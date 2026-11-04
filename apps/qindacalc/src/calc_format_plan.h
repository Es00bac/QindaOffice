// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "spreadsheet_document.h"

namespace QindaOffice::Apps::QindaCalc
{
struct WorkbookEditPlan;

// A dialog's fields, borders and merge choice form ONE transaction. Callbacks
// only read cached sheet values; they must not evaluate formulas or refuse.
struct CellFormatEdit
{
    using Edit = std::function<void(const CalcEng::Sheet &, CalcEng::CellStyle *, qint32 row, qint32 col)>;
    Edit style;
    // Otherwise the edit is independent of the cell position/value. A value
    // edit treats blank cells alike; (-1,-1) addresses a blank default format.
    bool usesCellValues = false;
    bool touchesProtection = false;
    std::optional<BorderPlan> borders;
    std::optional<bool> merge;
};

// Appends checks and infallible writes; does not touch the workbook. Selected
// line defaults are expanded before checking cost; overlapping style areas
// are edited once, while borders/merges retain their individual rectangles.
void appendFormatEdit(WorkbookEditPlan &, qint32 sheet, const QList<CalcEng::CellRange> &, CalcEng::LineKind,
                      const CellFormatEdit &);
void bordersOnSheet(CalcEng::Workbook &, qint32 sheet, const CalcEng::CellRange &, const BorderPlan &);
} // namespace QindaOffice::Apps::QindaCalc
