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

#pragma once

#include <QByteArray>
#include <QString>

#include <atomic>
#include <functional>
#include <memory>

struct SynthesisRequest {
  QString engine = "kokoro";
  QString modelPath;
  QString voicePath;
  QString text;
  QString espeakLanguage;
  QString phonemizerPythonPath;
  QString chinesePhonemizerScriptPath;
  QString japanesePhonemizerScriptPath;
  QString zipVoiceRuntimePath;
  QString zipVoiceModelDir;
  QString zipVoiceVocoderPath;
  QString zipVoiceReferenceAudioPath;
  QString zipVoiceReferenceText;
  int zipVoiceNumSteps = 4;
  QString kittenPythonPath;
  QString kittenWorkerScriptPath;
  QString kittenModelCacheDir;
  QString kittenModelId;
  QString kittenVoice;
  QString piperPythonPath;
  QString piperWorkerScriptPath;
  bool useChineseFrontend = false;
  bool useJapaneseFrontend = false;
  double speed = 1.0;
  int threads = 0;
  int backend = 0;
  std::shared_ptr<std::atomic_bool> cancelFlag;
  std::function<void(int, const QString &)> progressCallback;
};

struct SynthesisResult {
  bool ok = false;
  bool canceled = false;
  QString message;
  QString backendName;
  QByteArray pcm16;
  int sampleRate = 0;
};

SynthesisResult runDirectSynthesis(const SynthesisRequest &request);

bool writeSynthesisRequestFile(const QString &path,
                               const SynthesisRequest &request,
                               QString &error);
bool readSynthesisRequestFile(const QString &path,
                              SynthesisRequest &request,
                              QString &error);

bool writeSynthesisResultFiles(const QString &resultPath,
                               const QString &pcmPath,
                               const SynthesisResult &result,
                               QString &error);
bool readSynthesisResultFiles(const QString &resultPath,
                              const QString &pcmPath,
                              SynthesisResult &result,
                              QString &error);
