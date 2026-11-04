// SPDX-License-Identifier: GPL-3.0-or-later
// SpreadsheetItem's selection of several areas (M106, D-123): Ctrl+click and
// Ctrl+drag add an area, Shift+F8 (Add to Selection) makes plain clicks add,
// the name box and status bar list the areas. The active area is the usual
// anchor..cursor rectangle; the areas before it are `m_extraAreas`. Commands
// that format or clear take selectionAreas(); the ones Excel refuses on
// several areas (Copy, Cut, Sort…) take selectionRange() and the host says no.

#include "spreadsheet_item.h"

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;

QList<CellRange> SpreadsheetItem::selectionAreas() const
{
    QList<CellRange> areas = m_extraAreas;
    areas.append(selectionRange());
    return areas;
}

bool SpreadsheetItem::isSelected(const CellAddr &addr) const
{
    if (selectionRange().contains(addr)) {
        return true;
    }
    for (const CellRange &area : m_extraAreas) {
        if (area.contains(addr)) {
            return true;
        }
    }
    return false;
}

void SpreadsheetItem::setSelectionAreas(const QList<CellRange> &areas)
{
    if (areas.isEmpty()) {
        return;
    }
    m_extraAreas = areas.mid(0, areas.size() - 1);
    const CellRange last = areas.last();
    // The active cell (the cursor, where typing goes) is the last area's first cell, Excel's.
    m_anchor = last.bottomRight;
    m_cursor = last.topLeft;
    m_selectionKind = CellSelection;
    scrollIntoView(m_cursor);
    update();
    emit cursorChanged();
    emitSelectionChanged();
}

void SpreadsheetItem::setAddMode(bool on)
{
    if (m_addMode == on) {
        return;
    }
    m_addMode = on;
    emit addModeChanged();
    update();
}

QString SpreadsheetItem::areasText() const
{
    QStringList parts;
    for (const CellRange &area : selectionAreas()) {
        parts.append(area.topLeft == area.bottomRight ? addrText(area.topLeft)
                                                      : QStringLiteral("%1:%2").arg(addrText(area.topLeft), addrText(area.bottomRight)));
    }
    return parts.join(QLatin1Char(','));
}

} // namespace QindaOffice::Apps::QindaCalc
