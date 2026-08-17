<!-- Copyright (C) 2026 Flyandance JZ - GPL-3.0-or-later -->

# FlyingWaves TTS Pro

### Native Windows AI text-to-speech with 4 engines, 24 languages, 78 built-in voices, voice cloning, batch tasks, Speak Training, and WAV/MP3/M4A export.

<img src="img/FD-Icon.png" alt="FlyingWaves TTS Pro" width="128" align="left">

**FlyingWaves TTS Pro** is a native Windows desktop application for local AI speech generation, voice cloning, batch TTS work, and pronunciation practice. It combines **Kokoro, ZipVoice, KittenTTS, and Piper** in one interface with **24 supported languages**, **78 built-in voices**, reusable ZipVoice profiles, waveform playback, portable projects, and WAV/MP3/M4A audio export.

The application is designed for both quick one-time conversion and larger queued jobs. Enter text, choose an engine, model, language, voice, processing mode, and speed, then convert immediately or add the work to the Task queue. Successful audio is kept in memory so it can be played or saved without running TTS again.

Currently this is the only known open source AI voice TTS application to me. That is the reason for me to create it in the first place. I have put a huge amount of effort into making it into fruition. It has most of the functionalities that you would need a speech generator to do, and I also turn this into a relatively practical and useful spoken languages learning tool. There are more AI voice models that can be included, and more language/voice can be included as well, but GitHub has a 2 GiB file size limit, and I don't want to bloat it up with low quality voice and huge AI voice model, so most-likely this is the final version with hand-picked best option currently available. Time is also a factor. 
<br clear="left">

## Four TTS engines in one application

FlyingWaves currently integrates four local speech engines:

| Engine | Models / mode | Built-in voices | Main use |
|---|---|---:|---|
| **Kokoro** | F16 and F8, CPU or Vulkan | 53 | High-quality multilingual TTS |
| **ZipVoice** | Distill INT8 | Custom profiles | English US, English UK, and Chinese voice cloning |
| **KittenTTS** | Mini 80M, Micro 40M, Nano 15M FP32 | 8 | Lightweight English CPU TTS |
| **Piper** | 17 selected models | 17 | Additional multilingual CPU voices |

The **78 built-in voices** are 53 Kokoro voices, 8 KittenTTS voices, and 17 Piper voices. User-created ZipVoice profiles are additional custom voices and are not included in that count.

# Three main workspaces

FlyingWaves is built around three practical workflows: **direct TTS**, **batch production**, and **pronunciation training**. Each one has its own dedicated tab instead of forcing everything into one screen.

## 1. TTS — direct speech generation

<img src="img/FlyingWaves_TTS.png" alt="FlyingWaves TTS tab" width="100%">

The **TTS** tab is the main workspace for one-time speech generation. Choose the engine, model, language, voice, processing mode, and speech speed, then press **Convert**.

**Three key features:**

- **Four engines in one workflow** — switch between Kokoro, ZipVoice, KittenTTS, and Piper without changing applications.
- **Cached generated audio** — a successful conversion remains available for waveform review, playback, and saving without running TTS again.
- **Flexible local output** — export generated speech as native PCM16 WAV, MP3, or M4A.

The fresh default selection is **Kokoro F16 / English US / Bella**, while saved user preferences are respected after they have been set.

## 2. Task — batch TTS queue

<img src="img/FlyingWaves_queue.png" alt="FlyingWaves Task queue tab" width="100%">

The **Task** tab turns FlyingWaves into a batch production tool. **Add Queue** stores the current TTS job without starting synthesis, so a complete job list can be prepared before processing begins.

**Three key features:**

- **Visual batch queue** — tasks can be reordered, edited, removed, and processed sequentially with **Start Queue**.
- **Portable project workflow** — complete queued work can be saved and restored as `.fwp` project files.
- **Dedicated progress tracking** — percentage, elapsed time, and final total time are shown independently from one-time TTS conversion.

Each task card keeps its complete TTS configuration while showing the most useful identifying information. Card widths remain consistent even when the final row is only partially filled. **Stop Queue** stops the current run without deleting the interrupted task, allowing stopped or failed work to be retried later.

## 3. Speak — pronunciation training

<img src="img/FlyingWaves_speak.png" alt="FlyingWaves Speak Training tab" width="100%">

The **Speak** tab combines generated AI pronunciation with microphone recording so you can hear the reference, record yourself, compare both results, and save the audio from the same workspace.

**Three key features:**

- **AI pronunciation reference** — generate a consistent reference voice with dedicated pronunciation controls.
- **Record and compare** — capture your own speech through the microphone and compare it with the artificial pronunciation waveform.
- **Language-learning guidance** — Speak Training includes Basic Lesson phrases plus IPA, Pinyin, Romaji, or readable Vietnamese pronunciation guidance depending on the selected language.

Speak Training supports **General American English, British RP, Mandarin Chinese, Japanese, Spanish, and Vietnamese**. Each choice includes **10 Basic Lesson phrases**. For non-English lessons, the English translation is displayed under the native Training Text but is excluded from TTS and pronunciation conversion.

## ZipVoice cloning

<img src="img/FlyingWaves_clipper.png" alt="FlyingWaves ZipVoice Manager" width="460" align="right">

FlyingWaves includes two ZipVoice workflows. **ZipVoice Manager** creates reusable private `.fwvoice` profiles, while **Custom ZipVoice** provides a one-time external reference WAV and transcript workflow.

Saved profiles are categorized as **English US, English UK, or Chinese**. The manager identifies the language beside the profile name, while the normal TTS Voice selector displays only the voice name. A saved English US voice appears only under English US, an English UK voice only under English UK, and a Chinese voice only under Chinese.

Reusable `.fwvoice` packages contain the profile identity, name, language category, transcript, embedded reference WAV data, and SHA-256, so the original external WAV is not required after the profile is saved. This makes a cloned voice portable and reusable instead of tying it permanently to the original reference file.

<br clear="right">

## 24 supported languages

FlyingWaves currently supports **24 language families**, with separate US and UK English choices where provided: English, Chinese, Japanese, Hindi, Spanish, Portuguese, Italian, French, Vietnamese, Korean, Urdu, Malayalam, Indonesian, Russian, Ukrainian, Persian, Arabic, Georgian, Polish, Swedish, Bulgarian, German, Telugu, Hungarian.

Different engines cover different subsets of these languages. Kokoro supplies the main multilingual voice library, Piper extends the language range, ZipVoice provides English/Chinese cloning, and KittenTTS provides lightweight English models.

## Waveform, playback, and audio export

Successful speech generation is normalized into a shared PCM audio buffer. The waveform and playback controls allow immediate review, seeking, replay, and saving without another synthesis pass.

FlyingWaves supports three user-facing output formats:

- **WAV** — native mono PCM16 RIFF/WAVE output with no additional encoder.
- **MP3** — encoded with LAME.
- **M4A (AAC)** — encoded with FFmpeg.

WAV, MP3, and M4A are available for one-time TTS and Task output. WAV is also available when saving Speak pronunciation audio. Audio-format choices are stored in Settings. Bitrate controls are automatically disabled for WAV because uncompressed PCM does not use an encoder bitrate.

## CPU and Vulkan processing

Kokoro supports both **CPU** and **Vulkan GPU** processing. CPU thread count is configurable so the application can be adapted to different systems.

ZipVoice, KittenTTS, and Piper use their established local CPU/runtime paths. FlyingWaves keeps engine-specific inference behind a shared audio workflow so successful output can use the same waveform, playback, queue, project, and export systems.

## Settings

The **Setting** tab keeps application-wide preferences in one place, including CPU thread count, editor font and size, automatic playback, one-time audio format and bitrate, queue audio format and bitrate, and the queue output folder.

The queue output directory defaults to a **FlyingWaves** folder on the Windows Desktop and can be changed at any time.

## Highlights

- Native **Windows desktop application** — no browser UI required.
- **4 local AI TTS engines**: Kokoro, ZipVoice, KittenTTS, and Piper.
- **24 supported languages** with separate US/UK English choices.
- **78 built-in voices** plus user-created ZipVoice profiles.
- Reusable **English US, English UK, and Chinese voice cloning** profiles.
- Direct one-time TTS plus a visual, reorderable **batch Task queue**.
- Dedicated queue progress with percentage, elapsed time, and total time.
- Portable schema-3 **`.fwp` project files** for complete queued work.
- **Speak Training** with AI speech, microphone recording, IPA, Pinyin, Romaji, and readable Vietnamese guidance.
- Waveform display and integrated playback.
- **WAV, MP3, and M4A** export from already-generated audio.
- Kokoro **CPU and Vulkan GPU** processing.
- Persistent desktop settings and project-local runtimes/resources.
- Open-source **GNU GPL-3.0-or-later** project.

## License

FlyingWaves TTS Pro is free software licensed under **GNU GPL-3.0-or-later**. See `LICENSE`. Third-party software, models, voices, and data retain their own licenses as documented by the project.

## Buy Me a Coffee

If FlyingWaves TTS Pro is useful for speech generation, language study, voice experimentation, or preparing larger TTS projects, you can support continued development here:

[![paypal](https://www.paypalobjects.com/en_US/i/btn/btn_donateCC_LG.gif)](https://paypal.me/flyandance?country.x=US&locale.x=en_US)
