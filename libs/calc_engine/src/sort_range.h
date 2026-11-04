// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Data ▸ Sort (M108, D-125): Excel's Sort dialog over the Workbook. Up to 64
// levels, each on a column (or a row, sorting left to right) and sorted on
// the cell's value, its fill colour, its font colour or its conditional-format
// icon; ascending, descending or by a custom list; case sensitive or not.
//
// What moves: the cells with their formulas (relative references shift with
// the row they travel on, absolute ones stay), formats, notes, one-cell
// hyperlinks and one-row merges, and the cells that conditional formats and
// data validations cover (their ranges are rebuilt around the moved cells).
// What stays: row heights, column widths, and — when the list is filtered —
// the rows the filter hid. Cells outside the range, and formulas elsewhere
// that name moved cells, are not touched (Excel's behaviour too).
//
// AGENT-CONTRACT: the caller owns undo (calc_data_ops.cpp snapshots around
// the call) and has already asked the guards that are about the document
// (protected sheet, chart sheet, PivotTable); this module refuses what is
// about the data (merged cells of different sizes, array formulas).
//
// Qt Core only.

#include "filter_model.h"
#include "sheet_rules.h"
#include "value.h"

#include <QList>
#include <QString>
#include <QStringList>

#include <optional>

namespace QindaOffice::Calc {

class Workbook;

inline constexpr int kMaxSortLevels = 64; // Excel's limit

// One row of the Sort dialog.
struct SortLevel {
    qint32 key = 0;                 // the column (the row, left to right) that holds the keys, absolute
    SortCondition::By by = SortCondition::By::Value;
    bool descending = false;        // Z to A / largest to smallest / the colour or icon On Bottom
    QStringList customList;         // order by position in this list (Custom List…); empty: none
    std::optional<Rgb> color;       // CellColor / FontColor: the colour that goes first; nullopt: No Fill / Automatic
    QString iconSet;                // Icon: the set …
    int iconId = 0;                 // … and the icon; at or past the set's size: No Cell Icon
};

struct SortRequest {
    CellRange range;                // what the dialog sorts, header row (column) included
    bool hasHeader = true;          // "My data has headers": the first row (column) stays put
    bool leftToRight = false;       // Options ▸ Sort left to right
    bool caseSensitive = false;
    QList<SortLevel> levels;
};

struct SortResult {
    QString error; // Excel's refusal; empty when the range was sorted
    bool moved = false;
};

// Sorts. A filtered list sorts its visible rows among themselves: the rows
// the filter hid keep their places. When the sorted body lies in a filter's
// or a table's range, its sortState is recorded there (Excel's arrow on the
// header button, and what Reapply sorts by).
[[nodiscard]] SortResult sortWorkbookRange(Workbook &book, qint32 sheet, const SortRequest &request);

// What the Sort dialog offers for one level's key: the kinds of value its
// cells hold (the Order drop-down reads A to Z, Smallest to Largest or Oldest
// to Newest) and the colours and icons they show (Sort On: Cell Color, Font
// Color, Cell Icon). `key` is the column (row) the level names.
struct SortKeyInfo {
    bool numbers = false;
    bool dates = false;
    bool text = false;
    QList<Rgb> fillColors;
    bool noFill = false;
    QList<Rgb> fontColors;
    bool noFontColor = false;
    QList<IconPaint> icons;
    bool noIcon = false;
};
[[nodiscard]] SortKeyInfo sortKeyInfo(const Workbook &book, qint32 sheet, const SortRequest &request, qint32 key);

// The sortState a request stands for / the request a sortState stands for
// (Reapply; the range is the state's body, so there is no header).
[[nodiscard]] SortState sortStateOf(const SortRequest &request);
[[nodiscard]] SortRequest sortRequestOf(const SortState &state);

// The data the Sort dialog opens on for a cursor at `at`: the range of the
// filter or table it is in, else its current region.
[[nodiscard]] CellRange sortRangeAround(const Workbook &book, qint32 sheet, const CellAddr &at);

// Excel's four built-in ordered lists (Sun, Mon … / Sunday, Monday … / Jan,
// Feb … / January …) — CustomLists::builtinLists(), one copy for AutoFill and
// sorting. AGENT-CONTRACT: the Sort dialog's "Custom List…" offers these and
// the owner's own lists through the app's store (calc_custom_lists.h:
// CalcCustomLists::instance().lists().all(), calc_host_sort.cpp); the engine
// keeps no storage of its own (custom_lists.h).
[[nodiscard]] QList<QStringList> sortOrderLists();

} // namespace QindaOffice::Calc
