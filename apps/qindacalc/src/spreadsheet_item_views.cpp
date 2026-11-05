// SPDX-License-Identifier: GPL-3.0-or-later
// SpreadsheetItem's part of Excel's Custom Views (M82, D-091): what a view
// keeps of this window — the zoom, a split's bars and where each pane is
// scrolled to, as the first cell it shows — read for Add and put back for
// Show (calc_host_views.cpp). The panes are spreadsheet_item_panes.cpp's.
// And View ▸ New Window's grid: a sheet of its own, view only.
//
// AGENT-NOTE: a pane's scroll is the px past its first line (AxisPane::base:
// 0, or the first line after frozen ones), so a cell's position along an
// axis is the sum of the sizes before it — rows the filter hides take none,
// exactly as paneBands() lays them out.

#include "spreadsheet_item.h"

#include "spreadsheet_document.h"

#include "sheet.h"
#include "image_geometry.h"

#include <functional>
#include <cmath>

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;

namespace {

// The px before `line` along an axis, from the sheet's first line.
qreal offsetOf(qint32 line, const std::function<qreal(qint32)> &size)
{
    qreal offset = 0;
    for (qint32 l = 0; l < line; ++l) {
        offset += size(l);
    }
    return offset;
}

} // namespace

void SpreadsheetItem::zoomToSelection()
{
    const Sheet *sheet = activeSheet();
    if (sheet == nullptr || viewportWidth() <= 0 || viewportHeight() <= 0) return;
    const auto areas = selectionAreas();
    CellRange bounds = areas.first();
    for (const auto &area : areas) {
        bounds.topLeft.row = qMin(bounds.topLeft.row, area.topLeft.row);
        bounds.topLeft.col = qMin(bounds.topLeft.col, area.topLeft.col);
        bounds.bottomRight.row = qMax(bounds.bottomRight.row, area.bottomRight.row);
        bounds.bottomRight.col = qMax(bounds.bottomRight.col, area.bottomRight.col);
    }
    if (m_pageLayout) {
        // A paged selection includes paper gaps and margins, not only the
        // cells' widths. Zoom once from the current screen extent, then align
        // its first visible cell; the cursor itself is not moved.
        const QRectF current = rangeItemRect(bounds.topLeft.row, bounds.topLeft.col, bounds.bottomRight.row, bounds.bottomRight.col);
        if (current.width() <= 0 || current.height() <= 0) return;
        setZoom(std::floor(m_zoom * qMin((viewportWidth() - 2) / current.width(), (viewportHeight() - 2) / current.height()) * 100) / 100);
        const auto check = rangeItemRect(bounds.topLeft.row, bounds.topLeft.col, bounds.bottomRight.row, bounds.bottomRight.col);
        if (check.width() > viewportWidth() - 2 || check.height() > viewportHeight() - 2)
            setZoom(std::floor(m_zoom * qMin((viewportWidth() - 2) / check.width(), (viewportHeight() - 2) / check.height()) * 100) / 100);
        const auto fitted = cellRect(bounds.topLeft);
        setScrollX(m_scrollX + fitted.left()); setScrollY(m_scrollY + fitted.top()); return;
    }
    const auto filtered = sheet->filteredOutRows();
    const qreal x = imageAxisPosition(*sheet, bounds.topLeft.col, false);
    const qreal y = imageAxisPosition(*sheet, bounds.topLeft.row, true, filtered);
    const qreal w = imageAxisPosition(*sheet, bounds.bottomRight.col + 1, false) - x;
    const qreal h = imageAxisPosition(*sheet, bounds.bottomRight.row + 1, true, filtered) - y;
    if (w <= 0 || h <= 0) return;
    // Floor to percent so rounding cannot put the last cell beyond the viewport.
    const qreal frozenW = imageAxisPosition(*sheet, frozen().col, false);
    const qreal frozenH = imageAxisPosition(*sheet, frozen().row, true, filtered);
    const auto rowPanes = panes(true), colPanes = panes(false);
    const auto rowPane = rowPanes.at(paneIndexFor(bounds.topLeft.row, true));
    const auto colPane = colPanes.at(paneIndexFor(bounds.topLeft.col, false));
    const qreal availableW = splitX() > 0 ? colPane.end - colPane.start : viewportWidth();
    const qreal availableH = splitY() > 0 ? rowPane.end - rowPane.start : viewportHeight();
    const qreal fit = qMin((availableW - 2) / (w + qMin(x, frozenW)),
                          (availableH - 2) / (h + qMin(y, frozenH)));
    setZoom(std::floor(fit * 100) / 100);
    const qreal scrollX = qMax<qreal>(0, (x - frozenW) * m_zoom);
    const qreal scrollY = qMax<qreal>(0, (y - frozenH) * m_zoom);
    if (splitX() > 0 && m_activeColPane == 0) setSplitScrollX(scrollX); else setScrollX(scrollX);
    if (splitY() > 0 && m_activeRowPane == 0) setSplitScrollY(scrollY); else setScrollY(scrollY);
}

qint32 SpreadsheetItem::sheetIndex() const
{
    if (m_document == nullptr || m_document->workbook()->sheetCount() == 0) {
        return -1;
    }
    if (!m_viewSheet.isEmpty()) {
        // A sheet renamed or deleted under New Window's grid: back to the
        // document's active sheet.
        const qint32 index = m_document->workbook()->sheetIndex(m_viewSheet);
        if (index >= 0) {
            return index;
        }
    }
    return m_document->activeSheet();
}

void SpreadsheetItem::setViewSheet(const QString &sheet)
{
    if (sheet == m_viewSheet) {
        return;
    }
    cancelEditor();
    m_viewSheet = sheet;
    m_fixedAreas.clear(); m_extraAreas.clear();
    m_anchor = {0, 0};
    m_cursor = {0, 0};
    m_scrollX = 0;
    m_scrollY = 0;
    refreshAll();
    emit viewSheetChanged();
    emit scrollChanged();
    emitSelectionChanged();
}

void SpreadsheetItem::setReadOnly(bool readOnly)
{
    if (readOnly == m_readOnly) {
        return;
    }
    cancelEditor();
    m_readOnly = readOnly;
    emit readOnlyChanged();
}

SpreadsheetItem::SheetWindow SpreadsheetItem::sheetWindow(const QString &sheet) const
{
    SheetWindow out;
    out.zoom = m_zoom;
    const bool onShow = sheet == m_splitSheet;
    const SplitState split = onShow ? m_split : m_splits.value(sheet);
    out.splitX = split.x;
    out.splitY = split.y;
    if (!onShow) {
        return out;
    }
    for (const bool rows : {true, false}) {
        const QVector<AxisPane> list = panes(rows);
        const QVector<Band> first = paneBands(list.first(), rows);
        const QVector<Band> far = paneBands(list.last(), rows);
        const qint32 a = first.isEmpty() ? 0 : first.first().index;
        const qint32 b = far.isEmpty() ? a : far.first().index;
        (rows ? out.topLeft.row : out.topLeft.col) = a;
        (rows ? out.farTopLeft.row : out.farTopLeft.col) = b;
    }
    return out;
}

void SpreadsheetItem::setSheetWindow(const QString &sheet, const SheetWindow &window)
{
    syncSplitSheet();
    if (sheet != m_splitSheet) {
        SplitState split;
        split.x = qMax<qreal>(0, window.splitX);
        split.y = qMax<qreal>(0, window.splitY);
        if (split.x > 0 || split.y > 0) {
            m_splits.insert(sheet, split);
        } else {
            m_splits.remove(sheet);
        }
        return;
    }
    setZoom(window.zoom);
    const Sheet *shown = activeSheet();
    const QSet<qint32> hidden = shown != nullptr ? shown->filteredOutRows() : QSet<qint32>();
    const auto rowSize = [&](qint32 row) { return visibleRowHeightPx(row, hidden); };
    const auto colSize = [&](qint32 col) { return colWidthPx(col); };
    const CellAddr frozenAt = frozen();
    if (frozenAt.row > 0 || frozenAt.col > 0) {
        // A frozen sheet has no split; its scrolling pane starts at the
        // first line after the frozen ones.
        clearSplit();
        setScrollY(offsetOf(qMax(window.farTopLeft.row, frozenAt.row), rowSize) - offsetOf(frozenAt.row, rowSize));
        setScrollX(offsetOf(qMax(window.farTopLeft.col, frozenAt.col), colSize) - offsetOf(frozenAt.col, colSize));
        return;
    }
    setSplitX(window.splitX);
    setSplitY(window.splitY);
    // Each split axis: the first pane at topLeft, the far one at
    // farTopLeft; an axis without a split scrolls to topLeft.
    if (m_split.y > 0) {
        setSplitScrollY(offsetOf(window.topLeft.row, rowSize));
        setScrollY(offsetOf(window.farTopLeft.row, rowSize));
    } else {
        setScrollY(offsetOf(window.topLeft.row, rowSize));
    }
    if (m_split.x > 0) {
        setSplitScrollX(offsetOf(window.topLeft.col, colSize));
        setScrollX(offsetOf(window.farTopLeft.col, colSize));
    } else {
        setScrollX(offsetOf(window.topLeft.col, colSize));
    }
    update();
}

} // namespace QindaOffice::Apps::QindaCalc
