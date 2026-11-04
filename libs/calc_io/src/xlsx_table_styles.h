// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Table styles in xl/styles.xml (M107, D-124): the workbook's custom
// <tableStyle> elements — each a set of <tableStyleElement type dxfId size>
// naming dxfs of the part's <dxfs> table — with the defaults new tables and
// PivotTables take (<tableStyles defaultTableStyle defaultPivotStyle>). A
// dxf as a table element uses it (font bold / italic / colour, a fill,
// borders with the lines inside) is the model's ElementFormat; the parts the
// model does not hold (a number format, an alignment) stay in
// ElementFormat::extra and are written back.
//
// AGENT-CONTRACT: the dxf table is shared with the conditional formats
// (DxfTable, xlsx_rules.h): their dxfIds stay where they were; an element
// that is still the dxf it was read from keeps that dxfId, any other gets a
// new dxf appended — which is why a save writes the table styles AFTER the
// rules have taken their ids.

#include "table_styles.h"
#include "xlsx_styles_read.h"

#include <QByteArray>
#include <QString>
#include <QStringList>

namespace QindaOffice::Calc::IO {

class DxfTable;

// A <dxf>'s font, fill and borders as a table element's format (extra: its
// numFmt, alignment and protection as written).
[[nodiscard]] ElementFormat decodeElementFormat(const QString &dxfXml, const ColorContext &colors);
// The <dxf> for a format.
[[nodiscard]] QByteArray encodeElementFormat(const ElementFormat &format);

// <tableStyles> as written (the whole element), over the package's dxfs
// (WorkbookSource::dxfs); an empty text gives Excel's defaults.
[[nodiscard]] TableStyleBook readTableStyles(const QString &tableStylesXml, const QStringList &dxfs, const ColorContext &colors);

// The <tableStyles> element of a save. Elements take their dxfIds through
// `dxfs`, which must hold the package's dxfs and the conditional formats' (idForRaw).
[[nodiscard]] QByteArray tableStylesXml(const TableStyleBook &book, const QStringList &sourceDxfs, const ColorContext &colors,
                                        DxfTable *dxfs);

} // namespace QindaOffice::Calc::IO
