// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// The XML helpers every part of office_chart shares (M105, D-122): element
// builders in the chart namespace, null-safe attribute reads, and the
// schema's child order (dml-chart.xsd) — ECMA-376 chart elements are
// xsd:sequences, so an element placed anywhere but its slot makes the part
// invalid ("We found a problem with some content" in Excel while other
// consumers open it silently). insertOrdered() puts a new child where the
// sequence of its parent says.
//
// AGENT-GUARD: the order tables in chart_xml.cpp are the dml-chart.xsd
// sequences, extracted by script, not remembered; a new edit operation
// writes its element through insertOrdered()/ensureChild() and never
// appends blindly.

#include "ooxml_xml.h"

#include <QList>
#include <QString>
#include <QStringList>

namespace QindaOffice::Chart::Xml {

using Ooxml::XmlElement;
using Ooxml::XmlElementPtr;
using Ooxml::XmlChild;

[[nodiscard]] const QString &nsC();   // the chart vocabulary
[[nodiscard]] const QString &nsA();   // DrawingML main
[[nodiscard]] const QString &nsR();   // relationships
[[nodiscard]] const QString &nsMc();  // markup compatibility

[[nodiscard]] XmlElementPtr make(const QString &name);                 // c:name
[[nodiscard]] XmlElementPtr makeA(const QString &name);                // a:name
[[nodiscard]] XmlElementPtr valued(const QString &name, const QString &value); // <c:name val="…"/>
[[nodiscard]] XmlElementPtr valued(const QString &name, int value);
[[nodiscard]] XmlElementPtr flag(const QString &name, bool on);        // <c:name val="1|0"/>
[[nodiscard]] XmlElementPtr numberOf(const QString &name, double value);

// Null-safe reads. boolVal follows CT_Boolean: an element without val is true.
[[nodiscard]] QString val(const XmlElement *element, const QString &fallback = QString());
[[nodiscard]] bool boolVal(const XmlElement *element, bool fallback = false);
[[nodiscard]] double numVal(const XmlElement *element, double fallback = 0);
[[nodiscard]] bool hasVal(const XmlElement *element);

// The child of `parent` named `name` in the chart namespace.
[[nodiscard]] const XmlElement *childOf(const XmlElement *parent, QStringView name);
[[nodiscard]] XmlElement *childOf(XmlElement *parent, QStringView name);

// The children of `parent` in schema order. `parent.name` picks the
// sequence ("ser" under a plot is told apart by the plot's name through
// `plotName`; axes by their own name).
[[nodiscard]] const QStringList &childOrder(QStringView parentName, QStringView plotName = {});
// Puts `child` before the first existing child that follows it in the
// parent's sequence (appends when none does). Does not replace.
void insertOrdered(XmlElement &parent, XmlElementPtr child, QStringView plotName = {});
// The existing child `name`, else a new empty one placed in order.
[[nodiscard]] XmlElement *ensureChild(XmlElement &parent, const QString &name, QStringView plotName = {});
// Sets (creating in order) the child's val attribute.
XmlElement *setValued(XmlElement &parent, const QString &name, const QString &value, QStringView plotName = {});
// Replaces every child of that name with `child` at its place (nullptr removes).
void replaceChild(XmlElement &parent, const QString &name, XmlElementPtr child, QStringView plotName = {});
void removeChildren(XmlElement &parent, QStringView name);

[[nodiscard]] bool isPlotElement(const XmlElement &e);
[[nodiscard]] bool isAxisElement(const XmlElement &e);
// The chart's own parts (nullptr when the tree is not a chart).
[[nodiscard]] XmlElement *chartOf(XmlElement &chartSpace);
[[nodiscard]] XmlElement *plotAreaOf(XmlElement &chartSpace);
[[nodiscard]] const XmlElement *chartOf(const XmlElement &chartSpace);
[[nodiscard]] const XmlElement *plotAreaOf(const XmlElement &chartSpace);
[[nodiscard]] QList<XmlElement *> plotsOf(XmlElement &plotArea);
[[nodiscard]] QList<const XmlElement *> plotsOf(const XmlElement &plotArea);
[[nodiscard]] QList<XmlElement *> axesOf(XmlElement &plotArea);

} // namespace QindaOffice::Chart::Xml
