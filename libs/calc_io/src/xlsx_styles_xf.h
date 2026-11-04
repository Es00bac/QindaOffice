// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// The <xf> records of xl/styles.xml before the font, fill and border tables are
// joined (M99, D-115; the cell styles' groups and names M107, D-124), shared by
// the styles reader.

#include "cell_style.h"
#include "named_styles.h"

#include <QList>
#include <QStringList>
#include <QXmlStreamReader>

namespace QindaOffice::Calc::IO {

// The raw <xf> attributes and children, before the tables are joined.
struct XfRecord {
    int numFmtId = 0;
    int fontId = 0;
    int fillId = 0;
    int borderId = 0;
    int xfId = 0;
    bool quotePrefix = false;
    StyleGroups includes = kAllStyleGroups; // a cell style xf's apply* flags (absent: applied)
    CellStyle alignment; // alignment and protection fields only
};

// The <xf> the reader is on (its start tag): the attributes, and the alignment and protection
// children; left on the element's end tag.
[[nodiscard]] XfRecord readXf(QXmlStreamReader &reader);

// The <cellStyle> elements (each as a self-contained text) named onto the cellStyleXfs rows of
// `styles` (the xf an element's xfId names): its name, builtinId, iLevel, hidden, customBuiltin and
// extension. A second name for the same xf is a copy appended after the rows.
void nameCellStyles(const QStringList &cellStyleElements, QList<NamedStyle> *styles);

} // namespace QindaOffice::Calc::IO
