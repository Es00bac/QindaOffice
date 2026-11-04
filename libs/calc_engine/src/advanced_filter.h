// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Data ▸ Sort & Filter ▸ Advanced (M108, D-125): Excel's Advanced Filter over
// the Workbook. A list range (field names in its first row) is filtered by a
// criteria range (field names in its first row, conditions below): the
// conditions of one row must all hold (AND across columns), any row may hold
// (OR across rows), an empty row matches every record. Filter the list in
// place hides the records that fail, as the AutoFilter does (without its
// buttons); Copy to another location writes the headers and the matching
// records elsewhere. Unique records only drops later records equal to an
// earlier one in every field. Like Excel it defines the sheet-local names
// `_xlnm._FilterDatabase` (the list, hidden), `_xlnm.Criteria` and, when it
// copies, `_xlnm.Extract`.
//
// Criteria, as the database functions read them:
//  - text `abc` matches a cell that BEGINS with abc, without regard to case;
//    `="=abc"` (the text =abc) matches exactly; `?` and `*` stand for one
//    character and any run, `~` makes the next one literal;
//  - `>`, `<`, `>=`, `<=`, `<>` and `=` before a number compare numerically,
//    before text alphabetically; `=` alone matches blank cells, `<>` alone
//    matches cells that are not blank;
//  - a number matches the cells holding it;
//  - a criteria cell holding a FORMULA under a header that is not one of the
//    list's field names (blank, or a label of its own) is a computed
//    criterion: the formula, written about the list's first record with
//    relative references, is worked out for every record and must be TRUE.
//
// Qt Core only.

#include "value.h"

#include <QString>

#include <optional>

namespace QindaOffice::Calc {

class Workbook;

struct AdvancedFilterRequest {
    CellRange list;                     // field names in the first row
    std::optional<CellRange> criteria;  // field names in the first row; none: every record
    bool copy = false;                  // Copy to another location (else filter in place)
    // The first cell of the copy, or — to copy only some fields — the row of
    // field names to copy, in the order they are wanted.
    CellRange copyTo;
    bool uniqueOnly = false;
};

struct AdvancedFilterResult {
    QString error;        // Excel's refusal; empty when it was done
    qint32 matched = 0;   // records that passed (after Unique records only)
    CellRange output;     // Copy: the headers and records written
};

[[nodiscard]] AdvancedFilterResult advancedFilter(Workbook &book, qint32 sheet, const AdvancedFilterRequest &request);

} // namespace QindaOffice::Calc
