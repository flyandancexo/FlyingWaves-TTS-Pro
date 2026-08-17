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
#include <QVector>

#include <array>
#include <atomic>
#include <mutex>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mmsystem.h>

class MicrophoneRecorder {
public:
  struct Device {
    int id = -1;
    QString name;
  };

  MicrophoneRecorder();
  ~MicrophoneRecorder();

  MicrophoneRecorder(const MicrophoneRecorder &) = delete;
  MicrophoneRecorder &operator=(const MicrophoneRecorder &) = delete;

  static QVector<Device> devices();

  bool start(int deviceId, QString &error);
  void stop();
  void clear();

  bool isRecording() const;
  int sampleRate() const;
  QByteArray snapshot() const;

private:
  static void CALLBACK waveInCallback(HWAVEIN handle,
                                      UINT message,
                                      DWORD_PTR instance,
                                      DWORD_PTR parameter1,
                                      DWORD_PTR parameter2);
  void handleWaveData(HWAVEIN handle, WAVEHDR *header);
  bool openAtSampleRate(UINT deviceId, int sampleRate, QString &error);
  void releaseHeaders();
  static QString waveInErrorText(MMRESULT code);

  static constexpr int kBufferCount = 4;
  static constexpr int kBufferBytes = 8192;

  mutable std::mutex mutex_;
  QByteArray pcm16_;
  HWAVEIN handle_ = nullptr;
  std::array<WAVEHDR, kBufferCount> headers_{};
  std::array<QByteArray, kBufferCount> buffers_{};
  std::atomic_bool recording_{false};
  int sampleRate_ = 0;
};
