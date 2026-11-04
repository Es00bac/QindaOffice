// SPDX-License-Identifier: GPL-3.0-or-later
#include "fill_series.h"

#include "fill_math.h"
#include "functions/functions.h"

#include <QDate>
#include <QRegularExpression>

#include <algorithm>
#include <cmath>

namespace QindaOffice::Calc {

using namespace FillMath;

namespace {

// ---- the source's shape --------------------------------------------------------

struct Shape {
    enum class Kind { Plain, Numbers, Dates, Times, DateTimes, List, TextNumber };
    Kind kind = Kind::Plain;
    QList<double> numbers;     // Numbers, Dates, Times, DateTimes
    qint32 list = -1;          // List
    QList<qint32> indices;
    QString prefix;            // TextNumber
    QString suffix;
    QList<qint64> counts;
    int pad = 0;               // zero padding width (0: none)
    bool ordinal = false;
    QString sample;            // the last source text: its capitals are kept
    QString formatCode;        // the first source's format
};

QString ordinalSuffix(qint64 n)
{
    const qint64 last = std::llabs(n) % 100;
    if (last >= 11 && last <= 13) {
        return QStringLiteral("th");
    }
    switch (last % 10) {
    case 1:
        return QStringLiteral("st");
    case 2:
        return QStringLiteral("nd");
    case 3:
        return QStringLiteral("rd");
    default:
        return QStringLiteral("th");
    }
}

struct Split {
    QString prefix;
    QString digits;
    QString suffix;
    bool ok = false;
};

// "Item 12" → "Item ", "12", ""; the last run of digits is the number.
Split splitText(const QString &text)
{
    static const QRegularExpression pattern(QStringLiteral("^(.*?)(\\d+)(\\D*)$"),
                                            QRegularExpression::DotMatchesEverythingOption);
    const QRegularExpressionMatch match = pattern.match(text);
    Split out;
    if (match.hasMatch() && match.captured(2).size() <= 15) {
        out.prefix = match.captured(1);
        out.digits = match.captured(2);
        out.suffix = match.captured(3);
        out.ok = true;
    }
    return out;
}

Shape classify(const QList<FillSource> &line, const CustomLists &lists)
{
    Shape shape;
    if (line.isEmpty()) {
        return shape;
    }
    shape.formatCode = line.first().formatCode;
    bool allNumbers = true;
    bool allText = true;
    for (const FillSource &item : line) {
        allNumbers = allNumbers && isNumber(item.value);
        allText = allText && isText(item.value) && !toText(item.value).isEmpty();
    }
    if (allNumbers) {
        NumberKind kind = line.first().kind;
        for (const FillSource &item : line) {
            if (item.kind != kind) {
                kind = NumberKind::Number;
            }
            shape.numbers.append(std::get<double>(item.value));
        }
        shape.kind = kind == NumberKind::Date       ? Shape::Kind::Dates
            : kind == NumberKind::Time              ? Shape::Kind::Times
            : kind == NumberKind::DateTime          ? Shape::Kind::DateTimes
                                                    : Shape::Kind::Numbers;
        return shape;
    }
    if (!allText) {
        return shape;
    }
    shape.sample = toText(line.last().value);
    // A list: every cell in the one list.
    const CustomLists::Hit first = lists.find(toText(line.first().value));
    if (first.valid()) {
        bool same = true;
        QList<qint32> indices;
        for (const FillSource &item : line) {
            const CustomLists::Hit hit = lists.find(toText(item.value));
            same = same && hit.valid() && hit.list == first.list;
            indices.append(hit.index);
        }
        if (same) {
            shape.kind = Shape::Kind::List;
            shape.list = first.list;
            shape.indices = indices;
            return shape;
        }
    }
    // Text with a number in it: every cell the same words around a number.
    const Split head = splitText(toText(line.first().value));
    if (!head.ok) {
        return shape;
    }
    QList<qint64> counts;
    for (const FillSource &item : line) {
        const Split split = splitText(toText(item.value));
        if (!split.ok || split.prefix != head.prefix
            || (split.suffix != head.suffix && split.suffix.compare(head.suffix, Qt::CaseInsensitive) != 0)) {
            return shape;
        }
        counts.append(split.digits.toLongLong());
    }
    shape.kind = Shape::Kind::TextNumber;
    shape.prefix = head.prefix;
    shape.suffix = head.suffix;
    shape.counts = counts;
    shape.pad = head.digits.size() > 1 && head.digits.startsWith(QLatin1Char('0')) ? int(head.digits.size()) : 0;
    shape.ordinal = !head.suffix.isEmpty()
        && head.suffix.compare(ordinalSuffix(counts.first()), Qt::CaseInsensitive) == 0;
    return shape;
}

// ---- generators ----------------------------------------------------------------

QList<Value> copyLine(const QList<FillSource> &line, qint32 count)
{
    QList<Value> out;
    for (qint32 i = 0; i < count; ++i) {
        out.append(line.at(i % line.size()).value);
    }
    return out;
}

QList<Value> dateLine(const Shape &shape, qint32 count, bool forward, FillKind kind)
{
    const double last = shape.numbers.last();
    QList<Value> out;
    FillKind unit = FillKind::Days;
    qint64 step = forward ? 1 : -1;
    const qsizetype n = shape.numbers.size();
    // The natural unit of the source.
    if (n >= 2) {
        std::optional<int> months;
        bool even = true;
        for (qsizetype i = 1; i < n && even; ++i) {
            const std::optional<int> gap = wholeMonthsBetween(shape.numbers.at(i - 1), shape.numbers.at(i));
            even = gap.has_value() && gap != 0 && (!months.has_value() || *gap == *months);
            if (even) {
                months = gap;
            }
        }
        if (even && months.has_value()) {
            unit = FillKind::Months;
            step = *months;
        } else {
            step = qint64(std::llround(fitLine(shape.numbers).slope));
        }
    } else {
        const DateShown shown = dateShownBy(shape.formatCode);
        if (shown.month && !shown.day) {
            unit = FillKind::Months;
        } else if (shown.year && !shown.day && !shown.month) {
            unit = FillKind::Years;
        }
    }
    if (kind == FillKind::Days || kind == FillKind::Weekdays || kind == FillKind::Months || kind == FillKind::Years) {
        // A chosen unit counts in steps of the natural one when it is the same, else one.
        if (kind != unit) {
            step = forward ? 1 : -1;
        }
        unit = kind;
    }
    if (step == 0) {
        step = forward ? 1 : -1;
    }
    for (qint32 i = 1; i <= count; ++i) {
        out.append(numberValue(dateAdvance(last, unit, step * i)));
    }
    return out;
}

QList<Value> timeLine(const Shape &shape, qint32 count, bool forward)
{
    if (shape.numbers.size() == 1) {
        return numberTrend(shape.numbers, count, false, (forward ? 1.0 : -1.0) / 24.0);
    }
    return numberTrend(shape.numbers, count, false, 0);
}

QString formatCount(const Shape &shape, qint64 count)
{
    QString digits = QString::number(std::llabs(count));
    if (shape.pad > digits.size()) {
        digits = QString(shape.pad - digits.size(), QLatin1Char('0')) + digits;
    }
    const QString sign = count < 0 ? QStringLiteral("-") : QString();
    QString suffix = shape.suffix;
    if (shape.ordinal) {
        suffix = matchCase(ordinalSuffix(count), shape.suffix);
    }
    return shape.prefix + sign + digits + suffix;
}

QList<Value> textNumberLine(const Shape &shape, qint32 count, bool forward)
{
    QList<double> counts;
    for (const qint64 c : shape.counts) {
        counts.append(double(c));
    }
    const QList<Value> numbers = numberTrend(counts, count, false, forward ? 1.0 : -1.0);
    QList<Value> out;
    for (const Value &number : numbers) {
        out.append(Value(formatCount(shape, qint64(std::llround(std::get<double>(number))))));
    }
    return out;
}

QList<Value> listLine(const Shape &shape, const CustomLists &lists, qint32 count, bool forward)
{
    const QStringList &entries = lists.all().at(shape.list);
    const qint32 size = qint32(entries.size());
    qint32 step = forward ? 1 : size - 1;
    if (shape.indices.size() >= 2) {
        const qint32 first = ((shape.indices.at(1) - shape.indices.at(0)) % size + size) % size;
        bool even = true;
        for (qsizetype i = 1; i < shape.indices.size() && even; ++i) {
            even = ((shape.indices.at(i) - shape.indices.at(i - 1)) % size + size) % size == first;
        }
        if (!even) {
            return {};
        }
        step = first;
    }
    QList<Value> out;
    qint32 at = shape.indices.last();
    for (qint32 i = 0; i < count; ++i) {
        at = (at + step) % size;
        out.append(Value(matchCase(entries.at(at), shape.sample)));
    }
    return out;
}

// What the plain drag does with this shape: false copies.
bool autoContinues(const Shape &shape)
{
    switch (shape.kind) {
    case Shape::Kind::Plain:
        return false;
    case Shape::Kind::Numbers:
        return shape.numbers.size() >= 2;
    case Shape::Kind::Dates:
    case Shape::Kind::DateTimes:
    case Shape::Kind::Times:
    case Shape::Kind::List:
    case Shape::Kind::TextNumber:
        return true;
    }
    return false;
}

QList<Value> seriesFor(const Shape &shape, const QList<FillSource> &line, const CustomLists &lists, qint32 count,
                       bool forward, FillKind kind)
{
    switch (shape.kind) {
    case Shape::Kind::Plain:
        return copyLine(line, count);
    case Shape::Kind::Numbers:
        return numberTrend(shape.numbers, count, kind == FillKind::GrowthTrend, forward ? 1.0 : -1.0);
    case Shape::Kind::Dates:
    case Shape::Kind::DateTimes:
        if (kind == FillKind::LinearTrend || kind == FillKind::GrowthTrend) {
            return numberTrend(shape.numbers, count, kind == FillKind::GrowthTrend, forward ? 1.0 : -1.0);
        }
        return dateLine(shape, count, forward, kind);
    case Shape::Kind::Times:
        if (kind == FillKind::GrowthTrend) {
            return numberTrend(shape.numbers, count, true, 1.0);
        }
        return timeLine(shape, count, forward);
    case Shape::Kind::List: {
        const QList<Value> out = listLine(shape, lists, count, forward);
        return out.isEmpty() ? copyLine(line, count) : out;
    }
    case Shape::Kind::TextNumber:
        return textNumberLine(shape, count, forward);
    }
    return copyLine(line, count);
}

} // namespace

FillCapabilities fillCapabilities(const QList<FillSource> &source, const CustomLists &lists)
{
    FillCapabilities caps;
    if (source.isEmpty()) {
        return caps;
    }
    const Shape shape = classify(source, lists);
    caps.series = shape.kind != Shape::Kind::Plain;
    caps.autoIsSeries = autoContinues(shape);
    caps.dates = shape.kind == Shape::Kind::Dates || shape.kind == Shape::Kind::DateTimes;
    caps.trends = (shape.kind == Shape::Kind::Numbers || caps.dates) && shape.numbers.size() >= 2;
    return caps;
}

QList<Value> fillLine(const QList<FillSource> &source, qint32 count, bool forward, FillKind kind,
                      const CustomLists &lists)
{
    if (count <= 0 || source.isEmpty()) {
        return {};
    }
    QList<FillSource> line = source;
    if (!forward) {
        std::reverse(line.begin(), line.end());
    }
    const Shape shape = classify(line, lists);
    if (kind == FillKind::Copy) {
        return copyLine(line, count);
    }
    if (kind == FillKind::Auto && !autoContinues(shape)) {
        return copyLine(line, count);
    }
    return seriesFor(shape, line, lists, count, forward, kind);
}

QList<Value> seriesLine(const QList<FillSource> &start, qint32 cellCount, const SeriesSpec &spec, const CustomLists &lists)
{
    QList<Value> out;
    if (start.isEmpty() || cellCount <= 1) {
        return out;
    }
    if (spec.type == SeriesSpec::Type::AutoFill) {
        const qint32 given = spec.trend ? qint32(start.size()) : 1;
        if (cellCount <= given) {
            return out;
        }
        return fillLine(start.mid(0, given), cellCount - given, true, FillKind::Series, lists);
    }
    // Only numbers (and dates, which are numbers) make these series.
    QList<double> numbers;
    for (const FillSource &item : start) {
        if (!isNumber(item.value)) {
            break;
        }
        numbers.append(std::get<double>(item.value));
    }
    if (numbers.isEmpty()) {
        return out;
    }
    const bool growth = spec.type == SeriesSpec::Type::Growth;
    const bool date = spec.type == SeriesSpec::Type::Date;
    // The starting cells: with Trend every numeric one the line starts with,
    // else only the first (the rest of the selection is written over).
    const qint32 given = spec.trend ? qint32(numbers.size()) : 1;
    if (cellCount <= given) {
        return out;
    }
    const qint32 wanted = cellCount - given;
    if (spec.trend) {
        return numberTrend(numbers.mid(0, given), wanted, growth, growth ? 1.0 : 0.0);
    }
    const auto beyondStop = [&spec](double value, double direction) {
        return spec.stop.has_value()
            && ((direction >= 0 && value > *spec.stop + 1e-12) || (direction < 0 && value < *spec.stop - 1e-12));
    };
    if (date) {
        for (qint32 i = 1; i <= wanted; ++i) {
            const double value = dateAdvance(numbers.first(), spec.dateUnit, qint64(std::llround(spec.step)) * i);
            if (beyondStop(value, spec.step)) {
                break;
            }
            out.append(numberValue(value));
        }
        return out;
    }
    double current = numbers.first();
    // Growth direction: a ratio above one climbs, below one falls (towards the stop).
    const double direction = growth ? ((spec.step >= 1) == (current >= 0) ? 1.0 : -1.0) : spec.step;
    for (qint32 i = 0; i < wanted; ++i) {
        current = growth ? current * spec.step : current + spec.step;
        if (!std::isfinite(current) || beyondStop(current, direction)) {
            break;
        }
        out.append(numberValue(current));
    }
    return out;
}

} // namespace QindaOffice::Calc
