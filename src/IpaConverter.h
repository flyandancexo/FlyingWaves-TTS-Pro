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

#include <QHash>
#include <QString>
#include <QStringList>
#include <QVector>

class IpaConverter {
public:
  enum class Accent {
    GeneralAmerican,
    BritishRp
  };

  explicit IpaConverter(QString resourcesDirectory);

  bool convertEnglish(const QString &text,
                      Accent accent,
                      QString &ipa,
                      QString &error);
  bool convertWithEspeak(const QString &text,
                         const QString &voice,
                         QString &ipa,
                         QString &error) const;

private:
  struct Phone {
    QString symbol;
    int stress = 0;
    bool vowel = false;
  };

  bool ensureAmericanLoaded(QString &error);
  bool ensureBritishLoaded(QString &error);
  bool loadCmuDict(const QString &path, QString &error);
  bool loadBritfone(const QString &path, QString &error);

  QVector<Phone> americanPhonesForWord(const QString &word,
                                       bool &fromLexicon,
                                       QString &error);
  QVector<Phone> britishPhonesForWord(const QString &word,
                                      bool &fromLexicon,
                                      QString &error);
  QVector<Phone> espeakFallback(const QString &word,
                                const QString &voice,
                                QString &error) const;

  static QString syllabify(const QVector<Phone> &phones);
  static bool isIpaVowel(const QString &symbol);
  static bool legalOnset(const QVector<Phone> &phones,
                         int start,
                         int endExclusive);
  static QString normalizeWord(QString word);
  static QString arpabetToIpa(const QString &base, int stress);

  QString resourcesDirectory;
  QHash<QString, QStringList> americanEntries;
  QHash<QString, QStringList> britishEntries;
  bool americanLoaded = false;
  bool britishLoaded = false;
};
