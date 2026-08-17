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
    [Parameter(Mandatory = $true)]
    [ValidateSet('PreparePartial', 'WriteState')]
    [string]$Action,
    [string]$ProjectRoot = '.',
    [string]$BuildRoot = 'build'
)

$ErrorActionPreference = 'Stop'

$root = (Resolve-Path -LiteralPath $ProjectRoot).Path
$root = $root.TrimEnd([System.IO.Path]::DirectorySeparatorChar, [System.IO.Path]::AltDirectorySeparatorChar)
$buildPath = Join-Path $root $BuildRoot
$stateFile = Join-Path $buildPath '.flyingwaves_source_hashes.tsv'

function Get-TrackedFiles {
    $items = @()

    $cmake = Join-Path $root 'CMakeLists.txt'
    if (Test-Path -LiteralPath $cmake -PathType Leaf) {
        $items += Get-Item -LiteralPath $cmake
    }

    $src = Join-Path $root 'src'
    if (Test-Path -LiteralPath $src -PathType Container) {
        $items += Get-ChildItem -LiteralPath $src -Recurse -File
    }

    $rcTemplate = Join-Path $root 'resources\ui\FlyingWaves.rc.in'
    if (Test-Path -LiteralPath $rcTemplate -PathType Leaf) {
        $items += Get-Item -LiteralPath $rcTemplate
    }

    return @($items | Sort-Object FullName -Unique)
}

function Get-RelativePath([string]$FullName) {
    $relative = $FullName.Substring($root.Length)
    return $relative.TrimStart([System.IO.Path]::DirectorySeparatorChar, [System.IO.Path]::AltDirectorySeparatorChar)
}

function Get-Hash([string]$Path) {
    return (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash.ToLowerInvariant()
}

function Read-State {
    $map = @{}
    if (-not (Test-Path -LiteralPath $stateFile -PathType Leaf)) {
        return $map
    }

    foreach ($line in Get-Content -LiteralPath $stateFile) {
        if ([string]::IsNullOrWhiteSpace($line)) { continue }
        $parts = $line -split "`t", 2
        if ($parts.Count -eq 2) {
            $map[$parts[1]] = $parts[0].ToLowerInvariant()
        }
    }
    return $map
}

$tracked = @(Get-TrackedFiles)
if ($tracked.Count -eq 0) {
    throw 'No project source files were found to track.'
}

if ($Action -eq 'PreparePartial') {
    $now = Get-Date
    $safeTime = $now.AddSeconds(-2)
    $futureLimit = $now
    $previous = Read-State
    $baselineMissing = -not (Test-Path -LiteralPath $stateFile -PathType Leaf)
    $currentPaths = @{}
    $contentChanges = 0
    $futureFixes = 0

    foreach ($file in $tracked) {
        $relative = Get-RelativePath $file.FullName
        $currentPaths[$relative] = $true
        $hash = Get-Hash $file.FullName
        $contentChanged = $baselineMissing -or (-not $previous.ContainsKey($relative)) -or ($previous[$relative] -ne $hash)
        $futureTimestamp = $file.LastWriteTime -gt $futureLimit

        if ($contentChanged -or $futureTimestamp) {
            $oldTime = $file.LastWriteTime
            $file.LastWriteTime = $safeTime
            $reasons = @()
            if ($contentChanged) {
                $reasons += 'content changed'
                $contentChanges++
            }
            if ($futureTimestamp) {
                $reasons += 'future timestamp'
                $futureFixes++
            }
            Write-Output ('Prepared source: {0} [{1}] {2:yyyy-MM-dd HH:mm:ss} -> {3:yyyy-MM-dd HH:mm:ss}' -f $relative, ($reasons -join ', '), $oldTime, $safeTime)
        }
    }

    if (-not $baselineMissing) {
        $removed = @($previous.Keys | Where-Object { -not $currentPaths.ContainsKey($_) })
        if ($removed.Count -gt 0) {
            foreach ($path in $removed) {
                Write-Output ('Detected removed source: {0}' -f $path)
            }
            $cmake = Join-Path $root 'CMakeLists.txt'
            if (Test-Path -LiteralPath $cmake -PathType Leaf) {
                (Get-Item -LiteralPath $cmake).LastWriteTime = $safeTime
                Write-Output 'Prepared CMakeLists.txt because tracked source files were removed.'
            }
        }
    }

    if ($baselineMissing) {
        Write-Output ('Source hash baseline was missing; prepared all {0} tracked project source files so Ninja cannot miss an older-timestamp overlay.' -f $tracked.Count)
    } elseif (($contentChanges -eq 0) -and ($futureFixes -eq 0)) {
        Write-Output 'Project source content and timestamps are unchanged.'
    } else {
        Write-Output ('Prepared {0} content change(s) and {1} future timestamp correction(s).' -f $contentChanges, $futureFixes)
    }
    exit 0
}

if ($Action -eq 'WriteState') {
    if (-not (Test-Path -LiteralPath $buildPath -PathType Container)) {
        throw "Build directory does not exist: $buildPath"
    }

    $lines = @()
    foreach ($file in $tracked) {
        $relative = Get-RelativePath $file.FullName
        $hash = Get-Hash $file.FullName
        $lines += "$hash`t$relative"
    }

    $temp = "$stateFile.tmp"
    [System.IO.File]::WriteAllLines($temp, [string[]]$lines, (New-Object System.Text.UTF8Encoding($false)))
    Move-Item -LiteralPath $temp -Destination $stateFile -Force
    Write-Output ('Recorded source hash baseline for {0} project source files.' -f $tracked.Count)
    exit 0
}
