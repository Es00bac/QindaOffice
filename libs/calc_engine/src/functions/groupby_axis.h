// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// The grouping engine under GROUPBY and PIVOTBY (M102, D-118): rows of key
// values become an ordered list of output lines - leaf groups, subtotals
// and a grand total - that either function lays out. Internal to
// calc_engine.
//
// Semantics, shared by the two functions (Microsoft's documentation of
// GROUPBY / PIVOTBY, where it speaks; the engine's choice where it does not,
// stated here):
//  * A group is the set of rows with the same key (numbers by value, text
//    without regard to case, a blank is its own group). Groups come out
//    in the order of the sort keys; with none given the first field
//    ascending, then the next within it, as a PivotTable does.
//  * Relationship 0 (hierarchy): field 1 groups the rows, field 2 groups
//    within each, and so on; a sort key for field j orders the groups of
//    level j inside their parent. Relationship 1 (table): one group per
//    distinct COMBINATION of the fields, sorted as a table.
//  * A sort key beyond the fields names an output value: groups are
//    ordered by the aggregate of their rows, at the level of the group
//    (a parent by its own total, not by its children's).
//  * total_depth 0: no totals; 1: a grand total; n >= 2: a subtotal after
//    each group of levels 1 .. n-1 as well; negative depths put the totals
//    first (a subtotal before its group) instead of last. Relationship 1
//    has the grand total only.

#include "functions.h"

#include <functional>

namespace QindaOffice::Calc::Grouping {

struct SortKey {
    int column = 0;        // 1-based: the fields first, then the output values
    bool descending = false;
};

struct AxisSpec {
    int fields = 0;
    bool hierarchy = true;
    int totalDepth = 1;
    QVector<SortKey> sort;
};

struct Entry {
    enum class Kind { Leaf, Subtotal, Total };
    Kind kind = Kind::Leaf;
    int level = 0;            // Leaf: the number of fields; Subtotal: the prefix length; Total: 0
    QVector<Value> key;       // the keys of the first `level` fields
    QVector<int> rows;        // the data rows the entry covers
    QVector<bool> showLabel;  // hierarchy: per field, draw its label on this line (first of its group)
};

// Aggregate of `rows` for output value `index` (0-based), used to order
// groups by value.
using Metric = std::function<Value(const QVector<int> &rows, int index)>;

// The lines for `keys` (one QVector<Value> of `fields` keys per data row).
[[nodiscard]] QVector<Entry> buildAxis(const QVector<QVector<Value>> &keys, const AxisSpec &spec, const Metric &metric);

// How two values order in a sort: numbers, then text (no case), then
// logicals, then errors, blanks last.
[[nodiscard]] int compareForGrouping(const Value &a, const Value &b);

// The key that decides whether two rows are in one group.
[[nodiscard]] QString groupKey(const Value &value);

} // namespace QindaOffice::Calc::Grouping
