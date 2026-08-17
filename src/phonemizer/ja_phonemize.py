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

import re
import sys

# Keep the portable runtime clean after deployment.
sys.dont_write_bytecode = True
from contextlib import redirect_stdout


_JAPANESE_CHAR = r"\u3040-\u30ff\u31f0-\u31ff\u3400-\u4dbf\u4e00-\u9fff\u3005"


def configure_utf8_streams() -> None:
    if hasattr(sys.stderr, "reconfigure"):
        sys.stderr.reconfigure(encoding="utf-8", errors="backslashreplace")


def normalize_japanese_text(text: str) -> str:
    normalized = re.sub(r"\s+", " ", text.strip())
    return re.sub(
        rf"(?<=[{_JAPANESE_CHAR}]) (?=[{_JAPANESE_CHAR}])",
        "",
        normalized,
    )


def phonemize(text: str) -> str:
    # Bypass JAG2P entirely. Misaki's bundled first-generation Cutlet frontend
    # emits the plain Kokoro Japanese phoneme stream without the second-gen
    # PyOpenJTalk pitch suffix that the 178-token Kokoro v1.0 GGUF vocabulary
    # does not represent.
    from misaki.cutlet import Cutlet

    clean_text = normalize_japanese_text(text)
    with redirect_stdout(sys.stderr):
        result = Cutlet()(clean_text)

    if isinstance(result, tuple):
        phonemes = result[0]
    else:
        phonemes = result
    return str(phonemes)


def main() -> int:
    configure_utf8_streams()
    text = "声 が 言葉 を 彩る。" if "--self-test" in sys.argv else sys.stdin.read()
    if not text.strip():
        return 0

    result = phonemize(text)
    if not result:
        print("Japanese G2P returned no phonemes.", file=sys.stderr)
        return 2

    sys.stdout.buffer.write(result.encode("utf-8"))
    sys.stdout.buffer.flush()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
