// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// What the grid draws for formula auditing (M104, D-121): the arrows of Trace
// Precedents / Dependents / Error in the ACTIVE sheet's cell coordinates —
// calc_formulas_audit.cpp turns calc_engine's AuditArrows (which span sheets)
// into these for the sheet on show; spreadsheet_item_audit.cpp paints them.

#include "value.h"

namespace QindaOffice::Apps::QindaCalc {

namespace CalcEng = QindaOffice::Calc;

struct AuditArrowView {
    CalcEng::CellRange tail;    // where the arrow starts: the precedent range (a dot in its first cell, a box round a block)
    CalcEng::CellAddr head;     // the cell it points to
    bool tailOffSheet = false;  // the tail is on another sheet: drawn from a worksheet icon, dashed black
    bool headOffSheet = false;  // the head is on another sheet: drawn to a worksheet icon, dashed black
    bool error = false;         // red: the tail shows an error value
    bool operator==(const AuditArrowView &) const = default;
};

} // namespace QindaOffice::Apps::QindaCalc
