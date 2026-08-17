#pragma once

#include <QByteArray>
#include <QString>

class AudioExporter {
public:
  static bool saveMonoPcm16(const QString &fileName,
                            const QByteArray &pcm16,
                            int sampleRate,
                            int bitrateKbps,
                            QString &error);
};
