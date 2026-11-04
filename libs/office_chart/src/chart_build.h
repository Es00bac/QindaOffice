// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Element builders for the chart parts office_chart writes (M105, D-122):
// DrawingML colours, fills, outlines and text properties as Excel writes
// them, and the reference and cache elements of a series. Shared by the
// generator of new charts (chart_new.h) and the edit operations
// (chart_doc.h), so a chart edited here carries the same look as one made
// here.

#include "chart_catalog.h"
#include "chart_style.h"
#include "chart_xml.h"

#include <initializer_list>

namespace QindaOffice::Chart::Build {

using Xml::XmlElementPtr;

[[nodiscard]] XmlElementPtr el(const QString &name, std::initializer_list<XmlElementPtr> children = {});   // c:name
[[nodiscard]] XmlElementPtr aEl(const QString &name, std::initializer_list<XmlElementPtr> children = {});  // a:name
[[nodiscard]] XmlElementPtr aVal(const QString &name, int value);
[[nodiscard]] XmlElementPtr scheme(const QString &slot, std::initializer_list<std::pair<const char *, int>> mods = {});
// accent1..6, then the darker and lighter cycles (painter: automaticSeriesColor).
[[nodiscard]] XmlElementPtr accent(int index);
[[nodiscard]] XmlElementPtr solid(const XmlElementPtr &color);
[[nodiscard]] XmlElementPtr line(int widthEmu, const XmlElementPtr &fill, bool round = true, bool cap = false);
[[nodiscard]] XmlElementPtr noLine();
// c:spPr holding `children` and an empty effect list, as Excel writes it.
[[nodiscard]] XmlElementPtr shape(std::initializer_list<XmlElementPtr> children);
[[nodiscard]] XmlElementPtr grey(int lumMod, int lumOff); // tx1 with a luminance change
// c:txPr: a size (hundredths of a point), Excel's text grey, the theme font.
[[nodiscard]] XmlElementPtr textProps(int sizeHundredths, bool bold = false, int rotation = 0, bool vertical = false);
// c:tx with c:rich: the title and axis title text.
[[nodiscard]] XmlElementPtr richText(const QString &text, int sizeHundredths, bool bold, int rotation = 0, bool vertical = false);

// Fill and outline elements for the formatting vocabulary (chart_style.h).
[[nodiscard]] XmlElementPtr colorElement(const QColor &color);
[[nodiscard]] XmlElementPtr fillElement(const Fill &fill);   // nullptr for Fill::Kind::Auto
[[nodiscard]] XmlElementPtr strokeElement(const Stroke &stroke); // a:ln, nullptr for Stroke::Kind::Auto without a width

[[nodiscard]] XmlElementPtr strCache(const QStringList &points);
[[nodiscard]] QString numberText(double v);
[[nodiscard]] XmlElementPtr numCache(const QList<double> &points, const QString &format);
[[nodiscard]] XmlElementPtr strRef(const QString &formula, const QStringList &points);
[[nodiscard]] XmlElementPtr numRef(const QString &formula, const QList<double> &points, const QString &format);
// c:marker with a symbol, size and the accent colouring of series `index`.
[[nodiscard]] XmlElementPtr marker(const QString &symbol, int size, int index);

// The plot element of `kind` as Excel writes it, with its options (grouping,
// gap width, overlap, markers, hole size, ...) but without series and axis ids.
[[nodiscard]] XmlElementPtr plotShell(const ChartKind &kind, const QString &element);
// c:dLbls with every show flag off, the placeholder Excel keeps in a plot.
[[nodiscard]] XmlElementPtr dataLabelsOff();
// An axis element with Excel's flat default look.
[[nodiscard]] XmlElementPtr axisElement(const QString &name, int id, int crossId, const QString &position, bool value, bool gridlines,
                                        bool deleted = false, bool crossesMax = false, bool midCat = false);

} // namespace QindaOffice::Chart::Build
