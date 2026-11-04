// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Internal to chart_read*.cpp (M105, D-122): the resolution context and the
// element readers the three files share.

#include "chart_model.h"
#include "chart_read.h"
#include "chart_xml.h"

namespace QindaOffice::Chart::Read {

using Ooxml::XmlElement;

// What a colour resolves against.
struct Ctx {
    Ooxml::Theme theme;
    Ooxml::ColorMap map;
    [[nodiscard]] QColor color(const XmlElement *colorElement) const;
    // The colour inside a container (a:solidFill, a:fgClr, ...).
    [[nodiscard]] QColor childColor(const XmlElement *container) const;
};

// ---- chart_read_style.cpp ----
[[nodiscard]] ShapeFormat shapeFormat(const XmlElement *spPr, const Ctx &ctx);
[[nodiscard]] Fill fillOf(const XmlElement *parent, const Ctx &ctx);
[[nodiscard]] Stroke strokeOf(const XmlElement *ln, const Ctx &ctx);
[[nodiscard]] TextStyle textStyle(const XmlElement *txPr, const Ctx &ctx);
[[nodiscard]] TextStyle runStyle(const XmlElement *rPr, const Ctx &ctx); // a:defRPr / a:rPr
[[nodiscard]] NumberFormat numberFormat(const XmlElement *numFmt);
[[nodiscard]] ManualLayout manualLayout(const XmlElement *layout);
[[nodiscard]] Marker markerOf(const XmlElement *marker, const Ctx &ctx);
[[nodiscard]] Title titleOf(const XmlElement *title, const Ctx &ctx);
// The text of a c:tx (c:rich paragraphs joined by '\n', or a string cache),
// and the cell formula behind it.
[[nodiscard]] QString textOf(const XmlElement *tx, QString *formula = nullptr);

// ---- chart_read_series.cpp ----
[[nodiscard]] Series seriesOf(const XmlElement &ser, const QString &plotElement, const Ctx &ctx);
[[nodiscard]] DataLabels dataLabelsOf(const XmlElement *dLbls, const Ctx &ctx);

// The points of a cache holder (c:strRef, c:numRef, c:strLit, c:numLit,
// c:multiLvlStrRef) placed by their idx; numbers as NaN where absent.
[[nodiscard]] QStringList cachedStrings(const XmlElement *holder);
[[nodiscard]] QList<double> cachedNumbers(const XmlElement *holder);
[[nodiscard]] QString formulaOf(const XmlElement *holder);
[[nodiscard]] QString formatCodeOf(const XmlElement *holder);

} // namespace QindaOffice::Chart::Read
