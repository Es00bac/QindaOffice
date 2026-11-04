// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// AutoFill, the Fill menu and Edit ▸ Fill ▸ Series as the document sees them
// (M106, D-123; the work is SpreadsheetDocument::autoFill and friends in
// calc_fill_ops.cpp, the series kinds are calc_engine's fill_series.h).

#include "fill_series.h"
#include "value.h"

#include <QString>

namespace QindaOffice::Apps::QindaCalc {

namespace CalcEng = QindaOffice::Calc;

// Fill ▸ Down, Right, Up, Left (Ctrl+D, Ctrl+R, and the two Excel has no key for).
enum class FillDirection { Down, Right, Up, Left };

// One AutoFill: the selection the fill handle was dragged from (`source`), and
// `extended` — the source plus the cells dragged over, on ONE side of it.
struct FillRequest {
    CalcEng::CellRange source;
    CalcEng::CellRange extended;
    CalcEng::FillKind kind = CalcEng::FillKind::Auto; // AutoFill Options' choice
    bool toggle = false;          // Ctrl was held: copy what would be a series, series what would be a copy
    bool formatsOnly = false;     // Fill Formatting Only
    bool withoutFormats = false;  // Fill Without Formatting
};

// Home ▸ Editing ▸ Clear: what it takes away (Clear All, Formats, Contents, Comments and
// Notes, Clear Hyperlinks — the link, not the look — and Remove Hyperlinks — both).
enum class ClearWhat { All, Formats, Contents, Notes, Hyperlinks, RemoveHyperlinks };

struct FillOutcome {
    bool ok = false;
    QString refusal;            // Excel's words when nothing was filled
    CalcEng::CellRange filled;  // the cells written (valid when ok): the extended range, or what a Series wrote
    FillDirection direction = FillDirection::Down;
};

} // namespace QindaOffice::Apps::QindaCalc
