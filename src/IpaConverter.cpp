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

#include "IpaConverter.h"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QSet>
#include <QStandardPaths>
#include <QStringConverter>
#include <QTextStream>
#include <QtGlobal>

#include <algorithm>
#include <utility>

namespace {

QString stripVariant(QString word) {
  static const QRegularExpression variantRe(R"(\([0-9]+\)$)");
  word.remove(variantRe);
  return word;
}

QStringList splitPhones(const QString &phones) {
  return phones.simplified().split(' ', Qt::SkipEmptyParts);
}

}  // namespace

IpaConverter::IpaConverter(QString resourcesDirectory)
    : resourcesDirectory(std::move(resourcesDirectory)) {}

QString IpaConverter::normalizeWord(QString word) {
  word = word.trimmed().toLower();
  word.replace(QChar(0x2019), QChar('\''));
  return word;
}

bool IpaConverter::ensureAmericanLoaded(QString &error) {
  if (americanLoaded) {
    return true;
  }
  return loadCmuDict(QDir(resourcesDirectory).filePath("ipa/cmudict.dict"), error);
}

bool IpaConverter::ensureBritishLoaded(QString &error) {
  if (britishLoaded) {
    return true;
  }
  return loadBritfone(
      QDir(resourcesDirectory).filePath("ipa/britfone.main.3.0.1.csv"), error);
}

bool IpaConverter::loadCmuDict(const QString &path, QString &error) {
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
    error = "CMUdict is missing. Run 1_dependencies.bat to install the IPA resources.";
    return false;
  }

  QTextStream stream(&file);
  stream.setEncoding(QStringConverter::Utf8);
  while (!stream.atEnd()) {
    const QString line = stream.readLine().trimmed();
    if (line.isEmpty() || line.startsWith(";;;") || line.startsWith("##")) {
      continue;
    }

    const int space = line.indexOf(' ');
    if (space <= 0) {
      continue;
    }

    const QString key = normalizeWord(stripVariant(line.left(space)));
    if (key.isEmpty() || americanEntries.contains(key)) {
      continue;
    }
    QString pronunciation = line.mid(space + 1).trimmed();
    const int comment = pronunciation.indexOf(" #");
    if (comment >= 0) {
      pronunciation.truncate(comment);
    }
    const QStringList phones = splitPhones(pronunciation);
    if (!phones.isEmpty()) {
      americanEntries.insert(key, phones);
    }
  }

  americanLoaded = !americanEntries.isEmpty();
  if (!americanLoaded) {
    error = "CMUdict could not be parsed.";
  }
  return americanLoaded;
}

bool IpaConverter::loadBritfone(const QString &path, QString &error) {
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
    error = "Britfone is missing. Run 1_dependencies.bat to install the IPA resources.";
    return false;
  }

  QTextStream stream(&file);
  stream.setEncoding(QStringConverter::Utf8);
  while (!stream.atEnd()) {
    const QString line = stream.readLine().trimmed();
    if (line.isEmpty() || line.startsWith('#')) {
      continue;
    }

    const int comma = line.indexOf(',');
    if (comma <= 0) {
      continue;
    }

    QString key = stripVariant(line.left(comma).trimmed()).toLower();
    key.replace('_', ' ');
    if (key.contains(' ') || britishEntries.contains(key)) {
      continue;
    }

    const QStringList phones = splitPhones(line.mid(comma + 1));
    if (!phones.isEmpty()) {
      britishEntries.insert(key, phones);
    }
  }

  britishLoaded = !britishEntries.isEmpty();
  if (!britishLoaded) {
    error = "Britfone could not be parsed.";
  }
  return britishLoaded;
}

QString IpaConverter::arpabetToIpa(const QString &base, int stress) {
  static const QHash<QString, QString> map = {
      {"AA", "ɑ"}, {"AE", "æ"}, {"AO", "ɔ"}, {"AW", "aʊ"},
      {"AY", "aɪ"}, {"EH", "ɛ"}, {"EY", "eɪ"}, {"IH", "ɪ"},
      {"IY", "i"}, {"OW", "oʊ"}, {"OY", "ɔɪ"}, {"UH", "ʊ"},
      {"UW", "u"}, {"AX", "ə"}, {"AXR", "ɚ"}, {"IX", "ɨ"},
      {"B", "b"}, {"CH", "tʃ"}, {"D", "d"}, {"DH", "ð"},
      {"F", "f"}, {"G", "ɡ"}, {"HH", "h"}, {"JH", "dʒ"},
      {"K", "k"}, {"L", "l"}, {"M", "m"}, {"N", "n"},
      {"NG", "ŋ"}, {"P", "p"}, {"R", "ɹ"}, {"S", "s"},
      {"SH", "ʃ"}, {"T", "t"}, {"TH", "θ"}, {"V", "v"},
      {"W", "w"}, {"Y", "j"}, {"Z", "z"}, {"ZH", "ʒ"}};

  if (base == "AH") {
    return stress == 0 ? "ə" : "ʌ";
  }
  if (base == "ER") {
    return stress == 0 ? "ɚ" : "ɝ";
  }
  return map.value(base);
}

QVector<IpaConverter::Phone> IpaConverter::americanPhonesForWord(
    const QString &word, bool &fromLexicon, QString &error) {
  fromLexicon = false;
  const QString key = normalizeWord(word);
  const auto it = americanEntries.constFind(key);
  if (it == americanEntries.constEnd()) {
    return espeakFallback(key, "en-us", error);
  }

  fromLexicon = true;
  QVector<Phone> phones;
  static const QSet<QString> vowels = {
      "AA", "AE", "AH", "AO", "AW", "AY", "EH", "ER", "EY",
      "IH", "IY", "OW", "OY", "UH", "UW", "AX", "AXR", "IX"};

  for (const QString &raw : it.value()) {
    QString base = raw;
    int stress = 0;
    if (!base.isEmpty() && base.back().isDigit()) {
      stress = base.back().digitValue();
      base.chop(1);
    }

    const QString symbol = arpabetToIpa(base, stress);
    if (symbol.isEmpty()) {
      error = QString("Unsupported CMUdict phone '%1' in '%2'.").arg(raw, word);
      return {};
    }
    phones.append({symbol, stress, vowels.contains(base)});
  }
  return phones;
}

QVector<IpaConverter::Phone> IpaConverter::britishPhonesForWord(
    const QString &word, bool &fromLexicon, QString &error) {
  fromLexicon = false;
  const QString key = normalizeWord(word);
  const auto it = britishEntries.constFind(key);
  if (it == britishEntries.constEnd()) {
    return espeakFallback(key, "en-gb", error);
  }

  fromLexicon = true;
  QVector<Phone> phones;
  for (QString raw : it.value()) {
    int stress = 0;
    if (raw.startsWith(QChar(0x02C8))) {
      stress = 1;
      raw.remove(0, 1);
    } else if (raw.startsWith(QChar(0x02CC))) {
      stress = 2;
      raw.remove(0, 1);
    }
    phones.append({raw, stress, isIpaVowel(raw)});
  }
  return phones;
}

QVector<IpaConverter::Phone> IpaConverter::espeakFallback(
    const QString &word, const QString &voice, QString &error) const {
  QString executable = QDir(QApplication::applicationDirPath()).filePath("espeak-ng.exe");
  if (!QFileInfo::exists(executable)) {
    executable = QStandardPaths::findExecutable("espeak-ng");
  }
  if (executable.isEmpty() || !QFileInfo::exists(executable)) {
    error = QString("'%1' is not in the IPA dictionary and the eSpeak NG fallback executable is unavailable.")
                .arg(word);
    return {};
  }

  QProcess process;
  process.setProgram(executable);
  process.setArguments({"-q", "--ipa=1", "--sep=_", "-v", voice, word});
  process.start();
  if (!process.waitForStarted(3000) || !process.waitForFinished(10000) ||
      process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
    error = QString("eSpeak NG fallback failed for '%1'.").arg(word);
    return {};
  }

  QString output = QString::fromUtf8(process.readAllStandardOutput()).trimmed();
  output.remove(QChar(0x200D));
  output.remove(QChar(0x0361));

  const QStringList rawPhones = output.split(
      QRegularExpression("_+|\\s+"), Qt::SkipEmptyParts);
  QVector<Phone> phones;
  for (QString raw : rawPhones) {
    int stress = 0;
    if (raw.startsWith(QChar(0x02C8))) {
      stress = 1;
      raw.remove(0, 1);
    } else if (raw.startsWith(QChar(0x02CC))) {
      stress = 2;
      raw.remove(0, 1);
    }
    if (!raw.isEmpty()) {
      phones.append({raw, stress, isIpaVowel(raw)});
    }
  }

  if (phones.isEmpty()) {
    error = QString("No IPA pronunciation was produced for '%1'.").arg(word);
  }
  return phones;
}

bool IpaConverter::isIpaVowel(const QString &symbol) {
  static const QSet<QString> vowels = {
      "i", "iː", "ɪ", "e", "eː", "ɛ", "æ", "a", "aː", "ɑ", "ɑː",
      "ɒ", "ɔ", "ɔː", "o", "oː", "ʊ", "u", "uː", "ʌ", "ɐ", "ə",
      "ɜ", "ɜː", "ɝ", "ɚ", "eɪ", "aɪ", "ɔɪ", "aʊ", "əʊ", "oʊ",
      "ɪə", "eə", "ɛə", "ʊə", "iə", "uə"};
  if (vowels.contains(symbol)) {
    return true;
  }
  for (const QChar ch : symbol) {
    if (QString("iɪeɛæaɑɒɔoʊuʌɐəɜɝɚ").contains(ch)) {
      return true;
    }
  }
  return false;
}

bool IpaConverter::legalOnset(const QVector<Phone> &phones,
                              int start,
                              int endExclusive) {
  const int count = endExclusive - start;
  if (count <= 0) {
    return true;
  }
  if (count == 1) {
    return phones[start].symbol != "ŋ";
  }

  QStringList symbols;
  for (int i = start; i < endExclusive; ++i) {
    symbols.append(phones[i].symbol);
  }
  const QString key = symbols.join(' ');
  static const QSet<QString> legal = {
      "p l", "p ɹ", "b l", "b ɹ", "t ɹ", "d ɹ", "k l", "k ɹ",
      "ɡ l", "ɡ ɹ", "f l", "f ɹ", "θ ɹ", "ʃ ɹ", "k w", "ɡ w",
      "s p", "s t", "s k", "s f", "s m", "s n", "s l", "s w",
      "s p l", "s p ɹ", "s t ɹ", "s k ɹ", "s k w"};
  return legal.contains(key);
}

QString IpaConverter::syllabify(const QVector<Phone> &phones) {
  if (phones.isEmpty()) {
    return {};
  }

  QVector<int> nuclei;
  for (int i = 0; i < phones.size(); ++i) {
    if (phones[i].vowel) {
      nuclei.append(i);
    }
  }
  if (nuclei.isEmpty()) {
    QString raw;
    for (const Phone &phone : phones) raw += phone.symbol;
    return raw;
  }

  QVector<int> starts;
  starts.append(0);
  for (int n = 0; n + 1 < nuclei.size(); ++n) {
    const int clusterStart = nuclei[n] + 1;
    const int nextNucleus = nuclei[n + 1];
    int onsetStart = nextNucleus;

    for (int candidate = clusterStart; candidate <= nextNucleus; ++candidate) {
      if (legalOnset(phones, candidate, nextNucleus)) {
        onsetStart = candidate;
        break;
      }
    }
    starts.append(onsetStart);
  }

  QStringList syllables;
  for (int s = 0; s < starts.size(); ++s) {
    const int start = starts[s];
    const int end = (s + 1 < starts.size()) ? starts[s + 1] : phones.size();
    QString body;
    int stress = 0;
    for (int i = start; i < end; ++i) {
      body += phones[i].symbol;
      stress = std::max(stress, phones[i].stress);
    }
    if (stress == 1) {
      body.prepend(QChar(0x02C8));
    } else if (stress == 2) {
      body.prepend(QChar(0x02CC));
    }
    syllables.append(body);
  }

  return syllables.join('.');
}

bool IpaConverter::convertWithEspeak(const QString &text,
                                      const QString &voice,
                                      QString &ipa,
                                      QString &error) const {
  if (text.trimmed().isEmpty()) {
    error = "Enter text to convert.";
    return false;
  }

  QString executable = QDir(QApplication::applicationDirPath()).filePath("espeak-ng.exe");
  if (!QFileInfo::exists(executable)) {
    executable = QStandardPaths::findExecutable("espeak-ng");
  }
  if (executable.isEmpty() || !QFileInfo::exists(executable)) {
    error = "eSpeak NG is unavailable. Run 1_dependencies.bat and rebuild the application.";
    return false;
  }

  QProcess process;
  process.setProgram(executable);
  // Feed text through stdin as explicit UTF-8. Passing accented text as a
  // Windows command-line argument can be converted through the active ANSI
  // code page before eSpeak receives it. eSpeak -b 1 selects UTF-8 input.
  process.setArguments({"-q", "--ipa", "-b", "1", "-v", voice, "--stdin"});
  process.setProcessChannelMode(QProcess::SeparateChannels);
  process.start();
  if (!process.waitForStarted(3000)) {
    error = QString("Could not start eSpeak NG: %1").arg(process.errorString());
    return false;
  }
  process.write(text.toUtf8());
  process.closeWriteChannel();
  if (!process.waitForFinished(10000)) {
    process.kill();
    process.waitForFinished(1000);
    error = "IPA conversion timed out.";
    return false;
  }
  if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
    const QString stderrText = QString::fromUtf8(process.readAllStandardError()).trimmed();
    error = stderrText.isEmpty()
        ? QString("IPA conversion failed with code %1.").arg(process.exitCode())
        : QString("IPA conversion failed: %1").arg(stderrText);
    return false;
  }

  QString output = QString::fromUtf8(process.readAllStandardOutput()).trimmed();
  output.remove(QChar(0x200D));
  output.remove(QChar(0x0361));
  output.remove(QChar('_'));

  // eSpeak's Vietnamese phoneme table exposes tone phonemes as the internal
  // symbols 1-7. Convert those implementation symbols to readable IPA tone
  // letters instead of showing raw digits in Speak Training.
  if (voice.startsWith(QStringLiteral("vi"), Qt::CaseInsensitive)) {
    output.replace(QChar('1'), QString::fromUtf8("˧"));
    output.replace(QChar('7'), QString::fromUtf8("˧"));
    output.replace(QChar('2'), QString::fromUtf8("˨˩"));
    output.replace(QChar('3'), QString::fromUtf8("˨˥"));
    output.replace(QChar('4'), QString::fromUtf8("˧˩˧"));
    output.replace(QChar('5'), QString::fromUtf8("˧ˀ˥"));
    output.replace(QChar('6'), QString::fromUtf8("˧ˀ˩"));
  }

  output = output.simplified();
  if (output.isEmpty()) {
    error = "No IPA pronunciation was produced.";
    return false;
  }

  ipa = QStringLiteral("/") + output + QStringLiteral("/");
  return true;
}

bool IpaConverter::convertEnglish(const QString &text,
                                  Accent accent,
                                  QString &ipa,
                                  QString &error) {
  if (text.trimmed().isEmpty()) {
    error = "Enter English text to convert.";
    return false;
  }

  if (accent == Accent::GeneralAmerican) {
    if (!ensureAmericanLoaded(error)) return false;
  } else {
    if (!ensureBritishLoaded(error)) return false;
  }

  static const QRegularExpression tokenRe(
      R"(([A-Za-z]+(?:['’][A-Za-z]+)*)|([0-9]+(?:\.[0-9]+)?)|([,;:])|([.!?]+)|([—–-]))");

  QStringList output;
  auto match = tokenRe.globalMatch(text);
  while (match.hasNext()) {
    const QRegularExpressionMatch m = match.next();
    if (!m.captured(1).isEmpty() || !m.captured(2).isEmpty()) {
      const QString word = !m.captured(1).isEmpty() ? m.captured(1) : m.captured(2);
      bool fromLexicon = false;
      QVector<Phone> phones = accent == Accent::GeneralAmerican
          ? americanPhonesForWord(word, fromLexicon, error)
          : britishPhonesForWord(word, fromLexicon, error);
      Q_UNUSED(fromLexicon);
      if (phones.isEmpty()) {
        return false;
      }
      output.append(syllabify(phones));
    } else if (!m.captured(3).isEmpty() || !m.captured(5).isEmpty()) {
      if (!output.isEmpty() && output.back() != "|" && output.back() != "‖") {
        output.append("|");
      }
    } else if (!m.captured(4).isEmpty()) {
      if (!output.isEmpty()) {
        if (output.back() == "|") {
          output.back() = "‖";
        } else if (output.back() != "‖") {
          output.append("‖");
        }
      }
    }
  }

  if (output.isEmpty()) {
    error = "No convertible English words were found.";
    return false;
  }

  ipa = "/" + output.join(' ') + "/";
  return true;
}
