// SPDX-License-Identifier: GPL-3.0-or-later
#include "sheet_qualifier.h"

#include <algorithm>

namespace QindaOffice::Calc {

namespace {

bool allDigits(const QString &text)
{
    return !text.isEmpty() && std::all_of(text.begin(), text.end(), [](QChar c) { return c.isDigit(); });
}

// What can stand between the brackets: a file's number ([1], how a file
// spells it) or a workbook file name ([Book2.xlsx], on screen). A name
// without an extension is left alone — it is a sheet called '[Draft] Sales'
// long before it is a workbook.
bool looksLikeBook(const QString &inside)
{
    return allDigits(inside) || inside.contains(QLatin1Char('.'));
}

bool bookNeedsQuotes(const QString &book)
{
    if (allDigits(book)) {
        return false;
    }
    return !std::all_of(book.begin(), book.end(), [](QChar c) {
        return c.isLetterOrNumber() || c == QLatin1Char('.') || c == QLatin1Char('_');
    });
}

} // namespace

std::optional<SheetQualifier> splitSheetQualifier(const QString &text)
{
    SheetQualifier q;
    QString rest = text;
    const qsizetype close = text.lastIndexOf(QLatin1Char(']'));
    if (close >= 0) {
        const qsizetype open = text.lastIndexOf(QLatin1Char('['), close);
        const QString path = open > 0 ? text.left(open) : QString();
        const QString inside = open >= 0 ? text.mid(open + 1, close - open - 1) : QString();
        const bool directory = path.isEmpty() || path.endsWith(QLatin1Char('/')) || path.endsWith(QLatin1Char('\\'));
        if (open >= 0 && directory && looksLikeBook(inside)) {
            q.path = path;
            q.book = inside;
            rest = text.mid(close + 1);
        }
    }
    const qsizetype colon = rest.indexOf(QLatin1Char(':'));
    if (colon < 0) {
        q.first = rest;
    } else {
        if (rest.indexOf(QLatin1Char(':'), colon + 1) >= 0) {
            return std::nullopt; // Sheet1:Sheet2:Sheet3 is no span
        }
        q.first = rest.left(colon);
        q.last = rest.mid(colon + 1);
        if (q.first.isEmpty() || q.last.isEmpty()) {
            return std::nullopt;
        }
    }
    if (q.first.isEmpty() && q.book.isEmpty()) {
        return std::nullopt;
    }
    return q;
}

void applySheetQualifier(RangeRef *ref, const SheetQualifier &q)
{
    ref->sheet = q.first;
    ref->sheetEnd = q.last.compare(q.first, Qt::CaseInsensitive) == 0 ? QString() : q.last;
    ref->book = 0;
    ref->bookFile.clear();
    if (q.external()) {
        if (allDigits(q.book)) {
            ref->book = q.book.toInt(); // [0] is this workbook
        } else {
            ref->bookFile = q.path + q.book;
        }
    }
}

QString sheetQualifierText(const SheetQualifier &q)
{
    QString names = q.first;
    if (!q.last.isEmpty()) {
        names += QLatin1Char(':') + q.last;
    }
    bool quote = (!q.first.isEmpty() && sheetNameNeedsQuotes(q.first))
        || (!q.last.isEmpty() && sheetNameNeedsQuotes(q.last));
    QString text = names;
    if (q.external()) {
        text = q.path + QLatin1Char('[') + q.book + QLatin1Char(']') + names;
        quote = quote || !q.path.isEmpty() || bookNeedsQuotes(q.book);
    }
    return quote ? QLatin1Char('\'') + text.replace(QLatin1Char('\''), QStringLiteral("''")) + QLatin1Char('\'') : text;
}

SheetQualifier qualifierOf(const RangeRef &ref)
{
    SheetQualifier q;
    q.first = unquotedSheetName(ref.sheet);
    q.last = unquotedSheetName(ref.sheetEnd);
    if (ref.book > 0) {
        q.book = QString::number(ref.book);
    } else if (!ref.bookFile.isEmpty()) {
        const qsizetype slash = std::max(ref.bookFile.lastIndexOf(QLatin1Char('/')), ref.bookFile.lastIndexOf(QLatin1Char('\\')));
        q.path = ref.bookFile.left(slash + 1);
        q.book = ref.bookFile.mid(slash + 1);
    }
    return q;
}

QString sheetQualifierText(const RangeRef &ref)
{
    return sheetQualifierText(qualifierOf(ref));
}

QString externalNameText(const SheetQualifier &qualifier, const QString &name)
{
    return sheetQualifierText(qualifier) + QLatin1Char('!') + name;
}

std::optional<ExternalNameParts> splitExternalName(const QString &text)
{
    QString head;
    qsizetype bang = -1;
    if (text.startsWith(QLatin1Char('\''))) {
        QString unquoted;
        qsizetype i = 1;
        while (i < text.size()) {
            if (text.at(i) == QLatin1Char('\'')) {
                if (i + 1 < text.size() && text.at(i + 1) == QLatin1Char('\'')) {
                    unquoted += QLatin1Char('\'');
                    i += 2;
                    continue;
                }
                break;
            }
            unquoted += text.at(i++);
        }
        if (i + 1 >= text.size() || text.at(i + 1) != QLatin1Char('!')) {
            return std::nullopt;
        }
        head = unquoted;
        bang = i + 1;
    } else {
        bang = text.indexOf(QLatin1Char('!'));
        if (bang <= 0) {
            return std::nullopt;
        }
        head = text.left(bang);
    }
    const std::optional<SheetQualifier> q = splitSheetQualifier(head);
    if (!q || !q->external() || bang + 1 >= text.size()) {
        return std::nullopt;
    }
    return ExternalNameParts{*q, text.mid(bang + 1)};
}

} // namespace QindaOffice::Calc
