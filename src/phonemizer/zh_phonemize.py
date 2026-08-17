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

import sys

# Keep the portable runtime clean after deployment.
sys.dont_write_bytecode = True
from contextlib import redirect_stdout


def configure_utf8_streams() -> None:
    # Windows PowerShell may launch redirected console programs with a legacy
    # code page such as GBK/CP936. Kokoro phonemes contain IPA symbols that
    # cannot be represented by that encoding. Force UTF-8 for diagnostics and
    # write the phoneme payload as UTF-8 bytes below so output is independent
    # of the active Windows console code page.
    if hasattr(sys.stderr, "reconfigure"):
        sys.stderr.reconfigure(encoding="utf-8", errors="backslashreplace")


from misaki import zh


def phonemize(text: str) -> str:
    # Kokoro-82M's Chinese KPipeline uses the legacy Misaki ZHG2P path
    # (version=None). Keep stdout reserved for the phoneme payload because the
    # native C++ caller reads it directly.
    with redirect_stdout(sys.stderr):
        g2p = zh.ZHG2P(version=None, en_callable=lambda _text: "")
        phonemes, _ = g2p(text)
    return phonemes


def main() -> int:
    configure_utf8_streams()
    if "--self-test" in sys.argv:
        text = "你好，我是晓晓。"
    else:
        text = sys.stdin.read()

    if not text.strip():
        return 0

    result = phonemize(text)
    if not result:
        print("Chinese G2P returned no phonemes.", file=sys.stderr)
        return 2

    sys.stdout.buffer.write(result.encode("utf-8"))
    sys.stdout.buffer.flush()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
