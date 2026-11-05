// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "value.h"
#include <QList>
#include <QString>
#include <QUuid>
#include <optional>

namespace QindaOffice::Calc {
// Shared selectors distribute the same typed filter to every connected report.
// This value is snapshot/recovery state: cache indexes may change on refresh,
// but named source fields and typed members retain their identity. The selector
// command updates its cache and every report atomically before observers run.
struct PivotSourceFilter {
    QUuid selector;
    QString field;
    bool all = true;
    bool rawValues = false; // timeline predicates bypass displayed date grouping
    QList<Value> selected;
    // A timeline tests raw source serials, including when the displayed field
    // is grouped. The exclusive upper bound includes all times on the last day.
    std::optional<double> dateFrom;
    std::optional<double> dateUntil;
    bool operator==(const PivotSourceFilter &) const = default;
};
} // namespace QindaOffice::Calc
