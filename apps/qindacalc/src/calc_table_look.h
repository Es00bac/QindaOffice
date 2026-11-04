// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// What a table style does to the cells of one sheet while they are painted
// (M107, D-124) — the grid and the printer ask the same object, so paper and
// screen show the same table. The style of each table is resolved once; a
// cell's look is the engine's layering of the elements (calc_engine's
// table_styles.h: whole table, stripes, first and last column, header and
// total rows, corner cells). It is the LOWEST layer: the cell's own format and
// the conditional formats paint over it.
//
// AGENT-GUARD: built per paint from a sheet that does not change during it;
// the pointers `bordered()` returns live as long as this object.

#include "sheet.h"
#include "table_styles.h"
#include "workbook.h"

#include <QtGlobal>

#include <optional>
#include <unordered_map>

namespace QindaOffice::Apps::QindaCalc {

namespace CalcEng = QindaOffice::Calc;

class TableLook {
public:
    TableLook(const CalcEng::Workbook &book, const CalcEng::Sheet &sheet);

    // False for a sheet without tables (nothing below costs anything then).
    [[nodiscard]] bool any() const { return m_any; }
    // The element formats layered for `addr`; nullopt outside tables and for a table without a style.
    [[nodiscard]] std::optional<CalcEng::ElementFormat> at(const CalcEng::CellAddr &addr) const;
    // `own` with the style's lines laid under its own — a side the cell leaves without a line takes
    // the style's; `own` itself when the style has none there.
    [[nodiscard]] const CalcEng::CellStyle *bordered(const CalcEng::CellAddr &addr, const CalcEng::CellStyle *own) const;

private:
    const CalcEng::Workbook &m_book;
    const CalcEng::Sheet &m_sheet;
    bool m_any;
    mutable std::unordered_map<const CalcEng::TableSpec *, std::optional<CalcEng::TableStyleDef>> m_styles;
    mutable std::unordered_map<quint64, std::optional<CalcEng::CellStyle>> m_bordered;
};

} // namespace QindaOffice::Apps::QindaCalc
