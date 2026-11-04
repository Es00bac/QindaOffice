// SPDX-License-Identifier: GPL-3.0-or-later
// Native Range Insert/Delete: preflight first, then one structural operation.
#include "excel_objects.h"
#include "structure.h"
#include "structure_cells.h"

namespace QindaOffice::CalcVba {
namespace {
// Detached before cells move. Whole lines retain sparse default formats,
// including explicit default-format overrides on otherwise styled lines.
struct InsertFormats {
    QHash<qint32, qint32> styles;
    qint32 lineStyle = -1;
    bool whole = false;
    bool down = true;
    Calc::CellRange area;
    void apply(Calc::Sheet &sheet) const
    {
        const qint32 first = down ? area.topLeft.row : area.topLeft.col;
        const qint32 last = down ? area.bottomRight.row : area.bottomRight.col;
        for (qint32 line = first; line <= last; ++line) {
            if (whole) {
                if (down)
                    sheet.setRowStyleId(line, lineStyle);
                else
                    sheet.setColumnStyleId(line, lineStyle);
            }
            for (auto it = styles.cbegin(); it != styles.cend(); ++it)
                sheet.setStyleIdAt(down ? Calc::CellAddr{line, it.key()} : Calc::CellAddr{it.key(), line}, it.value());
        }
    }
};

InsertFormats formatsFor(const Calc::Sheet &sheet, const Calc::CellRange &area, bool down, bool whole, bool below)
{
    InsertFormats result;
    result.area = area;
    result.down = down;
    result.whole = whole;
    const qint32 start = down ? area.topLeft.row : area.topLeft.col;
    const qint32 source = below ? start : start - 1;
    if (source < 0)
        return result;
    const qint32 lo = down ? area.topLeft.col : area.topLeft.row;
    const qint32 hi = down ? area.bottomRight.col : area.bottomRight.row;
    if (whole) {
        result.lineStyle = down ? sheet.rowStyleId(source) : sheet.columnStyleId(source);
        for (auto it = sheet.styleIds().cbegin(); it != sheet.styleIds().cend(); ++it) {
            const Calc::CellAddr a{qint32(it.key() & 0xffffffffu), qint32(it.key() >> 32)};
            if ((down ? a.row : a.col) == source)
                result.styles.insert(down ? a.col : a.row, it.value());
        }
    } else {
        for (qint32 p = lo; p <= hi; ++p)
            result.styles.insert(p, sheet.styleIdAt(down ? Calc::CellAddr{source, p} : Calc::CellAddr{p, source}));
    }
    const qint64 count =
        down ? area.bottomRight.row - area.topLeft.row + 1 : area.bottomRight.col - area.topLeft.col + 1;
    if (count * result.styles.size() > 4'000'000)
        raise(7, QStringLiteral("The inserted formatting is too large"));
    return result;
}
} // namespace

void RangeObject::insertOrDelete(bool insert, const Value &shift, const Value &origin)
{
    const auto area = range(); // resolve once, preserve event coordinates after deletion
    const auto *affectedSheet = sheetPtr();
    const qint32 index = sheetIndex();
    const bool rows = area.topLeft.col == 0 && area.bottomRight.col == kMaxCol;
    const bool cols = area.topLeft.row == 0 && area.bottomRight.row == kMaxRow;
    // Omitted Shift follows the selection's shape; a square shifts vertically.
    bool down = rows || (!cols && area.bottomRight.col - area.topLeft.col >= area.bottomRight.row - area.topLeft.row);
    if (!shift.isEmpty()) {
        const auto direction = shift.toLong();
        if (direction == (insert ? -4121 : -4162))
            down = true;
        else if (direction == (insert ? -4161 : -4159))
            down = false;
        else
            raise(1004, QStringLiteral("Invalid Insert/Delete Shift direction"));
    }
    if ((rows && !down) || (cols && !rows && down))
        raise(1004, QStringLiteral("Cannot shift a whole line past the worksheet edge"));
    const auto copyOrigin = origin.isEmpty() ? 0 : origin.toLong();
    if (copyOrigin != 0 && copyOrigin != 1)
        raise(1004, QStringLiteral("Invalid Insert CopyOrigin"));
    const bool whole = rows || cols;
    const Calc::StructureEdit lineEdit{
        down ? (insert ? Calc::StructureOp::InsertRows : Calc::StructureOp::RemoveRows)
             : (insert ? Calc::StructureOp::InsertColumns : Calc::StructureOp::RemoveColumns),
        index, down ? area.topLeft.row : area.topLeft.col,
        down ? area.bottomRight.row - area.topLeft.row + 1 : area.bottomRight.col - area.topLeft.col + 1};
    const Calc::CellShiftEdit cellEdit{
        index, area,
        down ? (insert ? Calc::CellShiftKind::InsertDown : Calc::CellShiftKind::DeleteUp)
             : (insert ? Calc::CellShiftKind::InsertRight : Calc::CellShiftKind::DeleteLeft)};
    const auto refusal =
        whole ? Calc::structureEditRefusal(*m_st->wb, lineEdit) : Calc::cellShiftRefusal(*m_st->wb, cellEdit);
    if (!refusal.isEmpty())
        raise(1004, refusal);
    const auto formats = insert ? formatsFor(sheet(), area, down, whole, copyOrigin == 1) : InsertFormats{};
    if (m_st->macroProtected(sheetPtr())) {
        const auto &p = sheet().protection();
        if (insert ? (down ? p.insertRows : p.insertColumns) : (down ? p.deleteRows : p.deleteColumns))
            raise(1004, QStringLiteral("Worksheet protection does not allow this Insert/Delete operation"));
    }
    m_st->checkChange(sheetPtr(), area, !insert);
    m_st->beginChange();
    if (whole)
        Calc::applyStructureEdit(*m_st->wb, lineEdit);
    else
        Calc::applyCellShift(*m_st->wb, cellEdit);
    if (insert) {
        formats.apply(m_st->sheet(affectedSheet));
        // A format-reading UDF and precision-as-displayed must see the
        // completed CopyOrigin formats, not the intermediate blank cells.
        m_st->wb->recalcAll();
    }
    m_st->afterChange(affectedSheet, area);
}
} // namespace QindaOffice::CalcVba
