// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_autocorrect.h"
#include "calc_proof_text.h"
#include "calc_proof_addresses.h"
#include <algorithm>
namespace QindaOffice::Apps::QindaCalc {
namespace {
bool wordCharacter(QChar ch)
{
    const auto category = ch.category();
    return ch.isLetterOrNumber() || category == QChar::Mark_NonSpacing || category == QChar::Mark_SpacingCombining
        || category == QChar::Mark_Enclosing || ch == QLatin1Char('_');
}
QString matchCase(QString replacement, const QString &word)
{
    if (word == word.toUpper() && word != word.toLower()) return replacement.toUpper();
    if (!word.isEmpty() && word.front().isUpper() && word.mid(1) == word.mid(1).toLower() && !replacement.isEmpty())
        replacement[0] = replacement.front().toUpper();
    return replacement;
}
QString replaceTokens(const QString &input, const QMap<QString, QString> &replacements)
{
    auto keys = replacements.keys();
    std::sort(keys.begin(), keys.end(), [](const QString &a, const QString &b) { return a.size() > b.size(); });
    const auto addresses = proofAddressSpans(input);
    qsizetype addressIndex = 0;
    QString result;
    for (qsizetype at = 0; at < input.size();) {
        while (addressIndex < addresses.size() && addresses.at(addressIndex).start + addresses.at(addressIndex).length <= at) ++addressIndex;
        if (addressIndex < addresses.size() && addresses.at(addressIndex).start == at) {
            result += input.mid(at, addresses.at(addressIndex).length);
            at += addresses.at(addressIndex).length;
            continue;
        }
        bool replaced = false;
        if (at == 0 || !wordCharacter(input.at(at - 1))) for (const auto &key : keys) {
            if (key.isEmpty() || at + key.size() > input.size()) continue;
            if (addressIndex < addresses.size() && at + key.size() > addresses.at(addressIndex).start) continue;
            if (at + key.size() < input.size() && wordCharacter(input.at(at + key.size()))) continue;
            const auto token = input.mid(at, key.size());
            if (token.compare(key, Qt::CaseInsensitive) != 0) continue;
            auto value = replacements.value(key);
            // Explicit mixed-case replacement keys (names, units) are exact;
            // ordinary lowercase dictionary entries preserve typed case.
            if (key == key.toLower()) value = matchCase(value, token);
            else if (token != key) continue;
            result += value; at += key.size(); replaced = true; break;
        }
        if (!replaced) result += input.at(at++);
        if (result.size() > 32767) return input;
    }
    return result;
}
bool sentenceStart(const QString &text, qsizetype at, const QStringList &exceptions)
{
    auto end = at;
    while (end > 0 && (text.at(end - 1).isSpace() || text.at(end - 1) == QLatin1Char('"') || text.at(end - 1) == QChar(0x201c))) --end;
    if (end == 0) return true;
    const auto mark = text.at(end - 1);
    if (mark != QLatin1Char('.') && mark != QLatin1Char('?') && mark != QLatin1Char('!')) return false;
    if (end == at) return false; // a period inside an address or number
    if (mark == QLatin1Char('.')) {
        auto start = end - 1;
        while (start > 0 && (text.at(start - 1).isLetter() || text.at(start - 1) == QLatin1Char('.'))) --start;
        if (exceptions.contains(text.mid(start, end - start), Qt::CaseInsensitive)) return false;
    }
    return true;
}
}
QString correctText(const QString &input, const AutoCorrectSettings &settings, const QLocale &locale)
{
    QString text = settings.replaceText ? replaceTokens(input, settings.replacements) : input;
    if (!settings.twoInitialCapitals && !settings.sentenceCapitals && !settings.dayCapitals && !settings.accidentalCapsLock) return text;
    const auto words = proofWords(text, false);
    for (auto it = words.crbegin(); it != words.crend(); ++it) {
        QString word = text.mid(it->start, it->length);
        if (word.isEmpty()) continue;
        if (settings.capitalizationExceptions.contains(word, Qt::CaseInsensitive)) continue;
        if (settings.accidentalCapsLock && word.size() > 1 && word.front().isLower()
            && word.mid(1) == word.mid(1).toUpper() && word.mid(1) != word.mid(1).toLower()) {
            word = word.toLower(); word[0] = word.front().toUpper();
        } else if (settings.twoInitialCapitals && word.size() > 2 && word.at(0).isUpper() && word.at(1).isUpper() && word.at(2).isLower())
            word[1] = word.at(1).toLower();
        if (settings.dayCapitals) for (int day = 1; day <= 7; ++day) {
            const auto name = locale.dayName(day, QLocale::LongFormat);
            if (word.compare(name, Qt::CaseInsensitive) == 0) { word = name; break; }
        }
        if (settings.sentenceCapitals && sentenceStart(text, it->start, settings.sentenceExceptions)) word[0] = word.front().toUpper();
        text.replace(it->start, it->length, word);
    }
    return text.size() > 32767 ? input : text;
}
QString autoCorrectInput(const QString &input, const AutoCorrectSettings &settings, const QLocale &locale)
{
    if (input.startsWith(QLatin1Char('=')) || input.startsWith(QLatin1String("{="))) {
        QString result;
        for (qsizetype at = 0; at < input.size();) {
            if (input.at(at) == QLatin1Char('\'')) {
                // Single quotes delimit sheet/workbook identifiers, whose
                // spelling must remain exact even when it contains a quote.
                const auto start = at++;
                while (at < input.size()) {
                    if (input.at(at++) != QLatin1Char('\'')) continue;
                    if (at < input.size() && input.at(at) == QLatin1Char('\'')) { ++at; continue; }
                    break;
                }
                result += input.mid(start, at - start);
                continue;
            }
            if (input.at(at) != QLatin1Char('"')) { result += input.at(at++); continue; }
            const auto start = at++;
            QString literal;
            bool closed = false;
            while (at < input.size()) {
                const auto ch = input.at(at++);
                if (ch != QLatin1Char('"')) { literal += ch; continue; }
                if (at < input.size() && input.at(at) == QLatin1Char('"')) { literal += ch; ++at; continue; }
                closed = true;
                break;
            }
            if (!closed) { result += input.mid(start); break; }
            auto corrected = correctText(literal, settings, locale);
            corrected.replace(QStringLiteral("\""), QStringLiteral("\"\""));
            result += QLatin1Char('"') + corrected + QLatin1Char('"');
        }
        return result.size() <= 32767 ? result : input;
    }
    if (input.startsWith(QLatin1Char('\''))) {
        const auto corrected = QLatin1Char('\'') + correctText(input.mid(1), settings, locale);
        return corrected.size() <= 32767 ? corrected : input;
    }
    return correctText(input, settings, locale);
}

}
