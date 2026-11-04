// SPDX-License-Identifier: GPL-3.0-or-later
// Range edits (excel_objects.h): Clear*, legacy cross-sheet copy, Merge,
// comments and Select/Activate. Structural Insert/Delete and rich transfers
// live in excel_range_structure.cpp / excel_range_transfer.cpp.

#include "excel_objects.h"

#include "parser.h"
#include "structure.h"
#include "range_math.h"

namespace QindaOffice::CalcVba {

void RangeObject::clear(bool contents, bool formats)
{
    refresh();
    const qint32 index = sheetIndex();
    if (formats && m_st->macroProtected(sheetPtr()) && sheet().protection().formatCells)
        raise(1004, QStringLiteral("The worksheet protection does not allow this formatting operation"));
    for (const auto &area : m_areas) m_st->checkChange(sheetPtr(), area, contents);
    if (contents) refuseArrayPart();
    m_st->beginChange();
    Calc::Sheet &s = sheet();
    Calc::Workbook &wb = *m_st->wb;
    if (contents) {
        QList<Calc::CellAddr> filled;
        for (auto it = s.cells().constBegin(); it != s.cells().constEnd(); ++it) {
            const Calc::CellAddr addr{qint32(it.key() & 0xffffffffu), qint32(it.key() >> 32)};
            if (contains(addr) && !it.value().isSpilled()) filled.append(addr);
        }
        wb.beginBatch();
        for (const Calc::CellAddr &addr : std::as_const(filled)) wb.setCellValue(index, addr, Calc::Value());
        wb.endBatch();
    }
    if (formats) {
        QList<Calc::CellAddr> styled;
        for (auto it = s.styleIds().constBegin(); it != s.styleIds().constEnd(); ++it) {
            const Calc::CellAddr addr{qint32(it.key() & 0xffffffffu), qint32(it.key() >> 32)};
            if (contains(addr)) styled.append(addr);
        }
        for (const Calc::CellAddr &addr : std::as_const(styled)) s.setStyleIdAt(addr, 0);
        for (const Calc::CellRange &merge : QList<Calc::CellRange>(s.merges())) {
            if (Calc::coveredBy(merge, m_areas)) s.removeMergeAt(merge.topLeft);
        }
    }
    if (contents) m_st->afterAreaChange(sheetPtr(), m_areas);
}

void RangeObject::copyTo(const Calc::Sheet *target, const Calc::CellAddr &at, int what)
{
    refresh();
    const qint32 from = sheetIndex();
    const qint32 to = m_st->indexOf(target);
    if (to < 0) raise(424);
    const qint32 rows = m_range.bottomRight.row - m_range.topLeft.row + 1;
    const qint32 cols = m_range.bottomRight.col - m_range.topLeft.col + 1;
    const Calc::CellRange dest{at, {at.row + rows - 1, at.col + cols - 1}};
    if (dest.bottomRight.row > kMaxRow || dest.bottomRight.col > kMaxCol) raise(1004);
    if (m_range.cellCount() > 2'000'000) raise(7);
    // Read everything first: the destination may overlap the source.
    struct Item {
        Calc::CellAddr offset;
        Calc::Cell cell;
        Calc::Value value;
        qint32 style = 0;
        bool filled = false;
    };
    QList<Item> items;
    const Calc::Sheet &source = sheet();
    for (qint32 r = 0; r < rows; ++r) {
        for (qint32 c = 0; c < cols; ++c) {
            const Calc::CellAddr addr{m_range.topLeft.row + r, m_range.topLeft.col + c};
            Item item;
            item.offset = {r, c};
            item.style = source.styleIdAt(addr);
            if (const Calc::Cell *cell = source.cellAt(addr); cell && !cell->isSpilled()) {
                item.cell = *cell;
                item.filled = true;
            }
            item.value = m_st->wb->cellValue(from, addr.row, addr.col);
            items.append(item);
        }
    }
    const bool content = what & (CopyValues | CopyFormulas);
    if (!content && (what & CopyFormats)) m_st->beforeFormatChange(target, dest, m_st->sheet(target).protection().formatCells);
    m_st->beforeChange(target, dest, content);
    Calc::Workbook &wb = *m_st->wb;
    const qint32 dr = at.row - m_range.topLeft.row;
    const qint32 dc = at.col - m_range.topLeft.col;
    wb.beginBatch();
    for (const Item &item : std::as_const(items)) {
        const Calc::CellAddr addr{at.row + item.offset.row, at.col + item.offset.col};
        if (what & CopyValues) {
            wb.setCellValue(to, addr, item.value);
        } else if (what & CopyFormulas) {
            if (item.filled && item.cell.hasFormula()) {
                const Calc::NodePtr ast = (what & CopyAsCut) ? item.cell.ast : Calc::shiftNode(item.cell.ast, dr, dc);
                wb.installFormula(to, addr, ast, Calc::nodeText(ast), item.cell.dynamicArray);
            } else {
                wb.setCellValue(to, addr, item.filled ? item.cell.value : Calc::Value());
            }
        }
        if (what & CopyFormats) wb.sheetAt(to).setStyleIdAt(addr, item.style);
    }
    wb.endBatch();
    m_st->afterChange(target, dest);
}

Value RangeObject::invokeEdit(Vba::Interpreter &vm, const QString &name, const Args &args)
{
    refresh();
    Calc::Sheet &s = sheet();
    if (name == QLatin1String("COPY") || name == QLatin1String("CUT") || name == QLatin1String("PASTESPECIAL"))
        return transfer(vm,name,args);
    if (name == QLatin1String("MERGE") || name == QLatin1String("UNMERGE")) {
        m_st->beforeChange(sheetPtr(), m_range, false);
        for (const Calc::CellRange &merge : QList<Calc::CellRange>(s.merges())) {
            const bool overlaps = !(merge.bottomRight.row < m_range.topLeft.row || merge.topLeft.row > m_range.bottomRight.row
                                    || merge.bottomRight.col < m_range.topLeft.col || merge.topLeft.col > m_range.bottomRight.col);
            if (overlaps) s.removeMergeAt(merge.topLeft);
        }
        if (name == QLatin1String("MERGE") && m_range.cellCount() > 1) {
            const ArgList a(args, {QStringLiteral("ACROSS")});
            if (a.has(0) && vm.scalar(a.at(0)).toBool()) {
                for (qint32 r = m_range.topLeft.row; r <= m_range.bottomRight.row; ++r)
                    if (m_range.bottomRight.col > m_range.topLeft.col) s.addMerge({{r, m_range.topLeft.col}, {r, m_range.bottomRight.col}});
            } else {
                s.addMerge(m_range);
            }
        }
        return {};
    }
    if (name == QLatin1String("MERGECELLS")) {
        const Calc::CellRange *merge = s.mergeCovering(m_range.topLeft);
        return Value::boolean(merge != nullptr);
    }
    if (name == QLatin1String("ADDCOMMENT")) {
        if (m_st->macroProtected(sheetPtr()) && s.protection().objects) raise(1004, QStringLiteral("The worksheet's drawings and comments are protected"));
        m_st->beforeChange(sheetPtr(), m_range, false);
        const ArgList a(args, {QStringLiteral("TEXT")});
        if (s.commentAt(m_range.topLeft)) raise(1004, QStringLiteral("The cell already has a comment"));
        s.setCommentAt(m_range.topLeft, Calc::CellComment{{}, a.has(0) ? vm.scalar(a.at(0)).toString() : QString()});
        return {};
    }
    if (name == QLatin1String("CLEARCOMMENTS")) {
        if (m_st->macroProtected(sheetPtr()) && s.protection().objects) raise(1004, QStringLiteral("The worksheet's drawings and comments are protected"));
        m_st->beforeChange(sheetPtr(), m_range, false);
        QList<Calc::CellAddr> noted;
        for (auto it = s.comments().constBegin(); it != s.comments().constEnd(); ++it) {
            const Calc::CellAddr addr{qint32(it.key() & 0xffffffffu), qint32(it.key() >> 32)};
            if (contains(addr)) noted.append(addr);
        }
        for (const Calc::CellAddr &addr : std::as_const(noted)) s.clearCommentAt(addr);
        return {};
    }
    if (name == QLatin1String("NAME")) {
        const QHash<QString, Calc::RangeRef> &names = m_st->wb->namedRanges();
        for (auto it = names.constBegin(); it != names.constEnd(); ++it) {
            const qint32 at = it.value().sheet.isEmpty() ? -1 : m_st->wb->sheetIndex(Calc::unquotedSheetName(it.value().sheet));
            if (at == sheetIndex() && it.value().range == m_range) return Value::object(std::make_shared<NameObject>(m_st, it.key()));
        }
        raise(1004, QStringLiteral("The range has no name"));
    }
    noMember(name);
}

void RangeObject::select(bool activate)
{
    refresh();
    if (m_st->readOnly) raise(1004, QStringLiteral("A function used in a cell cannot change the selection"));
    const qint32 index = sheetIndex();
    if (index != m_st->activeSheet) raise(1004, QStringLiteral("Select method of Range class failed: the range is not on the active sheet"));
    const auto previous = m_st->selectionAreas;
    if (activate) {
        bool selected = false;
        for (const auto &area : previous) selected = selected || area.contains(m_range.topLeft);
        if (cellCount() != 1 || !selected) raise(1004, QStringLiteral("Activate requires one cell inside the current selection"));
        m_st->activeCell = m_range.topLeft;
    } else {
        m_st->selection = m_range;
        m_st->selectionAreas = m_areas;
        m_st->activeCell = m_range.topLeft;
    }
    m_st->sheetViews.insert(sheet().identity(), {m_st->selectionAreas, m_st->activeCell});
    m_st->noteViewChanged();
    if (previous != m_st->selectionAreas) {
        Vba::RunResult result;
        if (m_st->selectionChanged(sheetPtr(), m_st->selectionAreas, &result) && !result.ok && !result.stopped)
            raise(result.errorNumber, result.errorText);
    }
}

} // namespace QindaOffice::CalcVba
