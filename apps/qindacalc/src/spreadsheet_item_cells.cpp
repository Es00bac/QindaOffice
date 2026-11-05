// SPDX-License-Identifier: GPL-3.0-or-later
// SpreadsheetItem: the cells of one pane (M82, D-091), painted in passes so
// a text running on over its neighbours is never painted over by them —
// fills (and data bars) first, then the grid lines (none under text that
// runs on, as in Excel), then icons and text, then comment markers, filter
// buttons, PivotTable rules and borders. A merged range is one block,
// painted even while its first cell is scrolled away.
//
// Text follows calc_text_overflow.h — the printer's rules too: left and
// General text runs right over empty cells, right-aligned text left,
// centred text both ways; numbers too wide show #### (General ones give up
// digits first). A text whose cell is scrolled out of the pane still shows
// the part that reaches in (nearestStop finds it).
//
// AGENT-GUARD: everything here is in GRID coordinates inside the pane's
// clip (paintGrid); cellRect()/colLeft() measure in the pane being painted.

#include "spreadsheet_item.h"

#include "calc_cell_look.h"
#include "calc_document_style.h"
#include "calc_cell_paint.h"
#include "calc_sparkline_look.h"
#include "calc_table_look.h"
#include "calc_text_overflow.h"
#include "spreadsheet_document.h"
#include "spreadsheet_item_cells.h"

#include "filter_apply.h"
#include "sheet.h"

#include <QPainter>

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;

using namespace GridPaint;

namespace {

const QColor kGridLine(0xd8, 0xd8, 0xdc);
const QColor kCommentMarker(0xc0, 0x39, 0x2b);
// How far beyond a pane's edge a text is looked for whose overflow reaches
// in (px at 100 %): about 2,700 characters of the default font.
constexpr qreal kSpillReach = 16384;

QColor rgb(const Rgb &c)
{
    return QColor(c.r, c.g, c.b);
}

quint64 packed(qint32 row, qint32 col)
{
    return (quint64(quint32(col)) << 32) | quint32(row);
}

} // namespace

void SpreadsheetItem::paintPaneCells(QPainter &p, const QVector<Band> &rows, const QVector<Band> &cols,
                                     const AxisPane &colPane)
{
    const Sheet *sheetPtr = activeSheet();
    if (sheetPtr == nullptr || rows.isEmpty() || cols.isEmpty()) {
        return;
    }
    const Sheet &sheet = *sheetPtr;
    const Workbook &wb = *m_document->workbook();
    const qint32 shownSheet = sheetIndex();
    const CellRange selection = selectionRange();
    const QColor selectionFill = m_selectionColor.lighter(160);
    // The cell font scales with the view, or zooming would only move the
    // grid lines and leave the text at its original size.
    const QFont baseFont = scaledFont();
    const ColumnWidth width = [this](qint32 col) { return colWidthPx(col); };
    // A frozen pane's text spills only over its own columns; the scrolling
    // pane's over the columns from its first line on.
    const qint32 minCol = colPane.base;
    const qint32 maxCol = colPane.limit >= 0 ? colPane.limit - 1 : Sheet::kMaxCols - 1;
    const qint32 firstRow = rows.first().index;
    const qint32 lastRow = rows.last().index;
    const qint32 firstCol = cols.first().index;
    const qint32 lastCol = cols.last().index;

    // A table's style (M107, D-124): resolved once per table and paint, then layered per cell by the
    // engine (the whole table, stripes, first and last column, header and total rows, corners).
    const TableLook tables(wb, sheet);

    const auto lookOf = [&](const CellAddr &addr, const QRectF &rect, bool merged) {
        CellLook look;
        look.addr = addr;
        look.rect = rect;
        look.merged = merged;
        const qint32 styleId = sheet.styleIdAt(addr);
        // Styles live on EMPTY cells too (fill, borders).
        look.style = styleId != 0 ? wb.style(styleId) : nullptr;
        // Conditional formatting layers OVER the cell's own style and under
        // the selection; evaluated through the workbook so Expression and
        // DataBar rules resolve against live values.
        look.conditional = sheet.condFormats().isEmpty() ? CondFormat{} : wb.condFormatFor(shownSheet, addr);
        // A PivotTable's style (M74): drawn from its name, like a table's.
        look.pivot = sheet.pivots().isEmpty() ? std::nullopt : pivotLookAt(sheet, addr);
        // Live previews keep the selection outline, while their fills and
        // text colors must remain visible underneath the selected cells.
        look.selected = isSelected(addr) && m_visualPreview.isNull();
        look.cursor = addr == m_cursor;
        look.table = tables.at(addr);
        return look;
    };

    // ---- the cells in view, merged blocks as one ----
    QList<CellRange> merges;
    for (const CellRange &merge : sheet.merges()) {
        if (merge.topLeft.row <= lastRow && merge.bottomRight.row >= firstRow && merge.topLeft.col <= lastCol
            && merge.bottomRight.col >= firstCol) {
            merges.append(merge);
        }
    }
    const auto coveredBy = [&merges](const CellAddr &addr) -> const CellRange * {
        for (const CellRange &merge : merges) {
            if (merge.contains(addr)) {
                return &merge;
            }
        }
        return nullptr;
    };
    QList<CellLook> looks;
    looks.reserve(rows.size() * cols.size() + merges.size());
    for (const Band &rowBand : rows) {
        for (const Band &colBand : cols) {
            const CellAddr addr{rowBand.index, colBand.index};
            if (coveredBy(addr) != nullptr) {
                continue;
            }
            looks.append(lookOf(addr, QRectF(colBand.pos, rowBand.pos, colBand.size, rowBand.size), false));
        }
    }
    for (const CellRange &merge : std::as_const(merges)) {
        // Measured from its own corners, so a block whose first cell is
        // scrolled away still paints where it is.
        const QRectF first = cellRect(merge.topLeft);
        const QRectF last = cellRect(merge.bottomRight);
        looks.append(lookOf(merge.topLeft, QRectF(first.topLeft(), last.bottomRight()), true));
    }

    // ---- pass 1: fills, under everything ----
    for (const CellLook &look : std::as_const(looks)) {
        if (look.selected) {
            p.fillRect(look.rect, look.cursor ? m_selectionColor : selectionFill);
            continue;
        }
        if (look.pivot && look.pivot->fill) {
            p.fillRect(look.rect, rgb(*look.pivot->fill));
        }
        // A structured table's style is the LOWEST layer: direct fills and
        // conditional formats paint over it (Excel's precedence).
        if (look.table && look.table->fill.has_value()) {
            p.fillRect(look.rect, toQColor(*look.table->fill));
        }
        if (look.conditional.background) {
            p.fillRect(look.rect, rgb(*look.conditional.background));
        } else if (look.style != nullptr && look.style->hasFill()) {
            paintCellFill(p, look.rect, *look.style, 1.0);
        }
        if (look.conditional.dataBar.has_value()) {
            paintDataBar(p, look.rect, *look.conditional.dataBar); // under the text (M78)
        }
    }
    // M90 (D-098): sparklines, over the fills and under the text.
    if (!sheet.sparklineGroups().isEmpty()) {
        const SparklinePainter sparklines(wb, shownSheet);
        for (const CellLook &look : std::as_const(looks)) {
            sparklines.paint(p, look.addr, look.rect, renderZoom() * 96.0 / 72.0);
        }
    }

    // ---- the texts, and the grid lines they hide ----
    PieceContext context;
    context.sheet = &sheet;
    context.book = &wb;
    context.baseFont = baseFont;
    context.baseInk = documentCellInk(wb, kInk);
    context.linkInk = documentLinkInk(wb, kLinkInk);
    context.zoom = renderZoom();
    context.width = width;
    context.minCol = minCol;
    context.maxCol = maxCol;
    context.hasLink = [this](const CellAddr &at) { return hasLink(at); };
    context.colLeft = [this](qint32 col) { return qreal(colLeft(col)); };
    const auto pieceOf = [&](const CellAddr &addr, const QRectF &rect, const CellLook *look) -> std::optional<TextPiece> {
        return buildTextPiece(context, look != nullptr ? *look : lookOf(addr, rect, false));
    };

    QList<TextPiece> pieces;
    QSet<quint64> noRightLine; // (row, col) whose right grid line text crosses
    const auto keep = [&](const TextPiece &piece) {
        for (qint32 c = piece.span.first; c < piece.span.last; ++c) {
            noRightLine.insert(packed(piece.addr.row, c));
        }
        pieces.append(piece);
    };
    for (const CellLook &look : std::as_const(looks)) {
        if (const std::optional<TextPiece> piece = pieceOf(look.addr, look.rect, &look)) {
            keep(*piece);
        }
    }
    // Text whose cell is outside the pane but whose overflow reaches in.
    const qreal reach = kSpillReach * renderZoom();
    for (const Band &rowBand : rows) {
        const qint32 row = rowBand.index;
        for (const int step : {-1, 1}) {
            const qint32 from = step < 0 ? firstCol - 1 : lastCol + 1;
            if (from < minCol || from > maxCol) {
                continue;
            }
            const qint32 col = nearestStop(sheet, row, from, step, step < 0 ? minCol : maxCol, width, reach);
            if (col < 0 || sheet.mergeCovering({row, col}) != nullptr) {
                continue;
            }
            const CellAddr addr{row, col};
            const QRectF rect(colLeft(col), rowBand.pos, colWidthPx(col), rowBand.size);
            const std::optional<TextPiece> piece = pieceOf(addr, rect, nullptr);
            if (piece && (step < 0 ? piece->span.last >= firstCol : piece->span.first <= lastCol)) {
                keep(*piece);
            }
        }
    }

    // ---- pass 2: grid lines (not under text that runs on) ----
    p.setPen(kGridLine);
    if (sheet.display().gridLines) for (const CellLook &look : std::as_const(looks)) {
        const qint32 rightCol = look.merged ? coveredBy(look.addr)->bottomRight.col : look.addr.col;
        p.drawLine(look.rect.bottomLeft(), look.rect.bottomRight());
        if (!noRightLine.contains(packed(look.addr.row, rightCol))) {
            p.drawLine(look.rect.topRight(), look.rect.bottomRight());
        }
    }

    // ---- pass 3: icons and text ----
    for (const CellLook &look : std::as_const(looks)) {
        // An icon set's icon at the cell's left edge (M78, D-087).
        if (look.conditional.icon.has_value()) {
            paintCfIcon(p, iconBox(look.rect), *look.conditional.icon);
        }
    }
    for (const TextPiece &piece : std::as_const(pieces)) {
        drawTextPiece(p, piece);
    }

    // ---- pass 4: markers, buttons, rules and borders over the text ----
    // M108 (D-125): the sheet's filter and each table's, with their criteria.
    struct FilterPaint {
        FilterView view;
        AutoFilter criteria;
    };
    QList<FilterPaint> filterPaints;
    for (const FilterView &view : filterViews(sheet)) {
        filterPaints.append({view, filterOf(sheet, view)});
    }
    QHash<quint64, const ThreadedComment *> threads;
    for (const auto &entry : sheet.threadedComments().comments) if (entry.parentId.isEmpty()) threads.insert(entry.cell.key(), &entry);
    for (const CellLook &look : std::as_const(looks)) {
        const QRectF &cell = look.rect;
        const CellAddr &addr = look.addr;
        // A comment marker: the small corner triangle every spreadsheet
        // uses. The text itself is the hover tooltip.
        const auto *thread = threads.value(addr.key(), nullptr);
        if ((thread != nullptr && !thread->done) || (thread == nullptr && sheet.commentAt(addr) != nullptr)) {
            const QPolygonF marker({cell.topRight() + QPointF(-7, 1), cell.topRight() + QPointF(-1, 1),
                                    cell.topRight() + QPointF(-1, 7)});
            p.setPen(Qt::NoPen);
            p.setBrush(thread != nullptr ? m_cursorColor : kCommentMarker);
            p.drawPolygon(marker);
            p.setBrush(Qt::NoBrush);
        }
        // Filter dropdown on the header row of a filter (the sheet's or a table's).
        for (const FilterPaint &paint : std::as_const(filterPaints)) {
            if (addr.row != paint.view.range.topLeft.row || addr.col < paint.view.range.topLeft.col
                || addr.col > paint.view.range.bottomRight.col) {
                continue;
            }
            const FilterColumn *column = paint.criteria.column(addr.col);
            if (column != nullptr && !column->showButton) {
                break;
            }
            const bool filtered = paint.criteria.columnFiltered(addr.col);
            const QRectF button(cell.right() - kFilterButtonPx, cell.top() + 2, kFilterButtonPx - 2, cell.height() - 4);
            p.setPen(m_headerLineColor);
            p.setBrush(filtered ? m_selectionColor : m_headerColor);
            p.drawRect(button);
            p.setPen(m_headerTextColor);
            const QPointF centre = button.center();
            // The arrow of a column the range is sorted by points the way it is sorted.
            int sorted = 0;
            if (const std::optional<SortState> &state = paint.criteria.sortState; state.has_value()
                && !state->conditions.isEmpty() && !state->columnSort && state->conditions.first().ref.topLeft.col == addr.col) {
                sorted = state->conditions.first().descending ? -1 : 1;
            }
            if (sorted != 0) {
                const qreal tip = sorted > 0 ? -3.5 : 3.5;
                p.drawLine(centre + QPointF(0, -tip), centre + QPointF(0, tip));
                p.drawLine(centre + QPointF(0, tip), centre + QPointF(-2.5, tip - sorted * 2.5));
                p.drawLine(centre + QPointF(0, tip), centre + QPointF(2.5, tip - sorted * 2.5));
            } else {
                p.setBrush(m_headerTextColor);
                p.drawPolygon(QPolygonF({centre + QPointF(-3, -1.5), centre + QPointF(3, -1.5), centre + QPointF(0, 2.5)}));
            }
            p.setBrush(Qt::NoBrush);
            break;
        }
        if (look.pivot) {
            paintPivotRules(p, cell, *look.pivot);
        }
    }

    // ---- borders, over the text: every underlying cell's own edges, each
    // shared edge drawn once by the cell that wins it (M99, D-115) ----
    // A table style's lines (M107) sit under the cell's own: a side the cell leaves without a line
    // takes the style's.
    const auto styleAt = [&](qint32 row, qint32 col) -> const CellStyle * {
        const qint32 styleId = sheet.styleIdAt({row, col});
        return tables.bordered({row, col}, styleId != 0 ? wb.style(styleId) : nullptr);
    };
    const SameBlock sameBlock = [&sheet](qint32 row, qint32 col, qint32 otherRow, qint32 otherCol) {
        const CellRange *first = sheet.mergeCovering({row, col});
        return first != nullptr && first->contains({otherRow, otherCol});
    };
    for (qsizetype r = 0; r < rows.size(); ++r) {
        for (qsizetype c = 0; c < cols.size(); ++c) {
            const Band &rowBand = rows.at(r);
            const Band &colBand = cols.at(c);
            const int forced = (r == 0 ? 1 : 0) | (c == 0 ? 2 : 0) | (r + 1 == rows.size() ? 4 : 0)
                | (c + 1 == cols.size() ? 8 : 0);
            paintCellBorders(p, QRectF(colBand.pos, rowBand.pos, colBand.size, rowBand.size), rowBand.index, colBand.index,
                             styleAt, sameBlock, 1.0, true, forced);
        }
    }
    for (const CellLook &look : std::as_const(looks)) {
        if (look.style != nullptr && look.style->borders.diagonal.visible()) {
            paintCellDiagonals(p, look.rect, *look.style, 1.0);
        }
    }
}

void SpreadsheetItem::paintSplitBars(QPainter &p)
{
    if (m_pageLayout) return;
    if (!isSplit() || frozen().row > 0 || frozen().col > 0) {
        return;
    }
    // In ITEM coordinates, across the headers as well: the bars are chrome.
    p.save();
    p.setPen(Qt::NoPen);
    p.setBrush(m_headerColor);
    const qreal left = headerWidth();
    const qreal top = headerHeight();
    QList<QRectF> bars;
    if (m_split.x > 0) {
        bars.append(QRectF(left + m_split.x, colGutterPx(), kSplitBar, height() - colGutterPx()));
    }
    if (m_split.y > 0) {
        bars.append(QRectF(rowGutterPx(), top + m_split.y, width() - rowGutterPx(), kSplitBar));
    }
    for (const QRectF &bar : std::as_const(bars)) {
        p.drawRect(bar);
    }
    p.setPen(m_headerLineColor);
    p.setBrush(Qt::NoBrush);
    for (const QRectF &bar : std::as_const(bars)) {
        p.drawRect(bar.adjusted(0, 0, -1, -1));
    }
    p.restore();
}

} // namespace QindaOffice::Apps::QindaCalc
