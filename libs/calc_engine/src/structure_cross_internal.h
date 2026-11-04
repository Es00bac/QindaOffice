// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "structure_cells.h"
#include "parser.h"
namespace QindaOffice::Calc::CrossMove {
[[nodiscard]] QString refusal(const Workbook &, const CellMove &);
void apply(Workbook &, const CellMove &);
[[nodiscard]] NodePtr formula(const Workbook &, const CellMove &, const NodePtr &, qint32 owner, qint32 newOwner);
[[nodiscard]] QString formulaText(const Workbook &, const CellMove &, const QString &, qint32 owner, qint32 newOwner,
                                 CellAddr oldAnchor = {}, CellAddr pieceAnchor = {});
void rewriteWorkbook(Workbook &, const CellMove &);
void moveRules(Workbook &, const CellMove &);
} // namespace QindaOffice::Calc::CrossMove
