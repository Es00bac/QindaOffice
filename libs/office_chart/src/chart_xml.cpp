// SPDX-License-Identifier: GPL-3.0-or-later
#include "chart_xml.h"

#include "ooxml_namespaces.h"

#include <QHash>
#include <QLocale>

namespace QindaOffice::Chart::Xml {

const QString &nsC()
{
    static const QString ns = QString::fromUtf16(Ooxml::Ns::C);
    return ns;
}
const QString &nsA()
{
    static const QString ns = QString::fromUtf16(Ooxml::Ns::A);
    return ns;
}
const QString &nsR()
{
    static const QString ns = QString::fromUtf16(Ooxml::Ns::R);
    return ns;
}
const QString &nsMc()
{
    static const QString ns = QString::fromUtf16(Ooxml::Ns::MC);
    return ns;
}

XmlElementPtr make(const QString &name)
{
    return std::make_shared<XmlElement>(nsC(), name);
}

XmlElementPtr makeA(const QString &name)
{
    return std::make_shared<XmlElement>(nsA(), name);
}

XmlElementPtr valued(const QString &name, const QString &value)
{
    XmlElementPtr e = make(name);
    e->setAttribute(QString(), QStringLiteral("val"), value);
    return e;
}

XmlElementPtr valued(const QString &name, int value)
{
    return valued(name, QString::number(value));
}

XmlElementPtr flag(const QString &name, bool on)
{
    return valued(name, on ? QStringLiteral("1") : QStringLiteral("0"));
}

XmlElementPtr numberOf(const QString &name, double value)
{
    return valued(name, QString::number(value, 'g', QLocale::FloatingPointShortest));
}

QString val(const XmlElement *element, const QString &fallback)
{
    return element != nullptr ? element->attr(u"val", fallback) : fallback;
}

bool hasVal(const XmlElement *element)
{
    return element != nullptr && element->hasAttribute(QString(), u"val");
}

bool boolVal(const XmlElement *element, bool fallback)
{
    if (element == nullptr) {
        return fallback;
    }
    if (!element->hasAttribute(QString(), u"val")) {
        return true; // CT_Boolean's default
    }
    const QString v = element->attr(u"val");
    return v == u"1" || v == u"true" || v == u"on";
}

double numVal(const XmlElement *element, double fallback)
{
    bool ok = false;
    const double v = element != nullptr ? element->attr(u"val").toDouble(&ok) : 0;
    return ok ? v : fallback;
}

const XmlElement *childOf(const XmlElement *parent, QStringView name)
{
    return parent != nullptr ? parent->child(nsC(), name) : nullptr;
}

XmlElement *childOf(XmlElement *parent, QStringView name)
{
    return parent != nullptr ? parent->child(nsC(), name) : nullptr;
}

namespace {

// The sequences of dml-chart.xsd, one list per parent element (the shared
// groups expanded). Extracted from the schema, see the file comment.
const QHash<QString, QStringList> &orderTable()
{
    static const QString title = QStringLiteral("tx layout overlay spPr txPr extLst");
    static const QString labelShared = QStringLiteral("numFmt spPr txPr dLblPos showLegendKey showVal showCatName "
                                                      "showSerName showPercent showBubbleSize separator");
    static const QString axisShared = QStringLiteral("axId scaling delete axPos majorGridlines minorGridlines title numFmt "
                                                     "majorTickMark minorTickMark tickLblPos spPr txPr crossAx crosses crossesAt");
    static const QHash<QString, QStringList> table{
        {QStringLiteral("chartSpace"), QStringLiteral("date1904 lang roundedCorners style AlternateContent clrMapOvr pivotSource "
                                                      "protection chart spPr txPr externalData printSettings userShapes extLst")
                                           .split(QLatin1Char(' '))},
        {QStringLiteral("chart"), QStringLiteral("title autoTitleDeleted pivotFmts view3D floor sideWall backWall plotArea legend "
                                                 "plotVisOnly dispBlanksAs showDLblsOverMax extLst")
                                      .split(QLatin1Char(' '))},
        {QStringLiteral("plotArea"), QStringLiteral("layout areaChart area3DChart lineChart line3DChart stockChart radarChart "
                                                    "scatterChart pieChart pie3DChart doughnutChart barChart bar3DChart ofPieChart "
                                                    "surfaceChart surface3DChart bubbleChart valAx catAx dateAx serAx dTable spPr extLst")
                                         .split(QLatin1Char(' '))},
        {QStringLiteral("title"), title.split(QLatin1Char(' '))},
        {QStringLiteral("legend"), QStringLiteral("legendPos legendEntry layout overlay spPr txPr extLst").split(QLatin1Char(' '))},
        {QStringLiteral("legendEntry"), QStringLiteral("idx delete txPr extLst").split(QLatin1Char(' '))},
        {QStringLiteral("dLbls"), (QStringLiteral("dLbl delete ") + labelShared + QStringLiteral(" showLeaderLines leaderLines extLst"))
                                      .split(QLatin1Char(' '))},
        {QStringLiteral("dLbl"), (QStringLiteral("idx delete layout tx ") + labelShared + QStringLiteral(" extLst")).split(QLatin1Char(' '))},
        {QStringLiteral("trendline"), QStringLiteral("name spPr trendlineType order period forward backward intercept dispRSqr "
                                                     "dispEq trendlineLbl extLst")
                                          .split(QLatin1Char(' '))},
        {QStringLiteral("trendlineLbl"), QStringLiteral("layout tx numFmt spPr txPr extLst").split(QLatin1Char(' '))},
        {QStringLiteral("errBars"), QStringLiteral("errDir errBarType errValType noEndCap plus minus val spPr extLst").split(QLatin1Char(' '))},
        {QStringLiteral("upDownBars"), QStringLiteral("gapWidth upBars downBars extLst").split(QLatin1Char(' '))},
        {QStringLiteral("marker"), QStringLiteral("symbol size spPr extLst").split(QLatin1Char(' '))},
        {QStringLiteral("dPt"), QStringLiteral("idx invertIfNegative marker bubble3D explosion spPr pictureOptions extLst")
                                    .split(QLatin1Char(' '))},
        {QStringLiteral("scaling"), QStringLiteral("logBase orientation max min extLst").split(QLatin1Char(' '))},
        {QStringLiteral("dispUnits"), QStringLiteral("custUnit builtInUnit dispUnitsLbl extLst").split(QLatin1Char(' '))},
        {QStringLiteral("dispUnitsLbl"), QStringLiteral("layout tx spPr txPr").split(QLatin1Char(' '))},
        {QStringLiteral("dTable"), QStringLiteral("showHorzBorder showVertBorder showOutline showKeys spPr txPr extLst")
                                       .split(QLatin1Char(' '))},
        {QStringLiteral("view3D"), QStringLiteral("rotX hPercent rotY depthPercent rAngAx perspective extLst").split(QLatin1Char(' '))},
        {QStringLiteral("floor"), QStringLiteral("thickness spPr pictureOptions extLst").split(QLatin1Char(' '))},
        {QStringLiteral("sideWall"), QStringLiteral("thickness spPr pictureOptions extLst").split(QLatin1Char(' '))},
        {QStringLiteral("backWall"), QStringLiteral("thickness spPr pictureOptions extLst").split(QLatin1Char(' '))},
        {QStringLiteral("manualLayout"), QStringLiteral("layoutTarget xMode yMode wMode hMode x y w h extLst").split(QLatin1Char(' '))},
        {QStringLiteral("layout"), QStringLiteral("manualLayout extLst").split(QLatin1Char(' '))},
        {QStringLiteral("catAx"), (axisShared + QStringLiteral(" auto lblAlgn lblOffset tickLblSkip tickMarkSkip noMultiLvlLbl extLst"))
                                      .split(QLatin1Char(' '))},
        {QStringLiteral("dateAx"), (axisShared + QStringLiteral(" auto lblOffset baseTimeUnit majorUnit majorTimeUnit minorUnit "
                                                                "minorTimeUnit extLst"))
                                       .split(QLatin1Char(' '))},
        {QStringLiteral("serAx"), (axisShared + QStringLiteral(" tickLblSkip tickMarkSkip extLst")).split(QLatin1Char(' '))},
        {QStringLiteral("valAx"), (axisShared + QStringLiteral(" crossBetween majorUnit minorUnit dispUnits extLst")).split(QLatin1Char(' '))},
        // The plots.
        {QStringLiteral("barChart"), QStringLiteral("barDir grouping varyColors ser dLbls gapWidth overlap serLines axId extLst")
                                         .split(QLatin1Char(' '))},
        {QStringLiteral("bar3DChart"), QStringLiteral("barDir grouping varyColors ser dLbls gapWidth gapDepth shape axId extLst")
                                           .split(QLatin1Char(' '))},
        {QStringLiteral("lineChart"), QStringLiteral("grouping varyColors ser dLbls dropLines hiLowLines upDownBars marker smooth "
                                                     "axId extLst")
                                          .split(QLatin1Char(' '))},
        {QStringLiteral("line3DChart"), QStringLiteral("grouping varyColors ser dLbls dropLines gapDepth axId extLst")
                                            .split(QLatin1Char(' '))},
        {QStringLiteral("stockChart"), QStringLiteral("ser dLbls dropLines hiLowLines upDownBars axId extLst").split(QLatin1Char(' '))},
        {QStringLiteral("scatterChart"), QStringLiteral("scatterStyle varyColors ser dLbls axId extLst").split(QLatin1Char(' '))},
        {QStringLiteral("radarChart"), QStringLiteral("radarStyle varyColors ser dLbls axId extLst").split(QLatin1Char(' '))},
        {QStringLiteral("areaChart"), QStringLiteral("grouping varyColors ser dLbls dropLines axId extLst").split(QLatin1Char(' '))},
        {QStringLiteral("area3DChart"), QStringLiteral("grouping varyColors ser dLbls dropLines gapDepth axId extLst")
                                            .split(QLatin1Char(' '))},
        {QStringLiteral("pieChart"), QStringLiteral("varyColors ser dLbls firstSliceAng extLst").split(QLatin1Char(' '))},
        {QStringLiteral("pie3DChart"), QStringLiteral("varyColors ser dLbls extLst").split(QLatin1Char(' '))},
        {QStringLiteral("doughnutChart"), QStringLiteral("varyColors ser dLbls firstSliceAng holeSize extLst").split(QLatin1Char(' '))},
        {QStringLiteral("ofPieChart"), QStringLiteral("ofPieType varyColors ser dLbls gapWidth splitType splitPos custSplit "
                                                      "secondPieSize serLines extLst")
                                           .split(QLatin1Char(' '))},
        {QStringLiteral("bubbleChart"), QStringLiteral("varyColors ser dLbls bubble3D bubbleScale showNegBubbles sizeRepresents axId "
                                                       "extLst")
                                            .split(QLatin1Char(' '))},
        {QStringLiteral("surfaceChart"), QStringLiteral("wireframe ser bandFmts axId extLst").split(QLatin1Char(' '))},
        {QStringLiteral("surface3DChart"), QStringLiteral("wireframe ser bandFmts axId extLst").split(QLatin1Char(' '))},
        // The series, told apart by their plot ("ser@barChart", ...).
        {QStringLiteral("ser@bar"), QStringLiteral("idx order tx spPr invertIfNegative pictureOptions dPt dLbls trendline errBars "
                                                   "cat val shape extLst")
                                        .split(QLatin1Char(' '))},
        {QStringLiteral("ser@line"), QStringLiteral("idx order tx spPr marker dPt dLbls trendline errBars cat val smooth extLst")
                                         .split(QLatin1Char(' '))},
        {QStringLiteral("ser@scatter"), QStringLiteral("idx order tx spPr marker dPt dLbls trendline errBars xVal yVal smooth extLst")
                                            .split(QLatin1Char(' '))},
        {QStringLiteral("ser@radar"), QStringLiteral("idx order tx spPr marker dPt dLbls cat val extLst").split(QLatin1Char(' '))},
        {QStringLiteral("ser@area"), QStringLiteral("idx order tx spPr pictureOptions dPt dLbls trendline errBars cat val extLst")
                                         .split(QLatin1Char(' '))},
        {QStringLiteral("ser@pie"), QStringLiteral("idx order tx spPr explosion dPt dLbls cat val extLst").split(QLatin1Char(' '))},
        {QStringLiteral("ser@bubble"), QStringLiteral("idx order tx spPr invertIfNegative dPt dLbls trendline errBars xVal yVal "
                                                      "bubbleSize bubble3D extLst")
                                           .split(QLatin1Char(' '))},
        {QStringLiteral("ser@surface"), QStringLiteral("idx order tx spPr cat val extLst").split(QLatin1Char(' '))},
    };
    return table;
}

QString seriesFlavour(QStringView plotName)
{
    if (plotName.startsWith(u"bar")) {
        return QStringLiteral("ser@bar");
    }
    if (plotName.startsWith(u"line") || plotName.startsWith(u"stock")) {
        return QStringLiteral("ser@line");
    }
    if (plotName.startsWith(u"scatter")) {
        return QStringLiteral("ser@scatter");
    }
    if (plotName.startsWith(u"radar")) {
        return QStringLiteral("ser@radar");
    }
    if (plotName.startsWith(u"area")) {
        return QStringLiteral("ser@area");
    }
    if (plotName.startsWith(u"bubble")) {
        return QStringLiteral("ser@bubble");
    }
    if (plotName.startsWith(u"surface")) {
        return QStringLiteral("ser@surface");
    }
    return QStringLiteral("ser@pie"); // pie, pie3D, doughnut, ofPie
}

} // namespace

const QStringList &childOrder(QStringView parentName, QStringView plotName)
{
    static const QStringList none;
    const QString key = parentName == u"ser" ? seriesFlavour(plotName) : parentName.toString();
    const auto it = orderTable().constFind(key);
    return it != orderTable().constEnd() ? it.value() : none;
}

namespace {

// A child's slot in its parent's sequence. The plot area's plots (and its
// axes) are a repeated choice, not a sequence: every plot shares the first
// plot's slot and every axis the first axis's, so a new one lands after the
// others of its kind and the plots keep their order.
qsizetype slotOf(const QStringList &order, QStringView parent, const QString &name)
{
    if (parent == u"plotArea") {
        if (name.endsWith(QLatin1String("Chart")) && name != u"chart") {
            return order.indexOf(QStringLiteral("areaChart"));
        }
        if (name == u"catAx" || name == u"dateAx" || name == u"serAx") {
            return order.indexOf(QStringLiteral("valAx"));
        }
    }
    return order.indexOf(name);
}

} // namespace

void insertOrdered(XmlElement &parent, XmlElementPtr child, QStringView plotName)
{
    const QStringList &order = childOrder(parent.name, plotName);
    const qsizetype slot = slotOf(order, parent.name, child->name);
    if (slot < 0) {
        parent.insertElementBefore(child, {u"extLst"});
        return;
    }
    // Before the first existing element that comes later in the sequence.
    for (qsizetype i = 0; i < parent.children.size(); ++i) {
        const XmlChild &c = parent.children.at(i);
        if (c.element && slotOf(order, parent.name, c.element->name) > slot) {
            parent.children.insert(i, XmlChild{child, QString()});
            return;
        }
    }
    parent.children.append(XmlChild{child, QString()});
}

XmlElement *ensureChild(XmlElement &parent, const QString &name, QStringView plotName)
{
    if (XmlElement *existing = parent.child(nsC(), name)) {
        return existing;
    }
    XmlElementPtr fresh = make(name);
    insertOrdered(parent, fresh, plotName);
    return fresh.get();
}

XmlElement *setValued(XmlElement &parent, const QString &name, const QString &value, QStringView plotName)
{
    XmlElement *e = ensureChild(parent, name, plotName);
    e->setAttribute(QString(), QStringLiteral("val"), value);
    return e;
}

void replaceChild(XmlElement &parent, const QString &name, XmlElementPtr child, QStringView plotName)
{
    qsizetype at = -1;
    for (qsizetype i = 0; i < parent.children.size(); ++i) {
        const XmlChild &c = parent.children.at(i);
        if (c.element && c.element->ns == nsC() && c.element->name == name) {
            at = i;
            break;
        }
    }
    removeChildren(parent, name);
    if (!child) {
        return;
    }
    if (at >= 0 && at <= parent.children.size()) {
        parent.children.insert(at, XmlChild{child, QString()});
    } else {
        insertOrdered(parent, child, plotName);
    }
}

void removeChildren(XmlElement &parent, QStringView name)
{
    parent.removeChildren(nsC(), name);
}

bool isPlotElement(const XmlElement &e)
{
    return e.ns == nsC() && e.name.endsWith(QLatin1String("Chart")) && e.name != u"chart";
}

bool isAxisElement(const XmlElement &e)
{
    return e.ns == nsC() && (e.name == u"catAx" || e.name == u"valAx" || e.name == u"dateAx" || e.name == u"serAx");
}

XmlElement *chartOf(XmlElement &chartSpace)
{
    return chartSpace.child(nsC(), u"chart");
}

XmlElement *plotAreaOf(XmlElement &chartSpace)
{
    return childOf(chartOf(chartSpace), u"plotArea");
}

const XmlElement *chartOf(const XmlElement &chartSpace)
{
    return chartSpace.child(nsC(), u"chart");
}

const XmlElement *plotAreaOf(const XmlElement &chartSpace)
{
    return childOf(chartOf(chartSpace), u"plotArea");
}

QList<XmlElement *> plotsOf(XmlElement &plotArea)
{
    QList<XmlElement *> plots;
    for (XmlChild &c : plotArea.children) {
        if (c.element && isPlotElement(*c.element)) {
            plots.append(c.element.get());
        }
    }
    return plots;
}

QList<const XmlElement *> plotsOf(const XmlElement &plotArea)
{
    QList<const XmlElement *> plots;
    for (const XmlChild &c : plotArea.children) {
        if (c.element && isPlotElement(*c.element)) {
            plots.append(c.element.get());
        }
    }
    return plots;
}

QList<XmlElement *> axesOf(XmlElement &plotArea)
{
    QList<XmlElement *> axes;
    for (XmlChild &c : plotArea.children) {
        if (c.element && isAxisElement(*c.element)) {
            axes.append(c.element.get());
        }
    }
    return axes;
}

} // namespace QindaOffice::Chart::Xml
