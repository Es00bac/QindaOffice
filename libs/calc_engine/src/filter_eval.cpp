// SPDX-License-Identifier: GPL-3.0-or-later
// Evaluating a filter's criteria over a sheet's rows (filter_eval.h, M108,
// D-125).

#include "filter_eval.h"

#include "filter_dates.h"
#include "filter_text.h"
#include "workbook.h"

#include <algorithm>
#include <cmath>

namespace QindaOffice::Calc {

namespace {

bool isNumeric(const Value &v)
{
    const auto *d = std::get_if<double>(&v);
    return d != nullptr && std::isfinite(*d);
}

} // namespace

bool customPasses(const FilterCustom &custom, const Value &value, const QString &text)
{
    using Op = FilterCustom::Op;
    bool numeric = false;
    const double wanted = custom.value.trimmed().toDouble(&numeric);
    if (numeric && !custom.value.trimmed().isEmpty()) {
        if (!isNumeric(value)) {
            return custom.op == Op::NotEqual; // text, logical and blank cells are never equal to a number
        }
        const double got = std::get<double>(value);
        switch (custom.op) {
        case Op::Equal: return got == wanted;
        case Op::NotEqual: return got != wanted;
        case Op::LessThan: return got < wanted;
        case Op::LessThanOrEqual: return got <= wanted;
        case Op::GreaterThan: return got > wanted;
        case Op::GreaterThanOrEqual: return got >= wanted;
        }
        return false;
    }
    // A text criterion. = and <> match the pattern against the whole text; a
    // blank cell is the empty text.
    switch (custom.op) {
    case Op::Equal: return wildcardMatch(custom.value, text);
    case Op::NotEqual: return !wildcardMatch(custom.value, text);
    default: break;
    }
    if (isNumeric(value) || isBlank(value)) {
        return false; // an ordering against text is for text cells
    }
    const int order = QString::compare(text, custom.value, Qt::CaseInsensitive);
    switch (custom.op) {
    case Op::LessThan: return order < 0;
    case Op::LessThanOrEqual: return order <= 0;
    case Op::GreaterThan: return order > 0;
    case Op::GreaterThanOrEqual: return order >= 0;
    default: return false;
    }
}

FilterEvaluator::FilterEvaluator(const Workbook &book, qint32 sheet, const FilterView &view, const QDate &today)
    : m_book(book)
    , m_sheet(sheet)
    , m_view(view)
    , m_today(today)
{
}

Value FilterEvaluator::value(qint32 row, qint32 column) const
{
    const Cell *cell = m_book.sheetAt(m_sheet).cellAt({row, column});
    return cell != nullptr ? cell->value : Value();
}

QString FilterEvaluator::text(qint32 row, qint32 column) const
{
    const Sheet &sheet = m_book.sheetAt(m_sheet);
    const Cell *cell = sheet.cellAt({row, column});
    if (cell == nullptr || isBlank(cell->value)) {
        return {};
    }
    const qint32 styleId = sheet.styleIdAt({row, column});
    auto it = m_formats.find(styleId);
    if (it == m_formats.end()) {
        const CellStyle *style = m_book.style(styleId);
        it = m_formats.insert(styleId, NumberFormat(style != nullptr && !style->numberFormat.isEmpty()
                                                        ? style->numberFormat
                                                        : QStringLiteral("General")));
    }
    return it.value().format(cell->value).text;
}

FilterEvaluator::Prepared FilterEvaluator::prepare(const FilterColumn &column, qint32 absoluteColumn,
                                                   const QVector<bool> &alive) const
{
    Prepared prepared;
    prepared.column = column;
    if (column.kind == FilterColumn::Kind::Values) {
        for (const QString &item : column.values) {
            prepared.values.insert(item.toLower());
        }
        return prepared;
    }
    const bool statistics = column.kind == FilterColumn::Kind::Top10
        || (column.kind == FilterColumn::Kind::Dynamic
            && (column.dynamicType == QLatin1String("aboveAverage") || column.dynamicType == QLatin1String("belowAverage")));
    if (!statistics) {
        return prepared;
    }
    QVector<double> numbers;
    for (qint32 i = 0; i < alive.size(); ++i) {
        if (!alive.at(i)) {
            continue;
        }
        const Value v = value(firstRow() + i, absoluteColumn);
        if (isNumeric(v)) {
            numbers.append(std::get<double>(v));
        }
    }
    if (numbers.isEmpty()) {
        return prepared;
    }
    if (column.kind == FilterColumn::Kind::Dynamic) {
        double sum = 0.0;
        for (const double n : numbers) {
            sum += n;
        }
        prepared.average = sum / double(numbers.size());
        prepared.averageValid = true;
        return prepared;
    }
    // Top 10: the n-th largest (smallest) value; with Percent, n is that
    // share of the numbers, rounded down, at least one. Ties at the cutoff
    // all pass, as in Excel.
    std::sort(numbers.begin(), numbers.end());
    const double count = std::max(1.0, std::floor(column.count));
    qsizetype n = column.percent ? qsizetype(std::floor(double(numbers.size()) * column.count / 100.0)) : qsizetype(count);
    n = std::clamp<qsizetype>(n, 1, numbers.size());
    prepared.cutoff = column.top ? numbers.at(numbers.size() - n) : numbers.at(n - 1);
    prepared.cutoffValid = true;
    return prepared;
}

bool FilterEvaluator::passes(const Prepared &prepared, qint32 row, qint32 absoluteColumn) const
{
    const FilterColumn &column = prepared.column;
    const Value v = value(row, absoluteColumn);
    switch (column.kind) {
    case FilterColumn::Kind::None:
        return true;
    case FilterColumn::Kind::Values: {
        const QString shown = text(row, absoluteColumn);
        if (shown.isEmpty()) {
            return column.blank;
        }
        if (isNumeric(v)) {
            for (const FilterDateItem &item : column.dates) {
                if (dateItemMatches(item, std::get<double>(v))) {
                    return true;
                }
            }
        }
        return prepared.values.contains(shown.toLower());
    }
    case FilterColumn::Kind::Custom: {
        if (column.custom.isEmpty()) {
            return true;
        }
        const QString shown = text(row, absoluteColumn);
        const bool first = customPasses(column.custom.at(0), v, shown);
        if (column.custom.size() < 2) {
            return first;
        }
        const bool second = customPasses(column.custom.at(1), v, shown);
        return column.customAnd ? (first && second) : (first || second);
    }
    case FilterColumn::Kind::Top10:
        return prepared.cutoffValid && isNumeric(v)
            && (column.top ? std::get<double>(v) >= prepared.cutoff : std::get<double>(v) <= prepared.cutoff);
    case FilterColumn::Kind::Dynamic: {
        if (!isNumeric(v)) {
            return false;
        }
        const double got = std::get<double>(v);
        if (column.dynamicType == QLatin1String("aboveAverage")) {
            return prepared.averageValid && got > prepared.average;
        }
        if (column.dynamicType == QLatin1String("belowAverage")) {
            return prepared.averageValid && got < prepared.average;
        }
        return isDatePeriodType(column.dynamicType)
            && datePeriodContains(column.dynamicType, dateTimeFromSerial(got).date(), m_today);
    }
    case FilterColumn::Kind::Color: {
        const std::optional<Rgb> shown = column.cellColor ? cellFillColor(m_book, m_sheet, {row, absoluteColumn})
                                                          : cellFontColor(m_book, m_sheet, {row, absoluteColumn});
        return shown == column.color;
    }
    case FilterColumn::Kind::Icon: {
        const std::optional<IconPaint> icon = cellIcon(m_book, m_sheet, {row, absoluteColumn});
        const bool none = column.iconId < 0 || column.iconSet == QLatin1String("NoIcons")
            || column.iconId >= iconSetSize(column.iconSet);
        if (none) {
            return !icon.has_value();
        }
        return icon.has_value() && icon->set == column.iconSet && icon->index == column.iconId;
    }
    }
    return true;
}

QVector<bool> FilterEvaluator::run(const QMap<qint32, FilterColumn> &criteria, qint32 skipColumn) const
{
    QVector<bool> alive(bodyRows(), true);
    for (auto it = criteria.constBegin(); it != criteria.constEnd(); ++it) {
        const qint32 column = it.key();
        if (column == skipColumn || !it.value().isActive()) {
            continue;
        }
        const Prepared prepared = prepare(it.value(), column, alive);
        for (qint32 i = 0; i < alive.size(); ++i) {
            if (alive.at(i) && !passes(prepared, firstRow() + i, column)) {
                alive[i] = false;
            }
        }
    }
    return alive;
}

} // namespace QindaOffice::Calc
