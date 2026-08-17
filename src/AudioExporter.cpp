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

#include "AudioExporter.h"
#include "Mp3Encoder.h"

#include <QCoreApplication>
#include <QDataStream>
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QSaveFile>

#include <algorithm>
#include <limits>

namespace {

bool saveWavPcm16(const QString &fileName,
                  const QByteArray &pcm16,
                  int sampleRate,
                  QString &error) {
  if (pcm16.isEmpty() || sampleRate <= 0 || (pcm16.size() % 2) != 0) {
    error = "Invalid generated audio data.";
    return false;
  }

  const quint64 dataSize = static_cast<quint64>(pcm16.size());
  const quint64 byteRate = static_cast<quint64>(sampleRate) * 2u;
  if (dataSize > static_cast<quint64>(std::numeric_limits<quint32>::max()) - 36u ||
      byteRate > std::numeric_limits<quint32>::max()) {
    error = "Generated audio is too large for a standard PCM WAV file.";
    return false;
  }

  QSaveFile file(fileName);
  if (!file.open(QIODevice::WriteOnly)) {
    error = QString("Could not create WAV file: %1").arg(file.errorString());
    return false;
  }

  QDataStream stream(&file);
  stream.setByteOrder(QDataStream::LittleEndian);
  stream.writeRawData("RIFF", 4);
  stream << static_cast<quint32>(36u + dataSize);
  stream.writeRawData("WAVE", 4);
  stream.writeRawData("fmt ", 4);
  stream << static_cast<quint32>(16u);
  stream << static_cast<quint16>(1u);
  stream << static_cast<quint16>(1u);
  stream << static_cast<quint32>(sampleRate);
  stream << static_cast<quint32>(byteRate);
  stream << static_cast<quint16>(2u);
  stream << static_cast<quint16>(16u);
  stream.writeRawData("data", 4);
  stream << static_cast<quint32>(dataSize);

  const qint64 written = stream.writeRawData(pcm16.constData(), pcm16.size());
  if (written != pcm16.size() || stream.status() != QDataStream::Ok) {
    file.cancelWriting();
    error = "Could not write the complete WAV audio file.";
    return false;
  }

  if (!file.commit()) {
    error = QString("Could not finish WAV file: %1").arg(file.errorString());
    return false;
  }
  return true;
}

bool saveM4aWithFfmpeg(const QString &fileName,
                       const QByteArray &pcm16,
                       int sampleRate,
                       int bitrateKbps,
                       QString &error) {
  if (pcm16.isEmpty() || sampleRate <= 0) {
    error = "Invalid generated audio data.";
    return false;
  }

  const QString ffmpegPath =
      QDir(QCoreApplication::applicationDirPath()).filePath("ffmpeg.exe");
  if (!QFileInfo::exists(ffmpegPath)) {
    error = "ffmpeg.exe is missing from the application folder.";
    return false;
  }

  QProcess process;
  process.setProgram(ffmpegPath);
  process.setArguments({
      "-y",
      "-hide_banner",
      "-loglevel", "error",
      "-f", "s16le",
      "-ar", QString::number(sampleRate),
      "-ac", "1",
      "-i", "pipe:0",
      "-c:a", "aac",
      "-b:a", QString("%1k").arg(std::clamp(bitrateKbps, 32, 320)),
      fileName});
  process.setProcessChannelMode(QProcess::SeparateChannels);
  process.start();

  if (!process.waitForStarted(10000)) {
    error = QString("Could not start M4A encoder: %1").arg(process.errorString());
    return false;
  }

  if (process.write(pcm16) < 0) {
    process.kill();
    process.waitForFinished();
    error = "Could not send generated audio to the M4A encoder.";
    return false;
  }
  process.closeWriteChannel();

  if (!process.waitForFinished(120000)) {
    process.kill();
    process.waitForFinished();
    error = "M4A encoding timed out.";
    return false;
  }

  if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
    const QString stderrText = QString::fromUtf8(process.readAllStandardError()).trimmed();
    error = stderrText.isEmpty()
        ? QString("M4A encoding failed with code %1.").arg(process.exitCode())
        : QString("M4A encoding failed: %1").arg(stderrText);
    return false;
  }

  if (!QFileInfo::exists(fileName) || QFileInfo(fileName).size() <= 0) {
    error = "M4A encoder completed without creating a valid output file.";
    return false;
  }

  return true;
}

}  // namespace

bool AudioExporter::saveMonoPcm16(const QString &fileName,
                                  const QByteArray &pcm16,
                                  int sampleRate,
                                  int bitrateKbps,
                                  QString &error) {
  const QString suffix = QFileInfo(fileName).suffix().toLower();

  if (suffix == "wav") {
    return saveWavPcm16(fileName, pcm16, sampleRate, error);
  }
  if (suffix == "mp3") {
    return Mp3Encoder::saveMonoPcm16(
        fileName, pcm16, sampleRate, bitrateKbps, error);
  }
  if (suffix == "m4a") {
    return saveM4aWithFfmpeg(
        fileName, pcm16, sampleRate, bitrateKbps, error);
  }

  error = "Unsupported audio extension. Use .wav, .mp3, or .m4a.";
  return false;
}
