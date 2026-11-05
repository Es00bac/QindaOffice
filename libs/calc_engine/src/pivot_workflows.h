// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "pivot_edit.h"

namespace QindaOffice::Calc {

// M112: deterministic recommendations over the actual source's types and
// cardinalities. The suggested definition remains an ordinary editable pivot.
struct PivotRecommendation {
    QString title;
    PivotTable layout;
    QString preview;
};
[[nodiscard]] QList<PivotRecommendation> recommendPivots(const Workbook &book, const PivotSource &source,
                                                        QString *error = nullptr);

// One new worksheet per visible item of a report filter, sharing the source
// cache and retaining all other settings. Prepares every result before adding
// any sheet. No mutation on failure. The document layer owns undo/protection.
[[nodiscard]] QList<PivotRef> createPivotReportPages(Workbook &book, const PivotRef &ref, qint32 field,
                                                    QString *error = nullptr);

} // namespace QindaOffice::Calc
