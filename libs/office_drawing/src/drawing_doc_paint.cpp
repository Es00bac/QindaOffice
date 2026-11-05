// SPDX-License-Identifier: GPL-3.0-or-later
#include "drawing_doc.h"
#include "drawing_style_paint.h"
#include "drawing_text_paint.h"
#include <QPainter>
#include <QTextCursor>
#include <QTextDocument>

namespace QindaOffice::Drawing {
void Doc::paint(QPainter *painter, const QRectF &rect, const IO::ThemeContext *theme, bool drawText) const
{
    if (!painter || !isValid()) return;
    const auto look = read(theme);
    const auto outline = look.customGeometry.isEmpty()
        ? Ooxml::Geometry::presetOutline(look.geometry, rect, look.adjustments)
        : Ooxml::Geometry::customOutline(look.customGeometry, rect);
    painter->save(); painter->setRenderHint(QPainter::Antialiasing);
    if (outline.isEmpty()) {
        // The source geometry is retained. A visible placeholder is more honest
        // than presenting a different shape as if its outline were supported.
        QPen pen(Qt::gray); pen.setStyle(Qt::DashLine); painter->setPen(pen);
        painter->setBrush(Qt::NoBrush); painter->drawRect(rect);
        painter->drawText(rect, Qt::AlignCenter | Qt::TextWordWrap, look.geometry);
    } else {
        Render::paintFill(painter, outline.fill, look.fill.plain, look.fill.style);
        const auto pen = Render::outlinePen(look.line.color, look.line.width, look.line.style);
        painter->setPen(pen); painter->setBrush(Qt::NoBrush); painter->drawPath(outline.stroke);
        if (!outline.stroke.isEmpty()) {
            const auto &path = outline.stroke;
            const QPointF start = path.pointAtPercent(0), end = path.pointAtPercent(1);
            const QPointF after = path.elementCount() > 1 ? QPointF(path.elementAt(1)) : end;
            const QPointF before = path.elementCount() > 1 ? QPointF(path.elementAt(path.elementCount() - 2)) : start;
            Render::paintLineEnd(painter, look.line.style.head, start, after, pen);
            Render::paintLineEnd(painter, look.line.style.tail, end, before, pen);
        }
    }
    if (!drawText) { painter->restore(); return; }
    const auto textRect = Ooxml::Geometry::textRect(look.geometry, rect, look.adjustments);
    auto body = look.body;
    if (body.autoFit == AutoFit::Normal && textRect.height() > 0 && !look.text.isEmpty()
        && Render::textHeight(look.text, textRect.width(), body) > textRect.height()) {
        qreal low = 1, high = body.fontScale;
        for (int i = 0; i < 12; ++i) {
            body.fontScale = (low + high) / 2;
            if (Render::textHeight(look.text, textRect.width(), body) <= textRect.height()) low = body.fontScale;
            else high = body.fontScale;
        }
        body.fontScale = low;
    }
    Render::paintText(painter, textRect, look.text, body);
    painter->restore();
}

QString Doc::html(const IO::ThemeContext *theme) const
{
    const auto look = read(theme);
    QTextDocument document; document.setDocumentMargin(0);
    QTextCursor cursor(&document); bool first = true;
    for (const auto &paragraph : look.text) {
        QTextBlockFormat block;
        block.setAlignment(Qt::Alignment(paragraph.alignment));
        block.setLeftMargin(paragraph.marginLeft * 96.0 / 72);
        block.setTextIndent(paragraph.indent * 96.0 / 72);
        if (paragraph.lineSpacing.value > 0)
            block.setLineHeight(paragraph.lineSpacing.unit == Spacing::Unit::Points ? paragraph.lineSpacing.value * 96.0 / 72 : paragraph.lineSpacing.value,
                paragraph.lineSpacing.unit == Spacing::Unit::Points ? QTextBlockFormat::FixedHeight : QTextBlockFormat::ProportionalHeight);
        if (first) { cursor.setBlockFormat(block); first = false; }
        else cursor.insertBlock(block);
        for (const auto &run : paragraph.runs) {
            auto format = Render::richTextFormat(run);
            if (!run.hyperlink.isEmpty()) { format.setAnchor(true); format.setAnchorHref(run.hyperlink); }
            cursor.insertText(run.text, format);
        }
    }
    return document.toHtml();
}
} // namespace QindaOffice::Drawing
