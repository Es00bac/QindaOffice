// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "chart_spec.h"
#include "pivot_edit.h"

namespace QindaOffice::Calc {
[[nodiscard]] PivotRef pivotChartRef(const Workbook &book, const ChartSpec &chart);
[[nodiscard]] bool pivotChartKindAllowed(const QString &kindId);
// A normal office_chart document whose source is the pivot. Totals and
// subtotal lines never become chart points; source values are live references.
[[nodiscard]] std::optional<ChartSpec> makePivotChart(const Workbook &book, const PivotRef &ref,
                                                     const QString &kindId, QString *error = nullptr);
// Called after a pivot's render changes. Updates data and c:pivotSource while
// retaining chart/series formatting. Does not touch unmodelled pivot sources.
void refreshPivotCharts(Workbook &book, const PivotRef &ref, const QString &previousName = {});
// A deleted source leaves a static ordinary chart with its last displayed
// data, rather than dangling references to cells another edit may reuse.
void detachOrphanPivotCharts(Workbook &book);
} // namespace QindaOffice::Calc
