// SPDX-License-Identifier: GPL-3.0-or-later
// SpreadsheetItem painting: the header bands, the grid pane by pane (M82:
// the frozen and scrolling parts, or a split's four panes — each clipped to
// itself, its cells painted by spreadsheet_item_cells.cpp) and the paint()
// that drives them. Moved from the Widgets view nearly verbatim: palette
// roles became the chrome colour properties, the document colours are
// fixed (D-004: paper stays paper).
//
// AGENT-GUARD: the grid is painted inside p.translate(headerWidth(),
// headerHeight()), so cellRect() is ALREADY correct in that block. Adding the
// header offset again there draws a full header down and to the right of the
// cell it belongs to — use cursorItemRect() only OUTSIDE the transform.

#include "spreadsheet_item.h"

#include "spreadsheet_document.h"

#include "sheet.h"

#include <QPainter>
#include <QPainterPath>
#include <QScopedValueRollback>

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;

namespace {
// The sheet is paper (D-004).
const QColor kPaper(Qt::white);
} // namespace

void SpreadsheetItem::paintHeaderBands(QPainter &p)
{
    if (!showHeadings()) { paintOutline(p); return; }
    if (m_pageLayout) p.setFont(scaledFont()); // labels must fit their scaled row bands
    const QList<CellRange> selections = selectionAreas(); // M106: every selected area
    const QColor selectedHeader = m_selectionColor.lighter(170);
    // The headers sit inside the outline gutter (M66): left of the row
    // headers, above the column headers; both are zero wide when the sheet
    // is not grouped.
    const qreal left = rowGutterPx();
    const qreal top = colGutterPx();

    const QRectF corner(left, top, kHeaderWidth, kHeaderHeight);
    p.fillRect(corner, m_headerColor);
    p.setPen(m_headerLineColor);
    // The corner box selects the whole sheet: the little triangle every
    // spreadsheet uses.
    const QPolygonF marker({QPointF(left + kHeaderWidth - 6, top + 5),
                            QPointF(left + kHeaderWidth - 6, top + kHeaderHeight - 5),
                            QPointF(left + 6, top + kHeaderHeight - 5)});
    p.setBrush(m_headerTextColor);
    p.drawPolygon(marker);
    p.setBrush(Qt::NoBrush);

    p.save();
    p.translate(headerWidth(), top);
    for (const Band &band : visibleColumnBands()) {
        const QRectF r(band.pos, 0, band.size, kHeaderHeight);
        bool selected = false;
        for (const CellRange &area : selections) {
            selected = selected || (band.index >= area.topLeft.col && band.index <= area.bottomRight.col);
        }
        p.fillRect(r, selected ? selectedHeader : m_headerColor);
        p.setPen(m_headerTextColor);
        p.drawText(r.adjusted(0, 0, -1, -1), Qt::AlignCenter, colName(band.index));
        p.setPen(m_headerLineColor);
        p.drawLine(r.bottomLeft(), r.bottomRight());
        p.drawLine(r.topRight(), r.bottomRight());
    }
    p.restore();

    p.save();
    p.translate(left, headerHeight());
    for (const Band &band : visibleRowBands()) {
        const QRectF r(0, band.pos, kHeaderWidth, band.size);
        bool selected = false;
        for (const CellRange &area : selections) {
            selected = selected || (band.index >= area.topLeft.row && band.index <= area.bottomRight.row);
        }
        p.fillRect(r, selected ? selectedHeader : m_headerColor);
        p.setPen(m_headerTextColor);
        p.drawText(r.adjusted(0, 0, -1, -1), Qt::AlignCenter, QString::number(band.index + 1));
        p.setPen(m_headerLineColor);
        p.drawLine(r.bottomLeft(), r.bottomRight());
        p.drawLine(r.bottomRight(), r.topRight());
    }
    p.restore();
    paintOutline(p);
}

void SpreadsheetItem::paintGrid(QPainter &p)
{
    if (activeSheet() == nullptr) {
        return;
    }
    p.save();
    p.translate(headerWidth(), headerHeight());
    p.setClipRect(QRectF(0, 0, viewportWidth(), viewportHeight()));
    if (m_pageLayout) paintPageFurniture(p);
    const QVector<AxisPane> rowList = panes(true);
    const QVector<AxisPane> colList = panes(false);
    // Pane by pane, each clipped to itself (M82): a text overflowing its
    // cell stops at the pane's edge, and under a split cellRect() measures
    // in the pane being painted.
    for (int r = 0; r < rowList.size(); ++r) {
        for (int c = 0; c < colList.size(); ++c) {
            const AxisPane &rowPane = rowList.at(r);
            const AxisPane &colPane = colList.at(c);
            if (m_pageLayout && rowPane.pageArea != colPane.pageArea) continue;
            const QRectF area(colPane.start, rowPane.start, colPane.end - colPane.start, rowPane.end - rowPane.start);
            if (area.width() <= 0 || area.height() <= 0) {
                continue;
            }
            m_paintRowPane = r;
            m_paintColPane = c;
            p.save();
            p.setClipRect(area, Qt::IntersectClip);
            paintSheetBackground(p, rowPane, colPane);
            paintPaneCells(p, paneBands(rowPane, true), paneBands(colPane, false), colPane);
            if (m_pageLayout && activeSheet()->printArea().has_value() && !rowPane.repeated && !colPane.repeated) {
                const auto printed = m_pageAxes.areas.at(rowPane.pageArea).printedArea;
                QPainterPath outside; outside.addRect(area);
                if (printed.isValid()) {
                    QPainterPath inside; inside.addRect(QRectF(cellRect(printed.topLeft).topLeft(), cellRect(printed.bottomRight).bottomRight()));
                    outside = outside.subtracted(inside);
                }
                p.fillPath(outside, QColor(128, 128, 128, 35)); // nonprinting page-area overlay
            }
            paintPivotPlaceholders(p); // an empty PivotTable (M74)
            if (!rowPane.repeated && !colPane.repeated) {
            paintImages(p);
            paintCharts(p); // M105 (D-122)
            paintShapes(p);
            }
            paintPageBreaks(p);     // Page Break Preview (M78)
            paintInvalidCircles(p); // Circle Invalid Data (M78)
            paintAuditOverlay(p, paneBands(rowPane, true), paneBands(colPane, false)); // indicators and arrows (M104)
            paintSpillBorder(p);
            // Cursor outline last, in GRID coordinates (see the file comment).
            p.setPen(QPen(m_cursorColor, 2));
            p.setBrush(Qt::NoBrush);
            if (m_selectedPicture.isNull() && m_selectedShape.isNull()) {
                p.drawRect(cellRect(m_cursor));
                paintSelectionFrame(p);
            } // M106: the frame, the fill handle, the drag preview
            p.restore();
        }
    }
    m_paintRowPane = -1;
    m_paintColPane = -1;

    // The frozen split, so the user can see where the sheet stops scrolling.
    if (frozen().row > 0 || frozen().col > 0) {
        p.setPen(QPen(m_headerLineColor.darker(150), 2));
        if (frozen().row > 0) {
            const qreal y = rowList.last().start;
            p.drawLine(QPointF(0, y), QPointF(viewportWidth(), y));
        }
        if (frozen().col > 0) {
            const qreal x = colList.last().start;
            p.drawLine(QPointF(x, 0), QPointF(x, viewportHeight()));
        }
    }
    p.restore();
}

void SpreadsheetItem::setVisualPreview(SpreadsheetDocument *document)
{
    m_visualPreview = document;
    m_chartModels.clear();
    update();
}

void SpreadsheetItem::paint(QPainter *painter)
{
    // The preview never becomes the input/host document. Cache invalidation
    // happens when preview ownership changes, not by editing the source.
    QScopedValueRollback<SpreadsheetDocument *> preview(m_document,
        m_visualPreview ? m_visualPreview.data() : m_document);
    painter->fillRect(QRectF(0, 0, width(), height()), m_pageLayout ? m_headerColor : kPaper);
    paintGrid(*painter);
    paintHeaderBands(*painter);
    paintSplitBars(*painter); // M82: across the headers too
}

} // namespace QindaOffice::Apps::QindaCalc
