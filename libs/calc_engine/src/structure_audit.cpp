// SPDX-License-Identifier: GPL-3.0-or-later
// Ignored errors and watched cells under structural edits (M104, D-121): the
// sheet's <ignoredErrors> ranges and <cellWatches> cells move with the rows
// and columns they sit in, and go when those do.

#include "structure_internal.h"

#include "sheet.h"
#include "workbook.h"

namespace QindaOffice::Calc::StructureMath {

void moveAuditState(Workbook &book, const StructureEdit &edit)
{
    Sheet &sheet = book.sheetAt(edit.sheet);
    const Band band = bandOf(edit);
    const bool rows = editsRows(edit);
    QList<IgnoredError> errors;
    for (IgnoredError entry : sheet.ignoredErrors()) {
        QList<CellRange> kept;
        for (CellRange range : std::as_const(entry.ranges)) {
            qint32 &lo = rows ? range.topLeft.row : range.topLeft.col;
            qint32 &hi = rows ? range.bottomRight.row : range.bottomRight.col;
            if (movedSpan(lo, hi, band)) {
                kept.append(range);
            }
        }
        if (!kept.isEmpty()) {
            entry.ranges = kept;
            errors.append(entry);
        }
    }
    sheet.setIgnoredErrors(std::move(errors));
    QList<CellAddr> watches;
    for (CellAddr addr : sheet.watches()) {
        qint32 &index = rows ? addr.row : addr.col;
        index = movedIndex(index, band);
        if (index >= 0) {
            watches.append(addr);
        }
    }
    sheet.setWatches(std::move(watches));
}

} // namespace QindaOffice::Calc::StructureMath
