param(
    [Parameter(Mandatory = $true)]
    [string[]]$Files,
    [string]$Message = "chore(queue): update workflow artifacts",
    [switch]$NoCommit
)

$ErrorActionPreference = "Stop"

$repoRoot = (Resolve-Path (Join-Path $PSScriptRoot "../..")).Path
Set-Location $repoRoot

if ($Files.Count -eq 0) {
    Write-Error "No files provided."
    exit 1
}

$validFiles = @()
foreach ($file in $Files) {
    if (Test-Path $file) {
        $validFiles += $file
        continue
    }

    $candidate = Join-Path $repoRoot $file
    if (Test-Path $candidate) {
        $validFiles += $file
    } else {
        Write-Error "File not found: $file"
        exit 1
    }
}

git add -- $validFiles
if ($LASTEXITCODE -ne 0) {
    exit $LASTEXITCODE
}

if ($NoCommit) {
    git status --short -- $validFiles
    exit 0
}

git commit -m $Message -- $validFiles
exit $LASTEXITCODE
