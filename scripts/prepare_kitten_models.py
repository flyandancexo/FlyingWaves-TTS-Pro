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

import json
import os
import pathlib
import sys

from huggingface_hub import hf_hub_download

MODELS = (
    ("KittenML/kitten-tts-mini-0.8", "kitten-tts-mini-0.8.ready"),
    ("KittenML/kitten-tts-micro-0.8", "kitten-tts-micro-0.8.ready"),
    ("KittenML/kitten-tts-nano-0.8-fp32", "kitten-tts-nano-0.8-fp32.ready"),
)


def main() -> int:
    if len(sys.argv) != 2:
        print("Usage: prepare_kitten_models.py CACHE_DIR", file=sys.stderr)
        return 2

    cache_dir = pathlib.Path(sys.argv[1]).resolve()
    cache_dir.mkdir(parents=True, exist_ok=True)
    os.environ.setdefault("HF_HUB_DISABLE_TELEMETRY", "1")

    for repo_id, marker_name in MODELS:
        print(f"Preparing {repo_id}...")
        config_path = hf_hub_download(
            repo_id=repo_id,
            filename="config.json",
            cache_dir=str(cache_dir),
        )
        with open(config_path, "r", encoding="utf-8") as handle:
            config = json.load(handle)

        model_file = config.get("model_file")
        voices_file = config.get("voices")
        if not model_file or not voices_file:
            raise RuntimeError(f"{repo_id} config.json is missing model_file or voices")

        hf_hub_download(
            repo_id=repo_id,
            filename=model_file,
            cache_dir=str(cache_dir),
        )
        hf_hub_download(
            repo_id=repo_id,
            filename=voices_file,
            cache_dir=str(cache_dir),
        )

        marker = cache_dir / marker_name
        marker.write_text(repo_id + "\n", encoding="ascii")
        print(f"Ready: {repo_id}")

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
