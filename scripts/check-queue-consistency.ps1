param(
    [string]$QueueFile = "",
    [string]$TaskStatusFile = "",
    [switch]$AutoFix
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

if ([string]::IsNullOrWhiteSpace($QueueFile)) {
    $QueueFile = Join-Path $PSScriptRoot "..\Docs\TASK_QUEUE.md"
}

if ([string]::IsNullOrWhiteSpace($TaskStatusFile)) {
    $TaskStatusFile = Join-Path $PSScriptRoot "task-status.json"
}

function Write-Utf8NoBomFile {
    param(
        [string]$Path,
        [string[]]$Lines
    )

    $encoding = New-Object System.Text.UTF8Encoding($false)
    [System.IO.File]::WriteAllText($Path, ($Lines -join "`r`n"), $encoding)
}

function Get-HeaderLineIndex {
    param(
        [string[]]$Lines,
        [string]$Header
    )

    for ($i = 0; $i -lt $Lines.Count; $i++) {
        if ($Lines[$i].Trim() -eq $Header) {
            return $i
        }
    }

    return -1
}

function Get-SectionLines {
    param(
        [string[]]$Lines,
        [int]$StartIndex,
        [int]$EndIndexExclusive
    )

    if ($StartIndex -lt 0 -or $EndIndexExclusive -le $StartIndex) {
        return @()
    }

    $start = $StartIndex + 1
    $end = $EndIndexExclusive - 1
    if ($start -gt $end) {
        return @()
    }

    return @($Lines[$start..$end])
}

function Replace-LineRange {
    param(
        [string[]]$Lines,
        [int]$StartIndex,
        [int]$EndIndexExclusive,
        [string[]]$NewLines
    )

    $prefix = @()
    if ($StartIndex -gt 0) {
        $prefix = @($Lines[0..($StartIndex - 1)])
    }

    $suffix = @()
    if ($EndIndexExclusive -lt $Lines.Count) {
        $suffix = @($Lines[$EndIndexExclusive..($Lines.Count - 1)])
    }

    return @($prefix + @($NewLines) + $suffix)
}

function Get-TaskIdsFromSection {
    param(
        [string[]]$Lines,
        [string]$SectionName
    )

    $pattern = ""
    switch ($SectionName) {
        "TODO"        { $pattern = '^\s*-\s+\[\s\]\s+\*\*(T-\d{3})\b'; break }
        "DONE"        { $pattern = '^\s*-\s+\[x\]\s+\*\*(T-\d{3})\b'; break }
        "REVIEWED"    { $pattern = '^\s*-\s+\[x\]\s+\*\*(T-\d{3})\b'; break }
        "IN_PROGRESS" { $pattern = '^\s*-\s+(T-\d{3})\b'; break }
        "BLOCKED"     { $pattern = '^\s*-\s+(T-\d{3})\b'; break }
        default       { return @() }
    }

    $ids = New-Object System.Collections.Generic.List[string]
    foreach ($line in $Lines) {
        $m = [regex]::Match($line, $pattern, [System.Text.RegularExpressions.RegexOptions]::IgnoreCase)
        if ($m.Success) {
            $ids.Add($m.Groups[1].Value.ToUpperInvariant())
        }
    }

    return @($ids)
}

function Get-DoneStatusIds {
    param([string]$StatusFilePath)

    $doneStatusIds = New-Object System.Collections.Generic.HashSet[string]
    if (-not (Test-Path -LiteralPath $StatusFilePath)) {
        return $doneStatusIds
    }

    try {
        $statusJson = Get-Content -Raw -Encoding UTF8 -LiteralPath $StatusFilePath | ConvertFrom-Json
        foreach ($prop in $statusJson.PSObject.Properties) {
            $taskId = $prop.Name.ToUpperInvariant()
            $taskValue = $prop.Value
            if ($null -ne $taskValue -and $taskValue.PSObject.Properties.Name -contains "status") {
                if (($taskValue.status -as [string]).ToLowerInvariant() -eq "done") {
                    [void]$doneStatusIds.Add($taskId)
                }
            }
        }
    }
    catch {
        throw "Failed to parse task-status.json: $($_.Exception.Message)"
    }

    return $doneStatusIds
}

function Invoke-AutoFixQueue {
    param(
        [string[]]$Lines,
        [System.Collections.Generic.HashSet[string]]$DoneStatusIds
    )

    $messages = New-Object System.Collections.Generic.List[string]
    $indexInProgress = Get-HeaderLineIndex -Lines $Lines -Header "## IN PROGRESS"
    $indexTodo = Get-HeaderLineIndex -Lines $Lines -Header "## TODO"
    $indexDone = Get-HeaderLineIndex -Lines $Lines -Header "## DONE (Pending Review)"
    $indexReviewed = Get-HeaderLineIndex -Lines $Lines -Header "## REVIEWED"
    $indexBlocked = Get-HeaderLineIndex -Lines $Lines -Header "## BLOCKED"

    if ($indexInProgress -lt 0 -or $indexTodo -lt 0 -or $indexDone -lt 0 -or $indexReviewed -lt 0 -or $indexBlocked -lt 0) {
        $messages.Add("Skip auto-fix: required section headers are missing.")
        return [PSCustomObject]@{
            Changed  = $false
            Lines    = $Lines
            Messages = @($messages)
        }
    }

    $sectionInProgress = Get-SectionLines -Lines $Lines -StartIndex $indexInProgress -EndIndexExclusive $indexTodo
    $sectionTodo = Get-SectionLines -Lines $Lines -StartIndex $indexTodo -EndIndexExclusive $indexDone
    $sectionDone = Get-SectionLines -Lines $Lines -StartIndex $indexDone -EndIndexExclusive $indexReviewed
    $sectionReviewed = Get-SectionLines -Lines $Lines -StartIndex $indexReviewed -EndIndexExclusive $indexBlocked
    $sectionBlocked = Get-SectionLines -Lines $Lines -StartIndex $indexBlocked -EndIndexExclusive $Lines.Count

    $idsInProgress = @(Get-TaskIdsFromSection -Lines $sectionInProgress -SectionName "IN_PROGRESS")
    $idsDone = @(Get-TaskIdsFromSection -Lines $sectionDone -SectionName "DONE")
    $idsReviewed = @(Get-TaskIdsFromSection -Lines $sectionReviewed -SectionName "REVIEWED")
    $idsBlocked = @(Get-TaskIdsFromSection -Lines $sectionBlocked -SectionName "BLOCKED")

    # Auto-fix IN PROGRESS marker conflict: keep task id, remove (none).
    $inProgressHasNone = ($sectionInProgress -join "`n") -match '-\s+\(none\)'
    if ($inProgressHasNone -and $idsInProgress.Count -gt 0) {
        $sectionInProgress = @($sectionInProgress | Where-Object { $_ -notmatch '^\s*-\s+\(none\)\s*$' })
        $messages.Add("Removed '(none)' from IN PROGRESS because a task id is present.")
    }
    elseif (-not $inProgressHasNone -and $idsInProgress.Count -eq 0) {
        $sectionInProgress += "- (none)"
        $messages.Add("Inserted '(none)' into IN PROGRESS because no task id was found.")
    }

    # Auto-fix TODO drift: remove tasks that already exist in other sections or task-status(done).
    $removeTodoIds = New-Object System.Collections.Generic.HashSet[string]
    foreach ($taskId in $DoneStatusIds) { [void]$removeTodoIds.Add($taskId) }
    foreach ($taskId in $idsDone) { [void]$removeTodoIds.Add($taskId) }
    foreach ($taskId in $idsReviewed) { [void]$removeTodoIds.Add($taskId) }
    foreach ($taskId in $idsBlocked) { [void]$removeTodoIds.Add($taskId) }
    foreach ($taskId in $idsInProgress) { [void]$removeTodoIds.Add($taskId) }

    $todoStartPattern = '^\s*-\s+\[\s\]\s+\*\*(T-\d{3})\b'
    $newTodoLines = New-Object System.Collections.Generic.List[string]
    $seenTodoIds = New-Object System.Collections.Generic.HashSet[string]
    for ($i = 0; $i -lt $sectionTodo.Count;) {
        $m = [regex]::Match($sectionTodo[$i], $todoStartPattern, [System.Text.RegularExpressions.RegexOptions]::IgnoreCase)
        if (-not $m.Success) {
            $newTodoLines.Add($sectionTodo[$i])
            $i++
            continue
        }

        $taskId = $m.Groups[1].Value.ToUpperInvariant()
        $j = $i + 1
        while ($j -lt $sectionTodo.Count) {
            $nextIsTask = [regex]::IsMatch($sectionTodo[$j], $todoStartPattern, [System.Text.RegularExpressions.RegexOptions]::IgnoreCase)
            if ($nextIsTask) { break }
            $j++
        }

        $drop = $false
        if ($removeTodoIds.Contains($taskId)) {
            $drop = $true
            $messages.Add("Removed TODO block $taskId because it is already tracked elsewhere.")
        }
        elseif ($seenTodoIds.Contains($taskId)) {
            $drop = $true
            $messages.Add("Removed duplicate TODO block $taskId.")
        }

        if (-not $drop) {
            [void]$seenTodoIds.Add($taskId)
            for ($k = $i; $k -lt $j; $k++) {
                $newTodoLines.Add($sectionTodo[$k])
            }
        }

        $i = $j
    }
    $sectionTodo = @($newTodoLines)

    # Auto-fix duplicate DONE rows by TaskId (keep first).
    $donePattern = '^\s*-\s+\[x\]\s+\*\*(T-\d{3})\b'
    $newDoneLines = New-Object System.Collections.Generic.List[string]
    $seenDoneIds = New-Object System.Collections.Generic.HashSet[string]
    foreach ($line in $sectionDone) {
        $m = [regex]::Match($line, $donePattern, [System.Text.RegularExpressions.RegexOptions]::IgnoreCase)
        if (-not $m.Success) {
            $newDoneLines.Add($line)
            continue
        }

        $taskId = $m.Groups[1].Value.ToUpperInvariant()
        if ($seenDoneIds.Contains($taskId)) {
            $messages.Add("Removed duplicate DONE row $taskId.")
            continue
        }

        [void]$seenDoneIds.Add($taskId)
        $newDoneLines.Add($line)
    }
    $sectionDone = @($newDoneLines)

    $replacements = @()
    $replacements += [PSCustomObject]@{ Start = $indexInProgress + 1; End = $indexTodo; NewLines = $sectionInProgress }
    $replacements += [PSCustomObject]@{ Start = $indexTodo + 1; End = $indexDone; NewLines = $sectionTodo }
    $replacements += [PSCustomObject]@{ Start = $indexDone + 1; End = $indexReviewed; NewLines = $sectionDone }

    $updatedLines = $Lines
    $changed = $false
    foreach ($replacement in ($replacements | Sort-Object Start -Descending)) {
        $oldChunk = @()
        if ($replacement.End -gt $replacement.Start) {
            $oldChunk = @($updatedLines[$replacement.Start..($replacement.End - 1)])
        }

        if (($oldChunk -join "`n") -ne (($replacement.NewLines) -join "`n")) {
            $updatedLines = Replace-LineRange -Lines $updatedLines -StartIndex $replacement.Start -EndIndexExclusive $replacement.End -NewLines $replacement.NewLines
            $changed = $true
        }
    }

    return [PSCustomObject]@{
        Changed  = $changed
        Lines    = $updatedLines
        Messages = @($messages)
    }
}

function Invoke-ConsistencyCheck {
    param(
        [string[]]$Lines,
        [System.Collections.Generic.HashSet[string]]$DoneStatusIds
    )

    $issues = New-Object System.Collections.Generic.List[string]

    $indexInProgress = Get-HeaderLineIndex -Lines $Lines -Header "## IN PROGRESS"
    $indexTodo = Get-HeaderLineIndex -Lines $Lines -Header "## TODO"
    $indexDone = Get-HeaderLineIndex -Lines $Lines -Header "## DONE (Pending Review)"
    $indexReviewed = Get-HeaderLineIndex -Lines $Lines -Header "## REVIEWED"
    $indexBlocked = Get-HeaderLineIndex -Lines $Lines -Header "## BLOCKED"

    if ($indexInProgress -lt 0) { $issues.Add("Missing section header: ## IN PROGRESS") }
    if ($indexTodo -lt 0) { $issues.Add("Missing section header: ## TODO") }
    if ($indexDone -lt 0) { $issues.Add("Missing section header: ## DONE (Pending Review)") }
    if ($indexReviewed -lt 0) { $issues.Add("Missing section header: ## REVIEWED") }
    if ($indexBlocked -lt 0) { $issues.Add("Missing section header: ## BLOCKED") }

    if ($issues.Count -eq 0) {
        $sectionInProgress = Get-SectionLines -Lines $Lines -StartIndex $indexInProgress -EndIndexExclusive $indexTodo
        $sectionTodo = Get-SectionLines -Lines $Lines -StartIndex $indexTodo -EndIndexExclusive $indexDone
        $sectionDone = Get-SectionLines -Lines $Lines -StartIndex $indexDone -EndIndexExclusive $indexReviewed
        $sectionReviewed = Get-SectionLines -Lines $Lines -StartIndex $indexReviewed -EndIndexExclusive $indexBlocked
        $sectionBlocked = Get-SectionLines -Lines $Lines -StartIndex $indexBlocked -EndIndexExclusive $Lines.Count

        $idsInProgress = @(Get-TaskIdsFromSection -Lines $sectionInProgress -SectionName "IN_PROGRESS")
        $idsTodo = @(Get-TaskIdsFromSection -Lines $sectionTodo -SectionName "TODO")
        $idsDone = @(Get-TaskIdsFromSection -Lines $sectionDone -SectionName "DONE")
        $idsReviewed = @(Get-TaskIdsFromSection -Lines $sectionReviewed -SectionName "REVIEWED")
        $idsBlocked = @(Get-TaskIdsFromSection -Lines $sectionBlocked -SectionName "BLOCKED")

        $inProgressHasNone = ($sectionInProgress -join "`n") -match '-\s+\(none\)'
        if ($inProgressHasNone -and $idsInProgress.Count -gt 0) {
            $issues.Add("IN PROGRESS contains both '(none)' and task ids.")
        }
        if ($idsInProgress.Count -gt 1) {
            $issues.Add("IN PROGRESS contains multiple tasks: $($idsInProgress -join ', ')")
        }
        if (-not $inProgressHasNone -and $idsInProgress.Count -eq 0) {
            $issues.Add("IN PROGRESS has neither '(none)' nor a valid task bullet.")
        }

        $sectionMap = [ordered]@{
            "TODO"        = $idsTodo
            "IN_PROGRESS" = $idsInProgress
            "DONE"        = $idsDone
            "REVIEWED"    = $idsReviewed
            "BLOCKED"     = $idsBlocked
        }

        foreach ($sectionName in $sectionMap.Keys) {
            $duplicates = @($sectionMap[$sectionName] | Group-Object | Where-Object { $_.Count -gt 1 } | Select-Object -ExpandProperty Name)
            if ($duplicates.Count -gt 0) {
                $issues.Add("Duplicate task ids inside ${sectionName}: $($duplicates -join ', ')")
            }
        }

        $taskToSections = @{}
        foreach ($sectionName in $sectionMap.Keys) {
            foreach ($taskId in $sectionMap[$sectionName]) {
                if (-not $taskToSections.ContainsKey($taskId)) {
                    $taskToSections[$taskId] = New-Object System.Collections.Generic.List[string]
                }
                $taskToSections[$taskId].Add($sectionName)
            }
        }

        foreach ($taskId in $taskToSections.Keys) {
            $sections = $taskToSections[$taskId]
            if ($sections.Count -gt 1) {
                $issues.Add("Task id appears in multiple sections: $taskId -> $($sections -join ', ')")
            }
        }

        foreach ($taskId in $DoneStatusIds) {
            if ($idsTodo -contains $taskId) {
                $issues.Add("task-status marks done but task is still in TODO: $taskId")
            }
            if ($idsInProgress -contains $taskId) {
                $issues.Add("task-status marks done but task is still IN PROGRESS: $taskId")
            }
            if ($idsBlocked -contains $taskId) {
                $issues.Add("task-status marks done but task is in BLOCKED: $taskId")
            }
        }
    }

    return @($issues)
}

if (-not (Test-Path -LiteralPath $QueueFile)) {
    Write-Output "CONSISTENCY_FAIL"
    Write-Output "QUEUE_FILE_MISSING: $QueueFile"
    exit 2
}

$lines = Get-Content -Encoding UTF8 -LiteralPath $QueueFile

try {
    $doneStatusIds = Get-DoneStatusIds -StatusFilePath $TaskStatusFile
}
catch {
    Write-Output "CONSISTENCY_FAIL"
    Write-Output $_.Exception.Message
    exit 2
}

if ($AutoFix) {
    $fixResult = Invoke-AutoFixQueue -Lines $lines -DoneStatusIds $doneStatusIds
    foreach ($message in $fixResult.Messages) {
        Write-Output ("AUTOFIX> " + $message)
    }
    if ($fixResult.Changed) {
        Write-Utf8NoBomFile -Path $QueueFile -Lines $fixResult.Lines
        Write-Output "AUTOFIX_APPLIED"
        $lines = Get-Content -Encoding UTF8 -LiteralPath $QueueFile
    }
    else {
        Write-Output "AUTOFIX_NO_CHANGES"
    }
}

$issues = @(Invoke-ConsistencyCheck -Lines $lines -DoneStatusIds $doneStatusIds)
if ($issues.Count -gt 0) {
    Write-Output "CONSISTENCY_FAIL"
    foreach ($issue in $issues) {
        Write-Output $issue
    }
    exit 2
}

Write-Output "CONSISTENCY_OK"
exit 0
