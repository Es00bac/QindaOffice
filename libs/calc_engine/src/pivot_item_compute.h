// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "pivot_compute.h"

namespace QindaOffice::Calc {
inline constexpr std::array<PivotFunction, 6> kPivotItemFunctions{
    PivotFunction::Sum, PivotFunction::Count, PivotFunction::CountNums,
    PivotFunction::Min, PivotFunction::Max, PivotFunction::Product};
using PivotItemAccumulators = std::array<PivotAcc, 6>;

struct PivotComputedItemRecord {
    QVector<qint32> items; // index-aligned with PivotComputedItemRecords::fields
    QVector<PivotItemValues> values; // index-aligned with the report's data fields
};
struct PivotComputedItemRecords {
    QList<qint32> fields;
    QList<PivotComputedItemRecord> records;
    QString problem;
    bool positionReferences = false;
};

[[nodiscard]] bool pivotItemFunctionAllowed(PivotFunction function);
[[nodiscard]] QString pivotItemsProblem(const PivotCache &cache, const PivotTable &pivot);
// Compute virtual leaf records without changing the cache's source records.
// Source members remain available to named references even when hidden in the
// report; the ordinary pivot filter pipeline decides which virtual records show.
[[nodiscard]] PivotComputedItemRecords computePivotItemRecords(const PivotCache &cache, const PivotTable &pivot,
                                                               const PivotResult *positionDomain = nullptr);
[[nodiscard]] PivotItemValues combinePivotItemTotals(const PivotAcc &source, const PivotItemAccumulators &calculated);
} // namespace QindaOffice::Calc
