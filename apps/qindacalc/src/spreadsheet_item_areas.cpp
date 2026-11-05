// SPDX-License-Identifier: GPL-3.0-or-later
// SpreadsheetItem's selection of several areas (M106, D-123): Ctrl+click and
// Ctrl+drag add an area, Shift+F8 (Add to Selection) makes plain clicks add,
// the name box and status bar list the areas. Pointer selections use the
// anchor..cursor rectangle with `m_extraAreas`; imported VBA selections keep
// explicit rectangles so the active cell can move inside them. Commands
// that format or clear take selectionAreas(); the ones Excel refuses on
// several areas (Copy, Cut, Sort…) take selectionRange() and the host says no.

#include "spreadsheet_item.h"

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;

QList<CellRange> SpreadsheetItem::selectionAreas() const
{
    if (!m_fixedAreas.isEmpty()) return m_fixedAreas;
    QList<CellRange> areas = m_extraAreas;
    areas.append(selectionRange());
    return areas;
}

bool SpreadsheetItem::isSelected(const CellAddr &addr) const
{
    for (const CellRange &area : selectionAreas()) {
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
    m_fixedAreas.clear();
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

bool SpreadsheetItem::setSelectionState(const QList<CellRange> &areas, const CellAddr &active)
{
    bool included = false;
    for (const auto &area : areas) {
        if (!area.isValid() || area.bottomRight.row >= Sheet::kMaxRows || area.bottomRight.col >= Sheet::kMaxCols) return false;
        included = included || area.contains(active);
    }
    if (!included) return false;
    syncSplitSheet();
    const bool changed = selectionAreas() != areas;
    const bool cursorMoved = m_cursor != active;
    if (m_selectedChart >= 0) selectChart(-1);
    selectPicture({});
    selectShape({});
    if (!changed && !cursorMoved) return true;
    m_fixedAreas = areas;
    m_extraAreas.clear();
    m_cursor = active;
    m_anchor = selectionRange().topLeft;
    m_selectionKind = CellSelection;
    // Layout can pass through narrow intermediate sizes. Scroll only after
    // QML's polish phase has supplied the final viewport for this frame.
    m_pendingCursorScroll = true;
    polish();
    update();
    if (cursorMoved) emit cursorChanged();
    if (changed) emitSelectionChanged();
    return true;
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
