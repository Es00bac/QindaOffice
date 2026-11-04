// SPDX-License-Identifier: GPL-3.0-or-later
#include "range_revision.h"

#include "sheet.h"
#include "structure_cells_internal.h"
#include "structure_internal.h"

namespace QindaOffice::Calc {

class RangeRevisionNode
{
  public:
    RangeRevision parent;
    quint64 depth = 0;
    RangeRevisionEdit edit;
    ~RangeRevisionNode()
    {
        // AGENT-GUARD: a long macro must not recursively destroy tens of
        // thousands of parent nodes and exhaust the C++ stack at shutdown.
        while (parent && parent.use_count() == 1) {
            auto previous = std::move(parent->parent);
            parent = std::move(previous);
        }
    }
};

RangeRevision newRangeRevision()
{
    return std::make_shared<RangeRevisionNode>();
}

RangeRevision nextRangeRevision(RangeRevision parent, const RangeRevisionEdit &edit)
{
    auto node = newRangeRevision();
    node->depth = parent ? parent->depth + 1 : 0;
    node->parent = std::move(parent);
    node->edit = edit;
    return node;
}

namespace {
StructureEdit inverse(StructureEdit e)
{
    switch (e.op) {
    case StructureOp::InsertRows:
        e.op = StructureOp::RemoveRows;
        break;
    case StructureOp::RemoveRows:
        e.op = StructureOp::InsertRows;
        break;
    case StructureOp::InsertColumns:
        e.op = StructureOp::RemoveColumns;
        break;
    case StructureOp::RemoveColumns:
        e.op = StructureOp::InsertColumns;
        break;
    }
    return e;
}

CellShiftEdit inverse(CellShiftEdit e)
{
    switch (e.kind) {
    case CellShiftKind::InsertDown:
        e.kind = CellShiftKind::DeleteUp;
        break;
    case CellShiftKind::DeleteUp:
        e.kind = CellShiftKind::InsertDown;
        break;
    case CellShiftKind::InsertRight:
        e.kind = CellShiftKind::DeleteLeft;
        break;
    case CellShiftKind::DeleteLeft:
        e.kind = CellShiftKind::InsertRight;
        break;
    }
    return e;
}

CellMove inverse(const CellMove &e)
{
    return {e.sheet, translatedRange(e.from, e.to.row - e.from.topLeft.row, e.to.col - e.from.topLeft.col),
            e.from.topLeft};
}

QList<CellRange> mapped(const QList<CellRange> &areas, const RangeRevisionEdit &edit, bool backwards)
{
    // Build a cell map once for the complete union, not once per area.
    const auto map = std::visit(
        [&](auto e) -> std::function<std::optional<RangeRef>(RangeRef)> {
            if (backwards)
                e = inverse(e);
            using Edit = decltype(e);
            if constexpr (std::is_same_v<Edit, StructureEdit>) {
                return [e](RangeRef ref) -> std::optional<RangeRef> {
                    return StructureMath::adjustRef(ref, e, true, {}) ? std::optional<RangeRef>(ref) : std::nullopt;
                };
            } else if constexpr (std::is_same_v<Edit, CellShiftEdit>)
                return CellRemap::shiftMap(e).reference;
            else
                return CellRemap::moveMap(e).reference;
        },
        edit);
    QList<CellRange> result;
    for (const auto &area : areas) {
        RangeRef ref;
        ref.range = area;
        ref.wholeRows = area.topLeft.col == 0 && area.bottomRight.col == Sheet::kMaxCols - 1;
        ref.wholeCols = area.topLeft.row == 0 && area.bottomRight.row == Sheet::kMaxRows - 1;
        if (auto next = map(ref)) {
            auto r = next->range;
            r.bottomRight.row = std::min(r.bottomRight.row, Sheet::kMaxRows - 1);
            r.bottomRight.col = std::min(r.bottomRight.col, Sheet::kMaxCols - 1);
            if (r.isValid())
                result.append(r);
        }
    }
    return result;
}
} // namespace

std::optional<QList<CellRange>> resolveRangeRevision(const RangeRevision &from, const RangeRevision &to,
                                                     const QList<CellRange> &areas)
{
    if (!from || !to)
        return std::nullopt;
    auto a = from;
    auto b = to;
    QList<RangeRevision> forward;
    QList<CellRange> result = areas;
    while (a != b) {
        if (a->depth >= b->depth) {
            if (!a->parent)
                return std::nullopt;
            result = mapped(result, a->edit, true);
            a = a->parent;
        } else {
            if (!b->parent)
                return std::nullopt;
            forward.append(b);
            b = b->parent;
        }
    }
    for (auto it = forward.crbegin(); it != forward.crend(); ++it)
        result = mapped(result, (*it)->edit, false);
    return result;
}

} // namespace QindaOffice::Calc
