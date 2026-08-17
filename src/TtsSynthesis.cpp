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

#include "TtsSynthesis.h"
#include "RuntimeLog.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QProcessEnvironment>
#include <QSaveFile>
#include <QStandardPaths>
#include <QStringList>
#include <QTemporaryDir>
#include <QThread>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <kokoro.h>
#include <vector>

namespace {

QByteArray floatToPcm16(const float *samples, int sampleCount) {
  if (samples == nullptr || sampleCount <= 0) return {};

  std::vector<qint16> pcm(static_cast<size_t>(sampleCount));
  for (int i = 0; i < sampleCount; ++i) {
    const float value = std::clamp(samples[i], -1.0f, 1.0f);
    pcm[static_cast<size_t>(i)] =
        static_cast<qint16>(std::lround(value * 32767.0f));
  }

  return QByteArray(reinterpret_cast<const char *>(pcm.data()),
                    static_cast<qsizetype>(pcm.size() * sizeof(qint16)));
}

bool cancelRequested(const SynthesisRequest &request) {
  return request.cancelFlag &&
         request.cancelFlag->load(std::memory_order_relaxed);
}

void reportProgress(const SynthesisRequest &request,
                    int value,
                    const QString &text) {
  if (request.progressCallback) {
    request.progressCallback(std::clamp(value, 0, 100), text);
  }
}

bool isChunkBreak(QChar ch) {
  return ch.isSpace() || ch == QLatin1Char('.') || ch == QLatin1Char(',') ||
         ch == QLatin1Char(';') || ch == QLatin1Char(':') ||
         ch == QLatin1Char('!') || ch == QLatin1Char('?') ||
         ch == QChar(0x3002) || ch == QChar(0xFF01) ||
         ch == QChar(0xFF0C) || ch == QChar(0xFF1B) ||
         ch == QChar(0xFF1A) || ch == QChar(0xFF1F);
}

QStringList splitSynthesisText(const QString &text, int maxChars) {
  QString remaining = text;
  remaining.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
  remaining.replace(QLatin1Char('\r'), QLatin1Char('\n'));
  remaining = remaining.trimmed();

  QStringList chunks;
  const int safeLimit = std::max(32, maxChars);
  const int preferredFloor = safeLimit / 2;

  while (!remaining.isEmpty()) {
    if (remaining.size() <= safeLimit) {
      chunks.append(remaining.trimmed());
      break;
    }

    int split = -1;
    for (int i = safeLimit; i >= preferredFloor; --i) {
      if (isChunkBreak(remaining.at(i - 1))) {
        split = i;
        break;
      }
    }
    if (split < 0) split = safeLimit;

    QString chunk = remaining.left(split).trimmed();
    if (chunk.isEmpty()) {
      chunk = remaining.left(safeLimit);
      split = safeLimit;
    }
    chunks.append(chunk);
    remaining = remaining.mid(split).trimmed();
  }

  chunks.removeAll(QString());
  return chunks;
}

bool phonemizeChinese(const SynthesisRequest &request,
                      const QString &text,
                      QString &phonemes,
                      QString &error) {
  if (request.phonemizerPythonPath.isEmpty() ||
      !QFileInfo::exists(request.phonemizerPythonPath)) {
    error = "Chinese phonemizer runtime is missing. Run 1_dependencies.bat.";
    return false;
  }
  if (request.chinesePhonemizerScriptPath.isEmpty() ||
      !QFileInfo::exists(request.chinesePhonemizerScriptPath)) {
    error = "Chinese phonemizer script is missing. Run 1_dependencies.bat.";
    return false;
  }

  QProcess process;
  QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
  environment.insert("PYTHONUTF8", "1");
  environment.insert("PYTHONIOENCODING", "utf-8");
  process.setProcessEnvironment(environment);
  process.setProgram(request.phonemizerPythonPath);
  process.setArguments({request.chinesePhonemizerScriptPath});
  process.setProcessChannelMode(QProcess::SeparateChannels);
  process.start();

  if (!process.waitForStarted(10000)) {
    error = QString("Could not start Chinese phonemizer: %1")
                .arg(process.errorString());
    return false;
  }

  process.write(text.toUtf8());
  process.closeWriteChannel();

  while (!process.waitForFinished(100)) {
    if (cancelRequested(request)) {
      process.kill();
      process.waitForFinished();
      error = "Canceled.";
      return false;
    }
  }

  const QString stdErr =
      QString::fromUtf8(process.readAllStandardError()).trimmed();
  if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
    error = stdErr.isEmpty()
        ? QString("Chinese phonemizer failed with exit code %1.")
              .arg(process.exitCode())
        : QString("Chinese phonemizer failed: %1").arg(stdErr);
    return false;
  }

  phonemes = QString::fromUtf8(process.readAllStandardOutput()).trimmed();
  if (phonemes.isEmpty()) {
    error = stdErr.isEmpty() ? "Chinese phonemizer returned no phonemes."
                             : stdErr;
    return false;
  }
  return true;
}

bool phonemizeJapanese(const SynthesisRequest &request,
                       const QString &text,
                       QString &phonemes,
                       QString &error) {
  if (request.phonemizerPythonPath.isEmpty() ||
      !QFileInfo::exists(request.phonemizerPythonPath)) {
    error = "Japanese phonemizer runtime is missing. Run 1_dependencies.bat.";
    return false;
  }
  if (request.japanesePhonemizerScriptPath.isEmpty() ||
      !QFileInfo::exists(request.japanesePhonemizerScriptPath)) {
    error = "Japanese phonemizer script is missing. Run 1_dependencies.bat.";
    return false;
  }

  QProcess process;
  QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
  environment.insert("PYTHONUTF8", "1");
  environment.insert("PYTHONIOENCODING", "utf-8");
  process.setProcessEnvironment(environment);
  process.setProgram(request.phonemizerPythonPath);
  process.setArguments({request.japanesePhonemizerScriptPath});
  process.setProcessChannelMode(QProcess::SeparateChannels);
  process.start();

  if (!process.waitForStarted(10000)) {
    error = QString("Could not start Japanese phonemizer: %1")
                .arg(process.errorString());
    return false;
  }

  process.write(text.toUtf8());
  process.closeWriteChannel();

  while (!process.waitForFinished(100)) {
    if (cancelRequested(request)) {
      process.kill();
      process.waitForFinished();
      error = "Canceled.";
      return false;
    }
  }

  const QString stdErr =
      QString::fromUtf8(process.readAllStandardError()).trimmed();
  if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
    error = stdErr.isEmpty()
        ? QString("Japanese phonemizer failed with exit code %1.")
              .arg(process.exitCode())
        : QString("Japanese phonemizer failed: %1").arg(stdErr);
    return false;
  }

  phonemes = QString::fromUtf8(process.readAllStandardOutput()).trimmed();
  if (phonemes.isEmpty()) {
    error = stdErr.isEmpty() ? "Japanese phonemizer returned no phonemes."
                             : stdErr;
    return false;
  }
  return true;
}

bool phonemizeWithBundledEspeak(const SynthesisRequest &request,
                                 const QString &text,
                                 QString &phonemes,
                                 QString &error) {
  QString executable = QDir(QCoreApplication::applicationDirPath())
                           .filePath(QStringLiteral("espeak-ng.exe"));
  if (!QFileInfo::exists(executable)) {
    executable = QStandardPaths::findExecutable(QStringLiteral("espeak-ng"));
  }
  if (executable.isEmpty() || !QFileInfo::exists(executable)) {
    error = "Bundled eSpeak NG executable is unavailable.";
    return false;
  }

  QDir modelDir = QFileInfo(request.modelPath).dir();
  if (!modelDir.cdUp()) {
    error = "Could not locate the runtime resources directory for eSpeak NG.";
    return false;
  }
  const QString resourcesDir = modelDir.absolutePath();
  if (!QDir(QDir(resourcesDir).filePath(QStringLiteral("espeak-ng-data"))).exists()) {
    error = "Bundled eSpeak NG data is unavailable.";
    return false;
  }

  QProcess process;
  process.setProgram(executable);
  process.setArguments({QStringLiteral("--path=%1").arg(resourcesDir),
                        QStringLiteral("-v"), request.espeakLanguage,
                        QStringLiteral("-q"), QStringLiteral("--ipa"),
                        QStringLiteral("-b"), QStringLiteral("1"),
                        QStringLiteral("--stdin")});
  process.setProcessChannelMode(QProcess::SeparateChannels);
  process.start();
  if (!process.waitForStarted(10000)) {
    error = QString("Could not start bundled eSpeak NG: %1")
                .arg(process.errorString());
    return false;
  }

  process.write(text.toUtf8());
  process.closeWriteChannel();
  while (!process.waitForFinished(100)) {
    if (cancelRequested(request)) {
      process.kill();
      process.waitForFinished();
      error = "Canceled.";
      return false;
    }
  }

  const QString stdErr =
      QString::fromUtf8(process.readAllStandardError()).trimmed();
  if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
    error = stdErr.isEmpty()
        ? QString("Bundled eSpeak NG failed with exit code %1.")
              .arg(process.exitCode())
        : QString("Bundled eSpeak NG failed: %1").arg(stdErr);
    return false;
  }

  phonemes = QString::fromUtf8(process.readAllStandardOutput());
  phonemes.replace(QLatin1Char('\r'), QLatin1Char(' '));
  phonemes.replace(QLatin1Char('\n'), QLatin1Char(' '));
  phonemes = phonemes.simplified();
  if (phonemes.isEmpty()) {
    error = stdErr.isEmpty() ? "Bundled eSpeak NG produced no phonemes."
                             : stdErr;
    return false;
  }
  return true;
}


quint16 readLe16(const char *p) {
  return static_cast<quint16>(static_cast<unsigned char>(p[0])) |
         (static_cast<quint16>(static_cast<unsigned char>(p[1])) << 8);
}

quint32 readLe32(const char *p) {
  return static_cast<quint32>(static_cast<unsigned char>(p[0])) |
         (static_cast<quint32>(static_cast<unsigned char>(p[1])) << 8) |
         (static_cast<quint32>(static_cast<unsigned char>(p[2])) << 16) |
         (static_cast<quint32>(static_cast<unsigned char>(p[3])) << 24);
}

bool readWaveAsPcm16(const QString &path,
                     const QString &engineLabel,
                     QByteArray &pcm16,
                     int &sampleRate,
                     QString &error) {
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly)) {
    error = QString("Could not read %1 output WAV: %2")
                .arg(engineLabel).arg(file.errorString());
    return false;
  }
  const QByteArray data = file.readAll();
  if (data.size() < 44 || data.mid(0, 4) != "RIFF" || data.mid(8, 4) != "WAVE") {
    error = QString("%1 output is not a valid RIFF/WAVE file.").arg(engineLabel);
    return false;
  }

  quint16 format = 0;
  quint16 channels = 0;
  quint16 bits = 0;
  quint32 rate = 0;
  qsizetype dataOffset = -1;
  quint32 dataSize = 0;
  qsizetype pos = 12;
  while (pos + 8 <= data.size()) {
    const QByteArray id = data.mid(pos, 4);
    const quint32 size = readLe32(data.constData() + pos + 4);
    const qsizetype payload = pos + 8;
    if (payload + static_cast<qsizetype>(size) > data.size()) break;
    if (id == "fmt " && size >= 16) {
      format = readLe16(data.constData() + payload);
      channels = readLe16(data.constData() + payload + 2);
      rate = readLe32(data.constData() + payload + 4);
      bits = readLe16(data.constData() + payload + 14);
    } else if (id == "data") {
      dataOffset = payload;
      dataSize = size;
    }
    pos = payload + size + (size & 1U);
  }

  if (dataOffset < 0 || channels != 1 || rate == 0) {
    error = QString("%1 output WAV must contain mono PCM audio.").arg(engineLabel);
    return false;
  }
  const qsizetype available = std::min<qsizetype>(
      static_cast<qsizetype>(dataSize), data.size() - dataOffset);

  if (format == 1 && bits == 16) {
    pcm16 = data.mid(dataOffset, available - (available % 2));
  } else if (format == 3 && bits == 32) {
    const qsizetype count = available / 4;
    std::vector<qint16> converted(static_cast<size_t>(count));
    for (qsizetype i = 0; i < count; ++i) {
      float value = 0.0f;
      std::memcpy(&value, data.constData() + dataOffset + i * 4, sizeof(float));
      value = std::clamp(value, -1.0f, 1.0f);
      converted[static_cast<size_t>(i)] =
          static_cast<qint16>(std::lround(value * 32767.0f));
    }
    pcm16 = QByteArray(reinterpret_cast<const char *>(converted.data()),
                       static_cast<qsizetype>(converted.size() * sizeof(qint16)));
  } else {
    error = QString("Unsupported %1 WAV format: format=%2 bits=%3")
                .arg(engineLabel)
                .arg(format)
                .arg(bits);
    return false;
  }

  if (pcm16.isEmpty()) {
    error = QString("%1 produced an empty WAV file.").arg(engineLabel);
    return false;
  }
  sampleRate = static_cast<int>(rate);
  return true;
}

SynthesisResult runZipVoiceSynthesis(const SynthesisRequest &request) {
  SynthesisResult result;
  const QString text = request.text.trimmed();
  if (text.isEmpty()) {
    result.message = "No text to synthesize.";
    return result;
  }

  const QString encoder = QDir(request.zipVoiceModelDir).filePath("encoder.int8.onnx");
  const QString decoder = QDir(request.zipVoiceModelDir).filePath("decoder.int8.onnx");
  const QString tokens = QDir(request.zipVoiceModelDir).filePath("tokens.txt");
  const QString lexicon = QDir(request.zipVoiceModelDir).filePath("lexicon.txt");
  const QString dataDir = QDir(request.zipVoiceModelDir).filePath("espeak-ng-data");
  const QStringList requiredFiles = {
      request.zipVoiceRuntimePath, encoder, decoder, tokens, lexicon,
      request.zipVoiceVocoderPath, request.zipVoiceReferenceAudioPath};
  for (const QString &required : requiredFiles) {
    if (required.isEmpty() || !QFileInfo::exists(required)) {
      result.message = QString("ZipVoice dependency is missing: %1. Run 1_dependencies.bat.")
                           .arg(required.isEmpty() ? QStringLiteral("<empty path>") : required);
      return result;
    }
  }
  if (!QDir(dataDir).exists()) {
    result.message = "ZipVoice eSpeak data is missing. Run 1_dependencies.bat.";
    return result;
  }
  if (request.zipVoiceReferenceText.trimmed().isEmpty()) {
    result.message = "ZipVoice requires the transcript for the reference WAV.";
    return result;
  }

  const QStringList chunks = splitSynthesisText(text, 180);
  if (chunks.isEmpty()) {
    result.message = "No text to synthesize.";
    return result;
  }

  reportProgress(request, 5, "Preparing ZipVoice");
  RuntimeLog::write(QString("ZipVoice request: chunks=%1 threads=%2 steps=%3 reference=%4")
                        .arg(chunks.size())
                        .arg(request.threads)
                        .arg(request.zipVoiceNumSteps)
                        .arg(QFileInfo(request.zipVoiceReferenceAudioPath).fileName()));
  RuntimeLog::setStage("Loading ZipVoice ONNX runtime");

  QTemporaryDir tempDir(
      QDir(QDir::tempPath()).filePath(QStringLiteral("FlyingWavesZipVoice_XXXXXX")));
  if (!tempDir.isValid()) {
    result.message = "Could not create a ZipVoice temporary directory.";
    return result;
  }

  int commonSampleRate = 0;
  for (int i = 0; i < chunks.size(); ++i) {
    if (cancelRequested(request)) {
      result.canceled = true;
      return result;
    }

    const QString outputPath = tempDir.filePath(QString("chunk_%1.wav").arg(i));
    QStringList args = {
        QString("--zipvoice-encoder=%1").arg(encoder),
        QString("--zipvoice-decoder=%1").arg(decoder),
        QString("--zipvoice-data-dir=%1").arg(dataDir),
        QString("--zipvoice-lexicon=%1").arg(lexicon),
        QString("--zipvoice-tokens=%1").arg(tokens),
        QString("--zipvoice-vocoder=%1").arg(request.zipVoiceVocoderPath),
        QString("--reference-audio=%1").arg(request.zipVoiceReferenceAudioPath),
        QString("--reference-text=%1").arg(request.zipVoiceReferenceText),
        QString("--num-steps=%1").arg(std::max(1, request.zipVoiceNumSteps)),
        QString("--num-threads=%1").arg(request.threads > 0
                                          ? request.threads
                                          : std::max(1, QThread::idealThreadCount())),
        QString("--speed=%1").arg(std::clamp(request.speed, 0.25, 4.0), 0, 'f', 2),
        QString("--output-filename=%1").arg(outputPath),
        chunks.at(i)};

    const int baseProgress = 10 + (80 * i) / chunks.size();
    reportProgress(request, baseProgress,
                   QString("ZipVoice chunk %1/%2").arg(i + 1).arg(chunks.size()));
    RuntimeLog::setStage(QString("ZipVoice synthesis - chunk %1/%2")
                             .arg(i + 1)
                             .arg(chunks.size()));

    QProcess process;
    process.setProgram(request.zipVoiceRuntimePath);
    process.setArguments(args);
    const QString runtimeBin = QFileInfo(request.zipVoiceRuntimePath).absolutePath();
    QDir runtimeRoot(runtimeBin);
    runtimeRoot.cdUp();
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    const QString inheritedPath = environment.value(QStringLiteral("PATH"));
    const QString zipRuntimePath = runtimeBin + QDir::listSeparator() +
        runtimeRoot.filePath(QStringLiteral("lib")) + QDir::listSeparator() +
        inheritedPath;
    environment.insert(QStringLiteral("PATH"), zipRuntimePath);
    process.setProcessEnvironment(environment);
    process.setWorkingDirectory(runtimeBin);
    process.setProcessChannelMode(QProcess::SeparateChannels);
    process.start();
    if (!process.waitForStarted(15000)) {
      result.message = QString("Could not start ZipVoice runtime: %1")
                           .arg(process.errorString());
      return result;
    }

    QByteArray stdoutBuffer;
    QByteArray stderrBuffer;
    while (!process.waitForFinished(100)) {
      stdoutBuffer.append(process.readAllStandardOutput());
      stderrBuffer.append(process.readAllStandardError());
      if (cancelRequested(request)) {
        process.terminate();
        if (!process.waitForFinished(1200)) {
          process.kill();
          process.waitForFinished(2000);
        }
        result.canceled = true;
        return result;
      }
    }
    stdoutBuffer.append(process.readAllStandardOutput());
    stderrBuffer.append(process.readAllStandardError());
    const QString stdErr = QString::fromUtf8(stderrBuffer).trimmed();
    if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
      result.message = stdErr.isEmpty()
          ? QString("ZipVoice failed in chunk %1/%2 with exit code %3.")
                .arg(i + 1).arg(chunks.size()).arg(process.exitCode())
          : QString("ZipVoice failed in chunk %1/%2: %3")
                .arg(i + 1).arg(chunks.size()).arg(stdErr);
      RuntimeLog::write(result.message);
      return result;
    }
    if (!stdErr.isEmpty()) RuntimeLog::write(QString("ZipVoice: %1").arg(stdErr));
    const QString stdOut = QString::fromUtf8(stdoutBuffer).trimmed();
    if (!stdOut.isEmpty()) RuntimeLog::write(QString("ZipVoice stdout: %1").arg(stdOut));

    QByteArray chunkPcm;
    int chunkRate = 0;
    QString waveError;
    if (!readWaveAsPcm16(outputPath, QStringLiteral("ZipVoice"),
                         chunkPcm, chunkRate, waveError)) {
      result.message = waveError;
      RuntimeLog::write(result.message);
      return result;
    }
    if (commonSampleRate == 0) commonSampleRate = chunkRate;
    if (chunkRate != commonSampleRate) {
      result.message = QString("ZipVoice changed sample rate between chunks (%1 -> %2 Hz).")
                           .arg(commonSampleRate).arg(chunkRate);
      return result;
    }
    result.pcm16.append(chunkPcm);
    reportProgress(request,
                   10 + (80 * (i + 1)) / chunks.size(),
                   QString("Completed ZipVoice chunk %1/%2")
                       .arg(i + 1).arg(chunks.size()));
  }

  result.sampleRate = commonSampleRate;
  if (result.pcm16.isEmpty() || result.sampleRate <= 0) {
    result.message = "ZipVoice returned no playable audio.";
    return result;
  }
  result.backendName = "sherpa-onnx CPU";
  result.ok = true;
  RuntimeLog::setStage("ZipVoice worker complete");
  reportProgress(request, 100, "Complete");
  return result;
}

SynthesisResult runKittenSynthesis(const SynthesisRequest &request) {
  SynthesisResult result;
  const QString text = request.text.trimmed();
  if (text.isEmpty()) {
    result.message = "No text to synthesize.";
    return result;
  }

  const QStringList requiredFiles = {
      request.kittenPythonPath, request.kittenWorkerScriptPath};
  for (const QString &required : requiredFiles) {
    if (required.isEmpty() || !QFileInfo::exists(required)) {
      result.message = QString("KittenTTS dependency is missing: %1. Run 1_dependencies.bat.")
                           .arg(required.isEmpty() ? QStringLiteral("<empty path>") : required);
      return result;
    }
  }
  if (request.kittenModelCacheDir.isEmpty() ||
      !QDir(request.kittenModelCacheDir).exists()) {
    result.message = "KittenTTS model cache is missing. Run 1_dependencies.bat.";
    return result;
  }
  if (request.kittenModelId.trimmed().isEmpty()) {
    result.message = "KittenTTS model selection is missing.";
    return result;
  }
  if (request.kittenVoice.trimmed().isEmpty()) {
    result.message = "KittenTTS voice selection is missing.";
    return result;
  }

  const QStringList chunks = splitSynthesisText(text, 280);
  if (chunks.isEmpty()) {
    result.message = "No text to synthesize.";
    return result;
  }

  reportProgress(request, 5, "Preparing KittenTTS");
  RuntimeLog::write(QString("KittenTTS request: model=%1 voice=%2 chunks=%3 speed=%4")
                        .arg(request.kittenModelId)
                        .arg(request.kittenVoice)
                        .arg(chunks.size())
                        .arg(request.speed, 0, 'f', 2));
  RuntimeLog::setStage("Loading KittenTTS runtime");

  QTemporaryDir tempDir(
      QDir(QDir::tempPath()).filePath(QStringLiteral("FlyingWavesKittenTTS_XXXXXX")));
  if (!tempDir.isValid()) {
    result.message = "Could not create a KittenTTS temporary directory.";
    return result;
  }

  int commonSampleRate = 0;
  for (int i = 0; i < chunks.size(); ++i) {
    if (cancelRequested(request)) {
      result.canceled = true;
      return result;
    }

    const QString textPath = tempDir.filePath(QString("chunk_%1.txt").arg(i));
    QSaveFile textFile(textPath);
    if (!textFile.open(QIODevice::WriteOnly) ||
        textFile.write(chunks.at(i).toUtf8()) < 0 ||
        !textFile.commit()) {
      result.message = "Could not prepare KittenTTS input text.";
      return result;
    }

    const QString outputPath = tempDir.filePath(QString("chunk_%1.wav").arg(i));
    QStringList args = {
        request.kittenWorkerScriptPath,
        QStringLiteral("--model-id"), request.kittenModelId,
        QStringLiteral("--cache-dir"), request.kittenModelCacheDir,
        QStringLiteral("--voice"), request.kittenVoice,
        QStringLiteral("--speed"),
        QString::number(std::clamp(request.speed, 0.25, 4.0), 'f', 2),
        QStringLiteral("--text-file"), textPath,
        QStringLiteral("--output"), outputPath};

    const int baseProgress = 10 + (80 * i) / chunks.size();
    reportProgress(request, baseProgress,
                   QString("KittenTTS chunk %1/%2").arg(i + 1).arg(chunks.size()));
    RuntimeLog::setStage(QString("KittenTTS synthesis - chunk %1/%2")
                             .arg(i + 1)
                             .arg(chunks.size()));

    QProcess process;
    process.setProgram(request.kittenPythonPath);
    process.setArguments(args);
    process.setWorkingDirectory(QFileInfo(request.kittenWorkerScriptPath).absolutePath());
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    environment.insert(QStringLiteral("PYTHONUTF8"), QStringLiteral("1"));
    environment.insert(QStringLiteral("PYTHONIOENCODING"), QStringLiteral("utf-8"));
    environment.insert(QStringLiteral("HF_HUB_OFFLINE"), QStringLiteral("1"));
    environment.insert(QStringLiteral("HF_HUB_DISABLE_TELEMETRY"), QStringLiteral("1"));
    process.setProcessEnvironment(environment);
    process.setProcessChannelMode(QProcess::SeparateChannels);
    process.start();
    if (!process.waitForStarted(15000)) {
      result.message = QString("Could not start KittenTTS runtime: %1")
                           .arg(process.errorString());
      return result;
    }

    QByteArray stdoutBuffer;
    QByteArray stderrBuffer;
    while (!process.waitForFinished(100)) {
      stdoutBuffer.append(process.readAllStandardOutput());
      stderrBuffer.append(process.readAllStandardError());
      if (cancelRequested(request)) {
        process.terminate();
        if (!process.waitForFinished(1200)) {
          process.kill();
          process.waitForFinished(2000);
        }
        result.canceled = true;
        return result;
      }
    }
    stdoutBuffer.append(process.readAllStandardOutput());
    stderrBuffer.append(process.readAllStandardError());
    const QString stdErr = QString::fromUtf8(stderrBuffer).trimmed();
    const QString stdOut = QString::fromUtf8(stdoutBuffer).trimmed();
    if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
      result.message = stdErr.isEmpty()
          ? QString("KittenTTS failed in chunk %1/%2 with exit code %3.")
                .arg(i + 1).arg(chunks.size()).arg(process.exitCode())
          : QString("KittenTTS failed in chunk %1/%2: %3")
                .arg(i + 1).arg(chunks.size()).arg(stdErr);
      RuntimeLog::write(result.message);
      return result;
    }
    if (!stdErr.isEmpty()) RuntimeLog::write(QString("KittenTTS: %1").arg(stdErr));
    if (!stdOut.isEmpty()) RuntimeLog::write(QString("KittenTTS helper: %1").arg(stdOut));

    QByteArray chunkPcm;
    int chunkRate = 0;
    QString waveError;
    if (!readWaveAsPcm16(outputPath, QStringLiteral("KittenTTS"),
                         chunkPcm, chunkRate, waveError)) {
      result.message = waveError;
      RuntimeLog::write(result.message);
      return result;
    }
    if (commonSampleRate == 0) commonSampleRate = chunkRate;
    if (chunkRate != commonSampleRate) {
      result.message = QString("KittenTTS changed sample rate between chunks (%1 -> %2 Hz).")
                           .arg(commonSampleRate).arg(chunkRate);
      return result;
    }
    result.pcm16.append(chunkPcm);
    reportProgress(request,
                   10 + (80 * (i + 1)) / chunks.size(),
                   QString("Completed KittenTTS chunk %1/%2")
                       .arg(i + 1).arg(chunks.size()));
  }

  result.sampleRate = commonSampleRate;
  if (result.pcm16.isEmpty() || result.sampleRate <= 0) {
    result.message = "KittenTTS returned no playable audio.";
    return result;
  }
  result.backendName = "KittenTTS CPU (ONNX Runtime)";
  result.ok = true;
  RuntimeLog::setStage("KittenTTS worker complete");
  reportProgress(request, 100, "Complete");
  return result;
}

SynthesisResult runPiperSynthesis(const SynthesisRequest &request) {
  SynthesisResult result;
  const QString text = request.text.trimmed();
  if (text.isEmpty()) {
    result.message = "No text to synthesize.";
    return result;
  }

  const QString modelPath = request.voicePath;
  const QString configPath = modelPath + QStringLiteral(".json");
  const QStringList requiredFiles = {
      request.piperPythonPath, request.piperWorkerScriptPath,
      modelPath, configPath};
  for (const QString &required : requiredFiles) {
    if (required.isEmpty() || !QFileInfo::exists(required)) {
      result.message = QString("Piper dependency is missing: %1. Run 1_dependencies.bat.")
                           .arg(required.isEmpty() ? QStringLiteral("<empty path>") : required);
      return result;
    }
  }

  if (cancelRequested(request)) {
    result.canceled = true;
    return result;
  }

  reportProgress(request, 5, "Preparing Piper");
  RuntimeLog::write(QString("Piper request: voice=%1 speed=%2 textChars=%3")
                        .arg(QFileInfo(modelPath).completeBaseName())
                        .arg(request.speed, 0, 'f', 2)
                        .arg(text.size()));
  RuntimeLog::setStage("Loading Piper CPU runtime");

  QTemporaryDir tempDir(
      QDir(QDir::tempPath()).filePath(QStringLiteral("FlyingWavesPiper_XXXXXX")));
  if (!tempDir.isValid()) {
    result.message = "Could not create a Piper temporary directory.";
    return result;
  }

  const QString textPath = tempDir.filePath(QStringLiteral("input.txt"));
  QSaveFile textFile(textPath);
  if (!textFile.open(QIODevice::WriteOnly) ||
      textFile.write(text.toUtf8()) < 0 ||
      !textFile.commit()) {
    result.message = "Could not prepare Piper input text.";
    return result;
  }

  const QString outputPath = tempDir.filePath(QStringLiteral("output.wav"));
  const QStringList args = {
      request.piperWorkerScriptPath,
      QStringLiteral("--model"), modelPath,
      QStringLiteral("--speed"),
      QString::number(std::clamp(request.speed, 0.25, 4.0), 'f', 2),
      QStringLiteral("--text-file"), textPath,
      QStringLiteral("--output"), outputPath};

  reportProgress(request, 15, "Synthesizing with Piper");
  RuntimeLog::setStage("Piper synthesis on CPU");

  QProcess process;
  process.setProgram(request.piperPythonPath);
  process.setArguments(args);
  process.setWorkingDirectory(QFileInfo(request.piperWorkerScriptPath).absolutePath());
  QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
  environment.insert(QStringLiteral("PYTHONUTF8"), QStringLiteral("1"));
  environment.insert(QStringLiteral("PYTHONIOENCODING"), QStringLiteral("utf-8"));
  process.setProcessEnvironment(environment);
  process.setProcessChannelMode(QProcess::SeparateChannels);
  process.start();
  if (!process.waitForStarted(15000)) {
    result.message = QString("Could not start Piper runtime: %1")
                         .arg(process.errorString());
    return result;
  }

  QByteArray stdoutBuffer;
  QByteArray stderrBuffer;
  while (!process.waitForFinished(100)) {
    stdoutBuffer.append(process.readAllStandardOutput());
    stderrBuffer.append(process.readAllStandardError());
    if (cancelRequested(request)) {
      process.terminate();
      if (!process.waitForFinished(1200)) {
        process.kill();
        process.waitForFinished(2000);
      }
      result.canceled = true;
      return result;
    }
  }
  stdoutBuffer.append(process.readAllStandardOutput());
  stderrBuffer.append(process.readAllStandardError());
  const QString stdErr = QString::fromUtf8(stderrBuffer).trimmed();
  const QString stdOut = QString::fromUtf8(stdoutBuffer).trimmed();
  if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
    result.message = stdErr.isEmpty()
        ? QString("Piper failed with exit code %1.").arg(process.exitCode())
        : QString("Piper failed: %1").arg(stdErr);
    RuntimeLog::write(result.message);
    return result;
  }
  if (!stdErr.isEmpty()) RuntimeLog::write(QString("Piper: %1").arg(stdErr));
  if (!stdOut.isEmpty()) RuntimeLog::write(QString("Piper helper: %1").arg(stdOut));

  reportProgress(request, 90, "Preparing Piper audio");
  QString waveError;
  if (!readWaveAsPcm16(outputPath, QStringLiteral("Piper"),
                       result.pcm16, result.sampleRate, waveError)) {
    result.message = waveError;
    RuntimeLog::write(result.message);
    return result;
  }

  result.backendName = "Piper CPU (ONNX Runtime)";
  result.ok = true;
  RuntimeLog::write(QString("Piper synthesis complete: %1 samples at %2 Hz")
                        .arg(result.pcm16.size() /
                             static_cast<qsizetype>(sizeof(qint16)))
                        .arg(result.sampleRate));
  RuntimeLog::setStage("Piper worker complete");
  reportProgress(request, 100, "Complete");
  return result;
}

bool writeJsonFile(const QString &path,
                   const QJsonObject &object,
                   QString &error) {
  QSaveFile file(path);
  if (!file.open(QIODevice::WriteOnly)) {
    error = QString("Could not write %1: %2").arg(path, file.errorString());
    return false;
  }
  if (file.write(QJsonDocument(object).toJson(QJsonDocument::Compact)) < 0) {
    error = QString("Could not write %1: %2").arg(path, file.errorString());
    return false;
  }
  if (!file.commit()) {
    error = QString("Could not commit %1: %2").arg(path, file.errorString());
    return false;
  }
  return true;
}

bool readJsonFile(const QString &path, QJsonObject &object, QString &error) {
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly)) {
    error = QString("Could not read %1: %2").arg(path, file.errorString());
    return false;
  }

  QJsonParseError parseError{};
  const QJsonDocument document =
      QJsonDocument::fromJson(file.readAll(), &parseError);
  if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
    error = QString("Invalid JSON in %1: %2")
                .arg(path, parseError.errorString());
    return false;
  }
  object = document.object();
  return true;
}

}  // namespace

SynthesisResult runDirectSynthesis(const SynthesisRequest &request) {
  if (request.engine.compare(QStringLiteral("zipvoice"), Qt::CaseInsensitive) == 0) {
    return runZipVoiceSynthesis(request);
  }
  if (request.engine.compare(QStringLiteral("kitten"), Qt::CaseInsensitive) == 0) {
    return runKittenSynthesis(request);
  }
  if (request.engine.compare(QStringLiteral("piper"), Qt::CaseInsensitive) == 0) {
    return runPiperSynthesis(request);
  }

  SynthesisResult result;
  const QString trimmedText = request.text.trimmed();
  if (trimmedText.isEmpty()) {
    result.message = "No text to synthesize.";
    return result;
  }

  const bool useExternalKokoroFrontend =
      request.useChineseFrontend || request.useJapaneseFrontend;
  const int sourceChunkLimit = useExternalKokoroFrontend ? 64 : 96;
  const QStringList chunks = splitSynthesisText(trimmedText, sourceChunkLimit);
  if (chunks.isEmpty()) {
    result.message = "No text to synthesize.";
    return result;
  }

  reportProgress(request, 8, "Preparing synthesis");

  RuntimeLog::write(QString("Direct synthesis request: backend=%1 threads=%2 speed=%3 model=%4 voice=%5 language=%6")
                        .arg(request.backend)
                        .arg(request.threads)
                        .arg(request.speed, 0, 'f', 2)
                        .arg(QFileInfo(request.modelPath).fileName())
                        .arg(QFileInfo(request.voicePath).fileName())
                        .arg(request.useChineseFrontend
                                 ? QStringLiteral("Chinese ZHG2P")
                                 : (request.useJapaneseFrontend
                                        ? QStringLiteral("Japanese Misaki JAG2P")
                                        : request.espeakLanguage)));
  RuntimeLog::write(QString("Input: %1 characters, %2 UTF-8 bytes, %3 synthesis chunk(s), max source chunk=%4")
                        .arg(trimmedText.size())
                        .arg(trimmedText.toUtf8().size())
                        .arg(chunks.size())
                        .arg(sourceChunkLimit));

  if (cancelRequested(request)) {
    result.canceled = true;
    return result;
  }

  kokoro_context_params params = kokoro_context_default_params();
  params.backend = static_cast<kokoro_backend>(request.backend);
  params.n_threads = request.threads > 0
                         ? request.threads
                         : std::max(1, QThread::idealThreadCount());
  params.verbosity = 0;

  const double safeSpeed = std::clamp(request.speed, 0.25, 4.0);
  params.length_scale = static_cast<float>(1.0 / safeSpeed);

  const QByteArray languageUtf8 = request.espeakLanguage.toUtf8();
  std::snprintf(params.espeak_lang,
                sizeof(params.espeak_lang),
                "%s",
                languageUtf8.constData());

  reportProgress(request, 10,
                 request.backend == static_cast<int>(KOKORO_BACKEND_VULKAN)
                     ? "Loading model on GPU"
                     : "Loading model on CPU");
  RuntimeLog::setStage(request.backend == static_cast<int>(KOKORO_BACKEND_VULKAN)
                           ? "Loading Kokoro model on GPU (Vulkan)"
                           : "Loading Kokoro model on CPU");
  const QByteArray modelUtf8 = QFile::encodeName(request.modelPath);
  kokoro_context *ctx = kokoro_init_from_file(modelUtf8.constData(), params);
  if (ctx == nullptr) {
    result.message = QString("Could not load Kokoro model: %1")
                         .arg(QString::fromUtf8(kokoro_last_error()));
    RuntimeLog::write(result.message);
    return result;
  }
  RuntimeLog::write("Kokoro model loaded successfully.");
  reportProgress(request, 25, "Model loaded");

  reportProgress(request, 28, "Loading voice");
  RuntimeLog::setStage("Loading voice pack");
  const QByteArray voiceUtf8 = QFile::encodeName(request.voicePath);
  if (kokoro_load_voice_pack(ctx, voiceUtf8.constData()) != KOKORO_STATUS_OK) {
    result.message = QString("Could not load Kokoro voice: %1")
                         .arg(QString::fromUtf8(kokoro_last_error()));
    RuntimeLog::write(result.message);
    kokoro_free(ctx);
    return result;
  }
  RuntimeLog::write("Voice pack loaded successfully.");
  reportProgress(request, 32, "Voice loaded");

  if (!useExternalKokoroFrontend) {
    reportProgress(request, 35, "Preparing language frontend");
    RuntimeLog::setStage("Preparing TTS language frontend");
    if (kokoro_set_language(ctx, languageUtf8.constData()) != KOKORO_STATUS_OK) {
      result.message = QString("Could not set language: %1")
                           .arg(QString::fromUtf8(kokoro_last_error()));
      RuntimeLog::write(result.message);
      kokoro_free(ctx);
      return result;
    }
    reportProgress(request, 38, "Language frontend ready");
  } else if (request.useChineseFrontend) {
    reportProgress(request, 38, "Chinese frontend ready");
  } else {
    reportProgress(request, 38, "Japanese frontend ready");
  }

  if (const char *backendName = kokoro_backend_name(ctx); backendName != nullptr) {
    result.backendName = QString::fromUtf8(backendName);
  }

  int sampleRate = 0;
  qsizetype totalChunkCharacters = 0;
  for (const QString &chunk : chunks) {
    totalChunkCharacters += chunk.size();
  }
  qsizetype completedChunkCharacters = 0;

  for (int chunkIndex = 0; chunkIndex < chunks.size(); ++chunkIndex) {
    if (cancelRequested(request)) {
      kokoro_free(ctx);
      result.canceled = true;
      return result;
    }

    const QString &chunk = chunks.at(chunkIndex);
    const QString chunkLabel =
        QString("chunk %1/%2").arg(chunkIndex + 1).arg(chunks.size());
    const int chunkStartProgress = 40 + static_cast<int>(
        (50 * completedChunkCharacters) / std::max<qsizetype>(1, totalChunkCharacters));
    reportProgress(request, chunkStartProgress,
                   useExternalKokoroFrontend
                       ? QString("Phonemizing %1").arg(chunkLabel)
                       : QString("Synthesizing %1").arg(chunkLabel));
    RuntimeLog::write(QString("Preparing %1: %2 source characters, %3 UTF-8 bytes")
                          .arg(chunkLabel)
                          .arg(chunk.size())
                          .arg(chunk.toUtf8().size()));

    kokoro_audio audio{};
    kokoro_status status = KOKORO_STATUS_SYNTH_FAILED;

    if (request.useChineseFrontend) {
      RuntimeLog::setStage(
          QString("Chinese ZHG2P phonemization - %1").arg(chunkLabel));
      QString phonemes;
      QString phonemizerError;
      if (!phonemizeChinese(request, chunk, phonemes, phonemizerError)) {
        kokoro_free(ctx);
        if (cancelRequested(request)) {
          result.canceled = true;
        } else {
          result.message = phonemizerError;
          RuntimeLog::write(result.message);
        }
        return result;
      }

      RuntimeLog::write(QString("Chinese %1: %2 phoneme characters, %3 UTF-8 bytes")
                            .arg(chunkLabel)
                            .arg(phonemes.size())
                            .arg(phonemes.toUtf8().size()));
      RuntimeLog::setStage(request.backend == static_cast<int>(KOKORO_BACKEND_VULKAN)
                               ? QString("Synthesizing Chinese audio on GPU (Vulkan) - %1")
                                     .arg(chunkLabel)
                               : QString("Synthesizing Chinese audio on CPU - %1")
                                     .arg(chunkLabel));
      const QByteArray phonemesUtf8 = phonemes.toUtf8();
      status = kokoro_synthesize_phonemes_audio(
          ctx, phonemesUtf8.constData(), &audio);
    } else if (request.useJapaneseFrontend) {
      RuntimeLog::setStage(
          QString("Japanese Misaki JAG2P phonemization - %1").arg(chunkLabel));
      QString phonemes;
      QString phonemizerError;
      if (!phonemizeJapanese(request, chunk, phonemes, phonemizerError)) {
        kokoro_free(ctx);
        if (cancelRequested(request)) {
          result.canceled = true;
        } else {
          result.message = phonemizerError;
          RuntimeLog::write(result.message);
        }
        return result;
      }

      RuntimeLog::write(QString("Japanese %1: %2 phoneme characters, %3 UTF-8 bytes")
                            .arg(chunkLabel)
                            .arg(phonemes.size())
                            .arg(phonemes.toUtf8().size()));
      RuntimeLog::setStage(request.backend == static_cast<int>(KOKORO_BACKEND_VULKAN)
                               ? QString("Synthesizing Japanese audio on GPU (Vulkan) - %1")
                                     .arg(chunkLabel)
                               : QString("Synthesizing Japanese audio on CPU - %1")
                                     .arg(chunkLabel));
      const QByteArray phonemesUtf8 = phonemes.toUtf8();
      status = kokoro_synthesize_phonemes_audio(
          ctx, phonemesUtf8.constData(), &audio);
    } else {
      RuntimeLog::setStage(request.backend == static_cast<int>(KOKORO_BACKEND_VULKAN)
                               ? QString("Synthesizing audio on GPU (Vulkan) - %1")
                                     .arg(chunkLabel)
                               : QString("Synthesizing audio on CPU - %1")
                                     .arg(chunkLabel));
      const QByteArray inputUtf8 = chunk.toUtf8();
      status = kokoro_synthesize_audio(ctx, inputUtf8.constData(), &audio);

      const QString firstError = status == KOKORO_STATUS_OK
          ? QString()
          : QString::fromUtf8(kokoro_last_error());
      if (status != KOKORO_STATUS_OK &&
          firstError.contains(QStringLiteral("phonemizer"), Qt::CaseInsensitive)) {
        RuntimeLog::write(QString("Internal Kokoro phonemizer failed in %1: %2. Trying bundled eSpeak NG fallback.")
                              .arg(chunkLabel, firstError));
        kokoro_audio_free(&audio);
        audio = {};

        QString fallbackPhonemes;
        QString fallbackError;
        if (phonemizeWithBundledEspeak(
                request, chunk, fallbackPhonemes, fallbackError)) {
          RuntimeLog::write(QString("Bundled eSpeak NG fallback for %1 produced %2 phoneme characters.")
                                .arg(chunkLabel)
                                .arg(fallbackPhonemes.size()));
          RuntimeLog::setStage(request.backend == static_cast<int>(KOKORO_BACKEND_VULKAN)
                                   ? QString("Synthesizing fallback phonemes on GPU (Vulkan) - %1")
                                         .arg(chunkLabel)
                                   : QString("Synthesizing fallback phonemes on CPU - %1")
                                         .arg(chunkLabel));
          const QByteArray fallbackUtf8 = fallbackPhonemes.toUtf8();
          status = kokoro_synthesize_phonemes_audio(
              ctx, fallbackUtf8.constData(), &audio);
        } else if (!cancelRequested(request)) {
          result.message = QString("Speech synthesis failed in %1: %2; eSpeak fallback failed: %3")
                               .arg(chunkLabel, firstError, fallbackError);
          RuntimeLog::write(result.message);
          kokoro_free(ctx);
          return result;
        }
      }
    }

    if (cancelRequested(request)) {
      kokoro_audio_free(&audio);
      kokoro_free(ctx);
      result.canceled = true;
      return result;
    }

    if (status != KOKORO_STATUS_OK) {
      result.message = QString("Speech synthesis failed in %1: %2")
                           .arg(chunkLabel, QString::fromUtf8(kokoro_last_error()));
      RuntimeLog::write(result.message);
      kokoro_audio_free(&audio);
      kokoro_free(ctx);
      return result;
    }

    if (audio.samples == nullptr || audio.n_samples <= 0 ||
        audio.sample_rate <= 0) {
      result.message = QString("Kokoro returned invalid audio in %1.")
                           .arg(chunkLabel);
      RuntimeLog::write(result.message);
      kokoro_audio_free(&audio);
      kokoro_free(ctx);
      return result;
    }

    if (sampleRate == 0) {
      sampleRate = audio.sample_rate;
    } else if (sampleRate != audio.sample_rate) {
      result.message = QString("Kokoro changed sample rate between chunks (%1 -> %2 Hz).")
                           .arg(sampleRate)
                           .arg(audio.sample_rate);
      RuntimeLog::write(result.message);
      kokoro_audio_free(&audio);
      kokoro_free(ctx);
      return result;
    }

    result.pcm16.append(floatToPcm16(audio.samples, audio.n_samples));
    RuntimeLog::write(QString("Completed %1: %2 samples at %3 Hz")
                          .arg(chunkLabel)
                          .arg(audio.n_samples)
                          .arg(audio.sample_rate));
    completedChunkCharacters += chunk.size();
    const int chunkDoneProgress = 40 + static_cast<int>(
        (50 * completedChunkCharacters) / std::max<qsizetype>(1, totalChunkCharacters));
    reportProgress(request, chunkDoneProgress,
                   QString("Completed %1").arg(chunkLabel));
    kokoro_audio_free(&audio);
  }

  reportProgress(request, 95, "Preparing audio buffer");
  RuntimeLog::setStage("Preparing PCM audio buffer");
  kokoro_free(ctx);
  result.sampleRate = sampleRate;

  if (result.pcm16.isEmpty() || result.sampleRate <= 0) {
    result.message = "Kokoro returned no playable audio.";
    return result;
  }

  result.ok = true;
  const qsizetype totalSamples =
      result.pcm16.size() / static_cast<qsizetype>(sizeof(qint16));
  RuntimeLog::write(QString("Synthesis complete: %1 samples at %2 Hz, backend=%3, chunks=%4")
                        .arg(totalSamples)
                        .arg(result.sampleRate)
                        .arg(result.backendName)
                        .arg(chunks.size()));
  RuntimeLog::setStage("TTS worker complete");
  reportProgress(request, 100, "Complete");
  return result;
}

bool writeSynthesisRequestFile(const QString &path,
                               const SynthesisRequest &request,
                               QString &error) {
  QJsonObject object;
  object.insert("engine", request.engine);
  object.insert("modelPath", request.modelPath);
  object.insert("voicePath", request.voicePath);
  object.insert("text", request.text);
  object.insert("espeakLanguage", request.espeakLanguage);
  object.insert("phonemizerPythonPath", request.phonemizerPythonPath);
  object.insert("chinesePhonemizerScriptPath",
                request.chinesePhonemizerScriptPath);
  object.insert("japanesePhonemizerScriptPath",
                request.japanesePhonemizerScriptPath);
  object.insert("zipVoiceRuntimePath", request.zipVoiceRuntimePath);
  object.insert("zipVoiceModelDir", request.zipVoiceModelDir);
  object.insert("zipVoiceVocoderPath", request.zipVoiceVocoderPath);
  object.insert("zipVoiceReferenceAudioPath", request.zipVoiceReferenceAudioPath);
  object.insert("zipVoiceReferenceText", request.zipVoiceReferenceText);
  object.insert("zipVoiceNumSteps", request.zipVoiceNumSteps);
  object.insert("kittenPythonPath", request.kittenPythonPath);
  object.insert("kittenWorkerScriptPath", request.kittenWorkerScriptPath);
  object.insert("kittenModelCacheDir", request.kittenModelCacheDir);
  object.insert("kittenModelId", request.kittenModelId);
  object.insert("kittenVoice", request.kittenVoice);
  object.insert("piperPythonPath", request.piperPythonPath);
  object.insert("piperWorkerScriptPath", request.piperWorkerScriptPath);
  object.insert("useChineseFrontend", request.useChineseFrontend);
  object.insert("useJapaneseFrontend", request.useJapaneseFrontend);
  object.insert("speed", request.speed);
  object.insert("threads", request.threads);
  object.insert("backend", request.backend);
  return writeJsonFile(path, object, error);
}

bool readSynthesisRequestFile(const QString &path,
                              SynthesisRequest &request,
                              QString &error) {
  QJsonObject object;
  if (!readJsonFile(path, object, error)) return false;

  request.engine = object.value("engine").toString(QStringLiteral("kokoro"));
  request.modelPath = object.value("modelPath").toString();
  request.voicePath = object.value("voicePath").toString();
  request.text = object.value("text").toString();
  request.espeakLanguage = object.value("espeakLanguage").toString();
  request.phonemizerPythonPath = object.value("phonemizerPythonPath").toString();
  request.chinesePhonemizerScriptPath =
      object.value("chinesePhonemizerScriptPath").toString();
  request.japanesePhonemizerScriptPath =
      object.value("japanesePhonemizerScriptPath").toString();
  request.zipVoiceRuntimePath = object.value("zipVoiceRuntimePath").toString();
  request.zipVoiceModelDir = object.value("zipVoiceModelDir").toString();
  request.zipVoiceVocoderPath = object.value("zipVoiceVocoderPath").toString();
  request.zipVoiceReferenceAudioPath = object.value("zipVoiceReferenceAudioPath").toString();
  request.zipVoiceReferenceText = object.value("zipVoiceReferenceText").toString();
  request.zipVoiceNumSteps = object.value("zipVoiceNumSteps").toInt(4);
  request.kittenPythonPath = object.value("kittenPythonPath").toString();
  request.kittenWorkerScriptPath = object.value("kittenWorkerScriptPath").toString();
  request.kittenModelCacheDir = object.value("kittenModelCacheDir").toString();
  request.kittenModelId = object.value("kittenModelId").toString();
  request.kittenVoice = object.value("kittenVoice").toString();
  request.piperPythonPath = object.value("piperPythonPath").toString();
  request.piperWorkerScriptPath = object.value("piperWorkerScriptPath").toString();
  request.useChineseFrontend = object.value("useChineseFrontend").toBool(false);
  request.useJapaneseFrontend = object.value("useJapaneseFrontend").toBool(false);
  request.speed = object.value("speed").toDouble(1.0);
  request.threads = object.value("threads").toInt(0);
  request.backend = object.value("backend").toInt(0);
  request.cancelFlag.reset();

  if (request.text.trimmed().isEmpty()) {
    error = "TTS worker request is incomplete.";
    return false;
  }
  if (request.engine.compare(QStringLiteral("zipvoice"), Qt::CaseInsensitive) == 0) {
    if (request.zipVoiceRuntimePath.isEmpty() || request.zipVoiceModelDir.isEmpty() ||
        request.zipVoiceVocoderPath.isEmpty() ||
        request.zipVoiceReferenceAudioPath.isEmpty() ||
        request.zipVoiceReferenceText.trimmed().isEmpty()) {
      error = "ZipVoice worker request is incomplete.";
      return false;
    }
  } else if (request.engine.compare(QStringLiteral("kitten"), Qt::CaseInsensitive) == 0) {
    if (request.kittenPythonPath.isEmpty() ||
        request.kittenWorkerScriptPath.isEmpty() ||
        request.kittenModelCacheDir.isEmpty() ||
        request.kittenModelId.trimmed().isEmpty() ||
        request.kittenVoice.trimmed().isEmpty()) {
      error = "KittenTTS worker request is incomplete.";
      return false;
    }
  } else if (request.engine.compare(QStringLiteral("piper"), Qt::CaseInsensitive) == 0) {
    if (request.piperPythonPath.isEmpty() ||
        request.piperWorkerScriptPath.isEmpty() ||
        request.voicePath.isEmpty()) {
      error = "Piper worker request is incomplete.";
      return false;
    }
  } else if (request.modelPath.isEmpty() || request.voicePath.isEmpty()) {
    error = "Kokoro worker request is incomplete.";
    return false;
  }
  return true;
}

bool writeSynthesisResultFiles(const QString &resultPath,
                               const QString &pcmPath,
                               const SynthesisResult &result,
                               QString &error) {
  if (result.ok) {
    QSaveFile pcmFile(pcmPath);
    if (!pcmFile.open(QIODevice::WriteOnly)) {
      error = QString("Could not write worker PCM: %1")
                  .arg(pcmFile.errorString());
      return false;
    }
    if (pcmFile.write(result.pcm16) != result.pcm16.size()) {
      error = QString("Could not write complete worker PCM: %1")
                  .arg(pcmFile.errorString());
      return false;
    }
    if (!pcmFile.commit()) {
      error = QString("Could not commit worker PCM: %1")
                  .arg(pcmFile.errorString());
      return false;
    }
  }

  QJsonObject object;
  object.insert("ok", result.ok);
  object.insert("canceled", result.canceled);
  object.insert("message", result.message);
  object.insert("backendName", result.backendName);
  object.insert("sampleRate", result.sampleRate);
  object.insert("pcmBytes", result.ok ? static_cast<double>(result.pcm16.size()) : 0.0);
  return writeJsonFile(resultPath, object, error);
}

bool readSynthesisResultFiles(const QString &resultPath,
                              const QString &pcmPath,
                              SynthesisResult &result,
                              QString &error) {
  QJsonObject object;
  if (!readJsonFile(resultPath, object, error)) return false;

  result.ok = object.value("ok").toBool(false);
  result.canceled = object.value("canceled").toBool(false);
  result.message = object.value("message").toString();
  result.backendName = object.value("backendName").toString();
  result.sampleRate = object.value("sampleRate").toInt(0);

  if (!result.ok) {
    result.pcm16.clear();
    return true;
  }

  QFile pcmFile(pcmPath);
  if (!pcmFile.open(QIODevice::ReadOnly)) {
    error = QString("Could not read worker PCM: %1").arg(pcmFile.errorString());
    return false;
  }
  result.pcm16 = pcmFile.readAll();
  const qint64 expectedBytes =
      static_cast<qint64>(object.value("pcmBytes").toDouble(0));
  if (expectedBytes <= 0 || result.pcm16.size() != expectedBytes ||
      result.sampleRate <= 0) {
    error = "TTS worker returned incomplete audio data.";
    return false;
  }
  return true;
}
