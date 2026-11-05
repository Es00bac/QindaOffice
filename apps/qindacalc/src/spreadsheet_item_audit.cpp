// SPDX-License-Identifier: GPL-3.0-or-later
// SpreadsheetItem's M104 overlay (D-121): Excel's green error indicators —
// a small triangle in a cell's top-left corner while background error
// checking finds something in it (error_check.h) — and the arrows of Trace
// Precedents / Dependents / Error: a dot in the first cell of what is read, a
// box round a block, a line with an arrowhead to the cell with the formula;
// blue, red where the tail shows an error, dashed black to or from a worksheet
// icon when the other end is on another sheet. Painted inside paintGrid's
// translate, in GRID coordinates, over the cells and under the cursor — and,
// like the invalid-data circles, document overlays: the same on every theme.

#include "spreadsheet_item.h"

#include "spreadsheet_document.h"

#include <QLineF>
#include <QPainter>
#include <QPolygonF>

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;

namespace {

const QColor kArrowBlue(0x1f, 0x4e, 0xc8);
const QColor kArrowRed(0xd0, 0x10, 0x10);
const QColor kArrowBlack(0x20, 0x20, 0x20);
const QColor kIndicatorGreen(0x1f, 0x9d, 0x3a);

// The point where the segment from `from` to the centre of `box` meets the box's edge.
QPointF entryPoint(const QPointF &from, const QRectF &box)
{
    const QLineF line(from, box.center());
    const QLineF edges[] = {QLineF(box.topLeft(), box.topRight()), QLineF(box.topRight(), box.bottomRight()),
                            QLineF(box.bottomRight(), box.bottomLeft()), QLineF(box.bottomLeft(), box.topLeft())};
    for (const QLineF &edge : edges) {
        QPointF hit;
        if (line.intersects(edge, &hit) == QLineF::BoundedIntersection) {
            return hit;
        }
    }
    return box.center();
}

void arrowhead(QPainter &p, const QPointF &tip, const QPointF &from, qreal size, const QColor &ink)
{
    const QLineF line(tip, from);
    const QLineF left = QLineF::fromPolar(size, line.angle() + 24).translated(tip);
    const QLineF right = QLineF::fromPolar(size, line.angle() - 24).translated(tip);
    p.setPen(Qt::NoPen);
    p.setBrush(ink);
    p.drawPolygon(QPolygonF({tip, left.p2(), right.p2()}));
}

// A worksheet icon: a page with a few lines.
void sheetIcon(QPainter &p, const QRectF &box)
{
    p.setPen(QPen(kArrowBlack, 1));
    p.setBrush(Qt::white);
    p.drawRect(box);
    for (int i = 1; i <= 3; ++i) {
        const qreal y = box.top() + box.height() * i / 4.5;
        p.drawLine(QPointF(box.left() + 2, y), QPointF(box.right() - 2, y));
    }
}

} // namespace

void SpreadsheetItem::setAuditArrows(const QList<AuditArrowView> &arrows)
{
    if (m_auditArrows == arrows) {
        return;
    }
    m_auditArrows = arrows;
    update();
}

void SpreadsheetItem::setErrorChecking(const ErrorCheckOptions &options)
{
    if (m_errorOptions == options) {
        return;
    }
    m_errorOptions = options;
    update();
}

void SpreadsheetItem::paintAuditOverlay(QPainter &p, const QVector<Band> &rows, const QVector<Band> &cols)
{
    paintErrorIndicators(p, rows, cols);
    paintAuditArrows(p);
}

void SpreadsheetItem::paintErrorIndicators(QPainter &p, const QVector<Band> &rows, const QVector<Band> &cols)
{
    if (!m_errorOptions.background || m_document == nullptr || activeSheet() == nullptr) {
        return;
    }
    const Workbook *book = m_document->workbook();
    const qint32 sheet = sheetIndex();
    p.save();
    p.setPen(Qt::NoPen);
    p.setBrush(kIndicatorGreen);
    for (const Band &row : rows) {
        for (const Band &col : cols) {
            if (errorsAt(*book, sheet, {row.index, col.index}, m_errorOptions).isEmpty()) {
                continue;
            }
            const QRectF cell = cellRect({row.index, col.index});
            const qreal size = qMin(6.0 * renderZoom() + 1.0, qMin(cell.width(), cell.height()) / 2);
            if (size >= 2) {
                p.drawPolygon(QPolygonF({cell.topLeft(), cell.topLeft() + QPointF(size, 0), cell.topLeft() + QPointF(0, size)}));
            }
        }
    }
    p.restore();
}

void SpreadsheetItem::paintAuditArrows(QPainter &p)
{
    if (m_auditArrows.isEmpty()) {
        return;
    }
    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);
    const qreal z = qMax(0.6, renderZoom());
    for (const AuditArrowView &arrow : std::as_const(m_auditArrows)) {
        const bool offSheet = arrow.tailOffSheet || arrow.headOffSheet;
        const QColor ink = arrow.error ? kArrowRed : (offSheet ? kArrowBlack : kArrowBlue);
        QPen pen(ink, 1.5, offSheet ? Qt::DashLine : Qt::SolidLine);
        QPointF from;
        QPointF to;
        QRectF headBox;
        if (arrow.tailOffSheet) {
            headBox = cellRect(arrow.head);
            const QRectF icon(headBox.left() - 34 * z, headBox.top() - 26 * z, 15 * z, 19 * z);
            sheetIcon(p, icon);
            from = icon.center();
        } else {
            const QRectF first = cellRect(arrow.tail.topLeft);
            const QRectF box(first.topLeft(), cellRect(arrow.tail.bottomRight).bottomRight());
            if (arrow.tail.cellCount() > 1) {
                p.setPen(QPen(ink, 1));
                p.setBrush(Qt::NoBrush);
                p.drawRect(box);
            }
            from = first.center();
            p.setPen(Qt::NoPen);
            p.setBrush(ink);
            p.drawEllipse(from, 3.2, 3.2);
        }
        if (arrow.headOffSheet) {
            const QRectF tailBox = cellRect(arrow.tail.bottomRight);
            const QRectF icon(tailBox.right() + 20 * z, tailBox.top() - 26 * z, 15 * z, 19 * z);
            sheetIcon(p, icon);
            to = icon.center();
            headBox = icon;
        } else {
            if (!arrow.tailOffSheet) {
                headBox = cellRect(arrow.head);
            }
            to = headBox.center();
        }
        if (QLineF(from, to).length() < 2) {
            continue; // a cell that reads itself: the dot is the whole arrow
        }
        const QPointF tip = entryPoint(from, headBox);
        p.setPen(pen);
        p.setBrush(Qt::NoBrush);
        p.drawLine(from, tip);
        arrowhead(p, tip, from, 9 * z, ink);
    }
    p.restore();
}

} // namespace QindaOffice::Apps::QindaCalc
