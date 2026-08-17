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

#include "MainWindow.h"
#include "IpaConverter.h"
#include "RuntimeLog.h"
#include "TtsSynthesis.h"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QIcon>
#include <QProcess>
#include <QProcessEnvironment>
#include <QThread>
#include <QStringList>

#include <algorithm>
#include <cstdio>
#include <kokoro.h>

namespace {

QString findResourcesDirectory() {
  const QString appDir = QApplication::applicationDirPath();
  const QStringList candidates = {
      QDir(appDir).filePath("resources"),
      QDir(appDir).filePath("../../resources"),
      QDir::current().filePath("resources")};

  for (const QString &path : candidates) {
    const QDir dir(QDir::cleanPath(path));
    if (dir.exists()) {
      return dir.absolutePath();
    }
  }

  return QDir(appDir).filePath("resources");
}

void configureEspeakDataPath() {
  const QDir resources(findResourcesDirectory());
  const QDir data(resources.filePath("espeak-ng-data"));
  if (!data.exists()) {
    return;
  }

  const QByteArray dataPath = QFile::encodeName(data.absolutePath());
  qputenv("KOKORO_ESPEAK_DATA_PATH", dataPath);
  qputenv("ESPEAK_DATA_PATH", dataPath);
}

int runTtsWorker(const QStringList &arguments) {
  if (arguments.size() != 5) {
    RuntimeLog::write("TTS worker invocation is invalid.");
    return 70;
  }

  const QString requestPath = arguments.at(2);
  const QString resultPath = arguments.at(3);
  const QString pcmPath = arguments.at(4);

  RuntimeLog::setStage("Isolated TTS worker reading request");
  SynthesisRequest request;
  QString error;
  if (!readSynthesisRequestFile(requestPath, request, error)) {
    RuntimeLog::write(QString("TTS worker request error: %1").arg(error));
    return 71;
  }

  RuntimeLog::write(QString("TTS worker request accepted: backend=%1 threads=%2 textChars=%3")
                        .arg(request.backend)
                        .arg(request.threads)
                        .arg(request.text.size()));
  request.progressCallback = [](int value, const QString &text) {
    QByteArray safeText = text.toUtf8();
    safeText.replace('\t', ' ');
    safeText.replace('\r', ' ');
    safeText.replace('\n', ' ');
    std::fprintf(stdout, "FWPROGRESS\t%d\t%s\n", value, safeText.constData());
    std::fflush(stdout);
  };
  RuntimeLog::setStage("Isolated TTS worker running synchronous synthesis");
  const SynthesisResult result = runDirectSynthesis(request);

  if (!writeSynthesisResultFiles(resultPath, pcmPath, result, error)) {
    RuntimeLog::write(QString("TTS worker result error: %1").arg(error));
    return 72;
  }

  RuntimeLog::write(QString("TTS worker result written: ok=%1 sampleRate=%2 pcmBytes=%3")
                        .arg(result.ok ? "true" : "false")
                        .arg(result.sampleRate)
                        .arg(result.pcm16.size()));
  RuntimeLog::setStage("Isolated TTS worker complete");
  return 0;
}

int runSelfTest() {
  const QDir resources(findResourcesDirectory());
  const QDir models(resources.filePath("models"));
  const QString modelPath = models.filePath("kokoro-82m-q8_0.gguf");

  QString voicePath = QDir(models.filePath("voices"))
                          .filePath("kokoro-voice-af_kore.gguf");
  if (!QFileInfo::exists(voicePath)) {
    voicePath = models.filePath("kokoro-voice-af_kore.gguf");
  }

  if (!QFileInfo::exists(modelPath) || !QFileInfo::exists(voicePath)) {
    return 10;
  }

  kokoro_context_params params = kokoro_context_default_params();
  params.backend = KOKORO_BACKEND_CPU;
  params.n_threads = std::max(1, QThread::idealThreadCount());
  params.verbosity = 0;

  const QByteArray modelUtf8 = QFile::encodeName(modelPath);
  kokoro_context *ctx = kokoro_init_from_file(modelUtf8.constData(), params);
  if (ctx == nullptr) {
    return 11;
  }

  const QByteArray voiceUtf8 = QFile::encodeName(voicePath);
  if (kokoro_load_voice_pack(ctx, voiceUtf8.constData()) != KOKORO_STATUS_OK) {
    kokoro_free(ctx);
    return 12;
  }

  if (kokoro_set_language(ctx, "en-us") != KOKORO_STATUS_OK) {
    kokoro_free(ctx);
    return 13;
  }

  kokoro_audio audio{};
  const kokoro_status status =
      kokoro_synthesize_audio(ctx, "Runtime self test.", &audio);
  const bool valid = status == KOKORO_STATUS_OK &&
                     audio.samples != nullptr &&
                     audio.n_samples > 0 &&
                     audio.sample_rate > 0;

  kokoro_audio_free(&audio);
  kokoro_free(ctx);
  if (!valid) {
    return 14;
  }

  IpaConverter converter(resources.absolutePath());
  QString ipa;
  QString ipaError;
  if (!converter.convertEnglish(
          "Pronunciation learning is important.",
          IpaConverter::Accent::GeneralAmerican,
          ipa,
          ipaError)) {
    return 15;
  }
  if (!ipa.contains(QChar(0x02C8)) || !ipa.contains('.') ||
      !ipa.contains(QChar(0x2016))) {
    return 16;
  }

  QString britishIpa;
  if (!converter.convertEnglish(
          "Pronunciation learning is important.",
          IpaConverter::Accent::BritishRp,
          britishIpa,
          ipaError)) {
    return 17;
  }
  if (!britishIpa.contains(QChar(0x02C8)) || !britishIpa.contains('.') ||
      !britishIpa.contains(QChar(0x2016))) {
    return 18;
  }

  const QString pythonPath = resources.filePath("phonemizer/python/python.exe");
  const QString helperPath = resources.filePath("phonemizer/zh_phonemize.py");
  if (!QFileInfo::exists(pythonPath) || !QFileInfo::exists(helperPath)) {
    return 19;
  }

  QProcess phonemizer;
  QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
  environment.insert("PYTHONUTF8", "1");
  environment.insert("PYTHONIOENCODING", "utf-8");
  phonemizer.setProcessEnvironment(environment);
  phonemizer.setProgram(pythonPath);
  phonemizer.setArguments({helperPath});
  phonemizer.start();
  if (!phonemizer.waitForStarted(10000)) {
    return 20;
  }
  phonemizer.write(QString::fromUtf8("你好，我是晓晓。").toUtf8());
  phonemizer.closeWriteChannel();
  if (!phonemizer.waitForFinished(30000) || phonemizer.exitCode() != 0) {
    return 21;
  }
  const QByteArray chinesePhonemes = phonemizer.readAllStandardOutput().trimmed();
  if (chinesePhonemes.isEmpty()) {
    return 22;
  }

  const QString chineseVoicePath = QDir(models.filePath("voices"))
                                       .filePath("kokoro-voice-zf_xiaoxiao.gguf");
  if (!QFileInfo::exists(chineseVoicePath)) {
    return 23;
  }
  kokoro_context_params chineseParams = kokoro_context_default_params();
  chineseParams.backend = KOKORO_BACKEND_CPU;
  chineseParams.n_threads = std::max(1, QThread::idealThreadCount());
  chineseParams.verbosity = 0;
  kokoro_context *chineseCtx = kokoro_init_from_file(modelUtf8.constData(), chineseParams);
  if (chineseCtx == nullptr) {
    return 24;
  }

  const QByteArray chineseVoiceUtf8 = QFile::encodeName(chineseVoicePath);
  if (kokoro_load_voice_pack(chineseCtx, chineseVoiceUtf8.constData()) != KOKORO_STATUS_OK) {
    kokoro_free(chineseCtx);
    return 25;
  }

  kokoro_audio chineseAudio{};
  const kokoro_status chineseStatus = kokoro_synthesize_phonemes_audio(
      chineseCtx, chinesePhonemes.constData(), &chineseAudio);
  const bool chineseValid = chineseStatus == KOKORO_STATUS_OK &&
                            chineseAudio.samples != nullptr &&
                            chineseAudio.n_samples > 0 &&
                            chineseAudio.sample_rate > 0;
  kokoro_audio_free(&chineseAudio);
  kokoro_free(chineseCtx);
  if (!chineseValid) {
    return 26;
  }

  return 0;
}

}  // namespace

int main(int argc, char *argv[]) {
  QApplication app(argc, argv);
  QApplication::setOrganizationName("Flyandance JZ");
  QApplication::setOrganizationDomain("flyingwaves.local");
  QApplication::setApplicationName("FlyingWaves TTS Pro");
  QApplication::setApplicationVersion("3.2.20");

  configureEspeakDataPath();
  RuntimeLog::initialize();

  const QString appIconPath = QDir(findResourcesDirectory()).filePath("ui/FD-Icon.png");
  if (QFileInfo::exists(appIconPath)) {
    QApplication::setWindowIcon(QIcon(appIconPath));
  }

  const QStringList arguments = QApplication::arguments();
  if (arguments.size() >= 2 && arguments.at(1) == QStringLiteral("--tts-worker")) {
    return runTtsWorker(arguments);
  }

  if (arguments.contains("--self-test")) {
    RuntimeLog::setStage("Executable self-test");
    const int code = runSelfTest();
    RuntimeLog::write(QString("Executable self-test exit code: %1").arg(code));
    RuntimeLog::setStage("Self-test complete");
    return code;
  }

  MainWindow window;
  window.showMaximized();
  RuntimeLog::setStage("Idle - GUI ready");
  return app.exec();
}
