// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "selector_edit.h"
namespace QindaOffice::Calc {
// Ordinary PivotTable field controls share their manual/date selection with
// every connected selector. Caller preflights protection for returned reports,
// then supplies the edited report as applySelectorChanges' override.
QList<SelectorChange> selectorChangesForPivot(const Workbook &, const PivotTable &before, const PivotTable &after);
// Selection propagates through overlapping selector connections. Presentation
// settings and connection membership remain local to their own cache.
bool expandSelectorChanges(const Workbook &, const QList<SelectorChange> &, QList<SelectorChange> *, QString *error);
}
