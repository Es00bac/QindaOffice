// SPDX-License-Identifier: GPL-3.0-or-later
// From Text/CSV: decoding, delimiter detection, splitting and typing
// (text_query.h, M108, D-125).

#include "text_query.h"

#include "functions/functions.h"

#include <QDate>
#include <QDateTime>
#include <QRegularExpression>
#include <QSet>
#include <QStringDecoder>

#include <algorithm>
#include <cmath>

namespace QindaOffice::Calc {

QList<FileOrigin> fileOrigins()
{
    return {{65001, QStringLiteral("65001: Unicode (UTF-8)")},
            {1200, QStringLiteral("1200: Unicode (UTF-16 little-endian)")},
            {1201, QStringLiteral("1201: Unicode (UTF-16 big-endian)")},
            {1252, QStringLiteral("1252: Western European (Windows)")},
            {28591, QStringLiteral("28591: Western European (ISO 8859-1)")},
            {28605, QStringLiteral("28605: Latin 9 (ISO 8859-15)")},
            {1250, QStringLiteral("1250: Central European (Windows)")},
            {28592, QStringLiteral("28592: Central European (ISO 8859-2)")},
            {1251, QStringLiteral("1251: Cyrillic (Windows)")},
            {20866, QStringLiteral("20866: Cyrillic (KOI8-R)")},
            {1253, QStringLiteral("1253: Greek (Windows)")},
            {1254, QStringLiteral("1254: Turkish (Windows)")},
            {1255, QStringLiteral("1255: Hebrew (Windows)")},
            {1256, QStringLiteral("1256: Arabic (Windows)")},
            {1257, QStringLiteral("1257: Baltic (Windows)")},
            {932, QStringLiteral("932: Japanese (Shift-JIS)")},
            {936, QStringLiteral("936: Chinese Simplified (GB2312)")},
            {949, QStringLiteral("949: Korean")},
            {950, QStringLiteral("950: Chinese Traditional (Big5)")},
            {437, QStringLiteral("437: OEM United States")},
            {850, QStringLiteral("850: Western European (DOS)")},
            {10000, QStringLiteral("10000: Western European (Mac)")}};
}

namespace {

const char *encodingName(int codePage)
{
    switch (codePage) {
    case 65001: return "UTF-8";
    case 1200: return "UTF-16LE";
    case 1201: return "UTF-16BE";
    case 1250: return "windows-1250";
    case 1251: return "windows-1251";
    case 1252: return "windows-1252";
    case 1253: return "windows-1253";
    case 1254: return "windows-1254";
    case 1255: return "windows-1255";
    case 1256: return "windows-1256";
    case 1257: return "windows-1257";
    case 28591: return "ISO-8859-1";
    case 28592: return "ISO-8859-2";
    case 28605: return "ISO-8859-15";
    case 20866: return "KOI8-R";
    case 932: return "Shift_JIS";
    case 936: return "GB2312";
    case 949: return "EUC-KR";
    case 950: return "Big5";
    case 437: return "IBM437";
    case 850: return "IBM850";
    case 10000: return "macintosh";
    default: return nullptr;
    }
}

bool startsWith(const QByteArray &bytes, std::initializer_list<unsigned char> prefix)
{
    if (bytes.size() < qsizetype(prefix.size())) {
        return false;
    }
    qsizetype i = 0;
    for (const unsigned char b : prefix) {
        if (static_cast<unsigned char>(bytes.at(i++)) != b) {
            return false;
        }
    }
    return true;
}

} // namespace

int detectCodePage(const QByteArray &bytes)
{
    if (startsWith(bytes, {0xEF, 0xBB, 0xBF})) {
        return 65001;
    }
    if (startsWith(bytes, {0xFF, 0xFE})) {
        return 1200;
    }
    if (startsWith(bytes, {0xFE, 0xFF})) {
        return 1201;
    }
    QStringDecoder utf8(QStringConverter::Utf8, QStringConverter::Flag::Stateless);
    const QString decoded = utf8.decode(bytes); // the conversion happens here, and counts invalid bytes
    Q_UNUSED(decoded)
    return utf8.hasError() ? 1252 : 65001;
}

QString decodeText(const QByteArray &bytes, int codePage)
{
    QByteArray body = bytes;
    if (codePage == 65001 && startsWith(bytes, {0xEF, 0xBB, 0xBF})) {
        body = bytes.mid(3);
    } else if ((codePage == 1200 && startsWith(bytes, {0xFF, 0xFE})) || (codePage == 1201 && startsWith(bytes, {0xFE, 0xFF}))) {
        body = bytes.mid(2);
    }
    if (const char *name = encodingName(codePage)) {
        QStringDecoder decoder(name);
        if (decoder.isValid()) {
            return decoder.decode(body);
        }
    }
    return QString::fromLatin1(body);
}

// ---- splitting ----

QList<QStringList> splitDelimited(const QString &text, const TextFormat &format, int maxRows)
{
    QSet<QChar> delimiters;
    if (format.tab) {
        delimiters.insert(QLatin1Char('\t'));
    }
    if (format.semicolon) {
        delimiters.insert(QLatin1Char(';'));
    }
    if (format.comma) {
        delimiters.insert(QLatin1Char(','));
    }
    if (format.space) {
        delimiters.insert(QLatin1Char(' '));
    }
    if (!format.other.isEmpty()) {
        delimiters.insert(format.other.at(0));
    }
    const QChar quote = format.qualifier.isEmpty() ? QChar() : format.qualifier.at(0);
    const bool quoting = !quote.isNull();
    const int skip = std::max(0, format.firstRow - 1);
    const int wanted = maxRows < 0 ? -1 : maxRows + skip;

    QList<QStringList> rows;
    QStringList row;
    QString field;
    bool inQuotes = false;
    bool quoted = false; // the field started with the qualifier
    const auto endField = [&] {
        row.append(field);
        field.clear();
        quoted = false;
    };
    const auto endRow = [&] {
        endField();
        rows.append(row);
        row.clear();
    };
    const qsizetype n = text.size();
    for (qsizetype i = 0; i < n && (wanted < 0 || rows.size() < wanted); ++i) {
        const QChar c = text.at(i);
        if (inQuotes) {
            if (c == quote) {
                if (i + 1 < n && text.at(i + 1) == quote) {
                    field.append(quote);
                    ++i;
                } else {
                    inQuotes = false;
                }
            } else {
                field.append(c);
            }
        } else if (quoting && c == quote && field.isEmpty() && !quoted) {
            inQuotes = true;
            quoted = true;
        } else if (delimiters.contains(c)) {
            endField();
            if (format.consecutive) {
                while (i + 1 < n && delimiters.contains(text.at(i + 1))) {
                    ++i;
                }
            }
        } else if (c == QLatin1Char('\n') || c == QLatin1Char('\r')) {
            if (c == QLatin1Char('\r') && i + 1 < n && text.at(i + 1) == QLatin1Char('\n')) {
                ++i;
            }
            endRow();
        } else {
            field.append(c);
        }
    }
    if ((wanted < 0 || rows.size() < wanted) && (!field.isEmpty() || !row.isEmpty() || quoted)) {
        endRow();
    }
    // Drop what is above "start import at row", pad to the widest row, trim empty rows at the end.
    rows = rows.mid(std::min<qsizetype>(skip, rows.size()));
    qsizetype width = 0;
    for (const QStringList &r : std::as_const(rows)) {
        width = std::max(width, r.size());
    }
    width = std::min<qsizetype>(width, 16384);
    for (QStringList &r : rows) {
        while (r.size() < width) {
            r.append(QString());
        }
        while (r.size() > width) {
            r.removeLast();
        }
    }
    const auto blank = [](const QStringList &r) {
        return std::all_of(r.cbegin(), r.cend(), [](const QString &f) { return f.isEmpty(); });
    };
    while (!rows.isEmpty() && blank(rows.last())) {
        rows.removeLast();
    }
    return rows;
}

TextFormat detectTextFormat(const QString &text, int codePage)
{
    TextFormat format;
    format.codePage = codePage;
    struct Candidate {
        QChar ch;
        int rank; // preference on a tie
    };
    const QList<Candidate> candidates{{QLatin1Char(','), 5}, {QLatin1Char(';'), 4}, {QLatin1Char('\t'), 3}, {QLatin1Char('|'), 2}, {QLatin1Char(' '), 1}};
    // The first 20 non-empty lines: how many fields each candidate makes outside the qualifier.
    QStringList lines;
    {
        bool inQuotes = false;
        QString line;
        for (const QChar c : text) {
            if (c == QLatin1Char('"')) {
                inQuotes = !inQuotes;
            }
            if (!inQuotes && (c == QLatin1Char('\n') || c == QLatin1Char('\r'))) {
                if (!line.isEmpty()) {
                    lines.append(line);
                    line.clear();
                }
                if (lines.size() >= 20) {
                    break;
                }
            } else {
                line.append(c);
            }
        }
        if (!line.isEmpty() && lines.size() < 20) {
            lines.append(line);
        }
    }
    QChar best = QLatin1Char(',');
    double bestScore = 0.0;
    for (const Candidate &candidate : candidates) {
        QList<int> counts;
        for (const QString &line : std::as_const(lines)) {
            int count = 0;
            bool inQuotes = false;
            for (const QChar c : line) {
                if (c == QLatin1Char('"')) {
                    inQuotes = !inQuotes;
                } else if (!inQuotes && c == candidate.ch) {
                    ++count;
                }
            }
            counts.append(count);
        }
        // A delimiter is on every line, the same number of times when it can be.
        if (counts.isEmpty() || *std::min_element(counts.cbegin(), counts.cend()) == 0) {
            continue;
        }
        const bool consistent = std::all_of(counts.cbegin(), counts.cend(), [&](int c) { return c == counts.first(); });
        const double score = (consistent ? 100.0 : 10.0) + candidate.rank;
        if (score > bestScore) {
            bestScore = score;
            best = candidate.ch;
        }
    }
    format.comma = best == QLatin1Char(',');
    format.semicolon = best == QLatin1Char(';');
    format.tab = best == QLatin1Char('\t');
    format.space = best == QLatin1Char(' ');
    if (best == QLatin1Char('|')) {
        format.other = QStringLiteral("|");
    }
    // A header: the first row has no numbers where the rows below do.
    const QList<QStringList> rows = splitDelimited(text, format, 3);
    static const QRegularExpression number(QStringLiteral("^[+-]?(\\d+([.,]\\d*)?|[.,]\\d+)%?$"));
    format.header = true;
    if (rows.size() >= 2) {
        const bool firstHasNumbers = std::any_of(rows.first().cbegin(), rows.first().cend(),
                                                 [&](const QString &f) { return number.match(f.trimmed()).hasMatch(); });
        bool belowHasNumbers = false;
        for (qsizetype r = 1; r < rows.size(); ++r) {
            belowHasNumbers = belowHasNumbers || std::any_of(rows.at(r).cbegin(), rows.at(r).cend(),
                                                              [&](const QString &f) { return number.match(f.trimmed()).hasMatch(); });
        }
        format.header = !firstHasNumbers || !belowHasNumbers;
    }
    return format;
}

} // namespace QindaOffice::Calc
