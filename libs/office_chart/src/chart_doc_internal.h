// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Internal to chart_doc*.cpp (M105, D-122): finding the elements an edit
// operation changes, and the small writers they share.

#include "chart_build.h"
#include "chart_doc.h"
#include "chart_xml.h"

#include <QHash>
#include <QSet>

namespace QindaOffice::Chart::DocImpl {

using namespace Xml;

[[nodiscard]] XmlElement *chartEl(XmlElement &root);
[[nodiscard]] XmlElement *plotAreaEl(XmlElement &root);
[[nodiscard]] XmlElement *plotAt(XmlElement &root, int plot);
// The c:ser of the read model's series `series` (by its c:idx), and its plot.
[[nodiscard]] XmlElement *seriesAt(XmlElement &root, const Model &model, int series, XmlElement **plotOut = nullptr);
// The series an operation applies to: one, or (-1) every series.
[[nodiscard]] QList<XmlElement *> targetSeries(XmlElement &root, const Model &model, int series);
[[nodiscard]] XmlElement *axisFor(XmlElement &root, AxisRole role);

// c:spPr of `parent`, created in order when absent.
[[nodiscard]] XmlElement *shapeOf(XmlElement &parent, QStringView plotName = {});
// Replaces the fill (outline) of an spPr, keeping the rest.
void setFill(XmlElement &spPr, const Fill &fill);
void setStroke(XmlElement &spPr, const Stroke &stroke);
// An spPr holding only a line (Excel's default look of gridlines, bars, ...).
[[nodiscard]] XmlElementPtr lineShape(int widthEmu, int lumMod, int lumOff);

// The c:dPt of `point` of a series, created in order when absent.
[[nodiscard]] XmlElement *pointElement(XmlElement &ser, QStringView plotName, int point);
// The first colour of an spPr (its fill, a gradient's first stop, or its line),
// else the accent of series `index`.
[[nodiscard]] XmlElementPtr firstColour(const XmlElement &spPr, int index);

// The label positions a plot's data labels may take (an invalid one makes
// Excel repair the file).
[[nodiscard]] QStringList labelPositions(const Plot &plot);
[[nodiscard]] bool trendlineAllowed(const Plot &plot);
[[nodiscard]] bool errorBarsAllowed(const Plot &plot);

// Every series element of every plot, in file order.
[[nodiscard]] QList<XmlElement *> allSeries(XmlElement &root);
// The plot element holding `ser`.
[[nodiscard]] XmlElement *plotOfSeries(XmlElement &root, const XmlElement *ser);

// Change Chart Type (chart_doc_convert.cpp, chart_doc_kind.cpp).
[[nodiscard]] bool pieLike(const ChartKind &kind);
[[nodiscard]] bool xyKind(const ChartKind &kind);
// A Plot with the kind's options, for the validity tables above.
[[nodiscard]] Plot plotFor(const ChartKind &kind);
// The first colour of a series' spPr: its fill, a gradient's first stop, or its line.
[[nodiscard]] XmlElementPtr colourOf(const XmlElement *spPr);
// `src` (a c:ser of any plot) as a series of `kind` in plot element `plotName`.
[[nodiscard]] XmlElementPtr convertSeries(const XmlElement &src, const ChartKind &kind, const QString &plotName);

} // namespace QindaOffice::Chart::DocImpl
