// SPDX-License-Identifier: GPL-3.0-or-later
// One cell's text in the grid (spreadsheet_item_cells.h, M82 D-091, M99
// D-115): its font, ink and Excel's placement, the columns it spills over,
// and the drawing — the part of the pane painting that only text needs.

#include "spreadsheet_item_cells.h"

#include "calc_cell_look.h"
#include "calc_cell_paint.h"

#include "number_format.h"

#include <QFontMetricsF>
#include <QPainter>
#include <QRegion>

namespace QindaOffice::Apps::QindaCalc::GridPaint {

using namespace CalcEng;

std::optional<TextPiece> buildTextPiece(const PieceContext &context, const CellLook &own)
{
    const Sheet &sheet = *context.sheet;
    const Cell *cellData = sheet.cellAt(own.addr);
    if (cellData == nullptr || own.conditional.hideValue) {
        return std::nullopt;
    }
    // Show Formulas (M104, D-121): a formula cell shows its formula as text and
    // every cell its value unformatted — Excel's Ctrl+`.
    const bool formulaView = sheet.showFormulas();
    const Value value = formulaView && cellData->hasFormula() ? Value(QStringLiteral("=") + cellData->formula)
                                                              : cellData->value;
    if (isBlank(value) || (!sheet.display().zeros && isNumber(value) && toNumber(value).value_or(1) == 0)) {
        return std::nullopt;
    }
    const CellStyle *style = own.style;
    const QString code = !formulaView && style != nullptr && !style->numberFormat.isEmpty() ? style->numberFormat
                                                                                            : QStringLiteral("General");
    const NumberFormat format(code);
    const FormattedText formatted = format.format(value);
    TextPiece piece;
    piece.addr = own.addr;
    piece.cell = own.rect;
    CellText& text = piece.text;
    text.style = style;
    QFont font = context.baseFont;
    if (style != nullptr) {
        if (!style->fontFamily.isEmpty()) {
            font.setFamily(style->fontFamily);
        }
        if (style->fontSize > 0) {
            font.setPointSizeF(style->fontSize * context.zoom);
        }
        font.setBold(style->bold);
        font.setItalic(style->italic);
        font.setStrikeOut(style->strikeout);
    }
    // The underline kind: the format's; a link reads as one (M66) and a rule
    // may switch it on or off.
    const bool link = context.hasLink && context.hasLink(own.addr);
    Underline underline = style != nullptr ? style->underline : Underline();
    if (link && !underline) {
        underline = Underline::Single;
    }
    const CondFormat &conditional = own.conditional;
    if (own.pivot && own.pivot->bold && (style == nullptr || !style->bold)) {
        font.setBold(true);
    }
    // A table style's font (M107): what the cell's own format leaves at its default.
    if (own.table) {
        if (own.table->bold.value_or(false) && (style == nullptr || !style->bold)) {
            font.setBold(true);
        }
        if (own.table->italic.value_or(false) && (style == nullptr || !style->italic)) {
            font.setItalic(true);
        }
        if (own.table->strikeout.value_or(false) && (style == nullptr || !style->strikeout)) {
            font.setStrikeOut(true);
        }
    }
    font.setBold(conditional.bold.value_or(font.bold()));
    font.setItalic(conditional.italic.value_or(font.italic()));
    font.setStrikeOut(conditional.strikeout.value_or(font.strikeOut()));
    if (conditional.underline.has_value()) {
        underline = *conditional.underline ? (underline ? underline : Underline(Underline::Single)) : Underline();
    }
    text.font = font;
    text.underline = underline;
    text.script = style != nullptr ? style->script : FontScript::Baseline;
    text.sizeScale = context.zoom;
    // One indent step is three spaces of the grid's Normal font.
    text.indentStep = 3 * QFontMetricsF(context.baseFont).horizontalAdvance(QLatin1Char(' '));
    if (conditional.foreground) {
        text.ink = toQColor(*conditional.foreground);
    } else if (formatted.colour.has_value()) {
        // A [Red]-style section colour wins over the font colour.
        text.ink = toQColor(*formatted.colour);
    } else if (style != nullptr && style->fg.has_value()) {
        text.ink = toQColor(*style->fg);
    } else if (own.pivot && own.pivot->text) {
        text.ink = toQColor(*own.pivot->text);
    } else if (link) {
        text.ink = context.linkInk;
    } else if (own.table && own.table->fontColor.has_value()) {
        text.ink = toQColor(*own.table->fontColor);
    } else {
        text.ink = context.baseInk;
    }
    piece.onCursor = own.selected && own.cursor;
    const CellHorizontal layout = horizontalLayout(value, style, own.merged);
    text.horizontal = layout.align;
    text.wrap = style != nullptr && style->wrap;
    // The runs apply while the text shown is the cell's own.
    if (cellData->rich != nullptr && isText(value) && formatted.text == std::get<QString>(value)) {
        text.rich = cellData->rich.get();
    }
    // A compact form's label sits one indent per level (M74); an icon
    // set's icon keeps the text clear of it (M78).
    const qreal extra = (own.pivot ? own.pivot->indent * 12.0 * context.zoom : 0.0)
        + (conditional.icon.has_value() && layout.align != Qt::AlignRight ? iconBox(own.rect).width() + 2 : 0.0);
    const QFontMetricsF metrics(font);
    const auto measure = [&metrics](const QString &shown) { return metrics.horizontalAdvance(shown); };
    const qreal room = own.rect.width() - 2 * kInset - extra - indentWidth(text);
    QString shown = formatted.text;
    if (layout.numeric) {
        shown = fittedNumber(std::get<double>(value), shown, format.isGeneral(), room, measure);
    }
    if (layout.fill) {
        shown = filledText(shown, room, measure);
    } else if (formatted.fillAt >= 0) {
        shown = paddedText(formatted.text, shown, formatted.fillAt, formatted.fillChar, room, measure); // Accounting (M107)
    }
    text.text = shown;
    const qreal need = naturalTextWidth(text) + 2 * kInset + extra;
    const SpillJoin joins = layout.across ? SpillJoin([&sheet, &context](const CellAddr &at) {
        const CellStyle *neighbour = context.book->style(sheet.styleIdAt(at));
        return neighbour != nullptr && neighbour->alignment == kAlignCenterContinuous;
    }) : SpillJoin();
    piece.span = own.merged ? SpillSpan{own.addr.col, own.addr.col}
                            : spillSpan(sheet, own.addr, layout.spill, need, context.width, context.minCol, context.maxCol, joins);
    if (layout.across && !own.merged) {
        // Center Across Selection centres over the cell AND the empty cells to
        // its right that are formatted the same way, whether the text needs
        // them or not (the left is never part of it).
        qint32 last = own.addr.col;
        for (qint32 col = own.addr.col + 1; col <= context.maxCol && !stopsSpill(sheet, {own.addr.row, col}) && joins({own.addr.row, col});
             ++col) {
            last = col;
        }
        piece.span = SpillSpan{own.addr.col, last};
    }
    // A text that never spills (wrapped, filled, merged, a number) is laid
    // out in its own cell: wrapping needs the cell's width.
    const qreal wide = layout.spill == SpillDirection::None ? own.rect.width() : qMax(own.rect.width(), need);
    const qreal left = layout.align == Qt::AlignRight ? own.rect.right() - wide
        : layout.align == Qt::AlignHCenter            ? own.rect.center().x() - wide / 2
                                                      : own.rect.left();
    piece.box = QRectF(left + extra, own.rect.top(), wide - extra, own.rect.height());
    if (own.merged || piece.span.first == piece.span.last) {
        piece.clip = own.rect;
    } else {
        const qreal x0 = context.colLeft(piece.span.first);
        const qreal x1 = context.colLeft(piece.span.last) + context.width(piece.span.last);
        piece.clip = QRectF(x0, own.rect.top(), x1 - x0, own.rect.height());
        if (layout.across) {
            piece.box = QRectF(x0 + extra, own.rect.top(), x1 - x0 - extra, own.rect.height()); // centred over the whole run
        }
    }
    return piece;
}

void drawTextPiece(QPainter &p, const TextPiece &piece)
{
    const QRectF box = piece.box.adjusted(kInset, 1, -kInset, -1);
    p.save();
    if (piece.onCursor) {
        // The cursor's own cell is a solid fill: its text is paper there and
        // ink where it runs on.
        p.setClipRegion(QRegion(piece.clip.toAlignedRect()).subtracted(QRegion(piece.cell.toAlignedRect())),
                        Qt::IntersectClip);
        drawCellText(p, box, piece.text);
        p.restore();
        p.save();
        p.setClipRect(piece.cell, Qt::IntersectClip);
        CellText onFill = piece.text;
        onFill.ink = kPaper;
        onFill.flatInk = true;
        drawCellText(p, box, onFill);
    } else {
        p.setClipRect(piece.clip, Qt::IntersectClip);
        drawCellText(p, box, piece.text);
    }
    p.restore();
}

} // namespace QindaOffice::Apps::QindaCalc::GridPaint
