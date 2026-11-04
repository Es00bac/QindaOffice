// SPDX-License-Identifier: GPL-3.0-or-later
// Data ▸ Group ▸ Auto Outline and Ungroup ▸ Clear Outline (subtotal.h, M108,
// D-125).

#include "subtotal.h"

#include "workbook.h"

#include <QSet>

#include <algorithm>

namespace QindaOffice::Calc {

namespace {

// The cell ranges a formula reads on `sheetName`'s sheet (an unqualified
// reference is the formula's own sheet).
void collectRefs(const NodePtr &node, const QString &sheetName, QList<CellRange> *out)
{
    if (!node) {
        return;
    }
    if (node->kind == Node::Kind::Ref && !node->ref.isExternal() && !node->ref.isSpan() && !node->ref.wholeRows
        && !node->ref.wholeCols
        && (node->ref.sheet.isEmpty() || unquotedSheetName(node->ref.sheet).compare(sheetName, Qt::CaseInsensitive) == 0)) {
        out->append(node->ref.range);
    }
    collectRefs(node->left, sheetName, out);
    collectRefs(node->right, sheetName, out);
    for (const NodePtr &arg : node->args) {
        collectRefs(arg, sheetName, out);
    }
}

CellRange usedArea(const Sheet &sheet)
{
    CellRange area{{0, 0}, {0, 0}};
    bool any = false;
    for (const auto &[key, cell] : sheet.cells().asKeyValueRange()) {
        Q_UNUSED(cell)
        const CellAddr at{qint32(key & 0xffffffffu), qint32(key >> 32)};
        if (!any) {
            area = {at, at};
            any = true;
        }
        area.topLeft.row = std::min(area.topLeft.row, at.row);
        area.topLeft.col = std::min(area.topLeft.col, at.col);
        area.bottomRight.row = std::max(area.bottomRight.row, at.row);
        area.bottomRight.col = std::max(area.bottomRight.col, at.col);
    }
    return area;
}

// A group of lines and the summary line that adds them up.
struct Group {
    qint32 lo = 0;
    qint32 hi = 0;
    qint32 summary = 0;
    bool operator==(const Group &) const = default;
};

// A summary that adds up other summaries covers the lines they cover: the
// grand total over two subtotals groups the sections' detail rows too, which
// nest one level deeper (what Excel's Auto Outline makes of a report).
void closeOverInnerGroups(QList<Group> *groups)
{
    for (bool changed = true; changed;) {
        changed = false;
        for (Group &outer : *groups) {
            for (const Group &inner : std::as_const(*groups)) {
                if (&inner != &outer && inner.summary >= outer.lo && inner.summary <= outer.hi
                    && (inner.lo < outer.lo || inner.hi > outer.hi)) {
                    outer.lo = std::min(outer.lo, inner.lo);
                    outer.hi = std::max(outer.hi, inner.hi);
                    changed = true;
                }
            }
        }
    }
}

bool within(qint32 lo, qint32 hi, qint32 from, qint32 to)
{
    return lo >= from && hi <= to;
}

} // namespace

void clearOutline(Sheet &sheet, const std::optional<CellRange> &range)
{
    const bool whole = !range.has_value() || range->topLeft == range->bottomRight;
    SheetOutline outline = sheet.outline();
    for (const OutlineAxis axis : {OutlineAxis::Rows, OutlineAxis::Columns}) {
        const qint32 lo = whole ? 0 : (axis == OutlineAxis::Rows ? range->topLeft.row : range->topLeft.col);
        const qint32 hi = whole ? Sheet::kMaxRows : (axis == OutlineAxis::Rows ? range->bottomRight.row : range->bottomRight.col);
        QMap<qint32, LineOutline> &lines = outline.lines(axis);
        for (auto it = lines.begin(); it != lines.end();) {
            if (it.key() >= lo && it.key() <= hi) {
                it.value().level = 0;
                it.value().collapsed = false;
                it.value().hidden = it.value().hidden && it.value().filtered; // what a group hid is shown again
            }
            it = it.value().isDefault() ? lines.erase(it) : std::next(it);
        }
    }
    sheet.setOutline(outline);
}

int autoOutline(Workbook &book, qint32 sheetIndex, const std::optional<CellRange> &range)
{
    if (sheetIndex < 0 || sheetIndex >= book.sheetCount()) {
        return 0;
    }
    Sheet &sheet = book.sheetAt(sheetIndex);
    const bool whole = !range.has_value() || range->topLeft == range->bottomRight;
    const CellRange area = whole ? usedArea(sheet) : *range;
    clearOutline(sheet, whole ? std::nullopt : range);
    SheetOutline outline = sheet.outline();
    const bool below = outline.summaryBelow;
    const bool right = outline.summaryRight;

    // Each summary line and the span of lines it adds up, from the formulas.
    QList<Group> rowGroups;
    QList<Group> colGroups;
    for (const auto &[key, cell] : sheet.cells().asKeyValueRange()) {
        if (!cell.ast) {
            continue;
        }
        const CellAddr at{qint32(key & 0xffffffffu), qint32(key >> 32)};
        if (!area.contains(at)) {
            continue;
        }
        QList<CellRange> refs;
        collectRefs(cell.ast, sheet.name(), &refs);
        // The lines the formula adds up, on the detail side of this one: all
        // before it (after it, with summaries above) and touching it.
        qint32 rowLo = -1;
        qint32 rowHi = -1;
        qint32 colLo = -1;
        qint32 colHi = -1;
        for (const CellRange &ref : refs) {
            if (below ? ref.bottomRight.row < at.row : ref.topLeft.row > at.row) {
                rowLo = rowLo < 0 ? ref.topLeft.row : std::min(rowLo, ref.topLeft.row);
                rowHi = std::max(rowHi, ref.bottomRight.row);
            }
            if (right ? ref.bottomRight.col < at.col : ref.topLeft.col > at.col) {
                colLo = colLo < 0 ? ref.topLeft.col : std::min(colLo, ref.topLeft.col);
                colHi = std::max(colHi, ref.bottomRight.col);
            }
        }
        // The detail must end where the summary starts.
        const bool rowsMeet = below ? rowHi == at.row - 1 : rowLo == at.row + 1;
        const bool colsMeet = right ? colHi == at.col - 1 : colLo == at.col + 1;
        if (rowLo >= 0 && rowsMeet && within(rowLo, rowHi, area.topLeft.row, area.bottomRight.row)) {
            const Group g{rowLo, rowHi, at.row};
            if (!rowGroups.contains(g)) {
                rowGroups.append(g);
            }
        }
        if (colLo >= 0 && colsMeet && within(colLo, colHi, area.topLeft.col, area.bottomRight.col)) {
            const Group g{colLo, colHi, at.col};
            if (!colGroups.contains(g)) {
                colGroups.append(g);
            }
        }
    }
    closeOverInnerGroups(&rowGroups);
    closeOverInnerGroups(&colGroups);
    int made = 0;
    for (const Group &g : std::as_const(rowGroups)) {
        made += groupLines(outline, OutlineAxis::Rows, g.lo, g.hi) ? 1 : 0;
    }
    for (const Group &g : std::as_const(colGroups)) {
        made += groupLines(outline, OutlineAxis::Columns, g.lo, g.hi) ? 1 : 0;
    }
    sheet.setOutline(outline);
    return made;
}

} // namespace QindaOffice::Calc
