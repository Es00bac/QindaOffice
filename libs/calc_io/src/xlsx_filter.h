// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// AutoFilter and sortState markup (M108, D-125): ECMA-376 §18.3.2 and
// §18.3.1.92 as Excel writes them, for a worksheet's <autoFilter> and
// <sortState> and for a table part's. Every kind of <filterColumn> child
// (filters with dateGroupItem and blank, customFilters, top10, dynamicFilter,
// colorFilter, iconFilter) and every <sortCondition> (value, cell colour, font
// colour, icon, custom list) is read into the model (filter_model.h) and
// written back as Excel spells it. A colour filter or colour sort names a
// dxf; reading resolves it to the colour through the package's dxf table,
// writing asks the save's DxfTable for the id (the source's own dxf while the
// colour is still the one it held).
//
// AGENT-CONTRACT: filters in a package live in four places — the worksheet,
// a table part, a custom view (xlsx_views.cpp) and a PivotTable's filter
// (xlsx_write_pivot_table.cpp, which writes its own); the first three go
// through this module.

#include "sheet_rules.h"
#include "xlsx_style.h"

#include <QByteArray>
#include <QStringList>
#include <QXmlStreamReader>

#include <optional>

namespace QindaOffice::Calc::IO {

class DxfTable;

// What reading a colour needs: the package's dxfs (WorkbookSource::dxfs) and
// the theme palette their colours resolve through.
struct FilterReadContext {
    QStringList dxfs;
    ThemePalette palette = ThemePalette::officeDefault();
};

// The reader is on an <autoFilter> / <sortState> start element; it is left
// after the element's end. Both tolerate unknown children and attributes.
[[nodiscard]] AutoFilter readAutoFilterElement(QXmlStreamReader &reader, const FilterReadContext &context);
[[nodiscard]] SortState readSortStateElement(QXmlStreamReader &reader, const FilterReadContext &context);

// The first sheet-level <autoFilter> of a part (or the root of a fragment),
// an inactive filter when there is none. Colour criteria resolve through the
// context's dxfs; without a context (Custom Views) they keep their dxf id.
[[nodiscard]] AutoFilter readAutoFilter(const QByteArray &xml, const FilterReadContext &context);
[[nodiscard]] AutoFilter readAutoFilter(const QByteArray &xml);

// A worksheet-level <sortState> (a direct child of <worksheet>, not the one
// inside an <autoFilter>), or nullopt.
[[nodiscard]] std::optional<SortState> readSheetSortState(const QByteArray &sheetXml, const FilterReadContext &context);

// <autoFilter> element text for the model (empty when the filter is inactive
// and holds no sort state). With `dxfs` null colour criteria keep the dxf id
// they were read with. An inactive filter that holds a sort state writes the
// worksheet-level <sortState> instead.
[[nodiscard]] QByteArray autoFilterXml(const AutoFilter &filter, DxfTable *dxfs);
// A table part's <autoFilter ref> (the table less its totals row) with the
// table's criteria and sort state; without the buttons only a <sortState>.
[[nodiscard]] QByteArray tableAutoFilterXml(const TableSpec &table, DxfTable *dxfs);
[[nodiscard]] QByteArray sortStateXml(const SortState &state, DxfTable *dxfs);

} // namespace QindaOffice::Calc::IO
