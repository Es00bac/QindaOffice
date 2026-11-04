// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "structure.h"
#include "structure_cells.h"

#include <QUuid>
#include <memory>
#include <optional>
#include <variant>

namespace QindaOffice::Calc {

// Opaque, immutable structural history, owned by a workbook, held references and
// in-memory undo snapshots. No sheet/workbook pointers and no file serialization.
// A freshly loaded/recovered workbook starts a new lineage. Thread-confined
// with the owning workbook, like the sheet model itself.
class RangeRevisionNode;
using RangeRevision = std::shared_ptr<RangeRevisionNode>;
using RangeRevisionEdit = std::variant<StructureEdit, CellShiftEdit, CellMove>;

[[nodiscard]] RangeRevision newRangeRevision();
[[nodiscard]] RangeRevision nextRangeRevision(RangeRevision, const RangeRevisionEdit &,
    const QUuid &sourceSheet = {}, const QUuid &targetSheet = {});
struct RangeLocation {
    QUuid sheet;
    QList<CellRange> areas;
};
// nullopt: unrelated lineage or areas now spanning multiple worksheets,
// which one Excel Range cannot represent. Empty areas: all cells were deleted.
[[nodiscard]] std::optional<RangeLocation> resolveRangeLocation(
    const RangeRevision &from, const RangeRevision &to, const RangeLocation &location);
// Resolves from the original anchor, including across undo/redo branches, so
// a temporarily deleted reference can revive when its original cells return.
// nullopt: unrelated sheet incarnation; empty list: all referenced cells gone.
// No input or workbook is mutated. Whole lines keep the fixed grid extent.
[[nodiscard]] std::optional<QList<CellRange>> resolveRangeRevision(const RangeRevision &from, const RangeRevision &to,
                                                                   const QList<CellRange> &areas);

} // namespace QindaOffice::Calc
