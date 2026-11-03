// SPDX-License-Identifier: GPL-3.0-or-later
// A cell's text laid out and drawn (calc_cell_text.h, M99, D-115).
//
// AGENT-NOTE: everything here goes through QTextLayout, one layout per cell:
// the same shaping Qt's drawText uses, but with the lines positioned by hand,
// because Excel's placement (a justified or distributed line, an indent, a
// block turned to an angle, a vertical Justify) is not what drawText's
// alignment flags say. Underlines are drawn here, not by Qt: Qt has one kind.

#include "calc_cell_text.h"

#include "calc_cell_paint.h"

#include <QFontMetricsF>
#include <QPainter>
#include <QTextLayout>
#include <QTextLine>
#include <QtMath>

#include <memory>

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;

namespace {

// A stretch of the text drawn in one font.
struct Span {
    qint32 start = 0;
    qint32 length = 0;
    QFont font;
    QColor color;
    Underline underline;
};

QString layoutText(const QString &text)
{
    QString out = text;
    out.replace(QLatin1Char('\n'), QChar::LineSeparator); // same length: run offsets keep
    out.replace(QLatin1Char('\r'), QString());
    return out;
}

// The spans of the text: the runs when they cover it, else the cell's font.
QList<Span> spansOf(const CellText &t, qreal factor)
{
    QFont base = t.font;
    base.setPointSizeF(qMax<qreal>(0.5, t.font.pointSizeF() * factor));
    base.setUnderline(false);
    QList<Span> spans;
    const bool useRuns = t.rich != nullptr && !t.rich->runs.isEmpty() && t.rich->plainText() == t.text;
    if (!useRuns) {
        spans.append({0, qint32(t.text.size()), base, t.ink, t.underline});
        return spans;
    }
    qint32 at = 0;
    for (const TextRun &run : t.rich->runs) {
        Span span;
        span.start = at;
        span.length = qint32(run.text.size());
        span.font = base;
        span.color = t.ink;
        span.underline = t.underline;
        const RunFont &f = run.font;
        if (f.family.has_value() && !f.family->isEmpty()) span.font.setFamily(*f.family);
        if (f.size.has_value()) span.font.setPointSizeF(qMax<qreal>(0.5, *f.size * t.sizeScale * factor));
        if (f.bold.has_value()) span.font.setBold(*f.bold);
        if (f.italic.has_value()) span.font.setItalic(*f.italic);
        if (f.strikeout.has_value()) span.font.setStrikeOut(*f.strikeout);
        if (f.underline.has_value()) span.underline = *f.underline;
        if (f.color.has_value() && !t.flatInk) span.color = toQColor(*f.color);
        spans.append(span);
        at += span.length;
    }
    return spans;
}

// The script of a span: the cell's, or a run's own.
FontScript scriptOf(const CellText &t, qint32 start)
{
    if (t.rich == nullptr || t.rich->runs.isEmpty() || t.rich->plainText() != t.text) {
        return t.script;
    }
    qint32 at = 0;
    for (const TextRun &run : t.rich->runs) {
        const qint32 end = at + qint32(run.text.size());
        if (start >= at && start < end) {
            return run.font.script.value_or(t.script);
        }
        at = end;
    }
    return t.script;
}

struct Laid {
    std::unique_ptr<QTextLayout> layout;
    QList<Span> spans;
    QList<QTextLine> lines;
    qreal width = 0;  // the widest line, as laid out
    qreal height = 0; // all the lines
};

// `width` <= 0: one unbounded line per paragraph. `letterSpacing` stretches
// every character (Distributed).
Laid lay(const CellText &t, qreal width, qreal factor, bool wrap, bool justify, qreal letterSpacing = 0)
{
    Laid laid;
    laid.spans = spansOf(t, factor);
    laid.layout = std::make_unique<QTextLayout>(layoutText(t.text), laid.spans.isEmpty() ? t.font : laid.spans.first().font);
    QList<QTextLayout::FormatRange> formats;
    for (const Span &span : std::as_const(laid.spans)) {
        if (span.length <= 0) {
            continue;
        }
        QTextCharFormat format;
        QFont font = span.font;
        if (letterSpacing != 0) {
            font.setLetterSpacing(QFont::AbsoluteSpacing, letterSpacing);
        }
        format.setFont(font);
        format.setForeground(span.color);
        if (const FontScript script = scriptOf(t, span.start); script != FontScript::Baseline) {
            format.setVerticalAlignment(script == FontScript::Superscript ? QTextCharFormat::AlignSuperScript
                                                                           : QTextCharFormat::AlignSubScript);
        }
        formats.append({span.start, span.length, format});
    }
    laid.layout->setFormats(formats);
    QTextOption option;
    option.setWrapMode(wrap && width > 0 ? QTextOption::WrapAtWordBoundaryOrAnywhere : QTextOption::NoWrap);
    option.setAlignment(justify ? Qt::AlignJustify : Qt::AlignLeft);
    if (t.style != nullptr && t.style->readingOrder != 0) {
        option.setTextDirection(t.style->readingOrder == 2 ? Qt::RightToLeft : Qt::LeftToRight);
    }
    laid.layout->setTextOption(option);
    laid.layout->beginLayout();
    qreal y = 0;
    while (true) {
        QTextLine line = laid.layout->createLine();
        if (!line.isValid()) {
            break;
        }
        line.setLineWidth(width > 0 ? width : 1.0e7);
        line.setPosition(QPointF(0, y));
        y += line.height();
        laid.width = qMax(laid.width, line.naturalTextWidth());
        laid.lines.append(line);
    }
    laid.layout->endLayout();
    laid.height = y;
    return laid;
}

// Underline segments of a line, drawn as Excel draws the kinds: a single or
// double line under the characters, an accounting one across the whole width.
void drawUnderlines(QPainter &p, const Laid &laid, const QTextLine &line, const QPointF &origin, const QRectF &across)
{
    const qint32 lineStart = line.textStart();
    const qint32 lineEnd = lineStart + line.textLength();
    for (const Span &span : laid.spans) {
        if (!span.underline) {
            continue;
        }
        const qint32 from = qMax(span.start, lineStart);
        const qint32 to = qMin(span.start + span.length, lineEnd);
        if (to <= from) {
            continue;
        }
        qreal x0 = origin.x() + line.x() + line.cursorToX(from);
        qreal x1 = origin.x() + line.x() + line.cursorToX(to);
        if (span.underline.isAccounting()) {
            x0 = across.left();
            x1 = across.right();
        }
        const QFontMetricsF metrics(span.font);
        const qreal thickness = qMax<qreal>(1.0, metrics.lineWidth());
        const qreal baseline = origin.y() + line.y() + line.ascent();
        const qreal y = baseline + qMax<qreal>(1.0, metrics.underlinePos()) + thickness / 2;
        p.fillRect(QRectF(x0, y - thickness / 2, x1 - x0, thickness), span.color);
        if (span.underline.isDouble()) {
            p.fillRect(QRectF(x0, y + thickness * 1.5, x1 - x0, thickness), span.color);
        }
    }
}

// The lines of `laid` placed in `box` and drawn. `inner` is the area the
// lines are aligned in (the box less the indent).
void drawBlock(QPainter &p, const Laid &laid, const QRectF &box, const QRectF &inner, Qt::Alignment horizontal,
               int vAlign, bool distributed)
{
    if (laid.lines.isEmpty()) {
        return;
    }
    const int count = int(laid.lines.size());
    qreal top = box.top();
    qreal gap = 0;
    const qreal free = box.height() - laid.height;
    switch (vAlign) {
    case kVAlignTop:
        break;
    case kVAlignBottom:
        top = box.bottom() - laid.height;
        break;
    case kVAlignJustify:
        gap = count > 1 && free > 0 ? free / (count - 1) : 0;
        break;
    case kVAlignDistributed:
        gap = free > 0 ? free / (count + 1) : 0;
        top = box.top() + gap;
        break;
    default:
        top = box.top() + free / 2;
        break;
    }
    qreal y = top;
    for (int i = 0; i < count; ++i) {
        QTextLine line = laid.lines.at(i);
        const qreal natural = line.naturalTextWidth();
        qreal x = inner.left();
        if (!distributed && horizontal.testFlag(Qt::AlignHCenter)) {
            x = inner.left() + (inner.width() - natural) / 2;
        } else if (!distributed && horizontal.testFlag(Qt::AlignRight)) {
            x = inner.right() - natural;
        }
        line.setPosition(QPointF(x, y));
        y += line.height() + gap;
    }
    laid.layout->draw(&p, QPointF(0, 0));
    for (const QTextLine &line : laid.lines) {
        drawUnderlines(p, laid, line, QPointF(0, 0), box);
    }
}

// The block, unrotated, in a box of the size it needs or is given.
void drawFlat(QPainter &p, const QRectF &box, const CellText &t)
{
    const CellStyle *s = t.style;
    const int vAlign = s != nullptr ? s->vAlign : kVAlignCenter;
    const int alignment = s != nullptr ? s->alignment : kAlignGeneral;
    const bool distributed = alignment == kAlignDistributed;
    const bool justify = alignment == kAlignJustify && t.wrap;
    const qreal indent = indentWidth(t);
    QRectF inner = box;
    if (indent > 0 && !t.horizontal.testFlag(Qt::AlignHCenter)) {
        if (t.horizontal.testFlag(Qt::AlignRight)) {
            inner.setRight(inner.right() - indent);
        } else {
            inner.setLeft(inner.left() + indent);
        }
    } else if (indent > 0 && distributed) {
        inner.adjust(indent, 0, -indent, 0);
    }
    const bool shrink = s != nullptr && s->shrinkToFit && !t.wrap;
    qreal factor = 1.0;
    if (shrink) {
        const Laid natural = lay(t, 0, 1.0, false, false);
        if (natural.width > inner.width() && inner.width() > 0 && natural.width > 0) {
            factor = qMax<qreal>(0.2, inner.width() / natural.width * 0.98);
        }
    }
    Laid laid = lay(t, t.wrap ? inner.width() : 0, factor, t.wrap, justify);
    if (distributed) {
        // Every character is spread to fill the line: the free width over
        // the characters, half of it on each side as the margins.
        const qint32 characters = qint32(t.text.size());
        if (characters > 0 && laid.width < inner.width()) {
            const qreal spacing = (inner.width() - laid.width) / characters;
            laid = lay(t, 0, factor, false, false, spacing);
            QRectF spread = inner;
            spread.setLeft(inner.left() + spacing / 2);
            drawBlock(p, laid, box, spread, Qt::AlignLeft, vAlign, true);
            return;
        }
    }
    drawBlock(p, laid, box, inner, t.horizontal, vAlign, false);
}

// Text turned by Excel's rotation (1…90 counterclockwise, 91…180 clockwise
// as value − 90) or stacked upright (255): the block is laid out flat, then
// placed by its rotated bounding box where the alignments say.
void drawTurned(QPainter &p, const QRectF &box, const CellText &t, int rotation)
{
    const CellStyle *s = t.style;
    const int vAlign = s != nullptr ? s->vAlign : kVAlignCenter;
    if (rotation == kRotationStacked) {
        CellText stacked = t;
        QString letters;
        for (const QChar c : t.text) {
            letters += c;
            letters += QChar::LineSeparator;
        }
        letters.chop(1);
        stacked.text = letters;
        stacked.rich = nullptr; // the characters moved: their runs no longer line up
        stacked.horizontal = Qt::AlignHCenter;
        stacked.wrap = false;
        const Laid laid = lay(stacked, 0, 1.0, false, false);
        QRectF block(0, 0, laid.width, laid.height);
        block.moveLeft(t.horizontal.testFlag(Qt::AlignHCenter) ? box.center().x() - block.width() / 2
                       : t.horizontal.testFlag(Qt::AlignRight)  ? box.right() - block.width()
                                                                : box.left());
        block.moveTop(vAlign == kVAlignTop ? box.top() : vAlign == kVAlignBottom ? box.bottom() - block.height()
                                                                                 : box.center().y() - block.height() / 2);
        drawBlock(p, laid, block, block, Qt::AlignHCenter, kVAlignTop, false);
        return;
    }
    const qreal degrees = rotation <= 90 ? rotation : -(rotation - 90); // counterclockwise positive
    const qreal angle = qDegreesToRadians(qAbs(degrees));
    const qreal c = qCos(angle);
    const qreal sn = qSin(angle);
    // The room along the text: the box's height for a vertical block, else
    // whichever of its width and height the slanted line reaches first.
    qreal length = 0;
    if (t.wrap) {
        length = sn > 0.999 ? box.height() : qMin(box.width() / qMax(c, 0.01), box.height() / qMax(sn, 0.01));
    }
    const Laid laid = lay(t, length, 1.0, t.wrap, false);
    const qreal w = laid.width;
    const qreal h = laid.height;
    const qreal boundsW = w * c + h * sn;
    const qreal boundsH = w * sn + h * c;
    const qreal left = t.horizontal.testFlag(Qt::AlignHCenter) ? box.center().x() - boundsW / 2
        : t.horizontal.testFlag(Qt::AlignRight)                 ? box.right() - boundsW
                                                                : box.left();
    const qreal top = vAlign == kVAlignTop ? box.top() : vAlign == kVAlignBottom ? box.bottom() - boundsH
                                                                                 : box.center().y() - boundsH / 2;
    // Where the block's own top-left lands: counterclockwise text rises from
    // the bottom-left of its bounds, clockwise text falls from the top-left.
    const QPointF origin = degrees > 0 ? QPointF(left, top + w * sn) : QPointF(left + h * sn, top);
    p.save();
    p.translate(origin);
    p.rotate(-degrees);
    const QRectF local(0, 0, w, h);
    drawBlock(p, laid, local, local, t.horizontal, kVAlignTop, false);
    p.restore();
}

} // namespace

qreal indentWidth(const CellText &text)
{
    if (text.style == nullptr || text.style->indent <= 0 || text.horizontal.testFlag(Qt::AlignHCenter)) {
        // Distributed text is indented from both sides, though it is "centred".
        if (text.style == nullptr || text.style->alignment != kAlignDistributed || text.style->indent <= 0) {
            return 0;
        }
    }
    return text.style->indent * text.indentStep;
}

qreal naturalTextWidth(const CellText &text)
{
    // Plain text on one line is its font's advance: no layout needed for the
    // overflow test every text cell goes through on every paint.
    const bool plain = text.rich == nullptr && text.script == FontScript::Baseline
        && !text.text.contains(QLatin1Char('\n')) && (text.style == nullptr || text.style->rotation == 0);
    if (plain) {
        return QFontMetricsF(text.font).horizontalAdvance(text.text) + indentWidth(text);
    }
    const Laid laid = lay(text, 0, 1.0, false, false);
    return laid.width + indentWidth(text);
}

void drawCellText(QPainter &p, const QRectF &box, const CellText &text)
{
    if (text.text.isEmpty() || box.width() <= 0 || box.height() <= 0) {
        return;
    }
    p.save();
    const int rotation = text.style != nullptr ? text.style->rotation : 0;
    if (rotation != 0) {
        drawTurned(p, box, text, rotation);
    } else {
        drawFlat(p, box, text);
    }
    p.restore();
}

} // namespace QindaOffice::Apps::QindaCalc
