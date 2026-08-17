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

#include "WaveformWidget.h"

#include <QFontMetrics>
#include <QMouseEvent>
#include <QPainter>
#include <QSizePolicy>

#include <algorithm>
#include <cmath>
#include <limits>

WaveformWidget::WaveformWidget(QWidget *parent) : QWidget(parent) {
  setMinimumHeight(58);
  setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
  setCursor(Qt::PointingHandCursor);
  setToolTip("Click or drag in the waveform to seek.");
}

void WaveformWidget::setAudio(const QByteArray &pcm16, int sampleRate) {
  minimumPeaks.clear();
  maximumPeaks.clear();
  positionRatio = 0.0;
  totalSampleCount = 0;
  audioSampleRate = sampleRate;

  if (pcm16.isEmpty() || sampleRate <= 0 ||
      (pcm16.size() % static_cast<qsizetype>(sizeof(qint16))) != 0) {
    update();
    return;
  }

  const auto *samples = reinterpret_cast<const qint16 *>(pcm16.constData());
  const qsizetype sampleCount = pcm16.size() / static_cast<qsizetype>(sizeof(qint16));
  totalSampleCount = static_cast<qint64>(sampleCount);
  const int bucketCount = static_cast<int>(std::min<qsizetype>(4096, sampleCount));
  if (bucketCount <= 0) {
    update();
    return;
  }

  minimumPeaks.resize(bucketCount);
  maximumPeaks.resize(bucketCount);

  for (int bucket = 0; bucket < bucketCount; ++bucket) {
    const qsizetype begin = (static_cast<qsizetype>(bucket) * sampleCount) / bucketCount;
    qsizetype end = (static_cast<qsizetype>(bucket + 1) * sampleCount) / bucketCount;
    if (end <= begin) end = begin + 1;
    end = std::min(end, sampleCount);

    qint16 minValue = std::numeric_limits<qint16>::max();
    qint16 maxValue = std::numeric_limits<qint16>::min();
    for (qsizetype i = begin; i < end; ++i) {
      minValue = std::min(minValue, samples[i]);
      maxValue = std::max(maxValue, samples[i]);
    }

    minimumPeaks[bucket] = static_cast<float>(minValue) / 32768.0f;
    maximumPeaks[bucket] = static_cast<float>(maxValue) / 32768.0f;
  }

  update();
}

void WaveformWidget::clearAudio() {
  minimumPeaks.clear();
  maximumPeaks.clear();
  positionRatio = 0.0;
  totalSampleCount = 0;
  audioSampleRate = 0;
  update();
}

void WaveformWidget::setPositionRatio(double ratio) {
  positionRatio = std::clamp(ratio, 0.0, 1.0);
  update();
}

bool WaveformWidget::hasAudio() const {
  return !minimumPeaks.isEmpty() && audioSampleRate > 0 && totalSampleCount > 0;
}

QString WaveformWidget::formatTime(double seconds) {
  if (!std::isfinite(seconds) || seconds < 0.0) seconds = 0.0;
  const int totalSeconds = static_cast<int>(std::floor(seconds + 0.001));
  const int hours = totalSeconds / 3600;
  const int minutes = (totalSeconds % 3600) / 60;
  const int secs = totalSeconds % 60;
  if (hours > 0) {
    return QString("%1:%2:%3")
        .arg(hours)
        .arg(minutes, 2, 10, QChar('0'))
        .arg(secs, 2, 10, QChar('0'));
  }
  return QString("%1:%2").arg(minutes).arg(secs, 2, 10, QChar('0'));
}

void WaveformWidget::paintEvent(QPaintEvent *event) {
  Q_UNUSED(event);

  QPainter painter(this);
  painter.setRenderHint(QPainter::Antialiasing, false);

  const QRectF bounds = rect().adjusted(1, 1, -1, -1);
  painter.fillRect(bounds, QColor(249, 250, 252));
  painter.setPen(QPen(QColor(184, 194, 203), 1));
  painter.drawRect(bounds);

  // The waveform uses the full vertical area. Timestamps are overlaid inside the
  // waveform instead of reserving a separate strip, so the zero line remains
  // visually centered in the box.
  const QRectF plot = bounds.adjusted(6, 5, -6, -5);
  const qreal centerY = plot.center().y();
  painter.setPen(QPen(QColor(218, 223, 228), 1));
  painter.drawLine(QPointF(plot.left(), centerY), QPointF(plot.right(), centerY));

  const double totalSeconds = hasAudio()
      ? totalSampleCount / static_cast<double>(audioSampleRate)
      : 0.0;
  const double currentSeconds = totalSeconds * positionRatio;

  if (!minimumPeaks.isEmpty()) {
    const int widthPixels = std::max(1, static_cast<int>(plot.width()));
    const qreal amplitude = std::max<qreal>(1.0, plot.height() * 0.41);
    const qreal positionX = plot.left() + positionRatio * widthPixels;

    for (int x = 0; x < widthPixels; ++x) {
      const int bucket = std::clamp(
          static_cast<int>((static_cast<qint64>(x) * minimumPeaks.size()) / widthPixels),
          0,
          static_cast<int>(minimumPeaks.size()) - 1);
      const qreal yTop = centerY - maximumPeaks[bucket] * amplitude;
      const qreal yBottom = centerY - minimumPeaks[bucket] * amplitude;
      const qreal px = plot.left() + x;
      const QColor waveformColor = px <= positionX
          ? QColor(255, 105, 0)
          : QColor(126, 142, 160);
      painter.setPen(QPen(waveformColor, 1));
      painter.drawLine(QPointF(px, yTop), QPointF(px, yBottom));
    }

    painter.setPen(QPen(QColor(183, 169, 215), 2));
    painter.drawLine(QPointF(positionX, plot.top()),
                     QPointF(positionX, plot.bottom()));
  } else {
    painter.setPen(QColor(145, 153, 162));
    painter.drawText(plot, Qt::AlignCenter, "Generated waveform");
  }

  // Overlay current and total time in the lower corners of the waveform.
  QFont timeFont = painter.font();
  if (timeFont.pointSize() > 8) timeFont.setPointSize(timeFont.pointSize() - 1);
  painter.setFont(timeFont);
  const QString leftText = formatTime(currentSeconds);
  const QString rightText = formatTime(totalSeconds);
  const QFontMetrics metrics(timeFont);
  const int pad = 3;
  const QRectF leftRect(plot.left(), plot.bottom() - metrics.height() - 1,
                        metrics.horizontalAdvance(leftText) + pad * 2,
                        metrics.height() + 1);
  const QRectF rightRect(plot.right() - metrics.horizontalAdvance(rightText) - pad * 2,
                         plot.bottom() - metrics.height() - 1,
                         metrics.horizontalAdvance(rightText) + pad * 2,
                         metrics.height() + 1);
  painter.fillRect(leftRect, QColor(249, 250, 252, 220));
  painter.fillRect(rightRect, QColor(249, 250, 252, 220));
  painter.setPen(QColor(105, 114, 123));
  painter.drawText(leftRect.adjusted(pad, 0, -pad, 0),
                   Qt::AlignLeft | Qt::AlignVCenter, leftText);
  painter.drawText(rightRect.adjusted(pad, 0, -pad, 0),
                   Qt::AlignRight | Qt::AlignVCenter, rightText);
}

void WaveformWidget::mousePressEvent(QMouseEvent *event) {
  if (hasAudio() && event->button() == Qt::LeftButton) {
    emitSeekForX(event->position().x());
    event->accept();
    return;
  }
  QWidget::mousePressEvent(event);
}

void WaveformWidget::mouseMoveEvent(QMouseEvent *event) {
  if (hasAudio() && (event->buttons() & Qt::LeftButton)) {
    emitSeekForX(event->position().x());
    event->accept();
    return;
  }
  QWidget::mouseMoveEvent(event);
}

void WaveformWidget::emitSeekForX(double x) {
  const double left = 6.0;
  const double usable = std::max(1.0, static_cast<double>(width()) - 12.0);
  const double ratio = std::clamp((x - left) / usable, 0.0, 1.0);
  setPositionRatio(ratio);
  emit seekRequested(ratio);
}
