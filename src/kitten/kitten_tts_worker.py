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

import argparse
import contextlib
import io
import os
import sys

# Keep the portable runtime clean after deployment.
sys.dont_write_bytecode = True


def parse_args():
    parser = argparse.ArgumentParser(description="FlyingWaves KittenTTS helper")
    parser.add_argument("--model-id", required=True)
    parser.add_argument("--cache-dir", required=True)
    parser.add_argument("--voice", required=True)
    parser.add_argument("--speed", type=float, required=True)
    parser.add_argument("--text-file", required=True)
    parser.add_argument("--output", required=True)
    parser.add_argument("--self-test", action="store_true")
    return parser.parse_args()


def main():
    args = parse_args()

    os.environ.setdefault("HF_HUB_OFFLINE", "1")
    os.environ.setdefault("HF_HUB_DISABLE_TELEMETRY", "1")
    os.environ.setdefault("PYTHONUTF8", "1")

    try:
        # KittenTTS 0.8.1 uses phonemizer-fork directly for English.
        # Point it at the eSpeak-NG DLL/data bundled by espeakng-loader so
        # FlyingWaves does not depend on a machine-wide eSpeak installation.
        import espeakng_loader
        from phonemizer.backend.espeak.wrapper import EspeakWrapper

        EspeakWrapper.set_library(str(espeakng_loader.get_library_path()))
        EspeakWrapper.set_data_path(str(espeakng_loader.get_data_path()))

        from kittentts import KittenTTS
        import soundfile as sf
    except Exception as exc:
        print(f"KittenTTS runtime import failed: {exc}", file=sys.stderr)
        return 20

    if args.self_test:
        print("KittenTTS runtime imports are available.")
        return 0

    try:
        with open(args.text_file, "r", encoding="utf-8") as handle:
            text = handle.read().strip()
    except OSError as exc:
        print(f"Could not read KittenTTS input text: {exc}", file=sys.stderr)
        return 21

    if not text:
        print("KittenTTS input text is empty.", file=sys.stderr)
        return 22

    speed = max(0.25, min(4.0, float(args.speed)))

    try:
        # KittenTTS 0.8.1 prints the full synthesis text during generate().
        # Suppress that library stdout so FlyingWaves logs do not copy user text.
        captured = io.StringIO()
        with contextlib.redirect_stdout(captured):
            model = KittenTTS(args.model_id, cache_dir=args.cache_dir)
            available = list(model.available_voices)
            if args.voice not in available:
                raise ValueError(
                    f"Voice '{args.voice}' is unavailable. Available voices: {', '.join(available)}"
                )
            audio = model.generate(text, voice=args.voice, speed=speed)

        if audio is None or len(audio) == 0:
            raise RuntimeError("KittenTTS returned no audio samples.")

        sf.write(args.output, audio, 24000, subtype="PCM_16")
    except Exception as exc:
        print(f"KittenTTS synthesis failed: {exc}", file=sys.stderr)
        return 23

    if not os.path.isfile(args.output) or os.path.getsize(args.output) <= 44:
        print("KittenTTS did not produce a usable WAV file.", file=sys.stderr)
        return 24

    print("KittenTTS synthesis complete.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
