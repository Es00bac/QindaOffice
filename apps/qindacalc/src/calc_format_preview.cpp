// SPDX-License-Identifier: GPL-3.0-or-later
// The Format Cells previews (calc_format_preview.h, M107, D-124).

#include "calc_format_preview.h"

#include "calc_cell_paint.h"
#include "calc_cell_text.h"
#include "calc_format_internal.h"

#include <QFontMetricsF>
#include <QMouseEvent>
#include <QPainter>

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;
using namespace FormatCells;

namespace {

// The draft as one cell format (theme colours by the hex the dialog passed, which is the
// colour already resolved against the workbook's theme).
CellStyle styleOf(const QVariantMap &fields)
{
    CellStyle style;
    style.vAlign = kVAlignBottom;
    applyFields(&style, fields, {});
    const QVariantMap borders = fields.value(QStringLiteral("borders")).toMap();
    const auto edge = [&borders](const char *key) { return edgeFrom(borders.value(QString::fromLatin1(key)).toMap(), {}); };
    style.borders.left = edge("left");
    style.borders.right = edge("right");
    style.borders.top = edge("top");
    style.borders.bottom = edge("bottom");
    const BorderEdge up = edge("diagUp");
    const BorderEdge down = edge("diagDown");
    style.borders.diagonalUp = up.visible();
    style.borders.diagonalDown = down.visible();
    style.borders.diagonal = up.visible() ? up : down;
    return style;
}

} // namespace

FormatPreviewItem::FormatPreviewItem(QQuickItem *parent)
    : QQuickPaintedItem(parent)
{
    setAcceptedMouseButtons(Qt::LeftButton);
    setImplicitWidth(180);
    setImplicitHeight(96);
}

void FormatPreviewItem::setFields(const QVariantMap &fields)
{
    if (fields == m_fields) {
        return;
    }
    m_fields = fields;
    update();
    emit fieldsChanged();
}

void FormatPreviewItem::setText(const QString &text)
{
    if (text != m_text) {
        m_text = text;
        update();
        emit textChanged();
    }
}

void FormatPreviewItem::setMode(const QString &mode)
{
    if (mode != m_mode) {
        m_mode = mode;
        update();
        emit modeChanged();
    }
}

void FormatPreviewItem::setInsideLines(bool inside)
{
    if (inside != m_inside) {
        m_inside = inside;
        update();
        emit modeChanged();
    }
}

void FormatPreviewItem::setShowBorders(bool show)
{
    if (show != m_showBorders) {
        m_showBorders = show;
        update();
        emit modeChanged();
    }
}

void FormatPreviewItem::setGuideColor(const QColor &color)
{
    if (color != m_guide) {
        m_guide = color;
        update();
        emit modeChanged();
    }
}

QRectF FormatPreviewItem::blockRect() const
{
    return QRectF(0, 0, width(), height()).adjusted(14, 14, -14, -14);
}

void FormatPreviewItem::paint(QPainter *painter)
{
    painter->setRenderHint(QPainter::Antialiasing, false);
    painter->fillRect(QRectF(0, 0, width(), height()), Qt::white); // paper (D-004)
    if (m_mode == QLatin1String("borders")) {
        paintBorders(*painter);
    } else {
        paintSample(*painter);
    }
}

void FormatPreviewItem::paintSample(QPainter &p)
{
    const CellStyle style = styleOf(m_fields);
    const QRectF cell = QRectF(0, 0, width(), height()).adjusted(8, 8, -8, -8);
    paintCellFill(p, cell, style, 1.0);
    // The text: the draft's font, ink and Excel's placement.
    CellText text;
    text.text = m_text;
    text.style = &style;
    // Point sizes, as the grid's fonts: drawCellText scales the font it is given.
    QFont font;
    font.setPointSizeF(style.fontSize > 0 ? style.fontSize : 11.0);
    if (!style.fontFamily.isEmpty()) {
        font.setFamily(style.fontFamily);
    }
    font.setBold(style.bold);
    font.setItalic(style.italic);
    font.setStrikeOut(style.strikeout);
    text.font = font;
    text.ink = style.fg.has_value() ? toQColor(*style.fg) : QColor(0x20, 0x20, 0x28);
    text.underline = style.underline;
    text.script = style.script;
    text.sizeScale = 1.0;
    text.indentStep = 3 * QFontMetricsF(font).horizontalAdvance(QLatin1Char(' '));
    text.wrap = style.wrap;
    switch (style.alignment) {
    case kAlignCenter:
    case kAlignCenterContinuous: text.horizontal = Qt::AlignHCenter; break;
    case kAlignRight: text.horizontal = Qt::AlignRight; break;
    default: text.horizontal = Qt::AlignLeft; break;
    }
    p.save();
    p.setClipRect(cell);
    drawCellText(p, cell.adjusted(4, 1, -4, -1), text);
    p.restore();
    if (m_showBorders) {
        const StyleAt styleAt = [&style](qint32 row, qint32 col) -> const CellStyle * { return row == 0 && col == 0 ? &style : nullptr; };
        const SameBlock same = [](qint32, qint32, qint32, qint32) { return false; };
        paintCellBorders(p, cell, 0, 0, styleAt, same, 1.0, true, 0xF);
        paintCellDiagonals(p, cell, style, 1.0);
    }
}

void FormatPreviewItem::paintBorders(QPainter &p)
{
    const CellStyle edges = styleOf(m_fields);
    const QRectF block = blockRect();
    const int cols = m_inside ? 2 : 1;
    const int rows = m_inside ? 2 : 1;
    const QVariantMap borders = m_fields.value(QStringLiteral("borders")).toMap();
    const auto edge = [&borders](const char *key) { return edgeFrom(borders.value(QString::fromLatin1(key)).toMap(), {}); };
    // The block's cells: the outline on its sides, the inside lines between the cells.
    QVector<CellStyle> cells(rows * cols);
    for (int r = 0; r < rows; ++r) {
        for (int c = 0; c < cols; ++c) {
            CellStyle &cell = cells[r * cols + c];
            cell.borders.left = c == 0 ? edge("left") : edge("insideV");
            cell.borders.right = c == cols - 1 ? edge("right") : edge("insideV");
            cell.borders.top = r == 0 ? edge("top") : edge("insideH");
            cell.borders.bottom = r == rows - 1 ? edge("bottom") : edge("insideH");
        }
    }
    // Faint guides: where the cells are, and the sample text they would hold.
    p.setPen(QPen(m_guide, 1, Qt::DotLine));
    const qreal cw = block.width() / cols;
    const qreal ch = block.height() / rows;
    for (int c = 0; c <= cols; ++c) {
        p.drawLine(QPointF(block.left() + c * cw, block.top() - 6), QPointF(block.left() + c * cw, block.top() + 3));
        p.drawLine(QPointF(block.left() + c * cw, block.bottom() - 3), QPointF(block.left() + c * cw, block.bottom() + 6));
    }
    for (int r = 0; r <= rows; ++r) {
        p.drawLine(QPointF(block.left() - 6, block.top() + r * ch), QPointF(block.left() + 3, block.top() + r * ch));
        p.drawLine(QPointF(block.right() - 3, block.top() + r * ch), QPointF(block.right() + 6, block.top() + r * ch));
    }
    p.setPen(m_guide);
    for (int r = 0; r < rows; ++r) {
        for (int c = 0; c < cols; ++c) {
            p.drawText(QRectF(block.left() + c * cw, block.top() + r * ch, cw, ch), Qt::AlignCenter, tr("Text"));
        }
    }
    const StyleAt styleAt = [&cells, rows, cols](qint32 row, qint32 col) -> const CellStyle * {
        return row >= 0 && col >= 0 && row < rows && col < cols ? &cells.at(row * cols + col) : nullptr;
    };
    const SameBlock same = [](qint32, qint32, qint32, qint32) { return false; };
    for (int r = 0; r < rows; ++r) {
        for (int c = 0; c < cols; ++c) {
            const int forced = (r == 0 ? 1 : 0) | (c == 0 ? 2 : 0) | (r == rows - 1 ? 4 : 0) | (c == cols - 1 ? 8 : 0);
            paintCellBorders(p, QRectF(block.left() + c * cw, block.top() + r * ch, cw, ch), r, c, styleAt, same, 1.0, true, forced);
        }
    }
    paintCellDiagonals(p, block, edges, 1.0);
}

void FormatPreviewItem::mousePressEvent(QMouseEvent *event)
{
    event->accept();
    if (m_mode != QLatin1String("borders")) {
        return;
    }
    const QRectF block = blockRect();
    const QPointF at = event->position();
    constexpr qreal reach = 9;
    const bool nearLeft = qAbs(at.x() - block.left()) <= reach;
    const bool nearRight = qAbs(at.x() - block.right()) <= reach;
    const bool nearTop = qAbs(at.y() - block.top()) <= reach;
    const bool nearBottom = qAbs(at.y() - block.bottom()) <= reach;
    const bool insideX = at.x() >= block.left() - reach && at.x() <= block.right() + reach;
    const bool insideY = at.y() >= block.top() - reach && at.y() <= block.bottom() + reach;
    if (nearLeft && insideY) {
        emit edgeClicked(QStringLiteral("left"));
    } else if (nearRight && insideY) {
        emit edgeClicked(QStringLiteral("right"));
    } else if (nearTop && insideX) {
        emit edgeClicked(QStringLiteral("top"));
    } else if (nearBottom && insideX) {
        emit edgeClicked(QStringLiteral("bottom"));
    } else if (m_inside && qAbs(at.x() - block.center().x()) <= reach && insideY) {
        emit edgeClicked(QStringLiteral("insideV"));
    } else if (m_inside && qAbs(at.y() - block.center().y()) <= reach && insideX) {
        emit edgeClicked(QStringLiteral("insideH"));
    } else if (block.contains(at)) {
        // A click on a diagonal of the block: the one the point is nearer.
        const qreal fx = (at.x() - block.left()) / block.width();
        const qreal fy = (at.y() - block.top()) / block.height();
        emit edgeClicked(qAbs(fx - fy) < qAbs(fx - (1 - fy)) ? QStringLiteral("diagDown") : QStringLiteral("diagUp"));
    }
}

} // namespace QindaOffice::Apps::QindaCalc
