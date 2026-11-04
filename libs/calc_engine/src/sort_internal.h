// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Internal to calc_engine's sort: the permutation sort_range.cpp works out and
// sort_move.cpp carries out on the sheet.

#include "value.h"

#include <QHash>
#include <QVector>

namespace QindaOffice::Calc {

class Workbook;

struct SortMove {
    bool rows = true;          // the records are rows (else columns)
    CellRange block;           // the records' cells, header left out
    // For each destination slot, ascending: the slot's record index (a row or
    // column number) and the record that moves into it. Records the filter
    // hid are in neither list.
    QVector<qint32> places;
    QVector<qint32> sources;
};

// Carries out the move on the sheet: cells (formulas shifted along the axis
// the records move on), formats, notes, hyperlinks of one cell, merges of
// one record, conditional-format and validation ranges.
void applySortMove(Workbook &book, qint32 sheet, const SortMove &move);

} // namespace QindaOffice::Calc
