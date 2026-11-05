// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "pivot_edit.h"

namespace QindaOffice::Calc {
// Native calculated-item authoring. Every operation prepares all connected
// reports before changing the cache or cells. Caller owns protection and Undo.
// item=-1 adds; an existing item must be calculated, never a source member.
bool setPivotCalculatedItem(Workbook &book, const PivotRef &ref, qint32 field, qint32 item,
                            const QString &name, const QString &formula, QString *error = nullptr);
bool removePivotCalculatedItem(Workbook &book, const PivotRef &ref, qint32 field, qint32 item,
                               QString *error = nullptr);
// Add/modify an exact cell/intersection rule, optionally restricted to a source
// value field. An empty formula removes that scoped override.
bool setPivotItemRule(Workbook &book, const PivotRef &ref, const QList<PivotItemScope> &scope,
                      qint32 dataField, const QString &formula, QString *error = nullptr);
struct PivotItemRuleEdit {
    QList<PivotItemScope> scope;
    qint32 dataField = -1;
    QString formula;
};
bool setPivotItemRules(Workbook &book, const PivotRef &ref, const QList<PivotItemRuleEdit> &edits,
                       QString *error = nullptr);
bool movePivotItemRule(Workbook &book, const PivotRef &ref, qint32 from, qint32 to, QString *error = nullptr);
struct PivotItemCellRule {
    QList<PivotItemScope> scope;
    qint32 dataField = -1; // source/cache field, not the report data-field position
    qint32 ruleIndex = -1;
    QString formula;
};
// Only a calculated member's leaf value cell can override a rule. Subtotals,
// grand totals and labels are not formula-entry targets.
[[nodiscard]] std::optional<PivotItemCellRule> pivotItemCellRule(const Workbook &book, const PivotRef &ref,
                                                                 const CellAddr &cell);
} // namespace QindaOffice::Calc
