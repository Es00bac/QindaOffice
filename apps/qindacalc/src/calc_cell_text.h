// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// The text of a cell laid out and drawn the way Excel does (M99, D-115):
// left, centre, right, justified and distributed lines, an indent, top /
// middle / bottom / justified / distributed placement, wrapped text, text
// turned to any angle or stacked upright, shrunk to fit, runs in their own
// fonts, the four kinds of underline, superscript and subscript. The grid and
// the printer both draw through here, so paper and screen show the same
// lines in the same places.
//
// AGENT-CONTRACT: spreadsheet_item_text.cpp and calc_print_cells.cpp lay a
// cell's text out only through naturalTextWidth() (how much room it needs,
// for the overflow rules of calc_text_overflow.h) and drawCellText().

#include "cell_style.h"

#include <QColor>
#include <QFont>
#include <QRectF>
#include <QString>

class QPainter;

namespace QindaOffice::Apps::QindaCalc {

namespace CalcEng = QindaOffice::Calc;

struct CellText {
    QString text;                              // what shows: formatted, fitted, filled
    const CalcEng::RichText *rich = nullptr;   // runs, only when `text` is the cell's own text
    const CalcEng::CellStyle *style = nullptr; // alignment, indent, rotation, wrap, shrink; nullptr: a plain cell
    QFont font;                                // the cell's font, at the device size
    QColor ink;                                // the cell's text colour (runs may have their own)
    CalcEng::Underline underline;              // the cell's underline kind (a link or a rule may add one)
    CalcEng::FontScript script = CalcEng::FontScript::Baseline;
    qreal sizeScale = 1.0;                     // points → device points, for the sizes runs state
    bool flatInk = false;                      // `ink` for every run (the cursor's solid cell), ignoring runs' own colours
    qreal indentStep = 0;                      // device width of one indent step (3 spaces of the Normal font)
    Qt::Alignment horizontal = Qt::AlignLeft;  // AlignLeft, AlignHCenter or AlignRight (General resolved)
    bool wrap = false;
};

// The width the text takes on one line, indent included, in device units.
[[nodiscard]] qreal naturalTextWidth(const CellText &text);

// The room the style's indent takes at the side the text starts from.
[[nodiscard]] qreal indentWidth(const CellText &text);

// Draws the text in `box` (the cell less its insets). The caller clips: the
// text may be wider than the box, and rotated text is cut by the cell.
void drawCellText(QPainter &p, const QRectF &box, const CellText &text);

} // namespace QindaOffice::Apps::QindaCalc
