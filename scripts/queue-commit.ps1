param(
    [Parameter(Mandatory=$true)]
    [string]$Repo,

    [Parameter(Mandatory=$true)]
    [string]$Message,

    # Optional: stage only these files (relative to $Repo).
    # When omitted, falls back to git add --all (legacy behaviour).
    [string[]]$Files = @(),

    # Optional: task ID used only for log labelling; does not affect git.
    [string]$TaskId = ""
)

Set-StrictMode -Off
$ErrorActionPreference = 'Stop'

# -- Encoding: prevent garbled commit messages on CJK systems ----------------
[Console]::OutputEncoding = [System.Text.Encoding]::UTF8
$OutputEncoding          = [System.Text.Encoding]::UTF8

# -- Clear git env vars inherited from bash ----------------------------------
# Without this, git add may write to the wrong index and commit sees empty staging.
$env:GIT_DIR        = ""
$env:GIT_WORK_TREE  = ""
$env:GIT_INDEX_FILE = ""

# -- Helper: run git, capture stdout+stderr, return structured result --------
function Convert-ToTextLines {
    param([object[]]$Items)

    $lines = @()
    foreach ($item in @($Items))
    {
        if ($null -eq $item) { continue }
        $text = $item.ToString().Trim()
        if ($text -ne "") { $lines += $text }
    }
    return $lines
}

function Invoke-Git {
    param([string[]]$GitArgs)
    $prevPref = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'
    $out = & git -C $Repo @GitArgs 2>&1
    $code = $LASTEXITCODE
    $ErrorActionPreference = $prevPref
    [PSCustomObject]@{
        Lines    = Convert-ToTextLines @($out)
        ExitCode = $code
    }
}

function Normalize-FileList {
    param(
        [string]$RepoRoot,
        [string[]]$InputFiles
    )

    $normalized = @()
    foreach ($item in @($InputFiles))
    {
        if ($null -eq $item) { continue }
        $text = $item.ToString().Trim()
        if ($text -ne "") { $normalized += $text }
    }

    $wasCsvCollapsed = $false
    # powershell.exe -File ... -Files 'a','b' arrives as one "a,b" argument.
    if ($normalized.Count -eq 1 -and $normalized[0].Contains(",")) {
        $literal = $normalized[0]
        $literalRepoPath = Join-Path $RepoRoot $literal
        if (-not (Test-Path -LiteralPath $literalRepoPath)) {
            $split = @()
            foreach ($part in ($literal -split ",")) {
                $clean = $part.Trim().Trim("'`"")
                if ($clean -ne "") { $split += $clean }
            }
            if ($split.Count -gt 1) {
                $normalized = $split
                $wasCsvCollapsed = $true
            }
        }
    }

    [PSCustomObject]@{
        Files           = $normalized
        WasCsvCollapsed = $wasCsvCollapsed
    }
}

# -- 0. Validate commit message format ---------------------------------------
# Must match: feat(T-XXX): desc / fix / chore / docs / refactor / test
if ($Message -notmatch '^(feat|fix|chore|docs|refactor|test)\(T-\d+\):\s+\S') {
    Write-Output "INVALID_MESSAGE_FORMAT: '$Message'"
    Write-Output "  Required: 'type(T-XXX): description'  (e.g. feat(T-017): implement quest binding)"
    exit 7
}

# -- 1. Validate repo path ---------------------------------------------------
if (-not (Test-Path $Repo -PathType Container)) {
    Write-Output "ERROR_REPO_NOT_FOUND: $Repo"
    exit 3
}
if (-not (Test-Path (Join-Path $Repo ".git"))) {
    Write-Output "ERROR_NOT_GIT_REPO: $Repo"
    exit 3
}

# -- 1.5 Queue consistency preflight (when checker is available) ------------
$queueFilePath = Join-Path $Repo "Docs/TASK_QUEUE.md"
$taskStatusPath = Join-Path $Repo "scripts/task-status.json"
$queueConsistencyScript = Join-Path $Repo "scripts/check-queue-consistency.ps1"
if ((Test-Path $queueFilePath) -and (Test-Path $taskStatusPath) -and (Test-Path $queueConsistencyScript)) {
    $preflightOut = & powershell.exe -NoProfile -ExecutionPolicy Bypass -File $queueConsistencyScript -QueueFile $queueFilePath -TaskStatusFile $taskStatusPath 2>&1
    $preflightCode = $LASTEXITCODE
    foreach ($line in Convert-ToTextLines @($preflightOut)) {
        Write-Output ("CONSISTENCY> " + $line)
    }
    if ($preflightCode -ne 0) {
        Write-Output "CONSISTENCY> initial check failed, trying safe auto-fix once..."
        $autoFixOut = & powershell.exe -NoProfile -ExecutionPolicy Bypass -File $queueConsistencyScript -QueueFile $queueFilePath -TaskStatusFile $taskStatusPath -AutoFix 2>&1
        $autoFixCode = $LASTEXITCODE
        foreach ($line in Convert-ToTextLines @($autoFixOut)) {
            Write-Output ("CONSISTENCY> " + $line)
        }

        $recheckOut = & powershell.exe -NoProfile -ExecutionPolicy Bypass -File $queueConsistencyScript -QueueFile $queueFilePath -TaskStatusFile $taskStatusPath 2>&1
        $recheckCode = $LASTEXITCODE
        foreach ($line in Convert-ToTextLines @($recheckOut)) {
            Write-Output ("CONSISTENCY> " + $line)
        }

        if ($recheckCode -ne 0) {
            Write-Output "CONSISTENCY_CHECK_FAILED"
            exit 9
        }
    }
}

# -- 2. Record before-HEAD (handles empty repo first commit) ----------------
$before = $null
$r = Invoke-Git "rev-parse","HEAD"
if ($r.ExitCode -eq 0) { $before = ($r.Lines -join "").Trim() }

# -- 3. Early check: any changes at all? ------------------------------------
$r = Invoke-Git "status","--porcelain"
if (@($r.Lines).Count -eq 0) {
    Write-Output "NO_CHANGES"
    exit 0
}

# -- 3.5 Preflight: validate git index lock state and write permission -------
$indexLockPath = Join-Path (Join-Path $Repo ".git") "index.lock"
if (Test-Path $indexLockPath) {
    Write-Output ("INDEX_LOCK_EXISTS: " + $indexLockPath)
    Write-Output "HINT: close other git processes, then remove the lock manually if safe."
    exit 8
}

$indexProbePath = Join-Path (Join-Path $Repo ".git") ".queue-commit-write-probe.tmp"
try {
    [System.IO.File]::WriteAllText($indexProbePath, "probe")
    Remove-Item $indexProbePath -Force
}
catch {
    $probeError = $_.Exception.Message
    Write-Output "INDEX_DIR_NOT_WRITABLE: unable to write under .git"
    Write-Output ("DETAIL: " + $probeError)
    Write-Output "HINT: rerun in a session that can write git index files (index.lock)."
    exit 8
}

# Normalize -Files to handle native invocation collapsing CSV-style arguments.
$filesInfo = Normalize-FileList -RepoRoot $Repo -InputFiles $Files
$Files = @($filesInfo.Files)
if ($filesInfo.WasCsvCollapsed) {
    Write-Output "WARN: -Files arrived as one comma-joined argument; auto-splitting for git add."
}

# -- 4. Stage: specified files or fall back to all --------------------------
if ($Files.Count -gt 0) {
    # Stage only explicitly listed files to prevent unrelated dirty files leaking in
    $r = Invoke-Git (@("add", "--") + $Files)
} else {
    # No -Files supplied: fall back to git add --all (not recommended)
    Write-Output "WARN: no -Files specified, falling back to git add --all"
    $r = Invoke-Git "add","--all"
}
if ($r.ExitCode -ne 0) {
    $detail = ($r.Lines -join "; ")
    if ([string]::IsNullOrWhiteSpace($detail)) { $detail = "<no git output captured>" }
    Write-Output ("ADD_FAILED(exit " + $r.ExitCode + "): " + $detail)
    exit 4
}

# -- 5. Verify staging area is non-empty ------------------------------------
$r = Invoke-Git "diff","--cached","--name-only"
if (@($r.Lines | Where-Object { $_.Trim() -ne "" }).Count -eq 0) {
    Write-Output "STAGE_EMPTY_AFTER_ADD: staging area is empty after add. Check file paths and GIT_DIR env vars."
    exit 5
}

# -- 6. Commit ---------------------------------------------------------------
$r = Invoke-Git "commit","-m",$Message
if ($r.ExitCode -ne 0) {
    $detail = $r.Lines -join "`n"
    if ($detail -match "nothing to commit") {
        Write-Output "COMMIT_FAILED_NOTHING_TO_COMMIT"
    } elseif ($detail -match "hook") {
        Write-Output ("COMMIT_FAILED_HOOK(exit " + $r.ExitCode + "): " + $detail)
    } else {
        if ([string]::IsNullOrWhiteSpace($detail)) { $detail = "<no git output captured>" }
        Write-Output ("COMMIT_FAILED(exit " + $r.ExitCode + "): " + $detail)
    }
    exit 1
}

# -- 7. Verify HEAD changed --------------------------------------------------
$r = Invoke-Git "rev-parse","HEAD"
if ($r.ExitCode -ne 0) {
    Write-Output "HEAD_READ_FAILED"
    exit 6
}
$after = ($r.Lines -join "").Trim()

if ($null -ne $before -and $before -eq $after) {
    Write-Output "COMMIT_FAILED_NO_HEAD_CHANGE"
    exit 2
}

# -- 8. Success --------------------------------------------------------------
Write-Output ("COMMIT_OK=" + $after)
