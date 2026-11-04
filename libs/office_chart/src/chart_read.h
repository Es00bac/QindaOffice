// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Reading a chart part (M105, D-122): the XML tree of a c:chartSpace into
// the read model (chart_model.h). Everything a painter or an editor needs
// is derived here; the tree itself is never changed and is what a save
// keeps — the model is a view, not a second copy of the chart.
//
// Colours are resolved at read time against the document theme and colour
// map in force (the chart's own c:clrMapOvr applied on top), so a chart
// follows its workbook's or deck's theme without the part being touched.

#include "chart_model.h"

#include "ooxml_theme.h"
#include "ooxml_xml.h"

#include <QByteArray>

namespace QindaOffice::Chart {

struct ReadOptions {
    Ooxml::Theme theme;          // default: the Office theme
    Ooxml::ColorMap colorMap;    // default: bg1→lt1, tx1→dk1, bg2→lt2, tx2→dk2
};

// The model of `chartSpace` with the data its caches hold. An empty model
// (`isEmpty()`) when the tree has no plot area.
[[nodiscard]] Model readModel(const Ooxml::XmlElement &chartSpace, const ReadOptions &options = {});

// The model of a part's bytes (a standalone c:chartSpace document).
[[nodiscard]] Model readModel(const QByteArray &chartXml, const ReadOptions &options = {});

// Colour helpers shared with the painter and the editors.
[[nodiscard]] QColor accentColor(const ReadOptions &options, int accent /* 1..6 */);

// Excel's ST_Percentage / ST_Angle / EMU conversions.
[[nodiscard]] inline qreal emuToPoints(const QString &emu) { return emu.toDouble() / 12700.0; }

} // namespace QindaOffice::Chart
