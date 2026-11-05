// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Internal to calc_engine's block structural edits (structure_cells.h): a
// MAP says where the cells of the edited sheet go and how a reference or a
// rule's rectangle is rewritten. Insert / Delete Cells and a move are two
// maps over the same rewriting (structure_cells_refs.cpp), so every
// container of cell addresses is handled once.

#include "parser.h"
#include "range_math.h"
#include "structure_cells.h"

#include <QList>

#include <functional>
#include <optional>
#include <utility>

namespace QindaOffice::Calc {
class Workbook;
}

namespace QindaOffice::Calc::CellRemap {

struct Map {
    qint32 sheet = 0; // the edited sheet
    bool cutMove = false; // drawings move as a whole when their first marker is cut
    // A deleted drawing marker collapses onto the first surviving line.
    std::function<CellAddr(const CellAddr &)> drawingCell;
    // A cell of the edited sheet: where it lands; nullopt when it is gone.
    std::function<std::optional<CellAddr>(const CellAddr &)> cell;
    // A reference into the edited sheet as Excel rewrites it; nullopt: #REF!.
    std::function<std::optional<RangeRef>(const RangeRef &)> reference;
    // A rectangle (a rule's sqref, a link): its surviving pieces as (old, new).
    std::function<QList<std::pair<CellRange, CellRange>>(const CellRange &)> pieces;
    // For the refusals: the cells that move wholesale, those that go, and the
    // cells the edit touches at all.
    QList<CellRange> moved;
    QList<CellRange> gone;
    QList<CellRange> zone;
};

[[nodiscard]] Map shiftMap(const CellShiftEdit &edit);
[[nodiscard]] Map moveMap(const CellMove &move);
[[nodiscard]] QString refuseMap(const Workbook &, const Map &, bool pushesOffSheet);

// structure_cells_refs.cpp: everything that holds addresses, rewritten.
void rewriteFormulas(Workbook &book, const Map &map);   // every sheet's cells
void rewriteNames(Workbook &book, const Map &map);      // named ranges, formula names, list sources
void rewriteRules(Workbook &book, const Map &map);      // conditional formats and validations
void rewriteCharts(Workbook &book, const Map &map);     // chart ranges and anchors, picture anchors

} // namespace QindaOffice::Calc::CellRemap
