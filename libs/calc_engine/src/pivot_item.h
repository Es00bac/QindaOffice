// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "value.h"

#include <QByteArray>
#include <QList>
#include <QString>
#include <array>

namespace QindaOffice::Calc {

// A native calculated-item rule can apply to one member or to an
// intersection of members. Indices address cache/display items, not positions
// in a report. Scope stays separate from the formula's positional references.
struct PivotItemScope {
    qint32 field = -1;
    QList<qint32> items;
    bool selected = true;
    bool operator==(const PivotItemScope &) const = default;
};

struct PivotCalculatedItem {
    // Optional measure restriction: cache field index, NOT the dimension
    // containing the calculated member (identified by scope + sharedItems f).
    qint32 dataField = -1;
    QString formula;
    QList<PivotItemScope> scope;
    QByteArray extensions;
    bool operator==(const PivotCalculatedItem &) const = default;
};

// Calculated items support these six independent summary statistics. Counts
// can be fractional after a formula, so they cannot use PivotAcc's qint64
// source-record counters. The values are derived and never serialized.
enum class PivotItemStat : quint8 { Sum, Count, CountNums, Min, Max, Product };
using PivotItemValues = std::array<Value, 6>;
} // namespace QindaOffice::Calc
