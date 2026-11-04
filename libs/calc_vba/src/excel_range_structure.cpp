// SPDX-License-Identifier: GPL-3.0-or-later
// Native Range Insert/Delete: preflight first, then one structural operation.
#include "excel_objects.h"
#include "insertion_formats.h"
#include "line_edits.h"
#include "structure.h"
#include "structure_cells.h"
#include <algorithm>

namespace QindaOffice::CalcVba
{
void RangeObject::insertOrDelete(bool insert, const Value &shift, const Value &origin)
{
    refresh();
    const auto eventAreas = m_areas; // preserve event coordinates after deletion
    const auto area = eventAreas.first();
    const auto *affectedSheet = sheetPtr();
    const qint32 index = sheetIndex();
    const bool rows = std::all_of(eventAreas.cbegin(), eventAreas.cend(),
                                  [](const auto &a) { return a.topLeft.col == 0 && a.bottomRight.col == kMaxCol; });
    const bool cols = std::all_of(eventAreas.cbegin(), eventAreas.cend(),
                                  [](const auto &a) { return a.topLeft.row == 0 && a.bottomRight.row == kMaxRow; });
    if (eventAreas.size() > 1 && !rows && !cols)
        raise(1004, QStringLiteral("Insert/Delete requires one rectangle or whole lines of one kind"));
    // Omitted Shift follows the selection's shape; a square shifts vertically.
    bool down = rows || (!cols && area.bottomRight.col - area.topLeft.col >= area.bottomRight.row - area.topLeft.row);
    if (!shift.isEmpty())
    {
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
    QString error;
    const auto linePlan = whole
                              ? Calc::planLineEdits(*m_st->wb, index, eventAreas, down, insert, copyOrigin == 1, &error)
                              : std::optional<Calc::LineEditPlan>{};
    if (whole && !linePlan)
        raise(1004, error);
    const Calc::CellShiftEdit cellEdit{
        index, area,
        down ? (insert ? Calc::CellShiftKind::InsertDown : Calc::CellShiftKind::DeleteUp)
             : (insert ? Calc::CellShiftKind::InsertRight : Calc::CellShiftKind::DeleteLeft)};
    const auto refusal = whole ? QString{} : Calc::cellShiftRefusal(*m_st->wb, cellEdit);
    if (!refusal.isEmpty())
        raise(1004, refusal);
    QString formatError;
    const auto formats = insert && !whole
                             ? Calc::insertionFormats(sheet(), area, down, whole, copyOrigin == 1, &formatError)
                             : std::optional<Calc::InsertionFormats>(Calc::InsertionFormats{});
    if (!formats)
        raise(7, formatError);
    if (m_st->macroProtected(sheetPtr()))
    {
        const auto &p = sheet().protection();
        if (insert ? (down ? p.insertRows : p.insertColumns) : (down ? p.deleteRows : p.deleteColumns))
            raise(1004, QStringLiteral("Worksheet protection does not allow this "
                                       "Insert/Delete operation"));
    }
    const auto revision = m_st->wb->rangeRevision();
    const auto identity = sheet().identity();
    for (const auto &affected : whole ? linePlan->areas : eventAreas)
        // Excel requires every deleted row/column cell to be unlocked, even
        // when an Allow Users to Edit Ranges grant permits changing its value.
        m_st->checkChange(affectedSheet, affected, !insert, !whole);
    if (m_st->wb->rangeRevision() != revision || index >= m_st->wb->sheetCount() ||
        m_st->wb->sheetAt(index).identity() != identity)
        raise(1004, QStringLiteral("The workbook changed while authorizing this edit. Try again."));
    if (!whole)
    {
        const auto why = Calc::cellShiftRefusal(*m_st->wb, cellEdit);
        if (!why.isEmpty())
            raise(1004, why);
    }
    m_st->beginChange();
    if (whole)
    {
        Calc::applyLineEdits(*m_st->wb, *linePlan);
    }
    else
    {
        m_st->wb->beginBulkLoad();
        Calc::applyCellShift(*m_st->wb, cellEdit);
        if (insert)
            formats->apply(m_st->sheet(affectedSheet));
        m_st->wb->endBulkLoad();
    }
    m_st->afterAreaChange(affectedSheet, eventAreas);
}
} // namespace QindaOffice::CalcVba
