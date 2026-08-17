// ============================================================================
//  FLYINGWAVES TTS PRO
//  Flyandance JZ @ 2026
//  Copyright (C) 2026 Flyandance JZ
//  ----------------------------------------------------------------------------
//  This file is part of FlyingWaves TTS Pro.
//  Licensed under the GNU General Public License v3.0 or later.
//  SPDX-License-Identifier: GPL-3.0-or-later
//  Full license: licenses/GPL-3.0.txt
// ============================================================================

#include "Mp3Encoder.h"

#include <QFile>
#include <QtGlobal>
#include <algorithm>
#include <lame/lame.h>
#include <vector>

bool Mp3Encoder::saveMonoPcm16(const QString &fileName,
                               const QByteArray &pcm16,
                               int sampleRate,
                               int bitrateKbps,
                               QString &error) {
  if (pcm16.isEmpty() || sampleRate <= 0 ||
      (pcm16.size() % static_cast<qsizetype>(sizeof(qint16))) != 0) {
    error = "Invalid buffered audio data.";
    return false;
  }

  lame_t lame = lame_init();
  if (lame == nullptr) {
    error = "Could not initialize the MP3 encoder.";
    return false;
  }

  lame_set_num_channels(lame, 1);
  lame_set_in_samplerate(lame, sampleRate);
  lame_set_out_samplerate(lame, sampleRate);
  lame_set_brate(lame, std::clamp(bitrateKbps, 32, 320));
  lame_set_mode(lame, MONO);
  lame_set_quality(lame, 2);

  if (lame_init_params(lame) < 0) {
    lame_close(lame);
    error = "Could not configure the MP3 encoder.";
    return false;
  }

  QFile output(fileName);
  if (!output.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
    lame_close(lame);
    error = "Could not open the MP3 file for writing.";
    return false;
  }

  const qint16 *samples = reinterpret_cast<const qint16 *>(pcm16.constData());
  const int sampleCount = static_cast<int>(
      pcm16.size() / static_cast<qsizetype>(sizeof(qint16)));

  constexpr int chunkSamples = 8192;
  std::vector<unsigned char> mp3(static_cast<size_t>(1.25 * chunkSamples) + 7200);

  int position = 0;
  while (position < sampleCount) {
    const int count = std::min(chunkSamples, sampleCount - position);

    const int encoded = lame_encode_buffer(
        lame,
        reinterpret_cast<const short *>(samples + position),
        reinterpret_cast<const short *>(samples + position),
        count,
        mp3.data(),
        static_cast<int>(mp3.size()));

    if (encoded < 0) {
      output.close();
      lame_close(lame);
      error = "LAME failed while encoding the buffered audio.";
      return false;
    }

    if (encoded > 0 &&
        output.write(reinterpret_cast<const char *>(mp3.data()), encoded) != encoded) {
      output.close();
      lame_close(lame);
      error = "Failed while writing the MP3 file.";
      return false;
    }

    position += count;
  }

  const int flushed =
      lame_encode_flush(lame, mp3.data(), static_cast<int>(mp3.size()));
  if (flushed < 0) {
    output.close();
    lame_close(lame);
    error = "LAME failed while finishing the MP3 file.";
    return false;
  }

  if (flushed > 0 &&
      output.write(reinterpret_cast<const char *>(mp3.data()), flushed) != flushed) {
    output.close();
    lame_close(lame);
    error = "Failed while finishing the MP3 file.";
    return false;
  }

  output.close();
  lame_close(lame);
  return true;
}
