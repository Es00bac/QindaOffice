// SPDX-License-Identifier: GPL-3.0-or-later
// AutoFilter at work (filter_apply.h, M108, D-125): the filters of a sheet,
// applying and re-applying them, the records count and the criteria Excel's
// menus build.

#include "filter_apply.h"

#include "filter_eval.h"
#include "workbook.h"

namespace QindaOffice::Calc {

QList<FilterView> filterViews(const Sheet &sheet)
{
    QList<FilterView> views;
    const AutoFilter &filter = sheet.autoFilter();
    if (filter.active && filter.range.isValid()) {
        views.append(FilterView{false, -1, filter.range});
    }
    const QList<TableSpec> &tables = sheet.tables();
    for (qsizetype i = 0; i < tables.size(); ++i) {
        const TableSpec &table = tables.at(i);
        if (!table.autoFilter || !table.headerRow || !table.range.isValid()) {
            continue;
        }
        CellRange range = table.range;
        if (table.totalsRow && range.bottomRight.row > range.topLeft.row) {
            --range.bottomRight.row;
        }
        views.append(FilterView{true, i, range});
    }
    return views;
}

std::optional<FilterView> filterViewAtHeader(const Sheet &sheet, const CellAddr &cell)
{
    for (const FilterView &view : filterViews(sheet)) {
        if (cell.row == view.range.topLeft.row && cell.col >= view.range.topLeft.col
            && cell.col <= view.range.bottomRight.col) {
            return view;
        }
    }
    return std::nullopt;
}

std::optional<FilterView> filterViewContaining(const Sheet &sheet, const CellAddr &cell)
{
    std::optional<FilterView> found;
    for (const FilterView &view : filterViews(sheet)) {
        if (view.range.contains(cell) && (!found.has_value() || view.table)) {
            found = view; // a table inside the sheet's range is the nearer filter
        }
    }
    return found;
}

AutoFilter filterOf(const Sheet &sheet, const FilterView &view)
{
    if (view.table) {
        return view.tableIndex >= 0 && view.tableIndex < sheet.tables().size() ? sheet.tables().at(view.tableIndex).filter
                                                                               : AutoFilter{};
    }
    return sheet.autoFilter();
}

void setFilterOf(Sheet &sheet, const FilterView &view, const AutoFilter &filter)
{
    if (!view.table) {
        AutoFilter next = filter;
        next.range = sheet.autoFilter().range;
        next.active = sheet.autoFilter().active;
        sheet.setAutoFilter(next);
        return;
    }
    QList<TableSpec> tables = sheet.tables();
    if (view.tableIndex < 0 || view.tableIndex >= tables.size()) {
        return;
    }
    AutoFilter next = filter;
    next.range = {};
    next.active = false;
    next.allowed.clear();
    tables[view.tableIndex].filter = next;
    sheet.setTables(tables);
}

QMap<qint32, FilterColumn> effectiveCriteria(const AutoFilter &filter, const CellRange &range)
{
    QMap<qint32, FilterColumn> out;
    for (auto it = filter.allowed.constBegin(); it != filter.allowed.constEnd(); ++it) {
        if (it.key() >= range.topLeft.col && it.key() <= range.bottomRight.col) {
            out.insert(it.key(), valuesFilter(it.value(), it.value().contains(QString())));
        }
    }
    for (auto it = filter.columns.constBegin(); it != filter.columns.constEnd(); ++it) {
        const qint32 column = range.topLeft.col + it.key();
        if (it.value().isActive() && column >= range.topLeft.col && column <= range.bottomRight.col) {
            out.insert(column, it.value()); // the new model wins over a legacy entry
        }
    }
    return out;
}

bool hasCriteria(const AutoFilter &filter, const CellRange &range)
{
    return !effectiveCriteria(filter, range).isEmpty();
}

QList<qint32> excludedRows(const Workbook &book, qint32 sheet, const FilterView &view, const QDate &today,
                           qint32 skipColumn)
{
    QList<qint32> rows;
    const QMap<qint32, FilterColumn> criteria = effectiveCriteria(filterOf(book.sheetAt(sheet), view), view.range);
    if (criteria.isEmpty() || !view.hasBody()) {
        return rows;
    }
    const FilterEvaluator evaluator(book, sheet, view, today);
    const QVector<bool> alive = evaluator.run(criteria, skipColumn);
    for (qint32 i = 0; i < alive.size(); ++i) {
        if (!alive.at(i)) {
            rows.append(view.firstBodyRow() + i);
        }
    }
    return rows;
}

namespace {

// Hides the rows `excluded` flags and shows the others; true when anything
// changed. A row hidden by an outline group stays as the group has it.
void setRowsFiltered(SheetOutline *outline, const FilterView &view, const QSet<qint32> &excluded)
{
    for (qint32 row = view.firstBodyRow(); row <= view.lastBodyRow(); ++row) {
        LineOutline line = outline->line(OutlineAxis::Rows, row);
        if (excluded.contains(row)) {
            line.hidden = true;
            line.filtered = true;
        } else if (line.filtered) {
            line.hidden = false;
            line.filtered = false;
        } else if (line.hidden && line.level == 0) {
            line.hidden = false; // hidden by hand inside the list: the filter shows it
        }
        outline->setLine(OutlineAxis::Rows, row, line);
    }
}

} // namespace

int applyFilters(Workbook &book, qint32 sheet, const QDate &today)
{
    Sheet &target = book.sheetAt(sheet);
    SheetOutline outline = target.outline();
    for (const FilterView &view : filterViews(target)) {
        if (!view.hasBody()) {
            continue;
        }
        const QList<qint32> rows = excludedRows(book, sheet, view, today);
        setRowsFiltered(&outline, view, QSet<qint32>(rows.cbegin(), rows.cend()));
    }
    target.setOutline(outline);
    return int(target.filteredOutRows().size());
}

void reconcileFilterFlags(Workbook &book, qint32 sheet, const QDate &today)
{
    Sheet &target = book.sheetAt(sheet);
    SheetOutline outline = target.outline();
    bool changed = false;
    for (const FilterView &view : filterViews(target)) {
        if (!view.hasBody() || !hasCriteria(filterOf(target, view), view.range)) {
            continue;
        }
        bool anyHidden = false;
        for (auto it = outline.rows.lowerBound(view.firstBodyRow());
             it != outline.rows.constEnd() && it.key() <= view.lastBodyRow() && !anyHidden; ++it) {
            anyHidden = it.value().hidden;
        }
        if (!anyHidden) {
            // Saved by a program that did not hide the rows its filter
            // excludes (QindaCalc before M108): filter now.
            const QList<qint32> rows = excludedRows(book, sheet, view, today);
            if (!rows.isEmpty()) {
                setRowsFiltered(&outline, view, QSet<qint32>(rows.cbegin(), rows.cend()));
                changed = true;
            }
            continue;
        }
        // Excel hides the rows a filter excludes and nothing else inside the
        // list's body; the file cannot say which hidden row is whose, so a
        // hidden row in a filtered body is the filter's (even one our
        // evaluation of its text would have let through).
        for (auto it = outline.rows.begin(); it != outline.rows.end(); ++it) {
            if (it.key() >= view.firstBodyRow() && it.key() <= view.lastBodyRow() && it.value().hidden
                && !it.value().filtered && it.value().level == 0) {
                it.value().filtered = true;
                changed = true;
            }
        }
    }
    if (changed) {
        target.setOutline(outline);
    }
}

void setFilteredRows(Sheet &sheet, qint32 firstRow, qint32 lastRow, const QSet<qint32> &excluded)
{
    SheetOutline outline = sheet.outline();
    FilterView span;
    span.range = {{firstRow - 1, 0}, {lastRow, 0}};
    setRowsFiltered(&outline, span, excluded);
    sheet.setOutline(outline);
}

void showAllFilteredRows(Sheet &sheet)
{
    SheetOutline outline = sheet.outline();
    for (auto it = outline.rows.begin(); it != outline.rows.end();) {
        if (it.value().filtered) {
            it.value().filtered = false;
            it.value().hidden = false;
        }
        it = it.value().isDefault() ? outline.rows.erase(it) : std::next(it);
    }
    sheet.setOutline(outline);
}

void showFilteredRows(Sheet &sheet, const FilterView &view)
{
    SheetOutline outline = sheet.outline();
    for (qint32 row = view.firstBodyRow(); row <= view.lastBodyRow(); ++row) {
        LineOutline line = outline.line(OutlineAxis::Rows, row);
        if (line.filtered) {
            line.filtered = false;
            line.hidden = false;
            outline.setLine(OutlineAxis::Rows, row, line);
        }
    }
    sheet.setOutline(outline);
}

FilterCount filterCount(const Sheet &sheet, const FilterView &view)
{
    FilterCount count;
    if (!view.hasBody()) {
        return count;
    }
    count.total = view.lastBodyRow() - view.firstBodyRow() + 1;
    qint32 hidden = 0;
    const SheetOutline &outline = sheet.outline();
    for (auto it = outline.rows.lowerBound(view.firstBodyRow());
         it != outline.rows.constEnd() && it.key() <= view.lastBodyRow(); ++it) {
        hidden += it.value().filtered && it.value().hidden ? 1 : 0;
    }
    count.found = count.total - hidden;
    count.filtering = hasCriteria(filterOf(sheet, view), view.range);
    return count;
}

FilterColumn customFilter(const FilterCustom &first, const std::optional<FilterCustom> &second, bool both)
{
    FilterColumn column;
    column.kind = FilterColumn::Kind::Custom;
    column.custom.append(first);
    if (second.has_value()) {
        column.custom.append(*second);
    }
    column.customAnd = both;
    return column;
}

FilterColumn betweenFilter(const QString &low, const QString &high)
{
    return customFilter({FilterCustom::Op::GreaterThanOrEqual, low}, FilterCustom{FilterCustom::Op::LessThanOrEqual, high}, true);
}

FilterColumn top10Filter(bool top, bool percent, double count)
{
    FilterColumn column;
    column.kind = FilterColumn::Kind::Top10;
    column.top = top;
    column.percent = percent;
    column.count = count;
    return column;
}

FilterColumn dynamicFilter(const QString &type)
{
    FilterColumn column;
    column.kind = FilterColumn::Kind::Dynamic;
    column.dynamicType = type;
    return column;
}

FilterColumn colorFilter(bool cellColor, const std::optional<Rgb> &color)
{
    FilterColumn column;
    column.kind = FilterColumn::Kind::Color;
    column.cellColor = cellColor;
    column.color = color;
    return column;
}

FilterColumn iconFilter(const QString &iconSet, int iconId)
{
    FilterColumn column;
    column.kind = FilterColumn::Kind::Icon;
    column.iconSet = iconSet;
    column.iconId = iconId;
    return column;
}

FilterColumn valuesFilter(const QStringList &values, bool blank, const QList<FilterDateItem> &dates)
{
    FilterColumn column;
    column.kind = FilterColumn::Kind::Values;
    for (const QString &value : values) {
        if (!value.isEmpty()) {
            column.values.append(value);
        }
    }
    column.blank = blank;
    column.dates = dates;
    return column;
}

} // namespace QindaOffice::Calc
