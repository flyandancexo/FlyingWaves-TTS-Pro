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
