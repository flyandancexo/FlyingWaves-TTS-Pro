# ============================================================================
#  FLYINGWAVES TTS PRO
#  Flyandance JZ @ 2026
#  Copyright (C) 2026 Flyandance JZ
#  ----------------------------------------------------------------------------
#  This file is part of FlyingWaves TTS Pro.
#  Licensed under the GNU General Public License v3.0 or later.
#  SPDX-License-Identifier: GPL-3.0-or-later
#  Full license: licenses/GPL-3.0.txt
# ============================================================================

param(
    [Parameter(Mandatory=$true)][string]$ProjectRoot,
    [string]$LogPath = '',
    [string]$LedgerPath = '',
    [switch]$RequireReady
)

$ErrorActionPreference = 'Stop'
$ProjectRoot = (Resolve-Path -LiteralPath $ProjectRoot).Path
$ResourcesRoot = Join-Path $ProjectRoot 'resources'
$RuntimeTool = Join-Path $ProjectRoot 'scripts\RuntimeTree.ps1'

function Write-CleanLine([string]$Message) {
    Write-Host $Message
    if ($LogPath) {
        Add-Content -LiteralPath $LogPath -Value $Message -Encoding UTF8
    }
}

function Append-Ledger([string]$RuntimeName,[string]$Reason,[int64]$Files,[int64]$Bytes,[string]$Path) {
    if (-not $LedgerPath) { return }
    $line = "runtime-junk`t$RuntimeName`t$Reason`t$Files`t$Bytes`t$Path"
    Add-Content -LiteralPath $LedgerPath -Value $line -Encoding UTF8
}

function Get-TreeStats([string]$Path) {
    if (-not (Test-Path -LiteralPath $Path)) {
        return [pscustomobject]@{ Count=[int64]0; Bytes=[int64]0 }
    }
    $item = Get-Item -LiteralPath $Path -Force
    if (-not $item.PSIsContainer) {
        return [pscustomobject]@{ Count=[int64]1; Bytes=[int64]$item.Length }
    }
    $count = [int64]0
    $bytes = [int64]0
    Get-ChildItem -LiteralPath $Path -File -Recurse -Force -ErrorAction SilentlyContinue | ForEach-Object {
        $count++
        $bytes += [int64]$_.Length
    }
    return [pscustomobject]@{ Count=$count; Bytes=$bytes }
}

function Is-UnderPath([string]$Path,[string]$Parent) {
    $prefix = $Parent.TrimEnd('\') + '\'
    return $Path.StartsWith($prefix,[StringComparison]::OrdinalIgnoreCase)
}

if (-not (Test-Path -LiteralPath $RuntimeTool -PathType Leaf)) {
    throw "Runtime verification helper is missing: $RuntimeTool"
}

$runtimes = @(
    [pscustomobject]@{ Name='kitten'; Root=(Join-Path $ResourcesRoot 'kitten\python'); Profile=(Join-Path $ResourcesRoot 'kitten\RUNTIME_PROFILE.txt') },
    [pscustomobject]@{ Name='piper'; Root=(Join-Path $ResourcesRoot 'piper\python'); Profile=(Join-Path $ResourcesRoot 'piper\RUNTIME_PROFILE.txt') },
    [pscustomobject]@{ Name='phonemizer'; Root=(Join-Path $ResourcesRoot 'phonemizer\python'); Profile=(Join-Path $ResourcesRoot 'phonemizer\RUNTIME_PROFILE.txt') }
)

$missing = New-Object System.Collections.Generic.List[string]
foreach ($runtime in $runtimes) {
    foreach ($required in @(
        (Join-Path $runtime.Root 'python.exe'),
        (Join-Path $runtime.Root 'Lib\site-packages'),
        $runtime.Profile
    )) {
        if (-not (Test-Path -LiteralPath $required)) {
            $missing.Add($required)
        }
    }
}

if ($missing.Count -gt 0) {
    Write-CleanLine 'Embedded runtime cleanup: full runtime set is not provisioned.'
    foreach ($path in $missing) {
        Write-CleanLine ("  SKIP missing: {0}" -f $path)
    }
    if ($RequireReady) {
        throw 'Embedded runtime cleanup requires the fully provisioned Kitten, Piper, and phonemizer runtimes.'
    }
    Write-CleanLine 'Embedded runtime cleanup skipped. 1_dependencies.bat will run it automatically after provisioning.'
    return
}

$dirNames = @('__pycache__','.pytest_cache','.mypy_cache','.ruff_cache','tests','test','testdata','examples','example','benchmarks','benchmark')
$records = New-Object System.Collections.Generic.List[object]
$candidates = New-Object System.Collections.Generic.List[object]

foreach ($runtime in $runtimes) {
    $pythonRoot = (Resolve-Path -LiteralPath $runtime.Root).Path
    $siteRoot = Join-Path $pythonRoot 'Lib\site-packages'

    $rawDirs = @(Get-ChildItem -LiteralPath $pythonRoot -Directory -Recurse -Force -ErrorAction SilentlyContinue | Where-Object {
        $_.Name -in $dirNames
    })

    foreach ($topName in @('build','example','examples')) {
        $topPath = Join-Path $siteRoot $topName
        if (Test-Path -LiteralPath $topPath -PathType Container) {
            $rawDirs += Get-Item -LiteralPath $topPath -Force
        }
    }

    $selectedDirs = New-Object System.Collections.Generic.List[string]
    foreach ($dir in ($rawDirs | Sort-Object { $_.FullName.Length })) {
        $covered = $false
        foreach ($parent in $selectedDirs) {
            if (Is-UnderPath $dir.FullName $parent) {
                $covered = $true
                break
            }
        }
        if (-not $covered) {
            $selectedDirs.Add($dir.FullName)
            $reason = 'package-test-example-benchmark-tree'
            if ($dir.Name -in @('__pycache__','.pytest_cache','.mypy_cache','.ruff_cache')) {
                $reason = 'generated-python-cache'
            } elseif ($dir.FullName -eq (Join-Path $siteRoot 'build')) {
                $reason = 'top-level-packaging-artifact'
            }
            $candidates.Add([pscustomobject]@{ Runtime=$runtime.Name; PythonRoot=$pythonRoot; Path=$dir.FullName; Reason=$reason })
        }
    }

    $files = @(Get-ChildItem -LiteralPath $pythonRoot -File -Recurse -Force -ErrorAction SilentlyContinue | Where-Object {
        $_.Extension -in @('.pyc','.pyo') -or $_.Name -eq 'CACHEDIR.TAG' -or $_.Name -like 'test_*.py' -or $_.Name -like '*_test.py' -or $_.Name -eq 'conftest.py'
    })
    foreach ($file in $files) {
        $covered = $false
        foreach ($parent in $selectedDirs) {
            if (Is-UnderPath $file.FullName $parent) {
                $covered = $true
                break
            }
        }
        if ($covered) { continue }
        $reason = 'package-test-module'
        if ($file.Extension -in @('.pyc','.pyo') -or $file.Name -eq 'CACHEDIR.TAG') {
            $reason = 'generated-python-cache-file'
        }
        $candidates.Add([pscustomobject]@{ Runtime=$runtime.Name; PythonRoot=$pythonRoot; Path=$file.FullName; Reason=$reason })
    }
}

if ($candidates.Count -eq 0) {
    Write-CleanLine 'Embedded runtime cleanup: no removable test/example/cache material was found.'
    return
}

$totalCandidateFiles = [int64]0
$totalCandidateBytes = [int64]0
foreach ($candidate in $candidates) {
    $stats = Get-TreeStats $candidate.Path
    $totalCandidateFiles += [int64]$stats.Count
    $totalCandidateBytes += [int64]$stats.Bytes
}

Write-CleanLine ''
Write-CleanLine 'Embedded runtime cleanup: removable material found.'
Write-CleanLine ("  Candidate paths: {0}" -f $candidates.Count)
Write-CleanLine ("  Candidate files: {0}" -f $totalCandidateFiles)
Write-CleanLine ("  Candidate bytes: {0}" -f $totalCandidateBytes)
Write-CleanLine '  Safety: verify runtimes -> quarantine candidates -> verify again -> commit or restore.'
Write-CleanLine ''
Write-CleanLine 'Runtime verification BEFORE cleanup...'
& $RuntimeTool -Action VerifyResources -Root $ResourcesRoot -RunRuntimeTests
if (-not $?) {
    throw 'Runtime verification failed before runtime cleanup. No runtime package files were removed.'
}

$existingQuarantine = @(Get-ChildItem -LiteralPath $ProjectRoot -Directory -Force -Filter '.cleanup_runtime_quarantine_*' -ErrorAction SilentlyContinue)
if ($existingQuarantine.Count -gt 0) {
    throw "Existing runtime cleanup quarantine must be inspected first: $($existingQuarantine[0].FullName)"
}

$quarantine = Join-Path $ProjectRoot ('.cleanup_runtime_quarantine_' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Force -Path $quarantine | Out-Null
$committed = $false

try {
    foreach ($candidate in $candidates) {
        if (-not (Test-Path -LiteralPath $candidate.Path)) { continue }
        $stats = Get-TreeStats $candidate.Path
        $relative = $candidate.Path.Substring($candidate.PythonRoot.Length) -replace '^\\+',''
        $backupPath = Join-Path (Join-Path $quarantine $candidate.Runtime) $relative
        $backupParent = Split-Path -Parent $backupPath
        New-Item -ItemType Directory -Force -Path $backupParent | Out-Null

        Write-CleanLine ("  CLEAN {0}: {1} [{2} files, {3} bytes]" -f $candidate.Runtime,$relative,$stats.Count,$stats.Bytes)
        Move-Item -LiteralPath $candidate.Path -Destination $backupPath
        Append-Ledger $candidate.Runtime $candidate.Reason ([int64]$stats.Count) ([int64]$stats.Bytes) $candidate.Path
        $records.Add([pscustomobject]@{
            Original=$candidate.Path
            Backup=$backupPath
            Files=[int64]$stats.Count
            Bytes=[int64]$stats.Bytes
        })
    }

    Write-CleanLine ''
    Write-CleanLine 'Runtime verification AFTER cleanup...'
    & $RuntimeTool -Action VerifyResources -Root $ResourcesRoot -RunRuntimeTests
    if (-not $?) {
        throw 'Runtime verification failed after runtime cleanup.'
    }

    Remove-Item -LiteralPath $quarantine -Recurse -Force
    $committed = $true
    $removedFiles = [int64]0
    $removedBytes = [int64]0
    foreach ($record in $records) {
        $removedFiles += $record.Files
        $removedBytes += $record.Bytes
    }
    Write-CleanLine ("Embedded runtime cleanup PASSED: {0} files, {1} bytes removed." -f $removedFiles,$removedBytes)
} catch {
    $failure = $_.Exception.Message
    Write-CleanLine ("Runtime cleanup validation FAILED: {0}" -f $failure)
    Write-CleanLine 'Restoring quarantined runtime files...'
    for ($i = $records.Count - 1; $i -ge 0; $i--) {
        $record = $records[$i]
        if (-not (Test-Path -LiteralPath $record.Backup)) { continue }
        $originalParent = Split-Path -Parent $record.Original
        New-Item -ItemType Directory -Force -Path $originalParent | Out-Null
        if (Test-Path -LiteralPath $record.Original) {
            Remove-Item -LiteralPath $record.Original -Recurse -Force
        }
        Move-Item -LiteralPath $record.Backup -Destination $record.Original
    }
    if (Test-Path -LiteralPath $quarantine) {
        Remove-Item -LiteralPath $quarantine -Recurse -Force -ErrorAction SilentlyContinue
    }
    Write-CleanLine 'Runtime files restored. No runtime cleanup was committed.'
    throw $failure
} finally {
    if (-not $committed -and (Test-Path -LiteralPath $quarantine)) {
        Write-CleanLine ("WARNING: runtime cleanup quarantine remains for manual recovery: {0}" -f $quarantine)
    }
}
