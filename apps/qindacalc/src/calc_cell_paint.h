// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// What a cell format paints that is not text (M99, D-115): the fill — solid,
// Excel's eighteen patterns, linear and path gradients — and the borders:
// Excel's thirteen line styles in a colour per side, the diagonals, and the
// winner of an edge two cells share. The grid and the printer both paint
// through here, so paper and screen draw the same fill and the same line.
// Document content, not chrome: fixed colours like the paper itself (D-004).
//
// Units: `unit` is one pixel of a thin line in the painter's device — 1 on
// the screen, a point-and-a-half's worth of dots on paper — so a thick line
// is three units, a medium one two, whatever the device.
//
// AGENT-CONTRACT: spreadsheet_item_cells.cpp and calc_print_cells.cpp paint
// their fills and borders only through paintCellFill / paintCellBorders.

#include "cell_style.h"

#include <QColor>
#include <QRectF>

#include <functional>

class QPainter;

namespace QindaOffice::Apps::QindaCalc {

namespace CalcEng = QindaOffice::Calc;

// A StyleColor as the painter draws it (the resolved RGB).
[[nodiscard]] QColor toQColor(const CalcEng::StyleColor &color);
[[nodiscard]] QColor toQColor(const CalcEng::Rgb &color);

// The cell's fill into `rect`: nothing for a format without one. `colour`
// false is a black-and-white print: patterns and gradients keep their shape
// in grey, solid fills are left out as they always were.
void paintCellFill(QPainter &p, const QRectF &rect, const CalcEng::CellStyle &style, qreal unit, bool colour = true);

// The format of the cell at (row, col), nullptr for none (the neighbours of
// an edge cell, far outside the sheet, answer nullptr).
using StyleAt = std::function<const CalcEng::CellStyle *(qint32 row, qint32 col)>;
// Whether two cells lie in one merged range (the edge between them is not
// drawn).
using SameBlock = std::function<bool(qint32 row, qint32 col, qint32 otherRow, qint32 otherCol)>;

// The borders of the cell at (row, col), whose rectangle is `rect`: each
// side is drawn when this cell owns the edge, i.e. the neighbour across it
// has no border there or loses to this one — the heavier line wins, the
// later cell (the one below or to the right) wins a tie, as Excel draws a
// shared edge. A cell's top and left edges are drawn from its own side when
// it wins, the bottom and right ones only when it strictly wins, so a
// shared edge is drawn once. `forceSides` (bit 0 top, 1 left, 2 bottom, 3
// right) names the sides whose neighbour this pass does not paint — the
// edge of a pane or page — and draws the winning line there whichever cell
// it belongs to. `colour` false draws every line in the ink colour.
void paintCellBorders(QPainter &p, const QRectF &rect, qint32 row, qint32 col, const StyleAt &styleAt,
                      const SameBlock &sameBlock, qreal unit, bool colour = true, int forceSides = 0);
// The diagonals cross `diagonalRect` (a merged block's whole extent).
void paintCellDiagonals(QPainter &p, const QRectF &diagonalRect, const CalcEng::CellStyle &style, qreal unit,
                        bool colour = true);

// The edge two cells share: nullptr for "no line". `own` is the cell's side,
// `other` the neighbour's facing side; `ownIsLater` says the cell is the one
// below or to the right.
[[nodiscard]] const CalcEng::BorderEdge *winningEdge(const CalcEng::BorderEdge &own, const CalcEng::BorderEdge *other,
                                                     bool ownIsLater, bool *ownWins);

} // namespace QindaOffice::Apps::QindaCalc
