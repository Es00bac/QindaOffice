// SPDX-License-Identifier: GPL-3.0-or-later
// Range edits (excel_objects.h): Clear*, Insert/Delete of whole rows and
// columns, Copy/Cut/PasteSpecial, Merge, comments, Sort, AutoFilter,
// Find/FindNext, Select/Activate — each through calc_engine's own
// operations (structure.h, the sheet model), guarded like the window's.

#include "excel_objects.h"

#include "parser.h"
#include "structure.h"

namespace QindaOffice::CalcVba {

void RangeObject::clear(bool contents, bool formats)
{
    const qint32 index = sheetIndex();
    const bool formattingLocked = formats && sheet().protection().formatCells;
    m_st->beforeChange(m_sheet, m_range, contents || formattingLocked, !formattingLocked);
    if (contents) refuseArrayPart();
    Calc::Sheet &s = sheet();
    Calc::Workbook &wb = *m_st->wb;
    if (contents) {
        QList<Calc::CellAddr> filled;
        for (auto it = s.cells().constBegin(); it != s.cells().constEnd(); ++it) {
            const Calc::CellAddr addr{qint32(it.key() & 0xffffffffu), qint32(it.key() >> 32)};
            if (m_range.contains(addr) && !it.value().isSpilled()) filled.append(addr);
        }
        wb.beginBatch();
        for (const Calc::CellAddr &addr : std::as_const(filled)) wb.setCellValue(index, addr, Calc::Value());
        wb.endBatch();
    }
    if (formats) {
        QList<Calc::CellAddr> styled;
        for (auto it = s.styleIds().constBegin(); it != s.styleIds().constEnd(); ++it) {
            const Calc::CellAddr addr{qint32(it.key() & 0xffffffffu), qint32(it.key() >> 32)};
            if (m_range.contains(addr)) styled.append(addr);
        }
        for (const Calc::CellAddr &addr : std::as_const(styled)) s.setStyleIdAt(addr, 0);
        for (const Calc::CellRange &merge : QList<Calc::CellRange>(s.merges())) {
            if (m_range.contains(merge.topLeft) && m_range.contains(merge.bottomRight)) s.removeMergeAt(merge.topLeft);
        }
    }
    if (contents) m_st->afterChange(m_sheet, m_range);
}

void RangeObject::insertOrDelete(bool insert, const Value &shift)
{
    Q_UNUSED(shift);
    const qint32 index = sheetIndex();
    const bool rows = m_range.topLeft.col == 0 && m_range.bottomRight.col == kMaxCol;
    const bool cols = m_range.topLeft.row == 0 && m_range.bottomRight.row == kMaxRow;
    if (!rows && !cols) {
        raise(1004, QStringLiteral("Inserting or deleting part of a row or column is not available in QindaCalc macros; "
                                   "use EntireRow.%1 or EntireColumn.%1").arg(insert ? QStringLiteral("Insert") : QStringLiteral("Delete")));
    }
    m_st->beforeStructureChange(m_sheet);
    if (sheet().isChartSheet()) raise(1004, QStringLiteral("A chart sheet has no rows or columns"));
    Calc::StructureEdit edit;
    edit.sheet = index;
    if (rows) {
        edit.op = insert ? Calc::StructureOp::InsertRows : Calc::StructureOp::RemoveRows;
        edit.at = m_range.topLeft.row;
        edit.count = m_range.bottomRight.row - m_range.topLeft.row + 1;
    } else {
        edit.op = insert ? Calc::StructureOp::InsertColumns : Calc::StructureOp::RemoveColumns;
        edit.at = m_range.topLeft.col;
        edit.count = m_range.bottomRight.col - m_range.topLeft.col + 1;
    }
    Calc::applyStructureEdit(*m_st->wb, edit);
    m_st->afterChange(m_sheet, m_range);
}

void RangeObject::copyTo(const Calc::Sheet *target, const Calc::CellAddr &at, int what)
{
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
    m_st->beforeChange(target, dest);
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
    Calc::Sheet &s = sheet();
    if (name == QLatin1String("COPY") || name == QLatin1String("CUT")) {
        const bool cut = name == QLatin1String("CUT");
        const ArgList a(args, {QStringLiteral("DESTINATION")});
        if (a.has(0)) {
            const auto [destSheet, destRange] = m_st->rangeArg(a.at(0), m_sheet);
            copyTo(destSheet, destRange.topLeft, CopyFormulas | CopyFormats | (cut ? CopyAsCut : 0));
            if (cut && !(destSheet == m_sheet && destRange.topLeft == m_range.topLeft)) {
                // What the move left behind is empty (cells the paste covered stay).
                const Calc::CellRange moved{destRange.topLeft, {destRange.topLeft.row + m_range.bottomRight.row - m_range.topLeft.row,
                                                                destRange.topLeft.col + m_range.bottomRight.col - m_range.topLeft.col}};
                for (qint32 r = m_range.topLeft.row; r <= m_range.bottomRight.row; ++r) {
                    for (qint32 c = m_range.topLeft.col; c <= m_range.bottomRight.col; ++c) {
                        if (destSheet == m_sheet && moved.contains({r, c})) continue;
                        m_st->wb->setCellValue(sheetIndex(), {r, c}, Calc::Value());
                        s.setStyleIdAt({r, c}, 0);
                    }
                }
            }
        } else {
            m_st->clip = {m_sheet, m_range, cut};
        }
        return Value::boolean(true);
    }
    if (name == QLatin1String("PASTESPECIAL")) {
        const ArgList a(args, {QStringLiteral("PASTE"), QStringLiteral("OPERATION"), QStringLiteral("SKIPBLANKS"), QStringLiteral("TRANSPOSE")});
        if (!m_st->clip.sheet) raise(1004, QStringLiteral("PasteSpecial method of Range class failed: nothing was copied"));
        if (a.has(1) && vm.scalar(a.at(1)).toLong() != -4142) raise(1004, QStringLiteral("Paste Special operations are not available in QindaCalc macros"));
        if ((a.has(2) && vm.scalar(a.at(2)).toBool()) || (a.has(3) && vm.scalar(a.at(3)).toBool()))
            raise(1004, QStringLiteral("Paste Special's Skip Blanks and Transpose are not available in QindaCalc macros"));
        const qint64 paste = a.has(0) ? vm.scalar(a.at(0)).toLong() : -4104;
        int what = 0;
        switch (paste) {
        case -4104: what = CopyFormulas | CopyFormats; break;              // xlPasteAll
        case -4163: what = CopyValues; break;                              // xlPasteValues
        case -4122: what = CopyFormats; break;                             // xlPasteFormats
        case -4123: what = CopyFormulas; break;                            // xlPasteFormulas
        case 12: what = CopyValues | CopyFormats; break;                   // values and number formats
        default: raise(1004, QStringLiteral("This Paste Special option is not available in QindaCalc macros"));
        }
        RangeObject source(m_st, m_st->clip.sheet, m_st->clip.range);
        source.copyTo(m_sheet, m_range.topLeft, what);
        return {};
    }
    if (name == QLatin1String("MERGE") || name == QLatin1String("UNMERGE")) {
        m_st->beforeChange(m_sheet, m_range, false);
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
        m_st->beforeChange(m_sheet, m_range, false);
        const ArgList a(args, {QStringLiteral("TEXT")});
        if (s.commentAt(m_range.topLeft)) raise(1004, QStringLiteral("The cell already has a comment"));
        s.setCommentAt(m_range.topLeft, Calc::CellComment{{}, a.has(0) ? vm.scalar(a.at(0)).toString() : QString()});
        return {};
    }
    if (name == QLatin1String("CLEARCOMMENTS")) {
        m_st->beforeChange(m_sheet, m_range, false);
        QList<Calc::CellAddr> noted;
        for (auto it = s.comments().constBegin(); it != s.comments().constEnd(); ++it) {
            const Calc::CellAddr addr{qint32(it.key() & 0xffffffffu), qint32(it.key() >> 32)};
            if (m_range.contains(addr)) noted.append(addr);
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
    if (m_st->readOnly) raise(1004, QStringLiteral("A function used in a cell cannot change the selection"));
    const qint32 index = sheetIndex();
    if (index != m_st->activeSheet) raise(1004, QStringLiteral("Select method of Range class failed: the range is not on the active sheet"));
    if (activate && m_st->selection.contains(m_range.topLeft) && m_range.cellCount() == 1) {
        m_st->activeCell = m_range.topLeft;
    } else {
        m_st->selection = m_range;
        m_st->activeCell = m_range.topLeft;
    }
    m_st->sheetViews.insert(m_sheet, {m_st->selection, m_st->activeCell});
    m_st->noteViewChanged();
}

} // namespace QindaOffice::CalcVba
