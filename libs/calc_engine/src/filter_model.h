// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// The AutoFilter and sort models of Data ▸ Sort & Filter (M108, D-125),
// in the vocabulary of ECMA-376 §18.3.2 (autoFilter, filterColumn, filters,
// dateGroupItem, customFilters, top10, dynamicFilter, colorFilter,
// iconFilter) and §18.3.1.92 (sortState, sortCondition) so that what a file
// states is what the model holds and a save says it again.
//
// AGENT-CONTRACT: these are plain values. sheet_rules.h puts them in
// AutoFilter (a sheet's filter) and in TableSpec (a table's); filter_apply.h
// evaluates them; calc_io reads and writes them (xlsx_read_filter.cpp,
// xlsx_write_filter.cpp); the app's undo snapshot and recovery journal carry
// them through AutoFilter / TableSpec. A field added here must be added to
// all of those, or it silently stops travelling.
//
// Qt Core only.

#include "value.h"

#include <QList>
#include <QString>
#include <QStringList>

#include <optional>

namespace QindaOffice::Calc {

// ---- sorting ---------------------------------------------------------------

// One <sortCondition>: the key cells (a column's body, or a row's when the
// sort runs left to right), the direction, and what is sorted on.
struct SortCondition {
    enum class By : quint8 { Value, CellColor, FontColor, Icon };
    CellRange ref;
    // For a colour or an icon the file's `descending` says where the chosen
    // colour or icon goes: false On Top, true On Bottom.
    bool descending = false;
    By by = By::Value;
    // A custom list the order follows (the items joined with ',', as the file
    // keeps them); empty: none.
    QString customList;
    // CellColor / FontColor: the colour that is moved; nullopt is "No Cell
    // Color" / "Automatic". `dxfId` is the source package's dxf it was read
    // from (-1: none), kept so an unchanged condition keeps its id.
    std::optional<Rgb> color;
    int dxfId = -1;
    // Icon: the set and the icon's place in it (0 is the lowest band). An
    // iconId at or past the set's size is "No Cell Icon".
    QString iconSet;
    int iconId = 0;
    bool operator==(const SortCondition &) const = default;
};

// <sortState>: the last sort of a filter's or a table's range, which Excel
// shows as the arrow on the sorted header's button and offers again in the
// Sort dialog; Reapply sorts by it.
struct SortState {
    CellRange ref;                 // the sorted body (header row left out)
    bool columnSort = false;       // sorted left to right
    bool caseSensitive = false;
    QString sortMethod;            // "", "stroke" or "pinYin" (as the file)
    QList<SortCondition> conditions;
    bool operator==(const SortState &) const = default;
};

// ---- filtering -------------------------------------------------------------

// <dateGroupItem>: a year, a month of a year, a day, an hour … that the
// column's checked dates fall in. The grouping says how many of the fields
// count (year only; year and month; year, month and day …).
struct FilterDateItem {
    enum class Grouping : quint8 { Year, Month, Day, Hour, Minute, Second };
    Grouping grouping = Grouping::Day;
    int year = 0;
    int month = 0;
    int day = 0;
    int hour = 0;
    int minute = 0;
    int second = 0;
    bool operator==(const FilterDateItem &) const = default;
};

// <customFilter>: `operator` and the value as text (a number's digits, a
// date's serial, or a pattern with the wildcards ? and * and ~ to escape).
struct FilterCustom {
    enum class Op : quint8 { Equal, LessThan, LessThanOrEqual, NotEqual, GreaterThanOrEqual, GreaterThan };
    Op op = Op::Equal;
    QString value;
    bool operator==(const FilterCustom &) const = default;
};

// One column's criteria — Excel allows exactly one kind per column.
struct FilterColumn {
    enum class Kind : quint8 {
        None,    // buttons only (hiddenButton / showButton are the file's)
        Values,  // <filters>: the checked items
        Custom,  // <customFilters>: one or two conditions
        Top10,   // <top10>
        Dynamic, // <dynamicFilter>
        Color,   // <colorFilter>
        Icon,    // <iconFilter>
    };
    Kind kind = Kind::None;

    // Values: the checked items' display texts (<filter val>), whether blank
    // cells pass (<filters blank="1">) and the checked dates (<dateGroupItem>).
    QStringList values;
    bool blank = false;
    QList<FilterDateItem> dates;

    // Custom: one or two conditions, joined by AND (the file's and="1") or OR.
    QList<FilterCustom> custom;
    bool customAnd = false;

    // Top10: the n (or the percent) of the top (or the bottom) values.
    // `cutoff` is the file's filterVal — what the last application found.
    bool top = true;
    bool percent = false;
    double count = 10.0;
    double cutoff = 0.0;

    // Dynamic: ST_DynamicFilterType's name — aboveAverage, belowAverage,
    // today, thisWeek, nextQuarter, yearToDate, Q1 … Q4, M1 … M12 and the
    // rest; `from` / `to` are the file's val / maxVal (a date period's first
    // and last serial, or the average) as last applied.
    QString dynamicType;
    double from = 0.0;
    double to = 0.0;

    // Color: the cell's fill (cellColor) or the font's colour; nullopt is "No
    // Fill" / "Automatic". `dxfId` as in SortCondition.
    bool cellColor = true;
    std::optional<Rgb> color;
    int dxfId = -1;

    // Icon: a conditional-format icon set and its zero-based icon index.
    // -1 means iconId was absent in CT_IconFilter (No Cell Icon).
    QString iconSet;
    int iconId = 0;

    // <filterColumn showButton="0"> hides this column's dropdown button.
    bool showButton = true;

    [[nodiscard]] bool isActive() const { return kind != Kind::None; }
    bool operator==(const FilterColumn &) const = default;
};

} // namespace QindaOffice::Calc
