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

#include "MicrophoneRecorder.h"

#include <algorithm>
#include <QtGlobal>

MicrophoneRecorder::MicrophoneRecorder() = default;

MicrophoneRecorder::~MicrophoneRecorder() {
  stop();
}

QVector<MicrophoneRecorder::Device> MicrophoneRecorder::devices() {
  QVector<Device> result;
  result.append(Device{-1, QStringLiteral("Default microphone")});

  const UINT count = waveInGetNumDevs();
  for (UINT i = 0; i < count; ++i) {
    WAVEINCAPSW caps{};
    if (waveInGetDevCapsW(i, &caps, sizeof(caps)) != MMSYSERR_NOERROR) continue;
    QString name = QString::fromWCharArray(caps.szPname).trimmed();
    if (name.isEmpty()) name = QStringLiteral("Microphone %1").arg(i + 1);
    result.append(Device{static_cast<int>(i), name});
  }
  return result;
}

bool MicrophoneRecorder::start(int deviceId, QString &error) {
  stop();
  clear();

  const UINT device = deviceId < 0 ? WAVE_MAPPER : static_cast<UINT>(deviceId);
  const int rates[] = {44100, 48000, 16000};
  QString lastError;
  for (int rate : rates) {
    if (openAtSampleRate(device, rate, lastError)) {
      error.clear();
      return true;
    }
  }

  error = lastError.isEmpty()
      ? QStringLiteral("Could not open the selected microphone.")
      : lastError;
  return false;
}

bool MicrophoneRecorder::openAtSampleRate(UINT deviceId,
                                          int sampleRate,
                                          QString &error) {
  WAVEFORMATEX format{};
  format.wFormatTag = WAVE_FORMAT_PCM;
  format.nChannels = 1;
  format.nSamplesPerSec = static_cast<DWORD>(sampleRate);
  format.wBitsPerSample = 16;
  format.nBlockAlign = static_cast<WORD>(format.nChannels * format.wBitsPerSample / 8);
  format.nAvgBytesPerSec = format.nSamplesPerSec * format.nBlockAlign;
  format.cbSize = 0;

  MMRESULT rc = waveInOpen(
      &handle_,
      deviceId,
      &format,
      reinterpret_cast<DWORD_PTR>(&MicrophoneRecorder::waveInCallback),
      reinterpret_cast<DWORD_PTR>(this),
      CALLBACK_FUNCTION);
  if (rc != MMSYSERR_NOERROR) {
    handle_ = nullptr;
    error = QStringLiteral("Microphone does not support %1 Hz mono PCM: %2")
                .arg(sampleRate)
                .arg(waveInErrorText(rc));
    return false;
  }

  sampleRate_ = sampleRate;
  for (int i = 0; i < kBufferCount; ++i) {
    buffers_[i].resize(kBufferBytes);
    headers_[i] = {};
    headers_[i].lpData = buffers_[i].data();
    headers_[i].dwBufferLength = static_cast<DWORD>(buffers_[i].size());

    rc = waveInPrepareHeader(handle_, &headers_[i], sizeof(WAVEHDR));
    if (rc != MMSYSERR_NOERROR) {
      error = QStringLiteral("Could not prepare microphone buffer: %1")
                  .arg(waveInErrorText(rc));
      recording_.store(false, std::memory_order_release);
      waveInReset(handle_);
      releaseHeaders();
      waveInClose(handle_);
      handle_ = nullptr;
      sampleRate_ = 0;
      return false;
    }

    rc = waveInAddBuffer(handle_, &headers_[i], sizeof(WAVEHDR));
    if (rc != MMSYSERR_NOERROR) {
      error = QStringLiteral("Could not queue microphone buffer: %1")
                  .arg(waveInErrorText(rc));
      recording_.store(false, std::memory_order_release);
      waveInReset(handle_);
      releaseHeaders();
      waveInClose(handle_);
      handle_ = nullptr;
      sampleRate_ = 0;
      return false;
    }
  }

  recording_.store(true, std::memory_order_release);
  rc = waveInStart(handle_);
  if (rc != MMSYSERR_NOERROR) {
    recording_.store(false, std::memory_order_release);
    error = QStringLiteral("Could not start microphone recording: %1")
                .arg(waveInErrorText(rc));
    waveInReset(handle_);
    releaseHeaders();
    waveInClose(handle_);
    handle_ = nullptr;
    sampleRate_ = 0;
    return false;
  }

  return true;
}

void MicrophoneRecorder::stop() {
  if (handle_ == nullptr) return;

  recording_.store(false, std::memory_order_release);
  waveInStop(handle_);
  waveInReset(handle_);
  releaseHeaders();
  waveInClose(handle_);
  handle_ = nullptr;
}

void MicrophoneRecorder::releaseHeaders() {
  if (handle_ == nullptr) return;
  for (WAVEHDR &header : headers_) {
    if ((header.dwFlags & WHDR_PREPARED) == 0) continue;
    for (int retry = 0; retry < 20; ++retry) {
      const MMRESULT rc = waveInUnprepareHeader(handle_, &header, sizeof(WAVEHDR));
      if (rc == MMSYSERR_NOERROR) break;
      if (rc != WAVERR_STILLPLAYING) break;
      Sleep(5);
    }
  }
}

void MicrophoneRecorder::clear() {
  std::lock_guard<std::mutex> lock(mutex_);
  pcm16_.clear();
}

bool MicrophoneRecorder::isRecording() const {
  return recording_.load(std::memory_order_acquire);
}

int MicrophoneRecorder::sampleRate() const {
  return sampleRate_;
}

QByteArray MicrophoneRecorder::snapshot() const {
  std::lock_guard<std::mutex> lock(mutex_);
  return pcm16_;
}

void CALLBACK MicrophoneRecorder::waveInCallback(HWAVEIN handle,
                                                  UINT message,
                                                  DWORD_PTR instance,
                                                  DWORD_PTR parameter1,
                                                  DWORD_PTR parameter2) {
  Q_UNUSED(parameter2);
  if (message != WIM_DATA || instance == 0 || parameter1 == 0) return;
  auto *self = reinterpret_cast<MicrophoneRecorder *>(instance);
  self->handleWaveData(handle, reinterpret_cast<WAVEHDR *>(parameter1));
}

void MicrophoneRecorder::handleWaveData(HWAVEIN handle, WAVEHDR *header) {
  if (header == nullptr) return;

  if (header->dwBytesRecorded > 0) {
    std::lock_guard<std::mutex> lock(mutex_);
    pcm16_.append(header->lpData,
                  static_cast<qsizetype>(header->dwBytesRecorded));
  }

  if (!recording_.load(std::memory_order_acquire) || handle == nullptr) return;
  header->dwBytesRecorded = 0;
  waveInAddBuffer(handle, header, sizeof(WAVEHDR));
}

QString MicrophoneRecorder::waveInErrorText(MMRESULT code) {
  wchar_t buffer[MAXERRORLENGTH]{};
  if (waveInGetErrorTextW(code, buffer, MAXERRORLENGTH) == MMSYSERR_NOERROR) {
    return QString::fromWCharArray(buffer);
  }
  return QStringLiteral("WinMM error %1").arg(code);
}
