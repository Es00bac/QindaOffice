// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "selector_edit.h"

namespace QindaOffice::Calc {
struct SelectorRequest {
    SelectorKind kind = SelectorKind::Slicer;
    PivotRef pivot;       // pivot source, or invalid for a table slicer
    QString tableName;
    QString fieldName;
    DrawingAnchor placement;
};
// Insert Slicer/Timeline's checked fields are one transaction. Existing shared
// caches for the same source/field/kind are reused; every view has a fresh id.
// Empty result with error means no cache, name, drawing or report was changed.
[[nodiscard]] QList<QUuid> createSelectors(Workbook &book, const QList<SelectorRequest> &requests,
                                           QString *error = nullptr);
// Worksheet duplication: copied pivots join existing shared filter caches;
// slicers over copied tables get new caches for the new table identities.
bool copySheetSelectors(Workbook &book, qint32 source, qint32 target,
                         const QHash<QUuid, QUuid> &pivots, const QHash<QString, QString> &tables,
                         QString *error = nullptr);
} // namespace QindaOffice::Calc
