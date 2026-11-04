// SPDX-License-Identifier: GPL-3.0-or-later
// The lists a column's AutoFilter dropdown offers (filter_apply.h, M108,
// D-125): the distinct values of the rows the other columns let through, in
// Excel's order, which of them the column's criteria check, the colours and
// icons those rows show, and which way the range is sorted by the column.

#include "filter_dates.h"
#include "filter_eval.h"
#include "workbook.h"

#include <algorithm>
#include <cmath>

namespace QindaOffice::Calc {

QString cellDisplayText(const Workbook &book, qint32 sheet, const CellAddr &addr)
{
    const FilterView whole{false, -1, {addr, addr}};
    return FilterEvaluator(book, sheet, whole, QDate::currentDate()).text(addr.row, addr.col);
}

namespace {

// Excel orders a list: numbers (dates among them) ascending, text A to Z
// without regard to case, FALSE then TRUE, errors.
int kindRank(const Value &v)
{
    if (std::holds_alternative<double>(v)) return 0;
    if (std::holds_alternative<QString>(v)) return 1;
    if (std::holds_alternative<bool>(v)) return 2;
    return 3;
}

bool itemLess(const FilterItem &a, const FilterItem &b)
{
    const int ra = kindRank(a.value);
    const int rb = kindRank(b.value);
    if (ra != rb) {
        return ra < rb;
    }
    if (ra == 0) {
        return std::get<double>(a.value) < std::get<double>(b.value);
    }
    if (ra == 2) {
        return !std::get<bool>(a.value) && std::get<bool>(b.value);
    }
    return QString::compare(a.text, b.text, Qt::CaseInsensitive) < 0;
}

void addUnique(QList<Rgb> *colors, const Rgb &color)
{
    if (!colors->contains(color)) {
        colors->append(color);
    }
}

} // namespace

FilterColumnInfo filterColumnInfo(const Workbook &book, qint32 sheet, const FilterView &view, qint32 column,
                                  const QDate &today)
{
    FilterColumnInfo info;
    const Sheet &target = book.sheetAt(sheet);
    const AutoFilter filter = filterOf(target, view);
    const QMap<qint32, FilterColumn> criteria = effectiveCriteria(filter, view.range);
    const FilterEvaluator evaluator(book, sheet, view, today);
    info.title = evaluator.text(view.range.topLeft.row, column);
    if (const auto it = criteria.constFind(column); it != criteria.constEnd()) {
        info.current = it.value();
    }
    if (const std::optional<SortState> &sort = filter.sortState; sort.has_value() && !sort->conditions.isEmpty()
        && !sort->columnSort && sort->conditions.first().by == SortCondition::By::Value
        && sort->conditions.first().ref.topLeft.col == column) {
        info.sorted = sort->conditions.first().descending ? -1 : 1;
    }
    if (!view.hasBody()) {
        return info;
    }

    const QVector<bool> alive = evaluator.run(criteria, column);
    const FilterEvaluator::Prepared current = evaluator.prepare(info.current, column, evaluator.run(criteria, -1));
    // The rows other columns leave, grouped by display text without regard to case.
    QHash<QString, qsizetype> index; // lower-cased text → position in info.items
    QList<qint32> representative;    // the first row of each item
    qint32 blankRow = -1;
    bool allDates = true;
    for (qint32 i = 0; i < alive.size(); ++i) {
        if (!alive.at(i)) {
            continue;
        }
        const qint32 row = evaluator.firstRow() + i;
        const QString shown = evaluator.text(row, column);
        const Value v = evaluator.value(row, column);
        if (shown.isEmpty()) {
            ++info.blanks;
            blankRow = blankRow < 0 ? row : blankRow;
        } else {
            const QString key = shown.toLower();
            const auto found = index.constFind(key);
            if (found == index.constEnd()) {
                index.insert(key, info.items.size());
                info.items.append(FilterItem{shown, v, 1, true});
                representative.append(row);
            } else {
                ++info.items[found.value()].count;
            }
            if (std::holds_alternative<double>(v)) {
                const CellStyle *style = book.style(target.styleIdAt({row, column}));
                const bool isDate = style != nullptr && isDateFormatCode(style->numberFormat);
                info.hasDates = info.hasDates || isDate;
                info.hasNumbers = info.hasNumbers || !isDate;
                allDates = allDates && isDate;
            } else {
                info.hasText = true;
                allDates = false;
            }
        }
        // Colours and icons of every shown row, blanks included.
        if (const std::optional<Rgb> fill = cellFillColor(book, sheet, {row, column})) {
            addUnique(&info.fillColors, *fill);
        } else {
            info.noFill = true;
        }
        if (const std::optional<Rgb> ink = cellFontColor(book, sheet, {row, column})) {
            addUnique(&info.fontColors, *ink);
        } else {
            info.noFontColor = true;
        }
        if (const std::optional<IconPaint> icon = cellIcon(book, sheet, {row, column})) {
            if (!info.icons.contains(*icon)) {
                info.icons.append(*icon);
            }
        } else {
            info.noIcon = true;
        }
    }
    info.dateColumn = info.hasDates && allDates;
    // Checked: what the column's criteria let through.
    if (info.current.isActive()) {
        for (qsizetype i = 0; i < info.items.size(); ++i) {
            info.items[i].checked = evaluator.passes(current, representative.at(i), column);
        }
        info.blankChecked = blankRow < 0 || evaluator.passes(current, blankRow, column);
    }
    // Sort the items into Excel's order (representative rows are not needed any more).
    std::stable_sort(info.items.begin(), info.items.end(), itemLess);
    return info;
}

} // namespace QindaOffice::Calc
