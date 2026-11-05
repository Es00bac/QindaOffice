// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Native Office 2016 ChartEx (MS-ODRAWXML; M110, D-127). The XML remains
// canonical and unknown extensions survive targeted edits, as with c:charts.
#include "chart_new.h"
#include "chart_read.h"
#include "chart_refs.h"
namespace QindaOffice::Chart::Ex {
[[nodiscard]] inline QString ns() { return QStringLiteral("http://schemas.microsoft.com/office/drawing/2014/chartex"); }
[[nodiscard]] inline bool isChart(const Ooxml::XmlElement &root) { return root.is(ns(), u"chartSpace"); }
[[nodiscard]] Model read(const Ooxml::XmlElement &root, const ReadOptions &options);
[[nodiscard]] Ooxml::XmlElementPtr create(const NewChart &spec);
bool refresh(Ooxml::XmlElement &root, const Resolver &resolve);
[[nodiscard]] QList<SeriesRef> refs(const Ooxml::XmlElement &root);
bool setRefs(Ooxml::XmlElement &root, const QList<SeriesRef> &refs);
bool setOptions(Ooxml::XmlElement &root, const ModernOptions &options, int seriesIndex = -1);
bool setTitle(Ooxml::XmlElement &root, const QString &text, bool overlay = false);
bool setLegend(Ooxml::XmlElement &root, const QString &position, bool overlay = false);
// Ordered ChartEx child replacement; nullptr removes. Only its named
// child changes; relationships and extensions of the parent are retained.
void put(Ooxml::XmlElement &parent, const QString &name, Ooxml::XmlElementPtr child);
[[nodiscard]] Ooxml::XmlElementPtr element(const QString &name);
[[nodiscard]] Ooxml::XmlElement *series(Ooxml::XmlElement &root, int index);
} // namespace QindaOffice::Chart::Ex
