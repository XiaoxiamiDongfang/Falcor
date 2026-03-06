param(
    [string]$QueuePath = "$PSScriptRoot/../TASK_QUEUE.md"
)

$ErrorActionPreference = "Stop"

if (-not (Test-Path $QueuePath)) {
    Write-Output "CONSISTENCY_FAIL"
    Write-Output "Reason: Queue file not found at $QueuePath"
    exit 1
}

$lines = Get-Content -Path $QueuePath
$content = $lines -join "`n"
$errors = @()

$requiredHeaders = @(
    "## IN PROGRESS",
    "## TODO",
    "## DONE (Pending Review)",
    "## REVIEWED",
    "## BLOCKED"
)

foreach ($header in $requiredHeaders) {
    $pattern = "(?m)^" + [regex]::Escape($header) + "\s*$"
    if ($content -notmatch $pattern) {
        $errors += "Missing section header: $header"
    }
}

$taskPattern = '^- \[[ xX]\] \*\*(T-\d+)\s+\[(LEAF|NONLEAF|ARCH)\]\[(DEV|DOC)\]\s+.+\*\*$'
$legacySingleTagPattern = '^- \[[ xX]\] \*\*(T-\d+)\s+\[(LEAF|NONLEAF|ARCH)\](?!\[).+\*\*$'
$taskHeaderAnyPattern = '^- \[[ xX]\] \*\*(T-\d+)\s+\[.+\].*\*\*$'
$dailyReviewPattern = '^- \[[ xX]\] \*\*(T-\d+)\s+\[ARCH\]\[DOC\]\s+Daily Code-Doc Compare Review \((\d{4}-\d{2}-\d{2})\)\*\*$'

$fieldRules = @{
    "Goal" = '^\s*-\s+Goal:\s*\S+'
    "In Scope" = '^\s*-\s+In Scope:\s*\S+'
    "Out of Scope" = '^\s*-\s+Out of Scope:\s*\S+'
    "Deliverables" = '^\s*-\s+Deliverables:\s*\S+'
    "Acceptance" = '^\s*-\s+Acceptance:\s*\S+'
    "Dependencies" = '^\s*-\s+Dependencies:\s*\S+'
}

$seenTaskIds = @{}
$dailyReviewDateCounts = @{}
$currentSection = ""
$inProgressCount = 0

$capturedTasks = @()
$activeTask = $null

function Flush-ActiveTask {
    param([ref]$TaskRef, [ref]$TaskList)
    if ($null -ne $TaskRef.Value) {
        $TaskList.Value += $TaskRef.Value
        $TaskRef.Value = $null
    }
}

for ($i = 0; $i -lt $lines.Count; $i++) {
    $lineNo = $i + 1
    $line = $lines[$i]

    if ($line -match '^##\s+(.+)$') {
        Flush-ActiveTask -TaskRef ([ref]$activeTask) -TaskList ([ref]$capturedTasks)
        $currentSection = $Matches[1]
        continue
    }

    if ($line -match $dailyReviewPattern) {
        $reviewDate = $Matches[2]
        if (-not $dailyReviewDateCounts.ContainsKey($reviewDate)) {
            $dailyReviewDateCounts[$reviewDate] = 0
        }
        $dailyReviewDateCounts[$reviewDate]++
    }

    if ($line -match $legacySingleTagPattern) {
        $errors += "Task uses legacy single-tag format at line ${lineNo}. Use [SCOPE][INTENT]."
    }

    $isTaskHeader = $false
    if ($line -match $taskPattern) {
        $isTaskHeader = $true
        Flush-ActiveTask -TaskRef ([ref]$activeTask) -TaskList ([ref]$capturedTasks)

        $taskId = $Matches[1]

        if ($seenTaskIds.ContainsKey($taskId)) {
            $errors += "Duplicate task id detected: $taskId"
        } else {
            $seenTaskIds[$taskId] = $true
        }

        if ($currentSection -eq "IN PROGRESS") {
            $inProgressCount++
        }

        if ($currentSection -eq "TODO" -or $currentSection -eq "IN PROGRESS") {
            $activeTask = [PSCustomObject]@{
                TaskId = $taskId
                Section = $currentSection
                StartLine = $lineNo
                Details = @()
            }
        }
    } elseif ($line -match $taskHeaderAnyPattern) {
        $isTaskHeader = $true
        $errors += "Invalid task tag format at line ${lineNo}. Expected [LEAF|NONLEAF|ARCH][DEV|DOC]."
    }

    if (-not $isTaskHeader -and $null -ne $activeTask) {
        $activeTask.Details += $line
    }
}

Flush-ActiveTask -TaskRef ([ref]$activeTask) -TaskList ([ref]$capturedTasks)

if ($inProgressCount -gt 1) {
    $errors += "IN PROGRESS has more than one active task."
}

foreach ($reviewDate in $dailyReviewDateCounts.Keys) {
    if ($dailyReviewDateCounts[$reviewDate] -gt 1) {
        $errors += "Multiple daily compare review tasks detected for ${reviewDate}. Keep at most one per day."
    }
}

foreach ($task in $capturedTasks) {
    foreach ($fieldName in $fieldRules.Keys) {
        $rule = $fieldRules[$fieldName]
        $hasField = $false
        foreach ($detailLine in $task.Details) {
            if ($detailLine -match $rule) {
                $hasField = $true
                break
            }
        }
        if (-not $hasField) {
            $errors += "Task $($task.TaskId) in '$($task.Section)' missing required field: $fieldName"
        }
    }
}

if ($errors.Count -gt 0) {
    Write-Output "CONSISTENCY_FAIL"
    foreach ($errorText in $errors) {
        Write-Output "Reason: $errorText"
    }
    exit 1
}

Write-Output "CONSISTENCY_OK"
exit 0
