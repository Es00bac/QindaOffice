// SPDX-License-Identifier: GPL-3.0-or-later
// From Text/CSV: the column types and the typed table (text_query.h, M108,
// D-125). The splitting and the codecs are text_query.cpp.

#include "text_query.h"

#include "functions/functions.h"

#include <QDate>
#include <QDateTime>
#include <QRegularExpression>
#include <QSet>

#include <algorithm>
#include <cmath>

namespace QindaOffice::Calc {

namespace {

struct Typed {
    ColumnKind kind = ColumnKind::Text;
    QString format;
    bool dayFirst = false;
};

const QRegularExpression &numberPattern()
{
    static const QRegularExpression p(QStringLiteral("^[+-]?(\\d+(\\.\\d*)?|\\.\\d+)([eE][+-]?\\d+)?$"));
    return p;
}

const QRegularExpression &percentPattern()
{
    static const QRegularExpression p(QStringLiteral("^[+-]?(\\d+(\\.\\d*)?|\\.\\d+)%$"));
    return p;
}

const QRegularExpression &isoDatePattern()
{
    static const QRegularExpression p(QStringLiteral("^(\\d{4})-(\\d{1,2})-(\\d{1,2})$"));
    return p;
}

const QRegularExpression &isoDateTimePattern()
{
    static const QRegularExpression p(QStringLiteral("^(\\d{4})-(\\d{1,2})-(\\d{1,2})[T ](\\d{1,2}):(\\d{2})(:(\\d{2}))?$"));
    return p;
}

const QRegularExpression &slashDatePattern()
{
    static const QRegularExpression p(QStringLiteral("^(\\d{1,2})/(\\d{1,2})/(\\d{4})$"));
    return p;
}

// A number whose text has a leading zero ("007") is an identifier.
bool hasLeadingZero(const QString &s)
{
    const QString t = s.startsWith(QLatin1Char('-')) || s.startsWith(QLatin1Char('+')) ? s.mid(1) : s;
    return t.size() > 1 && t.at(0) == QLatin1Char('0') && t.at(1).isDigit();
}

bool isBooleanText(const QString &s)
{
    return s.compare(QLatin1String("true"), Qt::CaseInsensitive) == 0 || s.compare(QLatin1String("false"), Qt::CaseInsensitive) == 0;
}

std::optional<double> dateSerial(int y, int m, int d)
{
    const QDate date(y, m, d);
    return date.isValid() ? std::optional<double>(serialFromDate(date)) : std::nullopt;
}

// Whether every non-empty field in `fields` fits `kind` (and, for the slash
// dates, whether any first part is over 12 so the day comes first).
bool allFit(const QStringList &fields, ColumnKind kind, bool *dayFirst)
{
    bool any = false;
    for (const QString &raw : fields) {
        const QString f = raw.trimmed();
        if (f.isEmpty()) {
            continue;
        }
        any = true;
        switch (kind) {
        case ColumnKind::Number:
            if (!numberPattern().match(f).hasMatch() || hasLeadingZero(f)) {
                return false;
            }
            break;
        case ColumnKind::Percent:
            if (!percentPattern().match(f).hasMatch()) {
                return false;
            }
            break;
        case ColumnKind::Boolean:
            if (!isBooleanText(f)) {
                return false;
            }
            break;
        case ColumnKind::Date: {
            if (const auto m = isoDatePattern().match(f); m.hasMatch()) {
                if (!dateSerial(m.captured(1).toInt(), m.captured(2).toInt(), m.captured(3).toInt())) {
                    return false;
                }
            } else if (const auto s = slashDatePattern().match(f); s.hasMatch()) {
                if (s.captured(1).toInt() > 12) {
                    *dayFirst = true;
                }
            } else {
                return false;
            }
            break;
        }
        case ColumnKind::DateTime:
            if (!isoDateTimePattern().match(f).hasMatch()) {
                return false;
            }
            break;
        case ColumnKind::Text:
            break;
        }
    }
    return any;
}

// A field as its column's kind; one that does not fit (a later row, past the
// rows detection looked at) stays the text it was.
Value converted(const QString &raw, const Typed &typed)
{
    const QString f = raw.trimmed();
    if (f.isEmpty()) {
        return Value();
    }
    switch (typed.kind) {
    case ColumnKind::Number:
        return numberPattern().match(f).hasMatch() && !hasLeadingZero(f) ? Value(f.toDouble()) : Value(raw);
    case ColumnKind::Percent:
        return percentPattern().match(f).hasMatch() ? Value(f.left(f.size() - 1).toDouble() / 100.0) : Value(raw);
    case ColumnKind::Boolean:
        return isBooleanText(f) ? Value(f.compare(QLatin1String("true"), Qt::CaseInsensitive) == 0) : Value(raw);
    case ColumnKind::Date: {
        if (const auto m = isoDatePattern().match(f); m.hasMatch()) {
            const std::optional<double> serial = dateSerial(m.captured(1).toInt(), m.captured(2).toInt(), m.captured(3).toInt());
            return serial ? Value(*serial) : Value(raw);
        }
        const auto s = slashDatePattern().match(f);
        if (!s.hasMatch()) {
            return Value(raw);
        }
        const int a = s.captured(1).toInt();
        const int b = s.captured(2).toInt();
        const std::optional<double> serial = typed.dayFirst ? dateSerial(s.captured(3).toInt(), b, a) : dateSerial(s.captured(3).toInt(), a, b);
        return serial ? Value(*serial) : Value(raw);
    }
    case ColumnKind::DateTime: {
        const auto m = isoDateTimePattern().match(f);
        if (!m.hasMatch()) {
            return Value(raw);
        }
        const QDateTime stamp(QDate(m.captured(1).toInt(), m.captured(2).toInt(), m.captured(3).toInt()),
                              QTime(m.captured(4).toInt(), m.captured(5).toInt(), m.captured(7).toInt()));
        if (!stamp.isValid()) {
            return Value(raw);
        }
        return Value(serialFromDate(stamp.date()) + (stamp.time().msecsSinceStartOfDay() / 86400000.0));
    }
    case ColumnKind::Text:
        break;
    }
    return Value(raw);
}

} // namespace

TextTable typeTable(const QList<QStringList> &rows, const TextFormat &format, const QStringList &fieldTypes)
{
    TextTable table;
    if (rows.isEmpty()) {
        return table;
    }
    const qsizetype width = rows.first().size();
    const qsizetype dataFrom = format.header ? 1 : 0;
    // Names: the header row, "Column<N>" for an empty one, a number after a repeat.
    QSet<QString> used;
    for (qsizetype c = 0; c < width; ++c) {
        QString name = format.header ? rows.first().at(c).trimmed() : QString();
        if (name.isEmpty()) {
            name = QStringLiteral("Column%1").arg(c + 1);
        }
        QString unique = name;
        for (int n = 2; used.contains(unique.toLower()); ++n) {
            unique = QStringLiteral("%1%2").arg(name).arg(n);
        }
        used.insert(unique.toLower());
        TextColumn column;
        column.name = unique;
        const QString declared = c < fieldTypes.size() ? fieldTypes.at(c) : QString();
        column.skip = declared == QLatin1String("skip");
        table.columns.append(column);
    }
    // Detection over the first 200 rows, or all of them.
    const qsizetype limit = format.detection == 2 ? rows.size() : std::min<qsizetype>(rows.size(), dataFrom + 200);
    QList<Typed> types(width);
    for (qsizetype c = 0; c < width; ++c) {
        const QString declared = c < fieldTypes.size() ? fieldTypes.at(c) : QString();
        if (format.detection == 0 || declared == QLatin1String("text") || table.columns.at(c).skip) {
            continue;
        }
        QStringList sample;
        for (qsizetype r = dataFrom; r < limit; ++r) {
            sample.append(rows.at(r).at(c));
        }
        bool dayFirst = false;
        Typed typed;
        if (allFit(sample, ColumnKind::Boolean, &dayFirst)) {
            typed.kind = ColumnKind::Boolean;
        } else if (allFit(sample, ColumnKind::Number, &dayFirst)) {
            typed.kind = ColumnKind::Number;
        } else if (allFit(sample, ColumnKind::Percent, &dayFirst)) {
            typed.kind = ColumnKind::Percent;
            typed.format = QStringLiteral("0%");
        } else if (allFit(sample, ColumnKind::DateTime, &dayFirst)) {
            typed.kind = ColumnKind::DateTime;
            typed.format = QStringLiteral("yyyy-mm-dd hh:mm:ss");
        } else if (allFit(sample, ColumnKind::Date, &dayFirst)) {
            typed.kind = ColumnKind::Date;
            typed.dayFirst = dayFirst;
            bool iso = false;
            for (const QString &s : std::as_const(sample)) {
                iso = iso || isoDatePattern().match(s.trimmed()).hasMatch();
            }
            typed.format = iso ? QStringLiteral("yyyy-mm-dd") : dayFirst ? QStringLiteral("dd/mm/yyyy") : QStringLiteral("m/d/yyyy");
        }
        types[c] = typed;
        table.columns[c].kind = typed.kind;
        table.columns[c].formatCode = typed.format;
    }
    for (qsizetype r = dataFrom; r < rows.size(); ++r) {
        QList<Value> row;
        row.reserve(width);
        for (qsizetype c = 0; c < width; ++c) {
            row.append(converted(rows.at(r).at(c), types.at(c)));
        }
        table.rows.append(row);
    }
    return table;
}

} // namespace QindaOffice::Calc
