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
    [string]$LogPath = ''
)

$ErrorActionPreference = 'Stop'
$ProjectRoot = Split-Path -Parent $PSScriptRoot
$RuntimeCleaner = Join-Path $PSScriptRoot 'Clean-RuntimeJunk.ps1'

if ($LogPath) {
    if (-not [IO.Path]::IsPathRooted($LogPath)) {
        $LogPath = Join-Path $ProjectRoot $LogPath
    }
}

function Write-CleanLine([string]$Message) {
    Write-Host $Message
    if ($LogPath) {
        Add-Content -LiteralPath $LogPath -Value $Message -Encoding UTF8
    }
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

if (-not (Test-Path -LiteralPath (Join-Path $ProjectRoot 'CMakeLists.txt') -PathType Leaf)) {
    throw 'This script must be run from the FlyingWaves project.'
}
if (-not (Test-Path -LiteralPath $RuntimeCleaner -PathType Leaf)) {
    throw 'scripts\Clean-RuntimeJunk.ps1 is missing.'
}

foreach ($filter in @('.runtime_prune_backup_*','.cleanup_runtime_quarantine_*')) {
    $recovery = @(Get-ChildItem -LiteralPath $ProjectRoot -Directory -Force -Filter $filter -ErrorAction SilentlyContinue)
    if ($recovery.Count -gt 0) {
        throw "Recovery data exists and was deliberately NOT deleted: $($recovery[0].FullName)"
    }
}

$before = Get-TreeStats $ProjectRoot
Write-CleanLine '============================================================'
Write-CleanLine 'FlyingWaves TTS Pro V3.2.20 Cleanup V1'
Write-CleanLine 'Permanent general cleanup - live output enabled'
Write-CleanLine '============================================================'
Write-CleanLine ("Project files before cleanup: {0}" -f $before.Count)
Write-CleanLine ("Project bytes before cleanup: {0}" -f $before.Bytes)
Write-CleanLine ''

# Remove old cleanup reports before creating this run's reports.
$oldReportFiles = [int64]0
$oldReportBytes = [int64]0
$oldReports = Join-Path $ProjectRoot 'cleanup_reports'
if (Test-Path -LiteralPath $oldReports) {
    $oldStats = Get-TreeStats $oldReports
    $oldReportFiles = [int64]$oldStats.Count
    $oldReportBytes = [int64]$oldStats.Bytes
    Write-CleanLine ("[1/6] Removing old cleanup reports: {0} files, {1} bytes" -f $oldStats.Count,$oldStats.Bytes)
    Remove-Item -LiteralPath $oldReports -Recurse -Force
} else {
    Write-CleanLine '[1/6] Old cleanup reports: none.'
}

$ReportRoot = Join-Path $ProjectRoot 'cleanup_reports'
New-Item -ItemType Directory -Force -Path $ReportRoot | Out-Null
$stamp = Get-Date -Format 'yyyyMMdd_HHmmss'
$SummaryPath = Join-Path $ReportRoot "CLEANUP_SUMMARY_$stamp.txt"
$LedgerPath = Join-Path $ReportRoot "CLEANUP_DELETED_$stamp.txt"
[IO.File]::WriteAllText($LedgerPath,'',[Text.UTF8Encoding]::new($false))

function Add-Ledger([string]$Category,[int64]$Files,[int64]$Bytes,[string]$Path) {
    $line = "$Category`t`t`t$Files`t$Bytes`t$Path"
    Add-Content -LiteralPath $LedgerPath -Value $line -Encoding UTF8
}

function Remove-CleanTarget([string]$Path,[string]$Category) {
    if (-not (Test-Path -LiteralPath $Path)) {
        Write-CleanLine ("  SKIP {0}: not present" -f $Path)
        return
    }
    $stats = Get-TreeStats $Path
    Write-CleanLine ("  DELETE {0}: {1} [{2} files, {3} bytes]" -f $Category,$Path,$stats.Count,$stats.Bytes)
    Add-Ledger $Category ([int64]$stats.Count) ([int64]$stats.Bytes) $Path
    Remove-Item -LiteralPath $Path -Recurse -Force
}

Write-CleanLine ''
Write-CleanLine '[2/6] Generated build/release material'
Remove-CleanTarget (Join-Path $ProjectRoot 'build') 'generated-build-tree'
Remove-CleanTarget (Join-Path $ProjectRoot 'dist') 'generated-release-tree'

Write-CleanLine ''
Write-CleanLine '[3/6] Provisioning caches, stale generated files, and obsolete workflow artifacts'
foreach ($rel in @('deps\downloads','deps\kitten-hf-cache','deps\kitten-pip-cache','deps\runtime')) {
    Remove-CleanTarget (Join-Path $ProjectRoot $rel) 'provisioning-cache'
}
foreach ($rel in @('resources\kitten\RUNTIME_PACKAGES.txt','resources\piper\RUNTIME_PACKAGES.txt','resources\phonemizer\RUNTIME_PACKAGES.txt')) {
    Remove-CleanTarget (Join-Path $ProjectRoot $rel) 'stale-runtime-inventory'
}
foreach ($rel in @(
    'resources\models\kitten',
    'resources\kitten\kitten_synthesize.py',
    'src\kitten\kitten_synthesize.py',
    'scripts\deploy_ucrt_runtime.bat',
    'docs\FlyingWaves_TTS_Pro_V3.2.18_Handoff.txt',
    'metadata\V3.2.15_VALIDATION.txt',
    'metadata\V3.2.16_VALIDATION.txt',
    'licenses\piper-voices\fr_FR-mls-medium-MODEL_CARD.txt',
    'licenses\PyOpenJTalk-Plus_LICENSE.txt',
    'scripts\Prune-PythonRuntime.ps1',
    'scripts\Minimize-Runtimes.ps1'
)) {
    Remove-CleanTarget (Join-Path $ProjectRoot $rel) 'confirmed-stale-or-rejected-artifact'
}
foreach ($name in @('2_build.bat','2_build_FULL.bat','2_build_PARTIAL.bat','3_run.bat','4_release.bat')) {
    Remove-CleanTarget (Join-Path $ProjectRoot $name) 'obsolete-workflow-script'
}

$misakiLicensePath = Join-Path $ProjectRoot 'licenses\Misaki_LICENSE.txt'
if (Test-Path -LiteralPath $misakiLicensePath -PathType Container) {
    Remove-CleanTarget $misakiLicensePath 'malformed-license-artifact'
}

foreach ($pattern in @('LOG_2_build*.txt','LOG_3_build*.txt','LOG_4_build*.txt','LOG_4_release*.txt','LOG_6_release*.txt')) {
    Get-ChildItem -LiteralPath $ProjectRoot -File -Filter $pattern -Force -ErrorAction SilentlyContinue | ForEach-Object {
        Remove-CleanTarget $_.FullName 'generated-log'
    }
}

Write-CleanLine ''
Write-CleanLine '[4/6] Generated Python/cache material'
$cacheRoots = @((Join-Path $ProjectRoot 'resources'),(Join-Path $ProjectRoot 'src'),(Join-Path $ProjectRoot 'scripts'))
foreach ($root in $cacheRoots) {
    if (-not (Test-Path -LiteralPath $root -PathType Container)) {
        Write-CleanLine ("  SKIP cache root: {0}" -f $root)
        continue
    }
    $dirs = @(Get-ChildItem -LiteralPath $root -Directory -Recurse -Force -ErrorAction SilentlyContinue | Where-Object {
        $_.Name -in @('__pycache__','.pytest_cache','.mypy_cache','.ruff_cache','.locks')
    } | Sort-Object { $_.FullName.Length } -Descending)
    foreach ($dir in $dirs) {
        if (Test-Path -LiteralPath $dir.FullName) {
            Remove-CleanTarget $dir.FullName 'generated-cache'
        }
    }
    $files = @(Get-ChildItem -LiteralPath $root -File -Recurse -Force -ErrorAction SilentlyContinue | Where-Object {
        $_.Extension -in @('.pyc','.pyo') -or $_.Name -eq 'CACHEDIR.TAG'
    })
    foreach ($file in $files) {
        if (Test-Path -LiteralPath $file.FullName) {
            Remove-CleanTarget $file.FullName 'generated-cache-file'
        }
    }
}

Write-CleanLine ''
Write-CleanLine '[5/6] Embedded runtime package cleanup'
Write-CleanLine '  Rule: only tests/examples/benchmarks and generated Python cache material are candidates.'
Write-CleanLine '  Babel locale data, eSpeak data, ONNX Runtime modules, NumPy, package source, dist-info, models and voices are preserved.'
& $RuntimeCleaner -ProjectRoot $ProjectRoot -LogPath $LogPath -LedgerPath $LedgerPath
if (-not $?) {
    throw 'Embedded runtime cleanup failed.'
}

Write-CleanLine ''
Write-CleanLine '[6/6] Final project checks and totals'
foreach ($name in @('1_dependencies.bat','2_clean.bat','3_build_FULL.bat','4_build_PARTIAL.bat','5_run.bat','6_release.bat')) {
    $path = Join-Path $ProjectRoot $name
    if (-not (Test-Path -LiteralPath $path -PathType Leaf)) {
        throw "Required workflow script is missing after cleanup: $name"
    }
    Write-CleanLine ("  KEEP required workflow: {0}" -f $name)
}
foreach ($path in @((Join-Path $ProjectRoot 'resources'),(Join-Path $ProjectRoot 'deps\kokoro.cpp'),(Join-Path $ProjectRoot 'FlyingWavesTest'))) {
    if (Test-Path -LiteralPath $path) {
        Write-CleanLine ("  KEEP protected project content: {0}" -f $path)
    }
}

$after = Get-TreeStats $ProjectRoot
$deletedFiles = [int64]$oldReportFiles
$deletedBytes = [int64]$oldReportBytes
if (Test-Path -LiteralPath $LedgerPath -PathType Leaf) {
    Get-Content -LiteralPath $LedgerPath | ForEach-Object {
        if (-not [string]::IsNullOrWhiteSpace($_)) {
            $parts = $_ -split "`t", 6
            if ($parts.Count -ge 5) {
                $filesValue = [int64]0
                $bytesValue = [int64]0
                if ([int64]::TryParse($parts[3],[ref]$filesValue)) { $deletedFiles += $filesValue }
                if ([int64]::TryParse($parts[4],[ref]$bytesValue)) { $deletedBytes += $bytesValue }
            }
        }
    }
}
$treeFileDelta = [int64]$before.Count - [int64]$after.Count
$treeByteDelta = [int64]$before.Bytes - [int64]$after.Bytes
$summary = @(
    'FlyingWaves TTS Pro V3.2.20 Cleanup V1',
    "Finished: $(Get-Date -Format o)",
    "Files before: $($before.Count)",
    "Bytes before: $($before.Bytes)",
    "Files after: $($after.Count)",
    "Bytes after: $($after.Bytes)",
    "Actual files deleted: $deletedFiles",
    "Actual bytes deleted: $deletedBytes",
    "Project tree file delta: $treeFileDelta",
    "Project tree byte delta: $treeByteDelta",
    'Note: tree delta includes the newly written cleanup log/report files.',
    "Deletion ledger: $LedgerPath",
    'VERIFICATION: PASSED'
)
[IO.File]::WriteAllLines($SummaryPath,$summary,[Text.UTF8Encoding]::new($false))

Write-CleanLine ''
Write-CleanLine ("Project files after cleanup: {0}" -f $after.Count)
Write-CleanLine ("Project bytes after cleanup: {0}" -f $after.Bytes)
Write-CleanLine ("ACTUAL FILES DELETED: {0}" -f $deletedFiles)
Write-CleanLine ("ACTUAL BYTES DELETED: {0}" -f $deletedBytes)
Write-CleanLine ("Project tree delta (includes new log/reports): {0} files, {1} bytes" -f $treeFileDelta,$treeByteDelta)
Write-CleanLine 'CLEANUP V1: PASSED'
Write-CleanLine ("Summary: {0}" -f $SummaryPath)
Write-CleanLine ("Deletion ledger: {0}" -f $LedgerPath)
Write-CleanLine 'If dependencies are not provisioned, run 1_dependencies.bat. Then run 3_build_FULL.bat.'
