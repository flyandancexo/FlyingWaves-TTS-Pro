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

$ErrorActionPreference = 'Stop'
$env:PYTHONDONTWRITEBYTECODE = '1'
$env:PIP_NO_CACHE_DIR = '1'
$env:PIP_DISABLE_PIP_VERSION_CHECK = '1'

$ProjectRoot = Split-Path -Parent $PSScriptRoot
$DepsDownloads = Join-Path $ProjectRoot 'deps\downloads'
$PiperRoot = Join-Path $ProjectRoot 'resources\piper'
$PythonRoot = Join-Path $PiperRoot 'python'
$StageRoot = Join-Path $PiperRoot 'python.__new'
$OldRoot = Join-Path $PiperRoot 'python.__old'
$VoicesRoot = Join-Path $PiperRoot 'voices'
$RuntimeHelper = Join-Path $PiperRoot 'piper_tts_worker.py'
$SourceHelper = Join-Path $ProjectRoot 'src\piper\piper_tts_worker.py'
$ProfileFile = Join-Path $PiperRoot 'RUNTIME_PROFILE.txt'
$ProfileValue = 'FlyingWaves-Piper-1.6.1-runtime-v1'

$PythonVersion = '3.12.10'
$PythonZipName = "python-$PythonVersion-embed-amd64.zip"
$PythonZip = Join-Path $DepsDownloads $PythonZipName
$PythonUrl = "https://www.python.org/ftp/python/$PythonVersion/$PythonZipName"
$GetPip = Join-Path $DepsDownloads 'get-pip.py'
$GetPipUrl = 'https://bootstrap.pypa.io/get-pip.py'

$PiperVersion = '1.6.1'
$PiperWheelName = "piper_tts-$PiperVersion-cp39-abi3-win_amd64.whl"
$PiperWheel = Join-Path $DepsDownloads $PiperWheelName
$PiperWheelUrl = "https://github.com/OHF-Voice/piper1-gpl/releases/download/v$PiperVersion/$PiperWheelName"
$PiperWheelSha256 = '30e5203d2fceb4baa5c95ead6f408847fb5970540d840478dc8e6d397679cefc'

$VoiceIds = @(
    'vi_VN-vais1000-medium','ko_KR-kss-medium','ur_PK-aegis_female-medium','ml_IN-meera-medium','id_ID-news_tts-medium',
    'ru_RU-irina-medium','uk_UA-tetiana-high','fa_IR-gyro-medium','ar_JO-kareem-medium','ka_GE-natia-medium',
    'pl_PL-gosia-medium','sv_SE-alma-medium','bg_BG-dimitar-medium','de_DE-thorsten-high','fr_FR-siwis-medium',
    'te_IN-maya-medium','hu_HU-anna-medium'
)

$UpdatedVoiceTests = [ordered]@{
    'ru_RU-irina-medium' = 'Здравствуйте.'
    'te_IN-maya-medium' = 'నమస్కారం.'
    'uk_UA-tetiana-high' = 'Вітаю.'
    'ml_IN-meera-medium' = 'നമസ്കാരം.'
    'hu_HU-anna-medium' = 'Jó napot.'
}

function Download-IfMissing([string]$Path, [string]$Url, [string]$Label) {
    if (Test-Path -LiteralPath $Path) {
        Write-Host "Reusing $Label"
        return
    }
    Write-Host "Downloading $Label..."
    Invoke-WebRequest -Uri $Url -OutFile $Path
}

function Invoke-Python([string]$Exe, [string[]]$Arguments, [string]$Label) {
    & $Exe @Arguments
    $rc = $LASTEXITCODE
    if ($rc -ne 0) { throw "$Label failed with code $rc." }
}

function Initialize-EmbeddedPython([string]$TargetRoot) {
    if (Test-Path -LiteralPath $TargetRoot) { Remove-Item -Recurse -Force -LiteralPath $TargetRoot }
    New-Item -ItemType Directory -Force -Path $TargetRoot | Out-Null
    Expand-Archive -Path $PythonZip -DestinationPath $TargetRoot -Force
    $pth = Get-ChildItem -LiteralPath $TargetRoot -Filter 'python*._pth' | Select-Object -First 1
    if (-not $pth) { throw 'Portable Python ._pth file was not found.' }
    $lines = @(Get-Content -LiteralPath $pth.FullName) | ForEach-Object { if ($_ -eq '#import site') { 'import site' } else { $_ } }
    if ($lines -notcontains 'Lib\site-packages') { $lines += 'Lib\site-packages' }
    Set-Content -LiteralPath $pth.FullName -Value $lines -Encoding ASCII
    New-Item -ItemType Directory -Force -Path (Join-Path $TargetRoot 'Lib\site-packages') | Out-Null
}

function Remove-GeneratedPythonFiles([string]$TargetRoot) {
    Get-ChildItem -LiteralPath $TargetRoot -Directory -Recurse -Force -ErrorAction SilentlyContinue |
        Where-Object { $_.Name -eq '__pycache__' } |
        Sort-Object FullName -Descending |
        ForEach-Object { Remove-Item -Recurse -Force -LiteralPath $_.FullName -ErrorAction SilentlyContinue }
    Get-ChildItem -LiteralPath $TargetRoot -File -Recurse -Force -ErrorAction SilentlyContinue |
        Where-Object { $_.Extension -in @('.pyc','.pyo') } |
        ForEach-Object { Remove-Item -Force -LiteralPath $_.FullName -ErrorAction SilentlyContinue }
}

function Remove-ProvisioningTools([string]$TargetRoot) {
    $site = Join-Path $TargetRoot 'Lib\site-packages'
    foreach ($name in @('pip','setuptools','wheel','_distutils_hack')) {
        $path = Join-Path $site $name
        if (Test-Path -LiteralPath $path) { Remove-Item -Recurse -Force -LiteralPath $path }
    }
    Get-ChildItem -LiteralPath $site -Directory -Force -ErrorAction SilentlyContinue | Where-Object {
        $_.Name -like 'pip-*.dist-info' -or $_.Name -like 'setuptools-*.dist-info' -or $_.Name -like 'wheel-*.dist-info'
    } | ForEach-Object { Remove-Item -Recurse -Force -LiteralPath $_.FullName }
    Remove-Item -Force -ErrorAction SilentlyContinue (Join-Path $site 'distutils-precedence.pth')
    $scripts = Join-Path $TargetRoot 'Scripts'
    if (Test-Path -LiteralPath $scripts) { Remove-Item -Recurse -Force -LiteralPath $scripts }
    Remove-GeneratedPythonFiles $TargetRoot
}

function Assert-PiperRuntime([string]$TargetRoot) {
    $site = Join-Path $TargetRoot 'Lib\site-packages'
    foreach ($name in @('piper','onnxruntime','numpy','pathvalidate')) {
        if (-not (Test-Path -LiteralPath (Join-Path $site $name))) { throw "Required Piper package is missing: $name" }
    }
    if (Test-Path -LiteralPath (Join-Path $site 'piper\train')) { throw 'Piper training package remains in runtime.' }
}

function Ensure-SelectedVoices([string]$Exe) {
    $missing = New-Object System.Collections.Generic.List[string]
    foreach ($voice in $VoiceIds) {
        $model = Join-Path $VoicesRoot "$voice.onnx"
        $config = Join-Path $VoicesRoot "$voice.onnx.json"
        $modelOk = (Test-Path -LiteralPath $model -PathType Leaf) -and ((Get-Item -LiteralPath $model).Length -ge 1000000)
        $configOk = (Test-Path -LiteralPath $config -PathType Leaf) -and ((Get-Item -LiteralPath $config).Length -ge 100)
        if (-not ($modelOk -and $configOk)) { $missing.Add($voice) }
    }
    if ($missing.Count -eq 0) {
        Write-Host 'All selected Piper voices are already present.'
        return
    }
    Write-Host ("Downloading {0} missing Piper voice(s): {1}" -f $missing.Count, ($missing -join ', '))
    $download = @('-m','piper.download_voices','--data-dir',$VoicesRoot)
    foreach ($voice in $missing) { $download += $voice }
    Invoke-Python $Exe $download 'Piper voice download'
}

function Remove-UnselectedVoices() {
    $allowed = @()
    foreach ($voice in $VoiceIds) {
        $allowed += "$voice.onnx"
        $allowed += "$voice.onnx.json"
    }
    Get-ChildItem -LiteralPath $VoicesRoot -File -Force -ErrorAction SilentlyContinue | Where-Object {
        ($_.Name -like '*.onnx' -or $_.Name -like '*.onnx.json') -and $_.Name -notin $allowed
    } | ForEach-Object {
        Write-Host "Removing unselected Piper voice: $($_.Name)"
        Remove-Item -Force -LiteralPath $_.FullName
    }
}

function Assert-VoiceFiles() {
    foreach ($voice in $VoiceIds) {
        $model = Join-Path $VoicesRoot "$voice.onnx"
        $config = Join-Path $VoicesRoot "$voice.onnx.json"
        if (-not (Test-Path -LiteralPath $model) -or (Get-Item -LiteralPath $model).Length -lt 1000000) { throw "Piper model is missing or invalid: $voice.onnx" }
        if (-not (Test-Path -LiteralPath $config)) { throw "Piper model config is missing: $voice.onnx.json" }
    }
}

function Test-Piper([string]$Exe) {
    $probe = Join-Path $VoicesRoot 'ko_KR-kss-medium.onnx'
    $text = Join-Path $PiperRoot '_runtime_test.txt'
    $out = Join-Path $PiperRoot '_runtime_test.wav'
    [IO.File]::WriteAllText($text,'안녕하세요.',[Text.UTF8Encoding]::new($false))
    try {
        & $Exe -B $RuntimeHelper --model $probe --speed 1.0 --text-file $text --output $out
        $rc = $LASTEXITCODE
        if ($rc -ne 0) { throw "Piper synthesis test failed with code $rc." }
        if (-not (Test-Path -LiteralPath $out) -or (Get-Item -LiteralPath $out).Length -le 44) { throw 'Piper synthesis test did not produce a usable WAV.' }
    } finally {
        Remove-Item -Force -ErrorAction SilentlyContinue $text,$out
    }
}

function Test-PiperVoice([string]$Exe, [string]$VoiceId, [string]$SampleText) {
    $model = Join-Path $VoicesRoot "$VoiceId.onnx"
    $base = Join-Path $PiperRoot ('_voice_test_' + [guid]::NewGuid().ToString('N'))
    $textPath = $base + '.txt'
    $outPath = $base + '.wav'
    [IO.File]::WriteAllText($textPath,$SampleText,[Text.UTF8Encoding]::new($false))
    try {
        & $Exe -B $RuntimeHelper --model $model --speed 1.0 --text-file $textPath --output $outPath
        $rc = $LASTEXITCODE
        if ($rc -ne 0) { throw "Piper synthesis test failed for $VoiceId with code $rc." }
        if (-not (Test-Path -LiteralPath $outPath) -or (Get-Item -LiteralPath $outPath).Length -le 44) {
            throw "Piper synthesis test produced no usable WAV for $VoiceId."
        }
    } finally {
        Remove-Item -Force -ErrorAction SilentlyContinue $textPath,$outPath
    }
}

function Test-UpdatedVoices([string]$Exe) {
    foreach ($entry in $UpdatedVoiceTests.GetEnumerator()) {
        Write-Host "Testing Piper voice: $($entry.Key)"
        Test-PiperVoice $Exe $entry.Key $entry.Value
    }
}

function Ensure-PiperLicenses() {
    $licenses = Join-Path $ProjectRoot 'licenses'
    $voiceLicenses = Join-Path $licenses 'piper-voices'
    New-Item -ItemType Directory -Force -Path $licenses,$voiceLicenses | Out-Null

    $allowedCards = @()
    foreach ($voice in $VoiceIds) { $allowedCards += "$voice-MODEL_CARD.txt" }
    Get-ChildItem -LiteralPath $voiceLicenses -File -Filter '*-MODEL_CARD.txt' -ErrorAction SilentlyContinue |
        Where-Object { $_.Name -notin $allowedCards } |
        ForEach-Object { Remove-Item -Force -LiteralPath $_.FullName }

    $pythonLicense = Join-Path $PythonRoot 'LICENSE.txt'
    if (Test-Path -LiteralPath $pythonLicense) { Copy-Item -Force $pythonLicense (Join-Path $licenses 'Python_Piper_Runtime_LICENSE.txt') }

    $piperLicense = Join-Path $licenses 'Piper_LICENSE.txt'
    if (-not (Test-Path -LiteralPath $piperLicense)) {
        Invoke-WebRequest -Uri "https://raw.githubusercontent.com/OHF-Voice/piper1-gpl/v$PiperVersion/COPYING" -OutFile $piperLicense
    }

    foreach ($voice in $VoiceIds) {
        $parts = $voice -split '-',3
        $lang = $parts[0]
        $name = $parts[1]
        $quality = $parts[2]
        $family = ($lang -split '_',2)[0]
        $url = "https://huggingface.co/rhasspy/piper-voices/resolve/main/$family/$lang/$name/$quality/MODEL_CARD?download=true"
        $path = Join-Path $voiceLicenses "$voice-MODEL_CARD.txt"
        if (-not (Test-Path -LiteralPath $path)) { Invoke-WebRequest -Uri $url -OutFile $path }
    }
}

New-Item -ItemType Directory -Force -Path $DepsDownloads,$PiperRoot,$VoicesRoot | Out-Null
Copy-Item -Force $SourceHelper $RuntimeHelper
Remove-Item -Force -ErrorAction SilentlyContinue (Join-Path $PiperRoot 'RUNTIME_PACKAGES.txt')

$profileReady = (Test-Path -LiteralPath $ProfileFile) -and ((Get-Content -LiteralPath $ProfileFile -Raw).Trim() -eq $ProfileValue) -and (Test-Path -LiteralPath (Join-Path $PythonRoot 'python.exe'))
if ($profileReady) {
    Write-Host 'Reusing verified Piper runtime.'
    $runtimePython = Join-Path $PythonRoot 'python.exe'
    Assert-PiperRuntime $PythonRoot
    Ensure-SelectedVoices $runtimePython
    Assert-VoiceFiles
    Test-Piper $runtimePython
    Test-UpdatedVoices $runtimePython
    Remove-UnselectedVoices
    Assert-VoiceFiles
    Remove-GeneratedPythonFiles $PythonRoot
    Ensure-PiperLicenses
    Write-Host 'Piper runtime and 17 selected voices are ready.'
    exit 0
}

Remove-Item -Force -ErrorAction SilentlyContinue $ProfileFile
Download-IfMissing $PythonZip $PythonUrl $PythonZipName
Download-IfMissing $GetPip $GetPipUrl 'get-pip.py'
Download-IfMissing $PiperWheel $PiperWheelUrl $PiperWheelName
$hash = (Get-FileHash -Algorithm SHA256 -LiteralPath $PiperWheel).Hash.ToLowerInvariant()
if ($hash -ne $PiperWheelSha256) { throw "Piper wheel SHA-256 mismatch. Expected $PiperWheelSha256, got $hash." }

try {
    Write-Host 'Building a clean Piper runtime in staging...'
    Initialize-EmbeddedPython $StageRoot
    $stagePython = Join-Path $StageRoot 'python.exe'
    Invoke-Python $stagePython @($GetPip,'--disable-pip-version-check','--no-warn-script-location','--no-compile') 'Piper pip bootstrap'
    Invoke-Python $stagePython @('-m','pip','install','--no-cache-dir','--no-compile','--disable-pip-version-check','--no-warn-script-location',$PiperWheel) 'Piper runtime install'

    Write-Host 'Downloading/reusing 17 selected Piper voices...'
    $download = @('-m','piper.download_voices','--data-dir',$VoicesRoot) + $VoiceIds
    Invoke-Python $stagePython $download 'Piper voice download'
    Assert-VoiceFiles

    $train = Join-Path $StageRoot 'Lib\site-packages\piper\train'
    if (Test-Path -LiteralPath $train) {
        Remove-Item -Recurse -Force -LiteralPath $train
        Write-Host 'Removed Piper training-only package from runtime.'
    }

    Assert-PiperRuntime $StageRoot
    Test-Piper $stagePython
    Remove-ProvisioningTools $StageRoot
    Assert-PiperRuntime $StageRoot
    Test-Piper $stagePython
    Test-UpdatedVoices $stagePython
    Remove-GeneratedPythonFiles $StageRoot

    if (Test-Path -LiteralPath $OldRoot) { Remove-Item -Recurse -Force -LiteralPath $OldRoot }
    if (Test-Path -LiteralPath $PythonRoot) { Move-Item -LiteralPath $PythonRoot -Destination $OldRoot }
    try {
        Move-Item -LiteralPath $StageRoot -Destination $PythonRoot
        $finalPython = Join-Path $PythonRoot 'python.exe'
        Test-Piper $finalPython
        Test-UpdatedVoices $finalPython
        Remove-UnselectedVoices
        Assert-VoiceFiles
        Remove-GeneratedPythonFiles $PythonRoot
        Set-Content -LiteralPath $ProfileFile -Value $ProfileValue -Encoding ASCII
        if (Test-Path -LiteralPath $OldRoot) { Remove-Item -Recurse -Force -LiteralPath $OldRoot }
    } catch {
        if (Test-Path -LiteralPath $PythonRoot) { Remove-Item -Recurse -Force -LiteralPath $PythonRoot }
        if (Test-Path -LiteralPath $OldRoot) { Move-Item -LiteralPath $OldRoot -Destination $PythonRoot }
        Remove-Item -Force -ErrorAction SilentlyContinue $ProfileFile
        throw
    }
} catch {
    if (Test-Path -LiteralPath $StageRoot) { Remove-Item -Recurse -Force -LiteralPath $StageRoot -ErrorAction SilentlyContinue }
    throw
}

Ensure-PiperLicenses
Write-Host 'Piper runtime and 17 selected voices are ready.'
