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
$RuntimeRoot = Join-Path $ProjectRoot 'resources\phonemizer'
$PythonRoot = Join-Path $RuntimeRoot 'python'
$StageRoot = Join-Path $RuntimeRoot 'python.__new'
$OldRoot = Join-Path $RuntimeRoot 'python.__old'
$ZhSource = Join-Path $ProjectRoot 'src\phonemizer\zh_phonemize.py'
$JaSource = Join-Path $ProjectRoot 'src\phonemizer\ja_phonemize.py'
$ZhRuntime = Join-Path $RuntimeRoot 'zh_phonemize.py'
$JaRuntime = Join-Path $RuntimeRoot 'ja_phonemize.py'
$ProfileFile = Join-Path $RuntimeRoot 'RUNTIME_PROFILE.txt'
$ProfileValue = 'FlyingWaves-Misaki-0.9.4-ZHG2P-Cutlet-Romaji-v2'

$PythonVersion = '3.12.10'
$PythonZipName = "python-$PythonVersion-embed-amd64.zip"
$PythonZip = Join-Path $DepsDownloads $PythonZipName
$PythonUrl = "https://www.python.org/ftp/python/$PythonVersion/$PythonZipName"
$GetPip = Join-Path $DepsDownloads 'get-pip.py'
$GetPipUrl = 'https://bootstrap.pypa.io/get-pip.py'

function Download-IfMissing([string]$Path,[string]$Url,[string]$Label) {
    if (Test-Path -LiteralPath $Path) { Write-Host "Reusing $Label"; return }
    Write-Host "Downloading $Label..."; Invoke-WebRequest -Uri $Url -OutFile $Path
}
function Invoke-Python([string]$Exe,[string[]]$Arguments,[string]$Label) {
    & $Exe @Arguments
    $rc=$LASTEXITCODE
    if ($rc -ne 0) { throw "$Label failed with code $rc." }
}
function Initialize-EmbeddedPython([string]$TargetRoot) {
    if (Test-Path -LiteralPath $TargetRoot) { Remove-Item -Recurse -Force -LiteralPath $TargetRoot }
    New-Item -ItemType Directory -Force -Path $TargetRoot | Out-Null
    Expand-Archive -Path $PythonZip -DestinationPath $TargetRoot -Force
    $pth=Get-ChildItem -LiteralPath $TargetRoot -Filter 'python*._pth' | Select-Object -First 1
    if (-not $pth) { throw 'Portable Python ._pth file was not found.' }
    $lines=@(Get-Content -LiteralPath $pth.FullName) | ForEach-Object { if ($_ -eq '#import site') {'import site'} else {$_} }
    if ($lines -notcontains 'Lib\site-packages') { $lines += 'Lib\site-packages' }
    Set-Content -LiteralPath $pth.FullName -Value $lines -Encoding ASCII
    New-Item -ItemType Directory -Force -Path (Join-Path $TargetRoot 'Lib\site-packages') | Out-Null
}
function Remove-GeneratedPythonFiles([string]$TargetRoot) {
    Get-ChildItem -LiteralPath $TargetRoot -Directory -Recurse -Force -ErrorAction SilentlyContinue | Where-Object {$_.Name -eq '__pycache__'} | Sort-Object FullName -Descending | ForEach-Object {Remove-Item -Recurse -Force -LiteralPath $_.FullName -ErrorAction SilentlyContinue}
    Get-ChildItem -LiteralPath $TargetRoot -File -Recurse -Force -ErrorAction SilentlyContinue | Where-Object {$_.Extension -in @('.pyc','.pyo')} | ForEach-Object {Remove-Item -Force -LiteralPath $_.FullName -ErrorAction SilentlyContinue}
}
function Remove-ProvisioningTools([string]$TargetRoot) {
    $site=Join-Path $TargetRoot 'Lib\site-packages'
    foreach($name in @('pip','setuptools','wheel','_distutils_hack')) { $p=Join-Path $site $name; if(Test-Path -LiteralPath $p){Remove-Item -Recurse -Force -LiteralPath $p} }
    Get-ChildItem -LiteralPath $site -Directory -Force -ErrorAction SilentlyContinue | Where-Object {$_.Name -like 'pip-*.dist-info' -or $_.Name -like 'setuptools-*.dist-info' -or $_.Name -like 'wheel-*.dist-info'} | ForEach-Object {Remove-Item -Recurse -Force -LiteralPath $_.FullName}
    Remove-Item -Force -ErrorAction SilentlyContinue (Join-Path $site 'distutils-precedence.pth')
    $scripts=Join-Path $TargetRoot 'Scripts'; if(Test-Path -LiteralPath $scripts){Remove-Item -Recurse -Force -LiteralPath $scripts}
    Remove-GeneratedPythonFiles $TargetRoot
}
function Copy-LicenseFile([string]$SourceFile,[string]$TargetFile) {
    if(-not(Test-Path -LiteralPath $SourceFile -PathType Leaf)){return}
    if(Test-Path -LiteralPath $TargetFile){Remove-Item -Recurse -Force -LiteralPath $TargetFile}
    Copy-Item -Force -LiteralPath $SourceFile -Destination $TargetFile
    if(-not(Test-Path -LiteralPath $TargetFile -PathType Leaf)){throw "License normalization failed: $TargetFile"}
}
function Ensure-FrontendLicenses() {
    $licenses=Join-Path $ProjectRoot 'licenses'
    New-Item -ItemType Directory -Force -Path $licenses | Out-Null
    $pythonLicense=Join-Path $PythonRoot 'LICENSE.txt'
    Copy-LicenseFile $pythonLicense (Join-Path $licenses 'Python_LICENSE.txt')
    $site=Join-Path $PythonRoot 'Lib\site-packages'
    if(Test-Path -LiteralPath $site){
        $misakiLicense=Get-ChildItem -LiteralPath $site -Recurse -File -Filter 'LICENSE*' -ErrorAction SilentlyContinue | Where-Object {$_.FullName -match 'misaki.*dist-info'} | Select-Object -First 1
        if($misakiLicense){Copy-LicenseFile $misakiLicense.FullName (Join-Path $licenses 'Misaki_LICENSE.txt')}
        $cutletLicense=Get-ChildItem -LiteralPath $site -Recurse -File -Filter 'LICENSE*' -ErrorAction SilentlyContinue | Where-Object {$_.FullName -match 'cutlet.*dist-info'} | Select-Object -First 1
        if($cutletLicense){Copy-LicenseFile $cutletLicense.FullName (Join-Path $licenses 'Cutlet_LICENSE.txt')}
    }
}

function Assert-MinimalFrontend([string]$TargetRoot) {
    $site=Join-Path $TargetRoot 'Lib\site-packages'
    foreach($name in @('misaki','cutlet','jieba','pypinyin','cn2an','fugashi','jaconv','mojimoji','unidic_lite')) { if(-not(Test-Path -LiteralPath (Join-Path $site $name))){throw "Required phonemizer package is missing: $name"} }
    foreach($name in @('pyopenjtalk','numpy','sudachipy','sudachidict_core')) { if(Test-Path -LiteralPath (Join-Path $site $name)){throw "Unwanted second-generation Japanese dependency is present: $name"} }
}
function Test-Frontends([string]$Exe) {
    & $Exe -B $ZhRuntime --self-test | Out-Null; if($LASTEXITCODE -ne 0){throw "Chinese G2P self-test failed with code $LASTEXITCODE."}
    & $Exe -B $JaRuntime --self-test | Out-Null; if($LASTEXITCODE -ne 0){throw "Japanese Cutlet self-test failed with code $LASTEXITCODE."}
    & $Exe -B -c "import cutlet; r=cutlet.Cutlet('hepburn').romaji('日本語'); assert r" | Out-Null; if($LASTEXITCODE -ne 0){throw "Japanese Romaji self-test failed with code $LASTEXITCODE."}
}

New-Item -ItemType Directory -Force -Path $DepsDownloads,$RuntimeRoot | Out-Null
Copy-Item -Force $ZhSource $ZhRuntime
Copy-Item -Force $JaSource $JaRuntime
Remove-Item -Force -ErrorAction SilentlyContinue (Join-Path $RuntimeRoot 'RUNTIME_PACKAGES.txt')

$profileReady=(Test-Path -LiteralPath $ProfileFile) -and ((Get-Content -LiteralPath $ProfileFile -Raw).Trim() -eq $ProfileValue) -and (Test-Path -LiteralPath (Join-Path $PythonRoot 'python.exe'))
if($profileReady){
    Write-Host 'Reusing verified minimal Chinese/Japanese phonemizer runtime.'
    Assert-MinimalFrontend $PythonRoot
    Test-Frontends (Join-Path $PythonRoot 'python.exe')
    Remove-GeneratedPythonFiles $PythonRoot
    Ensure-FrontendLicenses
    Write-Host 'Chinese ZHG2P, Japanese direct Cutlet, and Japanese Romaji frontends are ready.'
    exit 0
}

Remove-Item -Force -ErrorAction SilentlyContinue $ProfileFile
Download-IfMissing $PythonZip $PythonUrl $PythonZipName
Download-IfMissing $GetPip $GetPipUrl 'get-pip.py'

try {
    Write-Host 'Building a clean Chinese ZHG2P + Japanese direct Cutlet runtime in staging...'
    Initialize-EmbeddedPython $StageRoot
    $stagePython=Join-Path $StageRoot 'python.exe'
    Invoke-Python $stagePython @($GetPip,'--disable-pip-version-check','--no-warn-script-location','--no-compile') 'phonemizer pip bootstrap'
    Invoke-Python $stagePython @('-m','pip','install','--no-cache-dir','--no-compile','--disable-pip-version-check','--no-warn-script-location','setuptools==83.0.0','wheel==0.47.0') 'phonemizer build tools install'
    Invoke-Python $stagePython @('-m','pip','install','--no-cache-dir','--no-compile','--disable-pip-version-check','--no-warn-script-location','--no-build-isolation','jieba==0.42.1') 'Jieba install'
    Invoke-Python $stagePython @('-m','pip','install','--no-cache-dir','--no-compile','--disable-pip-version-check','--no-warn-script-location','--no-deps','misaki==0.9.4') 'Misaki 0.9.4 install'
    Invoke-Python $stagePython @('-m','pip','install','--no-cache-dir','--no-compile','--disable-pip-version-check','--no-warn-script-location','addict==2.4.0','regex','ordered-set==4.1.0','pypinyin==0.55.0','pypinyin-dict==0.9.0','cn2an==0.5.24','proces==0.1.7','fugashi==1.5.2','jaconv==0.4.0','mojimoji==0.0.13','unidic-lite==1.0.8') 'Chinese/Japanese runtime dependencies install'
    Invoke-Python $stagePython @('-m','pip','install','--no-cache-dir','--no-compile','--disable-pip-version-check','--no-warn-script-location','--no-deps','cutlet==0.5.2') 'Japanese Romaji Cutlet install'

    Assert-MinimalFrontend $StageRoot
    Test-Frontends $stagePython
    Remove-ProvisioningTools $StageRoot
    Assert-MinimalFrontend $StageRoot
    Test-Frontends $stagePython
    Remove-GeneratedPythonFiles $StageRoot

    if(Test-Path -LiteralPath $OldRoot){Remove-Item -Recurse -Force -LiteralPath $OldRoot}
    if(Test-Path -LiteralPath $PythonRoot){Move-Item -LiteralPath $PythonRoot -Destination $OldRoot}
    try {
        Move-Item -LiteralPath $StageRoot -Destination $PythonRoot
        Test-Frontends (Join-Path $PythonRoot 'python.exe')
        Remove-GeneratedPythonFiles $PythonRoot
        Set-Content -LiteralPath $ProfileFile -Value $ProfileValue -Encoding ASCII
        if(Test-Path -LiteralPath $OldRoot){Remove-Item -Recurse -Force -LiteralPath $OldRoot}
    } catch {
        if(Test-Path -LiteralPath $PythonRoot){Remove-Item -Recurse -Force -LiteralPath $PythonRoot}
        if(Test-Path -LiteralPath $OldRoot){Move-Item -LiteralPath $OldRoot -Destination $PythonRoot}
        Remove-Item -Force -ErrorAction SilentlyContinue $ProfileFile
        throw
    }
} catch {
    if(Test-Path -LiteralPath $StageRoot){Remove-Item -Recurse -Force -LiteralPath $StageRoot -ErrorAction SilentlyContinue}
    throw
}

Ensure-FrontendLicenses
Write-Host 'Chinese ZHG2P, Japanese direct Cutlet, and Japanese Romaji frontends are ready.'
