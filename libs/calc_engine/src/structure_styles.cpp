// SPDX-License-Identifier: GPL-3.0-or-later
// Whole-row and whole-column default formats through a structural edit
// (structure_internal.h, M107, D-124).

#include "sheet.h"
#include "structure_internal.h"

namespace QindaOffice::Calc::StructureMath {

void moveSheetDefaultStyles(Sheet &sheet, const StructureEdit &edit)
{
    if (!sheet.hasDefaultFormats()) {
        return;
    }
    const Band band = bandOf(edit);
    const bool rows = editsRows(edit);
    const QHash<qint32, qint32> &in = rows ? sheet.rowStyleIds() : sheet.columnStyleIds();
    QHash<qint32, qint32> out;
    out.reserve(in.size());
    for (const auto &[index, id] : in.asKeyValueRange()) {
        const qint32 moved = movedIndex(index, band);
        if (moved >= 0) {
            out.insert(moved, id);
        }
    }
    // New lines are formatted like the one before them, as Excel's insert does.
    if (band.insert && band.at > 0) {
        if (const auto before = in.constFind(band.at - 1); before != in.constEnd()) {
            for (qint32 k = 0; k < band.count; ++k) {
                out.insert(band.at + k, before.value());
            }
        }
    }
    if (rows) {
        sheet.setRowStyleIds(std::move(out));
    } else {
        sheet.setColumnStyleIds(std::move(out));
    }
}

} // namespace QindaOffice::Calc::StructureMath
