// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Table Design ▸ Table Style Options and the style a table uses (M107,
// D-124): Header Row, First Column, Last Column, Banded Rows, Banded Columns
// and Filter Button on or off (Total Row is table_edit.h's), the style a
// table or a range is given (Format as Table), and the lookup of a style by
// name — the workbook's own first, then Excel's 60. Callers own undo; Qt Core
// only.

#include "table_styles.h"
#include "value.h"

#include <optional>

namespace QindaOffice::Calc {

class Workbook;

enum class TableOption { HeaderRow, FirstColumn, LastColumn, BandedRows, BandedColumns, FilterButton };

// Turns an option on or off for the table `tableIndex` of `sheet`.
//  * Header Row off: the header cells are emptied and leave the table (the column
//    names stay with it); on: the row above the table, which must be empty, becomes
//    the header again with those names. The Filter Button goes with the header.
//  * Filter Button needs a header row.
// False, with `error` set (Excel's wording) and nothing changed, when it cannot be done.
bool setTableOption(Workbook &book, qint32 sheet, qsizetype tableIndex, TableOption option, bool on, QString *error);

// The state of an option.
[[nodiscard]] bool tableOptionIsOn(const TableSpec &table, TableOption option);

// Format as Table: a table over `range` (createTable's rules) in the style `styleName`.
bool createStyledTable(Workbook &book, qint32 sheet, const CellRange &range, const QString &styleName, QString *error);

// The style called `name`: the workbook's custom one, else a built-in (resolved against the
// workbook's theme); nullopt for "" (no style) and for a name nobody defines.
[[nodiscard]] std::optional<TableStyleDef> findTableStyle(const Workbook &book, const QString &name);

} // namespace QindaOffice::Calc
