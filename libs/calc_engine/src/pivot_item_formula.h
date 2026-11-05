// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "parser.h"
#include "pivot.h"
#include <optional>

namespace QindaOffice::Calc {

// A calculated-item formula names members, not worksheet cells. Named members
// use cache item indices; positional members are resolved against the report's
// visible order at evaluation time. A tuple changes several field coordinates.
struct PivotItemReference {
    enum class Kind { Named, Position, Relative };
    qint32 field = -1;
    qint32 item = -1; // Named: cache item; Position: 1-based; Relative: signed offset
    Kind kind = Kind::Named;
    bool operator==(const PivotItemReference &) const = default;
};
using PivotItemTuple = QList<PivotItemReference>;

struct PivotItemFormula {
    NodePtr expression;
    QList<PivotItemTuple> references;
    QString problem;
    [[nodiscard]] bool isValid() const { return expression && problem.isEmpty(); }
};

// MS-OI29500 3.2.3.1.8.2: plain/quoted names, Field[Item], absolute and
// signed-relative positions, and intersections such as 'April North'.
// Compilation is independent of a workbook and never resolves a cell/name.
[[nodiscard]] PivotItemFormula compilePivotItemFormula(const PivotCache &cache, const QString &formula);
// The caller owns coordinate substitution, solve order and cycle detection.
// The resolver is called synchronously; neither callback nor result is retained.
[[nodiscard]] Value evaluatePivotItemFormula(const PivotItemFormula &formula,
                                             const std::function<Value(const PivotItemTuple &)> &resolve);
// Rename a member's symbolic operands, or replace a deleted operand with
// #NAME?. String literals and positional references are preserved.
[[nodiscard]] QString rewritePivotItemFormula(const PivotCache &cache, const QString &formula,
                                               qint32 field, qint32 item, const std::optional<QString> &name);
} // namespace QindaOffice::Calc
