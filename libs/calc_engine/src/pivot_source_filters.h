// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "pivot.h"
#include "pivot_source_filter.h"
#include <QHash>
#include <QSet>
#include <QVector>

namespace QindaOffice::Calc {
struct PivotSourceFilterDomain {
    // Applied before calculated items: filters on fields not displayed on an
    // axis, and raw timeline date predicates on grouped/ungrouped fields.
    QVector<bool> sourceAllowed;
    // Applied with normal hidden-axis members after calculated-item evaluation,
    // so an explicit named operand remains available when its item is hidden.
    QHash<qint32, QSet<qint32>> hiddenAxisItems;
    QString problem;
};
[[nodiscard]] PivotSourceFilterDomain preparePivotSourceFilters(const PivotCache &cache, const PivotTable &pivot,
                                                                 const QList<PivotSourceFilter> &filters);
[[nodiscard]] QString pivotSourceItemKey(const Value &value);
} // namespace QindaOffice::Calc
