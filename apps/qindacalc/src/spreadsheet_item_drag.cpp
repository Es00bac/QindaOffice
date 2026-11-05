// SPDX-License-Identifier: GPL-3.0-or-later
// SpreadsheetItem's fill handle and drag-and-drop (M106, D-123). The selection
// wears Excel's frame with a small square at its lower-right corner — the fill
// handle: dragged down, up, right or left it asks the host to AutoFill
// (fillRequested; Ctrl turns a copy into a series and back), a double click on
// it fills down to the end of the data beside it (fillDoubleClicked). Dragged
// by its border the selection moves (moveRequested; Ctrl copies, Shift
// inserts). The item itself never changes the document (AGENT-CONTRACT of
// spreadsheet_item.h): it previews with a dashed outline and reports.

#include "spreadsheet_item.h"
#include "calc_clipboard.h"
#include "calc_options.h"

#include "range_math.h"
#include "sheet.h"

#include <QMouseEvent>
#include <QPainter>

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;

namespace {
constexpr qreal kHandle = 6;     // the fill handle's side
constexpr qreal kBorderGrab = 3; // how near the frame a press picks the selection up
} // namespace

QRectF SpreadsheetItem::selectionGridRect() const
{
    const CellRange sel = selectionRange();
    return QRectF(cellRect(sel.topLeft).topLeft(), cellRect(sel.bottomRight).bottomRight());
}

bool SpreadsheetItem::editGesturesAllowed() const
{
    // Whole rows / columns and a selection of several areas do not drag.
    return !m_readOnly && !m_editing && m_document != nullptr && m_selectionKind == CellSelection && !isMultiSelection()
        && !m_pageBreaks.has_value();
}

bool SpreadsheetItem::overFillHandle(const QPointF &gridPos) const
{
    if (!editGesturesAllowed() || !CalcOptions::instance().fillHandle()) {
        return false;
    }
    const QRectF frame = selectionGridRect();
    return QRectF(frame.right() - kHandle / 2 - 2, frame.bottom() - kHandle / 2 - 2, kHandle + 4, kHandle + 4).contains(gridPos);
}

bool SpreadsheetItem::overSelectionBorder(const QPointF &gridPos) const
{
    if (!editGesturesAllowed() || !CalcOptions::instance().cellDragDrop() || overFillHandle(gridPos)) {
        return false;
    }
    const QRectF frame = selectionGridRect();
    const QRectF outer = frame.adjusted(-kBorderGrab, -kBorderGrab, kBorderGrab, kBorderGrab);
    const QRectF inner = frame.adjusted(kBorderGrab, kBorderGrab, -kBorderGrab, -kBorderGrab);
    return outer.contains(gridPos) && (!inner.isValid() || !inner.contains(gridPos));
}

bool SpreadsheetItem::editDragPress(const QPointF &gridPos, Qt::MouseButton button)
{
    if (button != Qt::LeftButton) {
        return false;
    }
    if (overFillHandle(gridPos)) {
        m_editDrag = EditDrag::Fill;
        m_dragSource = selectionRange();
        m_dragPreview = m_dragSource;
        update();
        return true;
    }
    if (overSelectionBorder(gridPos)) {
        m_editDrag = EditDrag::Move;
        m_dragSource = selectionRange();
        m_dragPreview = m_dragSource;
        m_dragGrab = cellAtPos(gridPos);
        update();
        return true;
    }
    return false;
}

bool SpreadsheetItem::editDragMove(const QPointF &gridPos)
{
    if (m_editDrag == EditDrag::None) {
        return false;
    }
    const CellAddr hit = cellAtPos(gridPos);
    const CellRange &s = m_dragSource;
    if (m_editDrag == EditDrag::Fill) {
        // How far the pointer is past each side of the selection, in cells; the longer way wins.
        const qint32 below = hit.row - s.bottomRight.row;
        const qint32 above = s.topLeft.row - hit.row;
        const qint32 right = hit.col - s.bottomRight.col;
        const qint32 left = s.topLeft.col - hit.col;
        const qint32 vertical = qMax(below, above);
        const qint32 horizontal = qMax(right, left);
        CellRange next = s;
        if (vertical <= 0 && horizontal <= 0) {
            next = s;
        } else if (vertical >= horizontal) {
            if (below > 0) {
                next.bottomRight.row = hit.row;
            } else {
                next.topLeft.row = hit.row;
            }
        } else if (right > 0) {
            next.bottomRight.col = hit.col;
        } else {
            next.topLeft.col = hit.col;
        }
        m_dragPreview = next;
    } else {
        const qint32 dr = qMax(hit.row - m_dragGrab.row, -s.topLeft.row);
        const qint32 dc = qMax(hit.col - m_dragGrab.col, -s.topLeft.col);
        m_dragPreview = translatedRange(s, dr, dc);
    }
    update();
    return true;
}

bool SpreadsheetItem::editDragRelease(Qt::KeyboardModifiers modifiers)
{
    if (m_editDrag == EditDrag::None) {
        return false;
    }
    const EditDrag kind = m_editDrag;
    const CellRange source = m_dragSource;
    const CellRange preview = m_dragPreview;
    m_editDrag = EditDrag::None;
    update();
    if (preview == source) {
        return true;
    }
    if (kind == EditDrag::Fill) {
        emit fillRequested(source, preview, (modifiers & Qt::ControlModifier) != 0);
    } else {
        emit moveRequested(source, preview.topLeft, (modifiers & Qt::ControlModifier) != 0, (modifiers & Qt::ShiftModifier) != 0);
    }
    return true;
}

void SpreadsheetItem::paintSelectionFrame(QPainter &p)
{
    if (m_document == nullptr || m_pageBreaks.has_value()) {
        return;
    }
    const CellRange cut = pendingCutRange(m_document, sheetIndex());
    if (cut.isValid()) {
        const QRectF frame = QRectF(cellRect(cut.topLeft).topLeft(), cellRect(cut.bottomRight).bottomRight()).adjusted(1, 1, -1, -1);
        p.save();
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(Qt::white, 2));
        p.drawRect(frame);
        QPen ants(Qt::black, 2, Qt::DashLine);
        ants.setDashOffset(m_cutDashOffset);
        p.setPen(ants);
        p.drawRect(frame);
        p.restore();
    }
    const CellRange sel = selectionRange();
    // The frame of a multi-cell selection (a single cell already wears its cursor outline).
    if (sel.cellCount() > 1 && m_selectionKind == CellSelection) {
        p.setPen(QPen(m_cursorColor, 2));
        p.setBrush(Qt::NoBrush);
        p.drawRect(selectionGridRect());
    }
    // The other areas of a selection of several (M106).
    for (const CellRange &area : selectionAreas()) {
        if (area == sel) continue;
        p.setPen(QPen(m_cursorColor, 2));
        p.setBrush(Qt::NoBrush);
        p.drawRect(QRectF(cellRect(area.topLeft).topLeft(), cellRect(area.bottomRight).bottomRight()));
    }
    if (editGesturesAllowed() && CalcOptions::instance().fillHandle()) {
        const QRectF frame = selectionGridRect();
        const QRectF handle(frame.right() - kHandle / 2, frame.bottom() - kHandle / 2, kHandle, kHandle);
        p.setPen(QPen(QColor(Qt::white), 1));
        p.setBrush(m_cursorColor);
        p.drawRect(handle);
    }
    // The preview of a drag in progress.
    if (m_editDrag != EditDrag::None && m_dragPreview != m_dragSource) {
        p.setPen(QPen(QColor(0x20, 0x20, 0x28), 2, Qt::DashLine));
        p.setBrush(Qt::NoBrush);
        p.drawRect(QRectF(cellRect(m_dragPreview.topLeft).topLeft(), cellRect(m_dragPreview.bottomRight).bottomRight()));
    }
}

} // namespace QindaOffice::Apps::QindaCalc
