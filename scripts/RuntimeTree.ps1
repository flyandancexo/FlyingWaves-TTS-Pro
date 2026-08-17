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
    [Parameter(Mandatory=$true)]
    [ValidateSet('VerifyResources','CopyResources','CopyLicenses','VerifyBuild','VerifyDist','CleanProvisioningCaches')]
    [string]$Action,
    [string]$Root = '',
    [string]$Source = '',
    [string]$Destination = '',
    [switch]$RunRuntimeTests
)

$ErrorActionPreference = 'Stop'

$KittenProfile = 'FlyingWaves-KittenTTS-0.8.1-minimal-v2'
$PiperProfile = 'FlyingWaves-Piper-1.6.1-runtime-v1'
$PhonemizerProfile = 'FlyingWaves-Misaki-0.9.4-ZHG2P-Cutlet-Romaji-v2'

$PiperVoices = @(
    'vi_VN-vais1000-medium','ko_KR-kss-medium','ur_PK-aegis_female-medium','ml_IN-meera-medium','id_ID-news_tts-medium',
    'ru_RU-irina-medium','uk_UA-tetiana-high','fa_IR-gyro-medium','ar_JO-kareem-medium','ka_GE-natia-medium',
    'pl_PL-gosia-medium','sv_SE-alma-medium','bg_BG-dimitar-medium','de_DE-thorsten-high','fr_FR-siwis-medium',
    'te_IN-maya-medium','hu_HU-anna-medium'
)

$KokoroVoices = @(
    'af_heart','af_bella','af_nicole','af_aoede','af_kore','af_sarah','af_sky','af_jessica','af_river','af_nova','af_alloy',
    'am_fenrir','am_michael','am_puck','am_echo','am_adam','am_santa','am_eric','am_liam','am_onyx',
    'bf_isabella','bf_alice','bf_lily','bf_emma','bm_fable','bm_george','bm_lewis','bm_daniel',
    'zf_xiaobei','zf_xiaoxiao','zf_xiaoyi','zf_xiaoni','zm_yunyang','zm_yunjian','zm_yunxia',
    'jf_alpha','jf_gongitsune','jf_tebukuro','jf_nezumi','jm_kumo',
    'hf_alpha','hf_beta','hm_omega','hm_psi','ef_dora','em_santa','em_alex','pf_dora','pm_alex','pm_santa',
    'if_sara','im_nicola','ff_siwis'
)

function Require-File([string]$Path, [long]$MinimumBytes = 1) {
    if (-not (Test-Path -LiteralPath $Path -PathType Leaf)) { throw "Required file is missing: $Path" }
    if ((Get-Item -LiteralPath $Path).Length -lt $MinimumBytes) { throw "Required file is unexpectedly small: $Path" }
}

function Require-Directory([string]$Path) {
    if (-not (Test-Path -LiteralPath $Path -PathType Container)) { throw "Required directory is missing: $Path" }
}

function Require-Profile([string]$Path, [string]$Expected) {
    Require-File $Path 1
    $Actual = (Get-Content -LiteralPath $Path -Raw).Trim()
    if ($Actual -ne $Expected) { throw "Runtime profile mismatch: $Path`nExpected: $Expected`nActual: $Actual" }
}

function Assert-Licenses([string]$LicenseRoot) {
    Require-Directory $LicenseRoot
    $required = @(
        'GPL-3.0.txt','THIRD_PARTY_NOTICES.txt','KittenTTS_MODELS_NOTICE.txt',
        'Britfone_LICENSE.txt','CMUdict_LICENSE.txt','KittenTTS_LICENSE.txt','kokoro.cpp_LICENSE.txt',
        'Piper_LICENSE.txt','Python_Kitten_Runtime_LICENSE.txt','Python_LICENSE.txt','Python_Piper_Runtime_LICENSE.txt',
        'sherpa-onnx_LICENSE.txt','ZipVoice_LICENSE.txt'
    )
    $optional = @('kokoro.cpp_NOTICE.txt','Misaki_LICENSE.txt','Cutlet_LICENSE.txt')
    foreach ($name in $required) { Require-File (Join-Path $LicenseRoot $name) 1 }

    $rootFiles = @(Get-ChildItem -LiteralPath $LicenseRoot -File -Force -ErrorAction Stop)
    foreach ($file in $rootFiles) {
        if ($file.Name -notin ($required + $optional)) { throw "Unexpected/stale license file: $($file.FullName)" }
    }
    $rootDirs = @(Get-ChildItem -LiteralPath $LicenseRoot -Directory -Force -ErrorAction Stop)
    foreach ($dir in $rootDirs) {
        if ($dir.Name -ne 'piper-voices') { throw "Unexpected license directory: $($dir.FullName)" }
    }

    $voiceRoot = Join-Path $LicenseRoot 'piper-voices'
    Require-Directory $voiceRoot
    $allowedCards = @()
    foreach ($voice in $PiperVoices) {
        $card = "$voice-MODEL_CARD.txt"
        $allowedCards += $card
        Require-File (Join-Path $voiceRoot $card) 1
    }
    $voiceFiles = @(Get-ChildItem -LiteralPath $voiceRoot -File -Force -ErrorAction Stop)
    foreach ($file in $voiceFiles) {
        if ($file.Name -notin $allowedCards) { throw "Unexpected/stale Piper model-card license: $($file.FullName)" }
    }
    $voiceDirs = @(Get-ChildItem -LiteralPath $voiceRoot -Directory -Force -ErrorAction Stop)
    if ($voiceDirs.Count -gt 0) { throw "Unexpected directory under Piper model-card licenses: $($voiceDirs[0].FullName)" }
}

function Copy-LicensesClean([string]$From, [string]$To) {
    Assert-Licenses $From
    if (Test-Path -LiteralPath $To) { Remove-Item -Recurse -Force -LiteralPath $To }
    New-Item -ItemType Directory -Force -Path $To | Out-Null

    $required = @(
        'GPL-3.0.txt','THIRD_PARTY_NOTICES.txt','KittenTTS_MODELS_NOTICE.txt',
        'Britfone_LICENSE.txt','CMUdict_LICENSE.txt','KittenTTS_LICENSE.txt','kokoro.cpp_LICENSE.txt',
        'Piper_LICENSE.txt','Python_Kitten_Runtime_LICENSE.txt','Python_LICENSE.txt','Python_Piper_Runtime_LICENSE.txt',
        'sherpa-onnx_LICENSE.txt','ZipVoice_LICENSE.txt'
    )
    foreach ($name in $required) { Copy-Item -Force -LiteralPath (Join-Path $From $name) -Destination (Join-Path $To $name) }
    foreach ($name in @('kokoro.cpp_NOTICE.txt','Misaki_LICENSE.txt')) {
        $sourceFile = Join-Path $From $name
        if (Test-Path -LiteralPath $sourceFile -PathType Leaf) { Copy-Item -Force -LiteralPath $sourceFile -Destination (Join-Path $To $name) }
    }
    $voiceTo = Join-Path $To 'piper-voices'
    New-Item -ItemType Directory -Force -Path $voiceTo | Out-Null
    foreach ($voice in $PiperVoices) {
        $card = "$voice-MODEL_CARD.txt"
        Copy-Item -Force -LiteralPath (Join-Path $From "piper-voices\$card") -Destination (Join-Path $voiceTo $card)
    }
    Assert-Licenses $To
}

function Assert-ResourcesTopLevel([string]$ResourcesRoot) {
    $allowed = @('espeak-ng-data','ipa','kitten','models','phonemizer','piper','sherpa-onnx','ui')
    Get-ChildItem -LiteralPath $ResourcesRoot -Force -ErrorAction Stop | ForEach-Object {
        if (-not $_.PSIsContainer -or $_.Name -notin $allowed) {
            throw "Unexpected top-level resource entry: $($_.FullName)"
        }
    }
}

function Assert-AppRuntimeLayout([string]$AppRoot, [bool]$AllowDiagnostics, [bool]$RequireLicenses) {
    $allowedDirs = @('generic','iconengines','imageformats','networkinformation','platforms','styles','tls','resources')
    if ($RequireLicenses) { $allowedDirs += 'licenses' }

    Get-ChildItem -LiteralPath $AppRoot -Directory -Force -ErrorAction Stop | ForEach-Object {
        if ($_.Name -notin $allowedDirs) { throw "Unexpected application runtime directory: $($_.FullName)" }
    }

    $resourcePrefix = [IO.Path]::GetFullPath((Join-Path $AppRoot 'resources')) + [IO.Path]::DirectorySeparatorChar
    $licensePrefix = [IO.Path]::GetFullPath((Join-Path $AppRoot 'licenses')) + [IO.Path]::DirectorySeparatorChar
    $bad = New-Object System.Collections.Generic.List[string]
    Get-ChildItem -LiteralPath $AppRoot -File -Recurse -Force -ErrorAction SilentlyContinue | ForEach-Object {
        $full = [IO.Path]::GetFullPath($_.FullName)
        $insideResources = $full.StartsWith($resourcePrefix,[StringComparison]::OrdinalIgnoreCase)
        $insideLicenses = $RequireLicenses -and $full.StartsWith($licensePrefix,[StringComparison]::OrdinalIgnoreCase)
        $runtimeDll = $_.Extension -eq '.dll'
        $runtimeExe = $_.Extension -eq '.exe' -and $_.DirectoryName -eq $AppRoot -and $_.Name -in @('FlyingWavesTTSPro.exe','espeak-ng.exe','ffmpeg.exe')
        $diagnostic = $AllowDiagnostics -and ($_.Name -in @('LOG_RUNTIME.txt','LOG_NATIVE_STDERR.txt') -or $_.Name -like 'CRASH_*.dmp')
        if (-not ($insideResources -or $insideLicenses -or $runtimeDll -or $runtimeExe -or $diagnostic)) { $bad.Add($_.FullName) }
    }
    if ($bad.Count -gt 0) { throw "Unexpected non-runtime file in application tree: $($bad[0])" }
}

function Assert-NoGeneratedGarbage([string]$TreeRoot) {
    Require-Directory $TreeRoot
    $bad = New-Object System.Collections.Generic.List[string]

    Get-ChildItem -LiteralPath $TreeRoot -Directory -Recurse -Force -ErrorAction SilentlyContinue | ForEach-Object {
        if ($_.Name -in @('__pycache__','.pytest_cache','.mypy_cache','.ruff_cache','.locks','python.__new','python.__old')) {
            $bad.Add($_.FullName)
        }
    }
    Get-ChildItem -LiteralPath $TreeRoot -File -Recurse -Force -ErrorAction SilentlyContinue | ForEach-Object {
        if ($_.Extension -in @('.pyc','.pyo') -or $_.Name -eq 'CACHEDIR.TAG') { $bad.Add($_.FullName) }
    }

    foreach ($engine in @('kitten','piper','phonemizer')) {
        $site = Join-Path $TreeRoot "$engine\python\Lib\site-packages"
        if (Test-Path -LiteralPath $site) {
            foreach ($name in @('pip','setuptools','wheel','_distutils_hack')) {
                if (Test-Path -LiteralPath (Join-Path $site $name)) { $bad.Add((Join-Path $site $name)) }
            }
            Get-ChildItem -LiteralPath $site -Directory -Force -ErrorAction SilentlyContinue | Where-Object {
                $_.Name -like 'pip-*.dist-info' -or $_.Name -like 'setuptools-*.dist-info' -or $_.Name -like 'wheel-*.dist-info'
            } | ForEach-Object { $bad.Add($_.FullName) }
        }
        $scripts = Join-Path $TreeRoot "$engine\python\Scripts"
        if (Test-Path -LiteralPath $scripts) { $bad.Add($scripts) }
    }

    $kittenSite = Join-Path $TreeRoot 'kitten\python\Lib\site-packages'
    foreach ($name in @('misaki','spacy','spacy_curated_transformers','thinc','torch','torchgen','functorch','sympy','networkx')) {
        if (Test-Path -LiteralPath (Join-Path $kittenSite $name)) { $bad.Add((Join-Path $kittenSite $name)) }
        Get-ChildItem -LiteralPath $kittenSite -Directory -Filter "$name-*.dist-info" -ErrorAction SilentlyContinue | ForEach-Object { $bad.Add($_.FullName) }
    }

    foreach ($legacy in @('models\kitten','kitten\kitten_synthesize.py','kitten\RUNTIME_PACKAGES.txt','piper\RUNTIME_PACKAGES.txt','phonemizer\RUNTIME_PACKAGES.txt')) {
        $path = Join-Path $TreeRoot $legacy
        if (Test-Path -LiteralPath $path) { $bad.Add($path) }
    }

    $phonSite = Join-Path $TreeRoot 'phonemizer\python\Lib\site-packages'
    foreach ($name in @('pyopenjtalk','numpy','sudachipy','sudachidict_core')) {
        if (Test-Path -LiteralPath (Join-Path $phonSite $name)) { $bad.Add((Join-Path $phonSite $name)) }
        Get-ChildItem -LiteralPath $phonSite -Directory -Filter "$name-*.dist-info" -ErrorAction SilentlyContinue | ForEach-Object { $bad.Add($_.FullName) }
    }

    if ($bad.Count -gt 0) {
        $sample = ($bad | Select-Object -First 25) -join "`n  "
        throw "Forbidden generated/provisioning material exists under $TreeRoot`n  $sample"
    }
}

function Assert-KittenModels([string]$ResourcesRoot) {
    $models = Join-Path $ResourcesRoot 'kitten\models'
    foreach ($marker in @('kitten-tts-mini-0.8.ready','kitten-tts-micro-0.8.ready','kitten-tts-nano-0.8-fp32.ready')) {
        Require-File (Join-Path $models $marker) 1
    }
    $checks = @(
        @{Repo='models--KittenML--kitten-tts-mini-0.8'; Model='kitten_tts_mini_v0_8.onnx'},
        @{Repo='models--KittenML--kitten-tts-micro-0.8'; Model='kitten_tts_micro_v0_8.onnx'},
        @{Repo='models--KittenML--kitten-tts-nano-0.8-fp32'; Model='kitten_tts_nano_v0_8.onnx'}
    )
    foreach ($c in $checks) {
        $repo = Join-Path $models $c.Repo
        Require-Directory $repo
        $model = Get-ChildItem -LiteralPath $repo -Recurse -File -Filter $c.Model -ErrorAction SilentlyContinue | Select-Object -First 1
        $voices = Get-ChildItem -LiteralPath $repo -Recurse -File -Filter 'voices.npz' -ErrorAction SilentlyContinue | Select-Object -First 1
        $config = Get-ChildItem -LiteralPath $repo -Recurse -File -Filter 'config.json' -ErrorAction SilentlyContinue | Select-Object -First 1
        if (-not $model -or $model.Length -lt 1000000) { throw "Kitten model payload is missing: $($c.Model)" }
        if (-not $voices -or $voices.Length -lt 100000) { throw "Kitten voices payload is missing: $($c.Repo)" }
        if (-not $config) { throw "Kitten config is missing: $($c.Repo)" }
    }
    $allowedTop = @(
        'kitten-tts-mini-0.8.ready','kitten-tts-micro-0.8.ready','kitten-tts-nano-0.8-fp32.ready',
        'models--KittenML--kitten-tts-mini-0.8','models--KittenML--kitten-tts-micro-0.8','models--KittenML--kitten-tts-nano-0.8-fp32'
    )
    $unexpected = @(Get-ChildItem -LiteralPath $models -Force -ErrorAction Stop | Where-Object { $_.Name -notin $allowedTop })
    if ($unexpected.Count -gt 0) { throw "Unexpected Kitten model-cache entry: $($unexpected[0].FullName)" }
}

function Assert-Resources([string]$ResourcesRoot, [bool]$DoRuntimeTests) {
    Require-Directory $ResourcesRoot
    Assert-ResourcesTopLevel $ResourcesRoot

    Require-File (Join-Path $ResourcesRoot 'models\kokoro-82m-q8_0.gguf') 100000000
    Require-File (Join-Path $ResourcesRoot 'models\kokoro-82m-f16.gguf') 100000000
    $kokoroVoiceRoot = Join-Path $ResourcesRoot 'models\voices'
    $allowedKokoroFiles = @()
    foreach ($voice in $KokoroVoices) {
        $name = "kokoro-voice-$voice.gguf"
        $allowedKokoroFiles += $name
        Require-File (Join-Path $kokoroVoiceRoot $name) 1000
    }
    $unexpectedKokoro = @(Get-ChildItem -LiteralPath $kokoroVoiceRoot -File -Filter 'kokoro-voice-*.gguf' -ErrorAction Stop | Where-Object { $_.Name -notin $allowedKokoroFiles })
    if ($unexpectedKokoro.Count -gt 0) { throw "Unexpected/retired Kokoro voice file: $($unexpectedKokoro[0].FullName)" }
    $kokoroVoiceFiles = @(Get-ChildItem -LiteralPath $kokoroVoiceRoot -File -Filter 'kokoro-voice-*.gguf' -ErrorAction Stop)
    if ($kokoroVoiceFiles.Count -ne 53) { throw "Expected exactly 53 Kokoro voices; found $($kokoroVoiceFiles.Count)." }

    foreach ($f in @('encoder.int8.onnx','decoder.int8.onnx','tokens.txt','lexicon.txt','vocos_24khz.onnx')) {
        Require-File (Join-Path $ResourcesRoot "models\zipvoice\$f") 1
    }
    Require-Directory (Join-Path $ResourcesRoot 'models\zipvoice\espeak-ng-data')
    Require-File (Join-Path $ResourcesRoot 'sherpa-onnx\bin\sherpa-onnx-offline-tts.exe') 100000

    Require-File (Join-Path $ResourcesRoot 'kitten\python\python.exe') 50000
    Require-File (Join-Path $ResourcesRoot 'kitten\kitten_tts_worker.py') 100
    Require-Profile (Join-Path $ResourcesRoot 'kitten\RUNTIME_PROFILE.txt') $KittenProfile
    Assert-KittenModels $ResourcesRoot

    Require-File (Join-Path $ResourcesRoot 'piper\python\python.exe') 50000
    Require-File (Join-Path $ResourcesRoot 'piper\piper_tts_worker.py') 100
    Require-Profile (Join-Path $ResourcesRoot 'piper\RUNTIME_PROFILE.txt') $PiperProfile
    $piperVoiceRoot = Join-Path $ResourcesRoot 'piper\voices'
    $allowedPiperFiles = @()
    foreach ($voice in $PiperVoices) {
        $allowedPiperFiles += "$voice.onnx"
        $allowedPiperFiles += "$voice.onnx.json"
        Require-File (Join-Path $piperVoiceRoot "$voice.onnx") 1000000
        Require-File (Join-Path $piperVoiceRoot "$voice.onnx.json") 100
    }
    $unexpectedPiper = @(Get-ChildItem -LiteralPath $piperVoiceRoot -File -Force -ErrorAction Stop | Where-Object { $_.Name -notin $allowedPiperFiles })
    if ($unexpectedPiper.Count -gt 0) { throw "Unexpected Piper voice/runtime file: $($unexpectedPiper[0].FullName)" }

    Require-File (Join-Path $ResourcesRoot 'phonemizer\python\python.exe') 50000
    Require-File (Join-Path $ResourcesRoot 'phonemizer\zh_phonemize.py') 100
    Require-File (Join-Path $ResourcesRoot 'phonemizer\ja_phonemize.py') 100
    Require-Profile (Join-Path $ResourcesRoot 'phonemizer\RUNTIME_PROFILE.txt') $PhonemizerProfile

    Require-Directory (Join-Path $ResourcesRoot 'espeak-ng-data')
    Require-File (Join-Path $ResourcesRoot 'ipa\cmudict.dict') 1000000
    Require-File (Join-Path $ResourcesRoot 'ipa\britfone.main.3.0.1.csv') 100000
    foreach ($f in @('FD-Icon.png','Start_Button.png','Que_Add_Button.png','Que_Update_Button.png','Que_start_button.png','Que_stop_button.png','custom_voice_button.png','Voice_engine.png','Pigeon_Coffee.png','FD-TTS.png')) {
        Require-File (Join-Path $ResourcesRoot "ui\$f") 1
    }

    Assert-NoGeneratedGarbage $ResourcesRoot

    if ($DoRuntimeTests) {
        $old = $env:PYTHONDONTWRITEBYTECODE
        $oldHfOffline = $env:HF_HUB_OFFLINE
        $oldHfTelemetry = $env:HF_HUB_DISABLE_TELEMETRY
        $env:PYTHONDONTWRITEBYTECODE = '1'
        $env:HF_HUB_OFFLINE = '1'
        $env:HF_HUB_DISABLE_TELEMETRY = '1'
        try {
            & (Join-Path $ResourcesRoot 'phonemizer\python\python.exe') -B (Join-Path $ResourcesRoot 'phonemizer\zh_phonemize.py') --self-test | Out-Null
            if ($LASTEXITCODE -ne 0) { throw "Chinese phonemizer runtime self-test failed with code $LASTEXITCODE." }
            & (Join-Path $ResourcesRoot 'phonemizer\python\python.exe') -B (Join-Path $ResourcesRoot 'phonemizer\ja_phonemize.py') --self-test | Out-Null
            if ($LASTEXITCODE -ne 0) { throw "Japanese phonemizer runtime self-test failed with code $LASTEXITCODE." }
            & (Join-Path $ResourcesRoot 'phonemizer\python\python.exe') -B -c "import cutlet; r=cutlet.Cutlet('hepburn').romaji('日本語'); assert r" | Out-Null
            if ($LASTEXITCODE -ne 0) { throw "Japanese Romaji runtime self-test failed with code $LASTEXITCODE." }
            $kittenBase = Join-Path ([IO.Path]::GetTempPath()) ('FlyingWaves_Kitten_Test_' + [guid]::NewGuid().ToString('N'))
            $kittenText = $kittenBase + '.txt'
            $kittenOut = $kittenBase + '.wav'
            [IO.File]::WriteAllText($kittenText,'Hello from FlyingWaves.',[Text.UTF8Encoding]::new($false))
            & (Join-Path $ResourcesRoot 'kitten\python\python.exe') -B (Join-Path $ResourcesRoot 'kitten\kitten_tts_worker.py') --model-id 'KittenML/kitten-tts-nano-0.8-fp32' --cache-dir (Join-Path $ResourcesRoot 'kitten\models') --voice 'Bella' --speed 1.0 --text-file $kittenText --output $kittenOut | Out-Null
            $kittenRc = $LASTEXITCODE
            $kittenOk = (Test-Path -LiteralPath $kittenOut) -and ((Get-Item -LiteralPath $kittenOut).Length -gt 44)
            Remove-Item -Force -ErrorAction SilentlyContinue $kittenText,$kittenOut
            if ($kittenRc -ne 0 -or -not $kittenOk) { throw "KittenTTS synthesis test failed with code $kittenRc." }
            $probeVoice = Join-Path $ResourcesRoot 'piper\voices\ko_KR-kss-medium.onnx'
            $piperBase = Join-Path ([IO.Path]::GetTempPath()) ('FlyingWaves_Piper_Test_' + [guid]::NewGuid().ToString('N'))
            $piperText = $piperBase + '.txt'
            $probeOut = $piperBase + '.wav'
            [IO.File]::WriteAllText($piperText,'안녕하세요.',[Text.UTF8Encoding]::new($false))
            & (Join-Path $ResourcesRoot 'piper\python\python.exe') -B (Join-Path $ResourcesRoot 'piper\piper_tts_worker.py') --model $probeVoice --speed 1.0 --text-file $piperText --output $probeOut | Out-Null
            $rc = $LASTEXITCODE
            $piperOk = (Test-Path -LiteralPath $probeOut) -and ((Get-Item -LiteralPath $probeOut).Length -gt 44)
            Remove-Item -Force -ErrorAction SilentlyContinue $piperText,$probeOut
            if ($rc -ne 0 -or -not $piperOk) { throw "Piper synthesis test failed with code $rc." }
        } finally {
            if ($null -eq $old) { Remove-Item Env:PYTHONDONTWRITEBYTECODE -ErrorAction SilentlyContinue } else { $env:PYTHONDONTWRITEBYTECODE = $old }
            if ($null -eq $oldHfOffline) { Remove-Item Env:HF_HUB_OFFLINE -ErrorAction SilentlyContinue } else { $env:HF_HUB_OFFLINE = $oldHfOffline }
            if ($null -eq $oldHfTelemetry) { Remove-Item Env:HF_HUB_DISABLE_TELEMETRY -ErrorAction SilentlyContinue } else { $env:HF_HUB_DISABLE_TELEMETRY = $oldHfTelemetry }
        }
        Assert-NoGeneratedGarbage $ResourcesRoot
    }
}

function Copy-ResourcesClean([string]$From, [string]$To) {
    Assert-Resources $From $false
    New-Item -ItemType Directory -Force -Path $To | Out-Null
    $args = @($From,$To,'/MIR','/COPY:DAT','/DCOPY:DAT','/R:2','/W:1','/NFL','/NDL','/NP',
        '/XD','__pycache__','.pytest_cache','.mypy_cache','.ruff_cache','.locks','python.__new','python.__old',
        '/XF','*.pyc','*.pyo','CACHEDIR.TAG')
    & robocopy @args | Out-Host
    $rc = $LASTEXITCODE
    if ($rc -ge 8) { throw "robocopy resources failed with exit code $rc." }
    Assert-Resources $To $false
}

switch ($Action) {
    'VerifyResources' {
        if ([string]::IsNullOrWhiteSpace($Root)) { throw '-Root is required.' }
        Assert-Resources (Resolve-Path -LiteralPath $Root).Path ([bool]$RunRuntimeTests)
        Write-Host 'Runtime resources verification PASSED.'
    }
    'CopyResources' {
        if ([string]::IsNullOrWhiteSpace($Source) -or [string]::IsNullOrWhiteSpace($Destination)) { throw '-Source and -Destination are required.' }
        Copy-ResourcesClean (Resolve-Path -LiteralPath $Source).Path $Destination
        Write-Host 'Clean runtime resource synchronization PASSED.'
    }
    'CopyLicenses' {
        if ([string]::IsNullOrWhiteSpace($Source) -or [string]::IsNullOrWhiteSpace($Destination)) { throw '-Source and -Destination are required.' }
        Copy-LicensesClean (Resolve-Path -LiteralPath $Source).Path $Destination
        Write-Host 'Clean license synchronization PASSED.'
    }
    'VerifyBuild' {
        if ([string]::IsNullOrWhiteSpace($Root)) { throw '-Root is required.' }
        $app = (Resolve-Path -LiteralPath $Root).Path
        Require-File (Join-Path $app 'FlyingWavesTTSPro.exe') 100000
        Require-File (Join-Path $app 'espeak-ng.exe') 10000
        Require-File (Join-Path $app 'ffmpeg.exe') 10000
        Assert-AppRuntimeLayout $app $true $false
        Assert-Resources (Join-Path $app 'resources') ([bool]$RunRuntimeTests)
        Write-Host 'Build runtime verification PASSED.'
    }
    'VerifyDist' {
        if ([string]::IsNullOrWhiteSpace($Root)) { throw '-Root is required.' }
        $app = (Resolve-Path -LiteralPath $Root).Path
        Require-File (Join-Path $app 'FlyingWavesTTSPro.exe') 100000
        Require-File (Join-Path $app 'espeak-ng.exe') 10000
        Require-File (Join-Path $app 'ffmpeg.exe') 10000
        Assert-Licenses (Join-Path $app 'licenses')
        Assert-AppRuntimeLayout $app $false $true
        Assert-Resources (Join-Path $app 'resources') $false
        $bad = @(Get-ChildItem -LiteralPath $app -File -Recurse -Force -ErrorAction SilentlyContinue | Where-Object { $_.Name -in @('LOG_RUNTIME.txt','LOG_NATIVE_STDERR.txt') -or $_.Name -like 'CRASH_*.dmp' })
        if ($bad.Count -gt 0) { throw "Development logs/dumps entered dist: $($bad[0].FullName)" }
        Write-Host 'Release verification PASSED.'
    }
    'CleanProvisioningCaches' {
        if ([string]::IsNullOrWhiteSpace($Root)) { throw '-Root is required.' }
        $project = (Resolve-Path -LiteralPath $Root).Path
        foreach ($p in @('deps\downloads','deps\kitten-hf-cache','deps\kitten-pip-cache','deps\runtime')) {
            $target = Join-Path $project $p
            if (Test-Path -LiteralPath $target) { Remove-Item -Recurse -Force -LiteralPath $target }
        }
        foreach ($f in @('resources\sherpa-onnx-runtime.tar.bz2','resources\zipvoice-model.tar.bz2')) {
            $target = Join-Path $project $f
            if (Test-Path -LiteralPath $target) { Remove-Item -Force -LiteralPath $target }
        }
        foreach ($r in @('resources\kitten','resources\piper','resources\phonemizer')) {
            $base = Join-Path $project $r
            foreach ($stage in @('python.__new','python.__old')) {
                $target = Join-Path $base $stage
                if (Test-Path -LiteralPath $target) { Remove-Item -Recurse -Force -LiteralPath $target }
            }
        }
        Write-Host 'Provisioning caches cleaned.'
    }
}
