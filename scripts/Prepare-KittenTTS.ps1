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
$KittenRoot = Join-Path $ProjectRoot 'resources\kitten'
$PythonRoot = Join-Path $KittenRoot 'python'
$StageRoot = Join-Path $KittenRoot 'python.__new'
$OldRoot = Join-Path $KittenRoot 'python.__old'
$ModelsRoot = Join-Path $KittenRoot 'models'
$RuntimeHelper = Join-Path $KittenRoot 'kitten_tts_worker.py'
$SourceHelper = Join-Path $ProjectRoot 'src\kitten\kitten_tts_worker.py'
$ModelPrepareScript = Join-Path $ProjectRoot 'scripts\prepare_kitten_models.py'
$ProfileFile = Join-Path $KittenRoot 'RUNTIME_PROFILE.txt'
$ProfileValue = 'FlyingWaves-KittenTTS-0.8.1-minimal-v2'

$PythonVersion = '3.12.10'
$PythonZipName = "python-$PythonVersion-embed-amd64.zip"
$PythonZip = Join-Path $DepsDownloads $PythonZipName
$PythonUrl = "https://www.python.org/ftp/python/$PythonVersion/$PythonZipName"
$GetPip = Join-Path $DepsDownloads 'get-pip.py'
$GetPipUrl = 'https://bootstrap.pypa.io/get-pip.py'

$KittenVersion = '0.8.1'
$KittenWheelName = "kittentts-$KittenVersion-py3-none-any.whl"
$KittenWheel = Join-Path $DepsDownloads $KittenWheelName
$KittenWheelUrl = "https://github.com/KittenML/KittenTTS/releases/download/$KittenVersion/$KittenWheelName"
$KittenWheelSha256 = '482a436c4f1f3192153710376e459ff3689517ebcda7c2b051e2fd4187b41851'

function Download-IfMissing([string]$Path, [string]$Url, [string]$Label) {
    if (Test-Path -LiteralPath $Path) { Write-Host "Reusing $Label"; return }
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
    $lines = @(Get-Content -LiteralPath $pth.FullName)
    $lines = $lines | ForEach-Object { if ($_ -eq '#import site') { 'import site' } else { $_ } }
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

function Remove-ModelCacheMetadata() {
    Get-ChildItem -LiteralPath $ModelsRoot -Directory -Recurse -Force -ErrorAction SilentlyContinue |
        Where-Object { $_.Name -eq '.locks' } |
        Sort-Object FullName -Descending |
        ForEach-Object { Remove-Item -Recurse -Force -LiteralPath $_.FullName -ErrorAction SilentlyContinue }
    Get-ChildItem -LiteralPath $ModelsRoot -File -Recurse -Force -ErrorAction SilentlyContinue |
        Where-Object { $_.Name -eq 'CACHEDIR.TAG' } |
        ForEach-Object { Remove-Item -Force -LiteralPath $_.FullName -ErrorAction SilentlyContinue }
}

function Remove-LegacyKittenArtifacts() {
    foreach ($path in @(
        (Join-Path $ProjectRoot 'resources\models\kitten'),
        (Join-Path $KittenRoot 'kitten_synthesize.py')
    )) {
        if (Test-Path -LiteralPath $path) {
            Write-Host "Removing obsolete Kitten artifact: $path"
            Remove-Item -Recurse -Force -LiteralPath $path
        }
    }
}

function Remove-ProvisioningTools([string]$TargetRoot) {
    $site = Join-Path $TargetRoot 'Lib\site-packages'
    foreach ($name in @('pip','setuptools','wheel','_distutils_hack')) {
        $p = Join-Path $site $name
        if (Test-Path -LiteralPath $p) { Remove-Item -Recurse -Force -LiteralPath $p }
    }
    Get-ChildItem -LiteralPath $site -Directory -Force -ErrorAction SilentlyContinue | Where-Object {
        $_.Name -like 'pip-*.dist-info' -or $_.Name -like 'setuptools-*.dist-info' -or $_.Name -like 'wheel-*.dist-info'
    } | ForEach-Object { Remove-Item -Recurse -Force -LiteralPath $_.FullName }
    foreach ($f in @('distutils-precedence.pth')) {
        Remove-Item -Force -ErrorAction SilentlyContinue (Join-Path $site $f)
    }
    $scripts = Join-Path $TargetRoot 'Scripts'
    if (Test-Path -LiteralPath $scripts) { Remove-Item -Recurse -Force -LiteralPath $scripts }
    Remove-GeneratedPythonFiles $TargetRoot
}

function Ensure-KittenLicenses() {
    $licenses = Join-Path $ProjectRoot 'licenses'
    New-Item -ItemType Directory -Force -Path $licenses | Out-Null
    $pythonLicense = Join-Path $PythonRoot 'LICENSE.txt'
    if (Test-Path -LiteralPath $pythonLicense) { Copy-Item -Force $pythonLicense (Join-Path $licenses 'Python_Kitten_Runtime_LICENSE.txt') }
    $kittenLicense = Join-Path $licenses 'KittenTTS_LICENSE.txt'
    if (-not (Test-Path -LiteralPath $kittenLicense)) {
        Invoke-WebRequest -Uri 'https://raw.githubusercontent.com/KittenML/KittenTTS/f0282f0198d497b7256535b755f9f3e339c1baa7/LICENSE' -OutFile $kittenLicense
    }
}

function Assert-MinimalKitten([string]$TargetRoot) {
    $site = Join-Path $TargetRoot 'Lib\site-packages'
    foreach ($name in @('kittentts','numpy','onnxruntime','phonemizer','espeakng_loader','huggingface_hub')) {
        if (-not (Test-Path -LiteralPath (Join-Path $site $name))) { throw "Required Kitten runtime package is missing: $name" }
    }
    foreach ($name in @('misaki','spacy','spacy_curated_transformers','thinc','torch','torchgen','functorch','sympy','networkx')) {
        if (Test-Path -LiteralPath (Join-Path $site $name)) { throw "Unwanted Kitten dependency is present: $name" }
    }
}

function Test-Kitten([string]$Exe) {
    $text = Join-Path $KittenRoot '_runtime_test.txt'
    $wav = Join-Path $KittenRoot '_runtime_test.wav'
    $oldOffline = $env:HF_HUB_OFFLINE
    $oldTelemetry = $env:HF_HUB_DISABLE_TELEMETRY
    $env:HF_HUB_OFFLINE = '1'
    $env:HF_HUB_DISABLE_TELEMETRY = '1'
    Set-Content -LiteralPath $text -Value 'Hello from FlyingWaves.' -Encoding ASCII
    try {
        $args = @($RuntimeHelper,'--model-id','KittenML/kitten-tts-nano-0.8-fp32','--cache-dir',$ModelsRoot,'--voice','Bella','--speed','1.0','--text-file',$text,'--output',$wav)
        Invoke-Python $Exe $args 'KittenTTS synthesis test'
        if (-not (Test-Path -LiteralPath $wav) -or (Get-Item -LiteralPath $wav).Length -le 44) { throw 'KittenTTS synthesis test did not produce a usable WAV.' }
    } finally {
        Remove-Item -Force -ErrorAction SilentlyContinue $text,$wav
        if ($null -eq $oldOffline) { Remove-Item Env:HF_HUB_OFFLINE -ErrorAction SilentlyContinue } else { $env:HF_HUB_OFFLINE = $oldOffline }
        if ($null -eq $oldTelemetry) { Remove-Item Env:HF_HUB_DISABLE_TELEMETRY -ErrorAction SilentlyContinue } else { $env:HF_HUB_DISABLE_TELEMETRY = $oldTelemetry }
    }
}

New-Item -ItemType Directory -Force -Path $DepsDownloads,$KittenRoot,$ModelsRoot | Out-Null
Copy-Item -Force $SourceHelper $RuntimeHelper
Remove-Item -Force -ErrorAction SilentlyContinue (Join-Path $KittenRoot 'RUNTIME_PACKAGES.txt')

$profileReady = (Test-Path -LiteralPath $ProfileFile) -and ((Get-Content -LiteralPath $ProfileFile -Raw).Trim() -eq $ProfileValue) -and (Test-Path -LiteralPath (Join-Path $PythonRoot 'python.exe'))
if ($profileReady) {
    Write-Host 'Reusing verified minimal KittenTTS runtime.'
    Remove-ModelCacheMetadata
    Assert-MinimalKitten $PythonRoot
    Test-Kitten (Join-Path $PythonRoot 'python.exe')
    Remove-LegacyKittenArtifacts
    Remove-GeneratedPythonFiles $PythonRoot
    Ensure-KittenLicenses
    Write-Host 'KittenTTS runtime and models are ready.'
    exit 0
}

Remove-Item -Force -ErrorAction SilentlyContinue $ProfileFile
Download-IfMissing $PythonZip $PythonUrl $PythonZipName
Download-IfMissing $GetPip $GetPipUrl 'get-pip.py'
Download-IfMissing $KittenWheel $KittenWheelUrl $KittenWheelName
$actualHash = (Get-FileHash -Algorithm SHA256 -LiteralPath $KittenWheel).Hash.ToLowerInvariant()
if ($actualHash -ne $KittenWheelSha256) { throw "KittenTTS wheel SHA-256 mismatch. Expected $KittenWheelSha256, got $actualHash." }

try {
    Write-Host 'Building a clean minimal KittenTTS runtime in staging...'
    Initialize-EmbeddedPython $StageRoot
    $stagePython = Join-Path $StageRoot 'python.exe'
    Invoke-Python $stagePython @($GetPip,'--disable-pip-version-check','--no-warn-script-location','--no-compile') 'KittenTTS pip bootstrap'
    Invoke-Python $stagePython @('-m','pip','install','--no-cache-dir','--no-compile','--disable-pip-version-check','--no-warn-script-location','setuptools==83.0.0','wheel==0.47.0') 'KittenTTS build tools install'
    Invoke-Python $stagePython @('-m','pip','install','--no-cache-dir','--no-compile','--disable-pip-version-check','--no-warn-script-location','--no-build-isolation','docopt==0.6.2') 'docopt install'
    Invoke-Python $stagePython @('-m','pip','install','--no-cache-dir','--no-compile','--disable-pip-version-check','--no-warn-script-location','--no-deps',$KittenWheel) 'KittenTTS wheel install'
    Invoke-Python $stagePython @('-m','pip','install','--no-cache-dir','--no-compile','--disable-pip-version-check','--no-warn-script-location','--no-deps','num2words==0.5.14') 'num2words install'
    Invoke-Python $stagePython @('-m','pip','install','--no-cache-dir','--no-compile','--disable-pip-version-check','--no-warn-script-location','espeakng_loader==0.2.4','phonemizer-fork==3.3.2','onnxruntime==1.28.0','soundfile==0.14.0','numpy==2.5.2','huggingface_hub==1.27.0') 'KittenTTS runtime dependencies install'

    $onnxModel = Join-Path $StageRoot 'Lib\site-packages\kittentts\onnx_model.py'
    $lines = [IO.File]::ReadAllLines($onnxModel)
    $matchCount = @($lines | Where-Object { $_ -eq 'from misaki import en, espeak' }).Count
    if ($matchCount -ne 1) { throw "Expected exactly one unused Misaki import in pinned KittenTTS 0.8.1; found $matchCount." }
    $patched = @($lines | Where-Object { $_ -ne 'from misaki import en, espeak' })
    [IO.File]::WriteAllLines($onnxModel,$patched,[Text.UTF8Encoding]::new($false))
    Write-Host 'Removed the single unused Misaki import from pinned KittenTTS 0.8.1.'

    Assert-MinimalKitten $StageRoot
    Write-Host 'Downloading/reusing official KittenTTS 0.8 model files...'
    Invoke-Python $stagePython @($ModelPrepareScript,$ModelsRoot) 'KittenTTS model preparation'
    foreach ($marker in @('kitten-tts-mini-0.8.ready','kitten-tts-micro-0.8.ready','kitten-tts-nano-0.8-fp32.ready')) {
        if (-not (Test-Path -LiteralPath (Join-Path $ModelsRoot $marker))) { throw "KittenTTS model marker is missing: $marker" }
    }
    Remove-ModelCacheMetadata

    Test-Kitten $stagePython
    Remove-ProvisioningTools $StageRoot
    Assert-MinimalKitten $StageRoot
    Test-Kitten $stagePython
    Remove-GeneratedPythonFiles $StageRoot

    if (Test-Path -LiteralPath $OldRoot) { Remove-Item -Recurse -Force -LiteralPath $OldRoot }
    if (Test-Path -LiteralPath $PythonRoot) { Move-Item -LiteralPath $PythonRoot -Destination $OldRoot }
    try {
        Move-Item -LiteralPath $StageRoot -Destination $PythonRoot
        Test-Kitten (Join-Path $PythonRoot 'python.exe')
        Remove-LegacyKittenArtifacts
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

Ensure-KittenLicenses
Write-Host 'KittenTTS minimal runtime and models are ready.'
