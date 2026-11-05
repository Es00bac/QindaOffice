// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Internal to the grid's cell painting (spreadsheet_item_cells.cpp: the
// passes over a pane; spreadsheet_item_text.cpp: one cell's text). A cell as
// one paint sees it, and the text piece built from it — the text, where it
// is laid out, and the columns it spills over.

#include "calc_cell_text.h"
#include "calc_text_overflow.h"

#include "pivot_style.h"
#include "sheet.h"
#include "workbook.h"

#include <QColor>
#include <QFont>
#include <QRectF>

#include <functional>
#include <optional>

namespace QindaOffice::Apps::QindaCalc::GridPaint {

// Document colours: the sheet is paper (D-004).
inline const QColor kPaper(Qt::white);
inline const QColor kInk(0x20, 0x20, 0x28);
// Excel's hyperlink colour (the Office theme's hlink): document ink.
inline const QColor kLinkInk(0x05, 0x63, 0xc1);
inline constexpr qreal kInset = 4;

// One visible cell (or merged block) as this paint sees it.
struct CellLook {
    CalcEng::CellAddr addr;
    QRectF rect;
    const CalcEng::CellStyle *style = nullptr;
    CalcEng::CondFormat conditional;
    std::optional<CalcEng::PivotCellLook> pivot;
    // The cell's table style layered for this cell (M107, D-124): fill, font and lines. The lowest
    // layer — the cell's own format and the conditional formats paint over it.
    std::optional<CalcEng::ElementFormat> table;
    bool selected = false;
    bool cursor = false;
    bool merged = false;
    bool skip = false; // covered by a merged block (painted with it)
};

// A text to draw: laid out in `box`, shown inside `clip` (the columns it
// spans, its row).
struct TextPiece {
    CalcEng::CellAddr addr;
    QRectF cell;
    QRectF clip;
    QRectF box;
    CellText text;
    bool onCursor = false; // its own cell is the cursor's solid fill
    SpillSpan span;
};

// What building a piece needs of the pane being painted.
struct PieceContext {
    const CalcEng::Sheet *sheet = nullptr;
    const CalcEng::Workbook *book = nullptr;
    QFont baseFont;                              // the grid font at the zoom
    QColor baseInk = kInk;
    QColor linkInk = kLinkInk;
    qreal zoom = 1.0;
    ColumnWidth width;                           // px, 0 for a hidden column
    qint32 minCol = 0;                           // the columns a text may spill over
    qint32 maxCol = 0;
    std::function<bool(const CalcEng::CellAddr &)> hasLink;
    std::function<qreal(qint32)> colLeft;        // a column's left edge, px
};

// The text of `look`'s cell as a piece, or nothing when the cell shows none.
[[nodiscard]] std::optional<TextPiece> buildTextPiece(const PieceContext &context, const CellLook &look);

// Draws a piece (the cursor's own cell in paper ink, the spill beyond it in
// the cell's).
void drawTextPiece(QPainter &p, const TextPiece &piece);

} // namespace QindaOffice::Apps::QindaCalc::GridPaint
