// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// AutoFilter at work (M108, D-125): the filters of a sheet (its AutoFilter
// and its tables'), what their criteria let through, hiding and showing the
// rows as Excel does, the lists a column's dropdown offers, and the records
// count of the status bar.
//
// AGENT-NOTE: Excel does not re-filter by itself. Choosing a criterion hides
// the rows it excludes (a row's hidden attribute — here LineOutline::hidden
// with ::filtered, which tells the filter's rows from those hidden by hand);
// editing data afterwards leaves the rows where they are until Data ▸
// Reapply. applyFilters is that "apply" and "reapply". Nothing evaluates a
// criterion while painting, so a filtered sheet paints as fast as any other.
//
// AGENT-NOTE (statistical filters): Top 10, Above Average and Below Average
// measure the rows that pass the criteria of the columns to their LEFT, in
// column order, which is how a filter built column by column behaves in
// Excel (a Top 10 chosen after another column was filtered ranks the rows
// that column left). The dropdown lists (filterColumnInfo) offer the items
// of the rows that pass every OTHER column's criteria.
//
// Qt Core only.

#include "cell_colors.h"
#include "sheet_rules.h"

#include <QDate>
#include <QList>
#include <QMap>
#include <QVariantMap>

#include <optional>

namespace QindaOffice::Calc {

class Sheet;
class Workbook;

// ---- the filters of a sheet --------------------------------------------------

// One filter: the sheet's AutoFilter or a table's own.
struct FilterView {
    bool table = false;
    qsizetype tableIndex = -1;  // in Sheet::tables(), when `table`
    CellRange range;            // the header row first; a table's totals row left out
    bool operator==(const FilterView &) const = default;
    [[nodiscard]] qint32 firstBodyRow() const { return range.topLeft.row + 1; }
    [[nodiscard]] qint32 lastBodyRow() const { return range.bottomRight.row; }
    [[nodiscard]] bool hasBody() const { return range.bottomRight.row > range.topLeft.row; }
};

// The sheet's filters that show buttons: its AutoFilter when `active`, and
// every table with a header row and buttons on (table.autoFilter).
[[nodiscard]] QList<FilterView> filterViews(const Sheet &sheet);
// The view whose header row holds `cell` (a button) / whose range holds it.
[[nodiscard]] std::optional<FilterView> filterViewAtHeader(const Sheet &sheet, const CellAddr &cell);
[[nodiscard]] std::optional<FilterView> filterViewContaining(const Sheet &sheet, const CellAddr &cell);
// The criteria holder of a view, and a sheet with it replaced (a table's
// goes into the table, the sheet's keeps its range and active flag).
[[nodiscard]] AutoFilter filterOf(const Sheet &sheet, const FilterView &view);
void setFilterOf(Sheet &sheet, const FilterView &view, const AutoFilter &filter);
// The criteria that count, by absolute column: `columns` with the legacy
// checklist (`allowed`) read as Values criteria for the columns it names.
[[nodiscard]] QMap<qint32, FilterColumn> effectiveCriteria(const AutoFilter &filter, const CellRange &range);
[[nodiscard]] bool hasCriteria(const AutoFilter &filter, const CellRange &range);

// ---- what the criteria let through -------------------------------------------

// The body rows (ascending) the view's criteria exclude, all columns or all
// but `skipColumn` (absolute; -1: none skipped). Dates are seen from `today`.
[[nodiscard]] QList<qint32> excludedRows(const Workbook &book, qint32 sheet, const FilterView &view,
                                         const QDate &today = QDate::currentDate(), qint32 skipColumn = -1);

// Applies every filter of the sheet: the rows they exclude are hidden (and
// marked as the filter's), the rows they let through are shown — including
// rows hidden by hand inside the range, as Excel's Reapply does — and
// nothing outside the filters' bodies changes. Returns how many rows are
// hidden by filters afterwards. The caller recalculates (SUBTOTAL and
// AGGREGATE read visibility).
int applyFilters(Workbook &book, qint32 sheet, const QDate &today = QDate::currentDate());

// For a freshly read sheet: the hidden rows its criteria exclude become the
// filter's (so clearing the filter shows them). A sheet whose criteria
// exclude rows that are all still visible — saved by a program that did not
// write the hidden attribute — is filtered now.
void reconcileFilterFlags(Workbook &book, qint32 sheet, const QDate &today = QDate::currentDate());

// Hides the rows in `excluded` (within [firstRow, lastRow]) as a filter's and
// shows the others of that span, as applyFilters does for a view — for filters
// that are not views (Advanced Filter, filter_advanced.h). A row hidden by
// an outline group stays as the group has it.
void setFilteredRows(Sheet &sheet, qint32 firstRow, qint32 lastRow, const QSet<qint32> &excluded);
// Shows every row any filter hid on the sheet (Data ▸ Clear, Show All).
void showAllFilteredRows(Sheet &sheet);

// Turns the sheet's AutoFilter off or a view's criteria off: shows the rows
// the filter hid. (The criteria are the caller's to clear.)
void showFilteredRows(Sheet &sheet, const FilterView &view);

// The status bar's "N of M records found": `total` body rows, `found` of them
// shown; `filtering` when the view has criteria.
struct FilterCount {
    qint32 found = 0;
    qint32 total = 0;
    bool filtering = false;
};
[[nodiscard]] FilterCount filterCount(const Sheet &sheet, const FilterView &view);

// ---- criteria from Excel's menus ----------------------------------------------

[[nodiscard]] FilterColumn customFilter(const FilterCustom &first, const std::optional<FilterCustom> &second = std::nullopt,
                                        bool both = true);
// Between: >= low and <= high (numbers as digits).
[[nodiscard]] FilterColumn betweenFilter(const QString &low, const QString &high);
[[nodiscard]] FilterColumn top10Filter(bool top, bool percent, double count);
[[nodiscard]] FilterColumn dynamicFilter(const QString &type);
[[nodiscard]] FilterColumn colorFilter(bool cellColor, const std::optional<Rgb> &color);
[[nodiscard]] FilterColumn iconFilter(const QString &iconSet, int iconId);
// The checked items: display texts, whether blanks pass, and the dates.
[[nodiscard]] FilterColumn valuesFilter(const QStringList &values, bool blank, const QList<FilterDateItem> &dates = {});

// ---- the dropdown ------------------------------------------------------------

// One distinct display text of the column (case-insensitive), with the
// first value that showed it and the rows that show it.
struct FilterItem {
    QString text;
    Value value;
    qint32 count = 0;
    bool checked = true; // passes the column's current criteria
};

struct FilterColumnInfo {
    QString title;                // the header cell's display text
    QList<FilterItem> items;      // non-blank items in Excel's order (numbers, dates, text …)
    qint32 blanks = 0;            // rows with a blank cell
    bool blankChecked = true;
    bool dateColumn = false;      // every item is a date: the dropdown is a Year ▸ Month ▸ Day tree
    bool hasNumbers = false;
    bool hasText = false;
    bool hasDates = false;
    // What the visible rows show, for Sort by Color and Filter by Color.
    QList<Rgb> fillColors;
    bool noFill = false;
    QList<Rgb> fontColors;
    bool noFontColor = false;
    QList<IconPaint> icons;
    bool noIcon = false;
    FilterColumn current;         // the column's criteria now (kind None: none)
    // Which way the range is sorted by this column (0 none, 1 ascending,
    // -1 descending), from the view's sortState.
    int sorted = 0;
};

[[nodiscard]] FilterColumnInfo filterColumnInfo(const Workbook &book, qint32 sheet, const FilterView &view, qint32 column,
                                                const QDate &today = QDate::currentDate());

// A cell's text as the grid shows it (its number format applied); "" for blank.
[[nodiscard]] QString cellDisplayText(const Workbook &book, qint32 sheet, const CellAddr &addr);

} // namespace QindaOffice::Calc
