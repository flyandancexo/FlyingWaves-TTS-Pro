#!/usr/bin/env python3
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

"""FlyingWaves project-local Piper TTS worker."""

from __future__ import annotations

import argparse
import sys

# Keep the portable runtime clean after deployment.
sys.dont_write_bytecode = True
import wave
from pathlib import Path


def parse_args() -> argparse.Namespace:
  parser = argparse.ArgumentParser()
  parser.add_argument("--model", required=True)
  parser.add_argument("--speed", type=float, default=1.0)
  parser.add_argument("--text-file", required=True)
  parser.add_argument("--output", required=True)
  parser.add_argument("--self-test", action="store_true")
  return parser.parse_args()


def main() -> int:
  args = parse_args()

  try:
    from piper import PiperVoice, SynthesisConfig
  except Exception as exc:
    print(f"Piper import failed: {exc}", file=sys.stderr)
    return 2

  model_path = Path(args.model)
  config_path = Path(str(model_path) + ".json")
  if not model_path.is_file():
    print(f"Piper model is missing: {model_path}", file=sys.stderr)
    return 3
  if not config_path.is_file():
    print(f"Piper model config is missing: {config_path}", file=sys.stderr)
    return 4

  try:
    voice = PiperVoice.load(str(model_path))
  except Exception as exc:
    print(f"Piper model load failed: {exc}", file=sys.stderr)
    return 5

  if args.self_test:
    print("Piper runtime self-test passed.")
    return 0

  text_path = Path(args.text_file)
  if not text_path.is_file():
    print(f"Piper input text is missing: {text_path}", file=sys.stderr)
    return 6

  try:
    text = text_path.read_text(encoding="utf-8").strip()
  except Exception as exc:
    print(f"Piper input text could not be read: {exc}", file=sys.stderr)
    return 7
  if not text:
    print("Piper input text is empty.", file=sys.stderr)
    return 8

  speed = min(4.0, max(0.25, float(args.speed)))
  synth_config = SynthesisConfig(length_scale=1.0 / speed)
  output_path = Path(args.output)
  output_path.parent.mkdir(parents=True, exist_ok=True)

  try:
    with wave.open(str(output_path), "wb") as wav_file:
      voice.synthesize_wav(text, wav_file, syn_config=synth_config)
  except Exception as exc:
    print(f"Piper synthesis failed: {exc}", file=sys.stderr)
    return 9

  if not output_path.is_file() or output_path.stat().st_size <= 44:
    print("Piper produced no usable WAV output.", file=sys.stderr)
    return 10

  print("Piper synthesis complete.")
  return 0


if __name__ == "__main__":
  raise SystemExit(main())
