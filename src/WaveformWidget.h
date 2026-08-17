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
#include <QWidget>

class WaveformWidget : public QWidget {
  Q_OBJECT

public:
  explicit WaveformWidget(QWidget *parent = nullptr);

  void setAudio(const QByteArray &pcm16, int sampleRate);
  void clearAudio();
  void setPositionRatio(double ratio);
  bool hasAudio() const;

signals:
  void seekRequested(double ratio);

protected:
  void paintEvent(QPaintEvent *event) override;
  void mousePressEvent(QMouseEvent *event) override;
  void mouseMoveEvent(QMouseEvent *event) override;

private:
  void emitSeekForX(double x);
  static QString formatTime(double seconds);

  QVector<float> minimumPeaks;
  QVector<float> maximumPeaks;
  double positionRatio = 0.0;
  qint64 totalSampleCount = 0;
  int audioSampleRate = 0;
};
