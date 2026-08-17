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

class AudioExporter {
public:
  static bool saveMonoPcm16(const QString &fileName,
                            const QByteArray &pcm16,
                            int sampleRate,
                            int bitrateKbps,
                            QString &error);
};
