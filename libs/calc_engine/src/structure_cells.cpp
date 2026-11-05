// SPDX-License-Identifier: GPL-3.0-or-later
#include "drawing_objects.h"
#include "structure_cells.h"

#include "structure_cells_internal.h"
#include "structure_cross_internal.h"

#include "sheet.h"
#include "structure_internal.h"
#include "workbook.h"
#include "drawing_objects.h"
#include "drawing_geometry.h"

#include <algorithm>

namespace QindaOffice::Calc {

namespace CellRemap {

namespace {

using StructureMath::Band;
using StructureMath::movedSpan;

// A reference through Insert / Delete Cells: it moves, grows or shrinks like a
// reference through a column (row) edit — but only when its rows (columns) lie
// wholly inside the block's stripe. A range only partly inside is left alone.
std::optional<RangeRef> shiftReference(RangeRef ref, const CellShiftEdit &e)
{
    if (ref.wholeRows || ref.wholeCols) {
        return ref;
    }
    const CellRange &b = e.block;
    const bool horizontal = e.kind == CellShiftKind::InsertRight || e.kind == CellShiftKind::DeleteLeft;
    const bool insert = e.kind == CellShiftKind::InsertRight || e.kind == CellShiftKind::InsertDown;
    const qint32 stripeLo = horizontal ? b.topLeft.row : b.topLeft.col;
    const qint32 stripeHi = horizontal ? b.bottomRight.row : b.bottomRight.col;
    const qint32 perpLo = horizontal ? ref.range.topLeft.row : ref.range.topLeft.col;
    const qint32 perpHi = horizontal ? ref.range.bottomRight.row : ref.range.bottomRight.col;
    if (perpLo < stripeLo || perpHi > stripeHi) {
        return ref;
    }
    const Band band{horizontal ? b.topLeft.col : b.topLeft.row,
                    horizontal ? b.bottomRight.col - b.topLeft.col + 1 : b.bottomRight.row - b.topLeft.row + 1, insert};
    qint32 &lo = horizontal ? ref.range.topLeft.col : ref.range.topLeft.row;
    qint32 &hi = horizontal ? ref.range.bottomRight.col : ref.range.bottomRight.row;
    if (!movedSpan(lo, hi, band)) {
        return std::nullopt;
    }
    const qint32 limit = (horizontal ? Sheet::kMaxCols : Sheet::kMaxRows) - 1;
    if (lo > limit) {
        return std::nullopt; // pushed off the sheet
    }
    hi = std::min(hi, limit);
    return ref;
}

} // namespace

Map shiftMap(const CellShiftEdit &e)
{
    const CellRange b = e.block;
    const bool horizontal = e.kind == CellShiftKind::InsertRight || e.kind == CellShiftKind::DeleteLeft;
    const bool insert = e.kind == CellShiftKind::InsertRight || e.kind == CellShiftKind::InsertDown;
    const qint32 w = b.bottomRight.col - b.topLeft.col + 1;
    const qint32 h = b.bottomRight.row - b.topLeft.row + 1;
    CellRange moved;
    qint32 dr = 0;
    qint32 dc = 0;
    if (horizontal) {
        moved = {{b.topLeft.row, insert ? b.topLeft.col : b.bottomRight.col + 1}, {b.bottomRight.row, Sheet::kMaxCols - 1}};
        dc = insert ? w : -w;
    } else {
        moved = {{insert ? b.topLeft.row : b.bottomRight.row + 1, b.topLeft.col}, {Sheet::kMaxRows - 1, b.bottomRight.col}};
        dr = insert ? h : -h;
    }
    Map map;
    map.sheet = e.sheet;
    if (moved.isValid()) {
        map.moved.append(moved);
        map.zone.append(moved);
    }
    map.zone.append(b);
    if (!insert) {
        map.gone.append(b);
    }
    map.cell = [=](const CellAddr &a) -> std::optional<CellAddr> {
        if (!insert && b.contains(a)) {
            return std::nullopt;
        }
        if (moved.isValid() && moved.contains(a)) {
            const CellAddr n{a.row + dr, a.col + dc};
            return n.row < Sheet::kMaxRows && n.col < Sheet::kMaxCols ? std::optional<CellAddr>(n) : std::nullopt;
        }
        return a;
    };
    map.drawingCell = [cell = map.cell, b, horizontal](const CellAddr &a) {
        if (const auto result = cell(a)) return *result;
        return horizontal ? CellAddr{a.row, b.topLeft.col} : CellAddr{b.topLeft.row, a.col};
    };
    map.pieces = [=](const CellRange &r) {
        QList<std::pair<CellRange, CellRange>> out;
        QList<CellRange> outside{r};
        if (moved.isValid()) {
            outside = subtractRange(outside, moved);
        }
        if (!insert) {
            outside = subtractRange(outside, b);
        }
        for (const CellRange &rect : std::as_const(outside)) {
            out.append({rect, rect});
        }
        if (moved.isValid()) {
            if (const std::optional<CellRange> in = intersectRanges(r, moved)) {
                CellRange n = translatedRange(*in, dr, dc);
                if (n.topLeft.row < Sheet::kMaxRows && n.topLeft.col < Sheet::kMaxCols) {
                    n.bottomRight.row = std::min(n.bottomRight.row, Sheet::kMaxRows - 1);
                    n.bottomRight.col = std::min(n.bottomRight.col, Sheet::kMaxCols - 1);
                    out.append({*in, n});
                }
            }
        }
        return out;
    };
    map.reference = [e](const RangeRef &ref) { return shiftReference(ref, e); };
    return map;
}

Map moveMap(const CellMove &m)
{
    const CellRange from = m.from;
    const qint32 dr = m.to.row - from.topLeft.row;
    const qint32 dc = m.to.col - from.topLeft.col;
    const CellRange dest = translatedRange(from, dr, dc);
    const QList<CellRange> dead = subtractRange(dest, from); // overwritten, and not themselves moved
    Map map;
    map.sheet = m.sheet;
    map.cutMove = true;
    map.moved.append(from);
    map.zone = {from, dest};
    map.gone = dead;
    map.cell = [=](const CellAddr &a) -> std::optional<CellAddr> {
        if (from.contains(a)) {
            return CellAddr{a.row + dr, a.col + dc};
        }
        for (const CellRange &rect : dead) {
            if (rect.contains(a)) {
                return std::nullopt;
            }
        }
        return a;
    };
    map.pieces = [=](const CellRange &r) {
        QList<std::pair<CellRange, CellRange>> out;
        for (const CellRange &rect : subtractRange(subtractRange(r, from), dest)) {
            out.append({rect, rect});
        }
        if (const std::optional<CellRange> in = intersectRanges(r, from)) {
            out.append({*in, translatedRange(*in, dr, dc)});
        }
        return out;
    };
    map.reference = [=](RangeRef ref) -> std::optional<RangeRef> {
        if (ref.wholeRows || ref.wholeCols) {
            return ref;
        }
        if (rangeContains(from, ref.range)) {
            ref.range = translatedRange(ref.range, dr, dc);
            return ref;
        }
        if (coveredBy(ref.range, dead)) {
            return std::nullopt;
        }
        return ref;
    };
    return map;
}

namespace {

bool touchesZone(const Map &map, const CellRange &range)
{
    for (const CellRange &rect : map.zone) {
        if (rangesOverlap(rect, range)) {
            return true;
        }
    }
    return false;
}

bool insideAny(const QList<CellRange> &rects, const CellRange &range)
{
    for (const CellRange &rect : rects) {
        if (rangeContains(rect, range)) {
            return true;
        }
    }
    return false;
}

// What both edits refuse, before anything changes.
QString commonRefusal(const Workbook &book, const Map &map, bool pushesOffSheet)
{
    const Sheet &sheet = book.sheetAt(map.sheet);
    if (sheet.isChartSheet()) {
        return QStringLiteral("A chart sheet has no cells.");
    }
    if (pushesOffSheet) {
        for (const DrawingAnchor &image : drawingAnchors(book)) {
            if (image.sheet != map.sheet || image.placement == DrawingAnchor::Placement::Free) continue;
            if (!map.cell({image.anchorRow, image.anchorCol})
                || (image.placement == DrawingAnchor::Placement::MoveAndSize && image.endRow >= 0 && image.endCol >= 0
                    && !map.cell({image.endRow, image.endCol})))
                return QStringLiteral("Cannot shift a drawing off of the worksheet.");
        }
        for (const auto &[packed, cell] : sheet.cells().asKeyValueRange()) {
            const CellAddr addr{qint32(packed & 0xffffffffu), qint32(packed >> 32)};
            if ((cell.hasFormula() || !isBlank(cell.value)) && !map.cell(addr).has_value() && !insideAny(map.gone, {addr, addr})) {
                return QStringLiteral("Cannot shift nonblank cells off of the worksheet.");
            }
        }
    }
    // An array formula changes, or goes, whole.
    for (const auto &[packed, cell] : sheet.cells().asKeyValueRange()) {
        Q_UNUSED(packed);
        if (cell.isArrayAnchor() && touchesZone(map, cell.arrayRange) && !insideAny(map.moved, cell.arrayRange)
            && !insideAny(map.gone, cell.arrayRange)) {
            return QStringLiteral("You can't change part of an array. Select the whole array formula to change or "
                                  "delete it, or edit it and press Ctrl+Shift+Enter.");
        }
    }
    for (const TableSpec &table : sheet.tables()) {
        if (touchesZone(map, table.range) && !insideAny(map.moved, table.range)) {
            return QStringLiteral("This operation is not allowed. The operation is attempting to shift cells in a table on your worksheet.");
        }
    }
    for (const CellRange &merge : sheet.merges()) {
        if (touchesZone(map, merge) && !insideAny(map.moved, merge) && !insideAny(map.gone, merge)) {
            return QStringLiteral("To do this, all the merged cells need to be the same size.");
        }
    }
    for (const PivotTable &pivot : sheet.pivots()) {
        if (touchesZone(map, pivot.extent)) {
            return QStringLiteral("We can't make this change for the selected cells because it will affect a PivotTable. "
                                  "Use the field list to change the report. If you are trying to insert or delete cells, "
                                  "move the PivotTable and try again.");
        }
    }
    for (const DataTableSpec &dataTable : sheet.dataTables()) {
        if (touchesZone(map, dataTable.ref)) {
            return QStringLiteral("Cannot change part of a data table.");
        }
    }
    for (const KeptRule &kept : sheet.keptRules()) {
        for (const CellRange &range : kept.ranges) {
            if (touchesZone(map, range)) {
                return QStringLiteral("Some conditional formats or validation rules here came from Excel and QindaCalc cannot move "
                                      "them yet. Clear them (or insert whole rows or columns) and try again.");
            }
        }
    }
    for (const SparklineGroup &group : sheet.sparklineGroups()) {
        for (const Sparkline &line : group.sparklines) {
            if (touchesZone(map, {line.location, line.location})) {
                return QStringLiteral("This operation is not allowed. The operation is attempting to shift cells that hold sparklines.");
            }
        }
    }
    const AutoFilter &filter = sheet.autoFilter();
    if (filter.range.isValid() && touchesZone(map, filter.range) && !insideAny(map.moved, filter.range)) {
        return QStringLiteral("This operation is not allowed. The operation is attempting to shift cells in a filtered range.");
    }
    return {};
}

// The cells themselves and what hangs on them: content, formats, notes, links,
// merges, the tables and filter that lie wholly in the moved region.
void moveSheetContents(Workbook &book, const Map &map)
{
    Sheet &sheet = book.sheetAt(map.sheet);
    QHash<quint64, Cell> cells;
    cells.reserve(sheet.cells().size());
    for (const auto &[packed, cell] : sheet.cells().asKeyValueRange()) {
        const CellAddr addr{qint32(packed & 0xffffffffu), qint32(packed >> 32)};
        const std::optional<CellAddr> to = map.cell(addr);
        if (!to.has_value()) {
            continue;
        }
        Cell copy = cell;
        if (copy.arrayRange.isValid()) {
            const std::optional<CellAddr> a = map.cell(copy.arrayRange.topLeft);
            const std::optional<CellAddr> z = map.cell(copy.arrayRange.bottomRight);
            copy.arrayRange = a && z ? CellRange{*a, *z} : CellRange{*to, *to};
        }
        cells.insert(to->key(), copy);
    }
    QHash<quint64, qint32> styles;
    styles.reserve(sheet.styleIds().size());
    for (const auto &[packed, id] : sheet.styleIds().asKeyValueRange()) {
        if (const auto to = map.cell({qint32(packed & 0xffffffffu), qint32(packed >> 32)})) {
            styles.insert(to->key(), id);
        }
    }
    QHash<quint64, CellComment> comments;
    for (const auto &[packed, comment] : sheet.comments().asKeyValueRange()) {
        if (const auto to = map.cell({qint32(packed & 0xffffffffu), qint32(packed >> 32)})) {
            comments.insert(to->key(), comment);
        }
    }
    QList<Hyperlink> links;
    for (const Hyperlink &link : sheet.hyperlinks()) {
        for (const auto &piece : map.pieces(link.range)) {
            Hyperlink moved = link;
            moved.range = piece.second;
            links.append(moved);
        }
    }
    QList<CellRange> merges;
    for (const CellRange &merge : sheet.merges()) {
        const auto pieces = map.pieces(merge);
        if (pieces.size() == 1 && pieces.first().first == merge) {
            merges.append(pieces.first().second);
        }
    }
    QList<TableSpec> tables = sheet.tables();
    for (TableSpec &table : tables) {
        const auto a = map.cell(table.range.topLeft);
        const auto z = map.cell(table.range.bottomRight);
        if (a && z) {
            table.range = {*a, *z};
        }
    }
    AutoFilter filter = sheet.autoFilter();
    if (filter.range.isValid()) {
        const auto a = map.cell(filter.range.topLeft);
        const auto z = map.cell(filter.range.bottomRight);
        filter.range = a && z ? CellRange{*a, *z} : CellRange{};
        if (!filter.range.isValid()) {
            filter = AutoFilter{};
        }
    }
    sheet.replaceContents(std::move(cells), std::move(styles), sheet.columnWidths(), sheet.rowHeights(), std::move(merges));
    sheet.setComments(std::move(comments));
    CommentThreads threads = sheet.threadedComments();
    mapCommentThreads(&threads, map.cell);
    sheet.setThreadedComments(std::move(threads));
    sheet.setHyperlinks(std::move(links));
    const bool rangesInitialized = sheet.protectedRangesInitialized();
    sheet.setProtectedRanges(mapProtectedRanges(sheet.protectedRanges(), [&](const CellRange &area) {
        QList<CellRange> areas;
        for (const auto &piece : map.pieces(area)) areas.append(piece.second);
        return areas;
    }));
    sheet.setProtectedRangesInitialized(rangesInitialized);
    sheet.setTables(std::move(tables));
    sheet.setAutoFilter(std::move(filter));
}

void remapWorkbook(Workbook &book, const Map &map, const RangeRevisionEdit &edit)
{
    book.beginBulkLoad();
    // AGENT-GUARD: formulas first, while the cells are still where the references
    // were written (the rewrite reads the pre-edit positions); then the cells move.
    rewriteFormulas(book, map);
    rewriteNames(book, map);
    rewriteRules(book, map);
    rewriteCharts(book, map);
    moveSheetContents(book, map);
    book.recordRangeEdit(edit);
    book.endBulkLoad();
}

} // namespace

} // namespace CellRemap

QString CellRemap::refuseMap(const Workbook &book, const Map &map, bool pushesOffSheet)
{
    return commonRefusal(book,map,pushesOffSheet);
}

QString cellShiftRefusal(const Workbook &book, const CellShiftEdit &edit)
{
    if (edit.sheet < 0 || edit.sheet >= book.sheetCount() || !edit.block.isValid() || edit.block.bottomRight.row >= Sheet::kMaxRows
        || edit.block.bottomRight.col >= Sheet::kMaxCols) {
        return QStringLiteral("There is nothing to shift.");
    }
    const bool insert = edit.kind == CellShiftKind::InsertRight || edit.kind == CellShiftKind::InsertDown;
    return CellRemap::commonRefusal(book, CellRemap::shiftMap(edit), insert);
}

void applyCellShift(Workbook &book, const CellShiftEdit &edit)
{
    CellRemap::remapWorkbook(book, CellRemap::shiftMap(edit), edit);
}

QString cellMoveRefusal(const Workbook &book, const CellMove &move, bool sourceInterfaceOnly, bool targetInterfaceOnly)
{
    const qint32 target=move.targetSheet<0 ? move.sheet : move.targetSheet;
    if(move.sheet<0 || move.sheet>=book.sheetCount() || target<0 || target>=book.sheetCount()
       || !move.from.isValid() || !move.to.isValid()) return QStringLiteral("There is nothing to move.");
    if(move.from.bottomRight.row>=Sheet::kMaxRows || move.from.bottomRight.col>=Sheet::kMaxCols
       || qint64(move.to.row)+move.from.bottomRight.row-move.from.topLeft.row>=Sheet::kMaxRows
       || qint64(move.to.col)+move.from.bottomRight.col-move.from.topLeft.col>=Sheet::kMaxCols)
        return QStringLiteral("The cells would run past the end of the worksheet.");
    const auto dest=translatedRange(move.from,move.to.row-move.from.topLeft.row,move.to.col-move.from.topLeft.col);
    for (const DrawingAnchor &image : drawingAnchors(book)) {
        if (image.sheet != move.sheet || image.placement != DrawingAnchor::Placement::MoveAndSize
            || !move.from.contains({image.anchorRow, image.anchorCol}) || image.endRow < 0 || image.endCol < 0) continue;
        const qint64 endRow = qint64(image.endRow) + move.to.row - move.from.topLeft.row;
        const qint64 endCol = qint64(image.endCol) + move.to.col - move.from.topLeft.col;
        if (endRow < 0 || endRow >= Sheet::kMaxRows || endCol < 0 || endCol >= Sheet::kMaxCols)
            return QStringLiteral("The drawing would run past the end of the worksheet.");
    }
    const auto hasObjects=[&](qint32 index,const CellRange &area) {
        const auto &sheet=book.sheetAt(index);
        for(auto it=sheet.comments().cbegin();it!=sheet.comments().cend();++it)
            if(area.contains({qint32(it.key() & 0xffffffffu),qint32(it.key() >> 32)})) return true;
        for(const auto &comment:sheet.threadedComments().comments) if(area.contains(comment.cell)) return true;
        for (const DrawingAnchor &image : drawingAnchors(book)) {
            if (image.sheet != index || !image.locked) continue;
            DrawingAnchor placed = image;
            if (placed.placement == DrawingAnchor::Placement::Free)
                setDrawingFrame(placed, sheet, drawingFrame(placed, sheet), {}, true);
            if (area.contains({placed.anchorRow, placed.anchorCol})) return true;
        }
        return false;
    };
    const auto protectedObjects=[&](qint32 sheet,bool interfaceOnly) {
        const auto &p=book.sheetAt(sheet).protection(); return !interfaceOnly && p.isProtected() && p.objects;
    };
    const bool sourceObjects=hasObjects(move.sheet,move.from);
    if((protectedObjects(move.sheet,sourceInterfaceOnly) && sourceObjects)
       || (protectedObjects(target,targetInterfaceOnly) && (sourceObjects || hasObjects(target,dest))))
        return QStringLiteral("Unprotect the worksheet's objects before moving comments, notes or drawings.");
    for (const auto &[index,area] : QList<std::pair<qint32,CellRange>>{{move.sheet,move.from},{target,dest}}) {
        const auto &sheet=book.sheetAt(index);
        for(auto it=sheet.cells().cbegin();it!=sheet.cells().cend();++it) {
            if(!it->hasFormula()) continue;
            const CellAddr at{qint32(it.key() & 0xffffffffu),qint32(it.key() >> 32)};
            if(const auto spill=book.spillExtent(index,at); spill && rangesOverlap(area,*spill)
               && !area.contains(at) && !(index==move.sheet && move.from.contains(at)))
                return QStringLiteral("You can't change part of an array.");
            const auto block=book.arrayBlockAt(index,at);
            if(!block || (index==move.sheet && rangeContains(move.from,*block))) continue;
            if(rangesOverlap(area,*block) && !rangeContains(area,*block)) return QStringLiteral("You can't change part of an array.");
        }
    }

    if(target!=move.sheet) return CrossMove::refusal(book,move);
    return CellRemap::commonRefusal(book,CellRemap::moveMap(move),false);
}

void applyCellMove(Workbook &book, const CellMove &move)
{
    if (move.targetSheet >= 0 && move.targetSheet != move.sheet) { CrossMove::apply(book,move); return; }
    CellRemap::remapWorkbook(book, CellRemap::moveMap(move), move);
}

} // namespace QindaOffice::Calc
