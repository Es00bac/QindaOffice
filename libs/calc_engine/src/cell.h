// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "cell_style.h"
#include "parser.h"
#include "value.h"

namespace QindaOffice::Calc {

// A sparse sheet cell (plan section 7.2): the formula text as entered, the
// parsed AST (shared so identical formulas cost one parse), the last
// computed value, the style id and the volatility flag (volatile cells
// recalculate on every edit regardless of dependencies).
struct Cell {
    QString formula;      // text after '='; empty for literal cells
    NodePtr ast;          // parsed formula; null for literal cells
    Value value;
    qint32 styleId = 0;
    bool isVolatile = false;
    // Dynamic arrays (M66, D-075; spill.cpp). An anchor's array result
    // spills into the cells below and to the right; those cells hold the
    // values and name their anchor. A spilled cell is never user content:
    // writing into it blocks the anchor (#SPILL!), and the engine drops and
    // rewrites spilled cells whenever the anchor recalculates.
    bool dynamicArray = false; // the formula spills (typed in the app, or Excel's cm/XLDAPR)
    CellAddr spillAnchor;      // set on a spilled cell: the anchor it shows a value of
    // A legacy array formula (Ctrl+Shift+Enter, <f t="array" ref> without
    // cm — M69, D-078), set on its anchor: the fixed block it fills. The
    // other cells of the block hold values and name the anchor in
    // spillAnchor, like a spill; unlike a spill the block never moves or
    // blocks, and it is edited only as a whole (Workbook::arrayBlockAt).
    CellRange arrayRange;
    // M99 (D-115): the runs inside a literal text cell (a shared or inline
    // string with <r> runs or phonetic guides), in the fonts the file gave
    // them. Null for every other cell. `value` is always the runs' plain
    // text; the pointer is cleared whenever the cell's content changes
    // (Workbook::setCellValue / installFormula): retyping a cell replaces
    // its runs, as in Excel.
    RichTextPtr rich;

    [[nodiscard]] bool hasFormula() const { return ast != nullptr; }
    [[nodiscard]] bool isSpilled() const { return spillAnchor.isValid() && !ast; }
    [[nodiscard]] bool isArrayAnchor() const { return ast != nullptr && arrayRange.isValid(); }
};

} // namespace QindaOffice::Calc
