// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Data ▸ Outline ▸ Subtotal and Group ▸ Auto Outline (M108, D-125), as Excel
// does them over the Workbook. Subtotal inserts, at each change in a column's
// value, a row that names the group ("East Total") and holds
// `=SUBTOTAL(9,D2:D5)` under each chosen column — with a Grand row for the
// whole list — and groups the rows into an outline (detail rows at level 2,
// subtotal rows at level 1, the grand row at level 0: the 1 2 3 buttons).
// The list is expected sorted by the column (Excel does not sort it).
// Replace current subtotals clears earlier ones first; without it a second
// subtotal nests inside the first. Remove All takes the rows and the outline
// away.
//
// Auto Outline reads the formulas: a row whose formulas add up the rows just
// above it (just below, with summary rows above) is the summary of those
// rows, which become a group; likewise for columns.
//
// AGENT-CONTRACT: the caller owns undo. Rows go in and out through the
// structure edits (structure.h), so every formula elsewhere follows.
//
// Qt Core only.

#include "value.h"

#include <QList>
#include <QString>

#include <optional>

namespace QindaOffice::Calc {

class Sheet;
class Workbook;

// The functions of Excel's "Use function" list, in its order.
enum class SubtotalFunction : quint8 { Sum, Count, Average, Max, Min, Product, CountNumbers, StdDev, StdDevP, Var, VarP };
inline constexpr int kSubtotalFunctionCount = 11;
// The SUBTOTAL function number (1-11) Excel writes for it: Average 1, Count
// Numbers 2, Count 3, Max 4, Min 5, Product 6, StdDev 7, StdDevp 8, Sum 9,
// Var 10, Varp 11.
[[nodiscard]] int subtotalFunctionNumber(SubtotalFunction function);
// The word after the group's name in the label ("East Total", "East Count"),
// and the Grand row's ("Grand Total").
[[nodiscard]] QString subtotalLabelWord(SubtotalFunction function);

struct SubtotalRequest {
    CellRange list;                 // field names in the first row, the records below
    qint32 groupColumn = 0;         // "At each change in", absolute
    SubtotalFunction function = SubtotalFunction::Sum;
    QList<qint32> columns;          // "Add subtotal to", absolute
    bool replace = true;            // Replace current subtotals
    bool pageBreaks = false;        // Page break between groups
    bool summaryBelow = true;       // Summary below data
};

struct SubtotalResult {
    QString error;
    qint32 groups = 0;
    CellRange list;   // the list afterwards (it grew by the rows added)
};

[[nodiscard]] SubtotalResult subtotal(Workbook &book, qint32 sheet, const SubtotalRequest &request);
// Remove All: the subtotal rows (rows of the list holding SUBTOTAL formulas)
// and the list's row outline. `list` afterwards is in the result.
[[nodiscard]] SubtotalResult removeSubtotals(Workbook &book, qint32 sheet, const CellRange &list);

// Data ▸ Group ▸ Auto Outline over `range` (the used area when empty).
// Returns the groups made (clearing an earlier outline of the area first).
int autoOutline(Workbook &book, qint32 sheet, const std::optional<CellRange> &range = std::nullopt);
// Data ▸ Ungroup ▸ Clear Outline: every group of the area goes, rows and
// columns the groups hid are shown again (rows a filter hid stay hidden).
void clearOutline(Sheet &sheet, const std::optional<CellRange> &range = std::nullopt);

} // namespace QindaOffice::Calc
