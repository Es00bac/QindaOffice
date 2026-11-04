// SPDX-License-Identifier: GPL-3.0-or-later
// Syntax colouring for the Visual Basic editor (vba_lexer.h): keywords,
// strings, comments (' and Rem) and numbers over the raw module text.

#include "vba_lexer.h"

namespace QindaOffice::Vba {

QList<Highlight> highlightModule(const QString &text)
{
    QList<Highlight> out;
    const qsizetype n = text.size();
    qsizetype i = 0;
    bool lineStart = true;
    while (i < n) {
        const QChar c = text.at(i);
        if (c == QLatin1Char('\n')) {
            lineStart = true;
            ++i;
            continue;
        }
        if (c.isSpace()) {
            ++i;
            continue;
        }
        if (c == QLatin1Char('\'')) {
            const qsizetype end = text.indexOf(QLatin1Char('\n'), i);
            const qsizetype stop = end < 0 ? n : end;
            out.append({int(i), int(stop - i), QStringLiteral("comment")});
            i = stop;
            continue;
        }
        if (c == QLatin1Char('"')) {
            qsizetype j = i + 1;
            while (j < n && text.at(j) != QLatin1Char('\n')) {
                if (text.at(j) == QLatin1Char('"')) {
                    if (j + 1 < n && text.at(j + 1) == QLatin1Char('"')) {
                        j += 2;
                        continue;
                    }
                    ++j;
                    break;
                }
                ++j;
            }
            out.append({int(i), int(j - i), QStringLiteral("string")});
            i = j;
            lineStart = false;
            continue;
        }
        if (c.isDigit()) {
            qsizetype j = i;
            while (j < n && (text.at(j).isLetterOrNumber() || text.at(j) == QLatin1Char('.'))) ++j;
            out.append({int(i), int(j - i), QStringLiteral("number")});
            i = j;
            lineStart = false;
            continue;
        }
        if (c.isLetter() || c == QLatin1Char('_')) {
            qsizetype j = i;
            while (j < n && (text.at(j).isLetterOrNumber() || text.at(j) == QLatin1Char('_'))) ++j;
            const QString word = text.mid(i, j - i).toUpper();
            const bool member = i > 0 && text.at(i - 1) == QLatin1Char('.');
            if (word == QLatin1String("REM") && lineStart) {
                const qsizetype end = text.indexOf(QLatin1Char('\n'), i);
                const qsizetype stop = end < 0 ? n : end;
                out.append({int(i), int(stop - i), QStringLiteral("comment")});
                i = stop;
                continue;
            }
            if (!member && (isKeyword(word) || word == QLatin1String("STRING") || word == QLatin1String("LONG")
                            || word == QLatin1String("INTEGER") || word == QLatin1String("DOUBLE") || word == QLatin1String("BOOLEAN")
                            || word == QLatin1String("VARIANT") || word == QLatin1String("OBJECT") || word == QLatin1String("DATE")
                            || word == QLatin1String("SINGLE") || word == QLatin1String("CURRENCY") || word == QLatin1String("BYTE")
                            || word == QLatin1String("EXPLICIT") || word == QLatin1String("ERROR") || word == QLatin1String("GOTO")
                            || word == QLatin1String("LONGLONG") || word == QLatin1String("ATTRIBUTE"))) {
                out.append({int(i), int(j - i), QStringLiteral("keyword")});
            }
            i = j;
            lineStart = false;
            continue;
        }
        lineStart = false;
        ++i;
    }
    return out;
}

} // namespace QindaOffice::Vba
