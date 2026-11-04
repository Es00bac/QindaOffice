// SPDX-License-Identifier: GPL-3.0-or-later
// What a number format says its number is (fill_series.h): a date, a time, both
// or a plain number. AutoFill reads it to know that 45292 is a day.

#include "fill_series.h"

namespace QindaOffice::Calc {

namespace {

// The letters of a format code's first section that stand for date and time
// parts, in order: d, m (month), n (minute), y, h, s. A format's quoted text,
// escapes, [colour] / [$-409] brackets (but not [h] / [mm] / [ss] elapsed
// time) and the "_x" / "*x" padding pairs say nothing.
QString dateTimeLetters(const QString &code)
{
    QString letters;
    QString raw;
    for (qsizetype i = 0; i < code.size(); ++i) {
        const QChar c = code.at(i);
        if (c == QLatin1Char(';')) {
            break; // the first section decides
        }
        if (c == QLatin1Char('"')) {
            const qsizetype end = code.indexOf(QLatin1Char('"'), i + 1);
            i = end < 0 ? code.size() : end;
            continue;
        }
        if (c == QLatin1Char('\\') || c == QLatin1Char('_') || c == QLatin1Char('*')) {
            ++i;
            continue;
        }
        if (c == QLatin1Char('[')) {
            const qsizetype end = code.indexOf(QLatin1Char(']'), i);
            const QString inside = end < 0 ? QString() : code.mid(i + 1, end - i - 1).toLower();
            if (!inside.isEmpty() && (inside.at(0) == QLatin1Char('h') || inside.at(0) == QLatin1Char('m')
                                      || inside.at(0) == QLatin1Char('s'))) {
                raw.append(inside.at(0)); // elapsed time: a time part
            }
            i = end < 0 ? code.size() : end;
            continue;
        }
        raw.append(c.toLower());
    }
    raw.remove(QStringLiteral("am/pm"));
    raw.remove(QStringLiteral("a/p"));
    // A run of m is a minute next to hours or seconds, otherwise a month.
    for (qsizetype i = 0; i < raw.size(); ++i) {
        const QChar c = raw.at(i);
        if (c != QLatin1Char('d') && c != QLatin1Char('m') && c != QLatin1Char('y') && c != QLatin1Char('h')
            && c != QLatin1Char('s')) {
            continue;
        }
        if (c == QLatin1Char('m')) {
            qsizetype end = i;
            while (end + 1 < raw.size() && raw.at(end + 1) == QLatin1Char('m')) {
                ++end;
            }
            QChar before;
            for (qsizetype k = i - 1; k >= 0; --k) {
                if (raw.at(k).isLetter()) {
                    before = raw.at(k);
                    break;
                }
            }
            QChar after;
            for (qsizetype k = end + 1; k < raw.size(); ++k) {
                if (raw.at(k).isLetter() && raw.at(k) != QLatin1Char('m')) {
                    after = raw.at(k);
                    break;
                }
            }
            const bool minute = before == QLatin1Char('h') || after == QLatin1Char('s');
            letters.append(minute ? QLatin1Char('n') : QLatin1Char('m'));
            i = end;
            continue;
        }
        letters.append(c);
    }
    return letters;
}

} // namespace

NumberKind numberKindOf(const QString &formatCode)
{
    const QString letters = dateTimeLetters(formatCode);
    const bool date = letters.contains(QLatin1Char('d')) || letters.contains(QLatin1Char('m'))
        || letters.contains(QLatin1Char('y'));
    const bool time = letters.contains(QLatin1Char('h')) || letters.contains(QLatin1Char('n'))
        || letters.contains(QLatin1Char('s'));
    if (date && time) {
        return NumberKind::DateTime;
    }
    return date ? NumberKind::Date : time ? NumberKind::Time : NumberKind::Number;
}

DateShown dateShownBy(const QString &formatCode)
{
    const QString letters = dateTimeLetters(formatCode);
    DateShown shown;
    shown.day = letters.contains(QLatin1Char('d'));
    shown.month = letters.contains(QLatin1Char('m'));
    shown.year = letters.contains(QLatin1Char('y'));
    return shown;
}

} // namespace QindaOffice::Calc
