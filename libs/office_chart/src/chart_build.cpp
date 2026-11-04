// SPDX-License-Identifier: GPL-3.0-or-later
#include "chart_build.h"

#include <QHash>
#include <QLocale>

#include <cmath>

namespace QindaOffice::Chart::Build {

using namespace Xml;

XmlElementPtr el(const QString &name, std::initializer_list<XmlElementPtr> children)
{
    XmlElementPtr e = make(name);
    for (const XmlElementPtr &c : children) {
        e->appendElement(c);
    }
    return e;
}

XmlElementPtr aEl(const QString &name, std::initializer_list<XmlElementPtr> children)
{
    XmlElementPtr e = makeA(name);
    for (const XmlElementPtr &c : children) {
        e->appendElement(c);
    }
    return e;
}

XmlElementPtr aVal(const QString &name, int value)
{
    XmlElementPtr e = makeA(name);
    e->setAttribute(QString(), QStringLiteral("val"), QString::number(value));
    return e;
}

XmlElementPtr scheme(const QString &slot, std::initializer_list<std::pair<const char *, int>> mods)
{
    XmlElementPtr c = makeA(QStringLiteral("schemeClr"));
    c->setAttribute(QString(), QStringLiteral("val"), slot);
    for (const auto &[name, value] : mods) {
        c->appendElement(aVal(QLatin1String(name), value));
    }
    return c;
}

// accent1..6, then the darker and lighter cycles (painter: automaticSeriesColor).
XmlElementPtr accent(int index)
{
    const QString slot = QStringLiteral("accent%1").arg(index % 6 + 1);
    const int round = index / 6;
    if (round == 0) {
        return scheme(slot);
    }
    switch ((round - 1) % 4) {
    case 0: return scheme(slot, {{"lumMod", 60000}});
    case 1: return scheme(slot, {{"lumMod", 80000}, {"lumOff", 20000}});
    case 2: return scheme(slot, {{"lumMod", 40000}, {"lumOff", 60000}});
    default: return scheme(slot, {{"lumMod", 50000}});
    }
}

XmlElementPtr solid(const XmlElementPtr &color)
{
    return aEl(QStringLiteral("solidFill"), {color});
}

XmlElementPtr line(int widthEmu, const XmlElementPtr &fill, bool round, bool cap)
{
    XmlElementPtr ln = makeA(QStringLiteral("ln"));
    ln->setAttribute(QString(), QStringLiteral("w"), QString::number(widthEmu));
    if (cap) {
        ln->setAttribute(QString(), QStringLiteral("cap"), QStringLiteral("rnd"));
    }
    ln->appendElement(fill);
    if (round) {
        ln->appendElement(makeA(QStringLiteral("round")));
    }
    return ln;
}

XmlElementPtr noLine()
{
    return aEl(QStringLiteral("ln"), {makeA(QStringLiteral("noFill"))});
}

XmlElementPtr shape(std::initializer_list<XmlElementPtr> children)
{
    XmlElementPtr sp = make(QStringLiteral("spPr"));
    for (const XmlElementPtr &c : children) {
        sp->appendElement(c);
    }
    sp->appendElement(makeA(QStringLiteral("effectLst")));
    return sp;
}

XmlElementPtr grey(int lumMod, int lumOff)
{
    return scheme(QStringLiteral("tx1"), {{"lumMod", lumMod}, {"lumOff", lumOff}});
}

// c:txPr with a size, the grey of Excel's flat style and the theme's font.
XmlElementPtr textProps(int sizeHundredths, bool bold, int rotation, bool vertical)
{
    XmlElementPtr tx = make(QStringLiteral("txPr"));
    XmlElementPtr body = makeA(QStringLiteral("bodyPr"));
    body->setAttribute(QString(), QStringLiteral("rot"), QString::number(rotation));
    body->setAttribute(QString(), QStringLiteral("vert"), vertical ? QStringLiteral("vert") : QStringLiteral("horz"));
    tx->appendElement(body);
    tx->appendElement(makeA(QStringLiteral("lstStyle")));
    XmlElementPtr def = makeA(QStringLiteral("defRPr"));
    def->setAttribute(QString(), QStringLiteral("sz"), QString::number(sizeHundredths));
    def->setAttribute(QString(), QStringLiteral("b"), bold ? QStringLiteral("1") : QStringLiteral("0"));
    def->appendElement(solid(grey(65000, 35000)));
    XmlElementPtr latin = makeA(QStringLiteral("latin"));
    latin->setAttribute(QString(), QStringLiteral("typeface"), QStringLiteral("+mn-lt"));
    def->appendElement(latin);
    XmlElementPtr ppr = aEl(QStringLiteral("pPr"), {def});
    XmlElementPtr end = makeA(QStringLiteral("endParaRPr"));
    end->setAttribute(QString(), QStringLiteral("lang"), QStringLiteral("en-US"));
    tx->appendElement(aEl(QStringLiteral("p"), {ppr, end}));
    return tx;
}

XmlElementPtr strCache(const QStringList &points)
{
    XmlElementPtr cache = el(QStringLiteral("strCache"));
    cache->appendElement(valued(QStringLiteral("ptCount"), int(points.size())));
    for (int i = 0; i < points.size(); ++i) {
        XmlElementPtr pt = make(QStringLiteral("pt"));
        pt->setAttribute(QString(), QStringLiteral("idx"), QString::number(i));
        pt->appendElement(make(QStringLiteral("v"))).appendText(Ooxml::xmlSafeText(points.at(i)));
        cache->appendElement(pt);
    }
    return cache;
}

QString numberText(double v)
{
    return QString::number(v, 'g', QLocale::FloatingPointShortest);
}

XmlElementPtr numCache(const QList<double> &points, const QString &format)
{
    XmlElementPtr cache = el(QStringLiteral("numCache"));
    cache->appendElement(make(QStringLiteral("formatCode"))).appendText(format.isEmpty() ? QStringLiteral("General") : format);
    cache->appendElement(valued(QStringLiteral("ptCount"), int(points.size())));
    for (int i = 0; i < points.size(); ++i) {
        if (!std::isfinite(points.at(i))) {
            continue;
        }
        XmlElementPtr pt = make(QStringLiteral("pt"));
        pt->setAttribute(QString(), QStringLiteral("idx"), QString::number(i));
        pt->appendElement(make(QStringLiteral("v"))).appendText(numberText(points.at(i)));
        cache->appendElement(pt);
    }
    return cache;
}

XmlElementPtr strRef(const QString &formula, const QStringList &points)
{
    XmlElementPtr ref = el(QStringLiteral("strRef"));
    ref->appendElement(make(QStringLiteral("f"))).appendText(formula);
    ref->appendElement(strCache(points));
    return ref;
}

XmlElementPtr numRef(const QString &formula, const QList<double> &points, const QString &format)
{
    XmlElementPtr ref = el(QStringLiteral("numRef"));
    ref->appendElement(make(QStringLiteral("f"))).appendText(formula);
    ref->appendElement(numCache(points, format));
    return ref;
}

XmlElementPtr marker(const QString &symbol, int size, int index)
{
    XmlElementPtr m = make(QStringLiteral("marker"));
    m->appendElement(valued(QStringLiteral("symbol"), symbol));
    if (symbol != u"none") {
        m->appendElement(valued(QStringLiteral("size"), size));
        m->appendElement(shape({solid(accent(index)), line(9525, solid(accent(index)), false)}));
    }
    return m;
}

XmlElementPtr richText(const QString &text, int sizeHundredths, bool bold, int rotation, bool vertical)
{
    XmlElementPtr tx = make(QStringLiteral("tx"));
    XmlElementPtr rich = make(QStringLiteral("rich"));
    XmlElementPtr body = makeA(QStringLiteral("bodyPr"));
    body->setAttribute(QString(), QStringLiteral("rot"), QString::number(rotation));
    body->setAttribute(QString(), QStringLiteral("vert"), vertical ? QStringLiteral("vert") : QStringLiteral("horz"));
    rich->appendElement(body);
    rich->appendElement(makeA(QStringLiteral("lstStyle")));
    XmlElementPtr def = makeA(QStringLiteral("defRPr"));
    def->setAttribute(QString(), QStringLiteral("sz"), QString::number(sizeHundredths));
    def->setAttribute(QString(), QStringLiteral("b"), bold ? QStringLiteral("1") : QStringLiteral("0"));
    def->appendElement(solid(grey(65000, 35000)));
    XmlElementPtr paragraph = aEl(QStringLiteral("p"), {aEl(QStringLiteral("pPr"), {def})});
    XmlElementPtr run = makeA(QStringLiteral("r"));
    XmlElementPtr props = makeA(QStringLiteral("rPr"));
    props->setAttribute(QString(), QStringLiteral("lang"), QStringLiteral("en-US"));
    run->appendElement(props);
    run->appendElement(makeA(QStringLiteral("t"))).appendText(Ooxml::xmlSafeText(text));
    paragraph->appendElement(run);
    rich->appendElement(paragraph);
    tx->appendElement(rich);
    return tx;
}

XmlElementPtr colorElement(const QColor &color)
{
    XmlElementPtr c = makeA(QStringLiteral("srgbClr"));
    c->setAttribute(QString(), QStringLiteral("val"), color.name(QColor::HexRgb).mid(1).toUpper());
    if (color.alpha() < 255) {
        c->appendElement(aVal(QStringLiteral("alpha"), int(std::lround(color.alphaF() * 100000))));
    }
    return c;
}

XmlElementPtr fillElement(const Fill &fill)
{
    switch (fill.kind) {
    case Fill::Kind::None:
        return makeA(QStringLiteral("noFill"));
    case Fill::Kind::Solid:
        return solid(colorElement(fill.color));
    case Fill::Kind::Gradient: {
        XmlElementPtr grad = makeA(QStringLiteral("gradFill"));
        grad->setAttribute(QString(), QStringLiteral("rotWithShape"), QStringLiteral("1"));
        XmlElementPtr list = makeA(QStringLiteral("gsLst"));
        for (const GradientStop &stop : fill.stops) {
            XmlElementPtr gs = makeA(QStringLiteral("gs"));
            gs->setAttribute(QString(), QStringLiteral("pos"), QString::number(int(std::lround(stop.position * 100000))));
            gs->appendElement(colorElement(stop.color));
            list->appendElement(gs);
        }
        grad->appendElement(list);
        XmlElementPtr lin = makeA(QStringLiteral("lin"));
        lin->setAttribute(QString(), QStringLiteral("ang"), QString::number(int(std::lround(fill.angle * 60000))));
        lin->setAttribute(QString(), QStringLiteral("scaled"), QStringLiteral("0"));
        grad->appendElement(lin);
        return grad;
    }
    case Fill::Kind::Pattern: {
        XmlElementPtr patt = makeA(QStringLiteral("pattFill"));
        patt->setAttribute(QString(), QStringLiteral("prst"), fill.preset.isEmpty() ? QStringLiteral("pct50") : fill.preset);
        patt->appendElement(aEl(QStringLiteral("fgClr"), {colorElement(fill.color)}));
        patt->appendElement(aEl(QStringLiteral("bgClr"), {colorElement(fill.background.isValid() ? fill.background : QColor(Qt::white))}));
        return patt;
    }
    default:
        return nullptr;
    }
}

XmlElementPtr strokeElement(const Stroke &stroke)
{
    if (stroke.kind == Stroke::Kind::Auto && stroke.width < 0) {
        return nullptr;
    }
    XmlElementPtr ln = makeA(QStringLiteral("ln"));
    if (stroke.width >= 0) {
        ln->setAttribute(QString(), QStringLiteral("w"), QString::number(int(std::lround(stroke.width * 12700))));
    }
    ln->setAttribute(QString(), QStringLiteral("cap"), stroke.cap == Qt::RoundCap ? QStringLiteral("rnd") : stroke.cap == Qt::SquareCap ? QStringLiteral("sq") : QStringLiteral("flat"));
    if (stroke.kind == Stroke::Kind::None) {
        ln->appendElement(makeA(QStringLiteral("noFill")));
        return ln;
    }
    if (stroke.kind == Stroke::Kind::Solid) {
        ln->appendElement(solid(colorElement(stroke.color)));
    }
    static const QHash<int, const char *> dashes{{Qt::DotLine, "sysDot"}, {Qt::DashLine, "dash"}, {Qt::DashDotLine, "dashDot"}, {Qt::DashDotDotLine, "lgDashDotDot"}};
    if (dashes.contains(stroke.dash)) {
        XmlElementPtr dash = aEl(QStringLiteral("prstDash"));
        dash->setAttribute(QString(), QStringLiteral("val"), QLatin1String(dashes.value(stroke.dash)));
        ln->appendElement(dash);
    }
    ln->appendElement(makeA(stroke.join == Qt::MiterJoin ? QStringLiteral("miter") : stroke.join == Qt::BevelJoin ? QStringLiteral("bevel") : QStringLiteral("round")));
    return ln;
}

XmlElementPtr dataLabelsOff()
{
    XmlElementPtr labels = make(QStringLiteral("dLbls"));
    for (const char *name : {"showLegendKey", "showVal", "showCatName", "showSerName", "showPercent", "showBubbleSize"}) {
        labels->appendElement(flag(QLatin1String(name), false));
    }
    return labels;
}

XmlElementPtr axisElement(const QString &name, int id, int crossId, const QString &position, bool value, bool gridlines, bool deleted,
                       bool crossesMax, bool midCat)
{
    XmlElementPtr a = make(name);
    const auto put = [&a](const XmlElementPtr &e) { insertOrdered(*a, e); };
    put(valued(QStringLiteral("axId"), id));
    XmlElementPtr scaling = make(QStringLiteral("scaling"));
    scaling->appendElement(valued(QStringLiteral("orientation"), QStringLiteral("minMax")));
    put(scaling);
    put(flag(QStringLiteral("delete"), deleted));
    put(valued(QStringLiteral("axPos"), position));
    if (gridlines) {
        put(el(QStringLiteral("majorGridlines"), {shape({line(9525, solid(grey(15000, 85000)), false, true)})}));
    }
    XmlElementPtr fmt = make(QStringLiteral("numFmt"));
    fmt->setAttribute(QString(), QStringLiteral("formatCode"), QStringLiteral("General"));
    fmt->setAttribute(QString(), QStringLiteral("sourceLinked"), QStringLiteral("1"));
    put(fmt);
    put(valued(QStringLiteral("majorTickMark"), QStringLiteral("none")));
    put(valued(QStringLiteral("minorTickMark"), QStringLiteral("none")));
    put(valued(QStringLiteral("tickLblPos"), QStringLiteral("nextTo")));
    put(shape({aEl(QStringLiteral("noFill")), value ? noLine() : line(9525, solid(grey(15000, 85000)), false, true)}));
    put(textProps(900));
    put(valued(QStringLiteral("crossAx"), crossId));
    put(valued(QStringLiteral("crosses"), crossesMax ? QStringLiteral("max") : QStringLiteral("autoZero")));
    if (name == u"catAx") {
        put(flag(QStringLiteral("auto"), true));
        put(valued(QStringLiteral("lblAlgn"), QStringLiteral("ctr")));
        put(valued(QStringLiteral("lblOffset"), 100));
        put(flag(QStringLiteral("noMultiLvlLbl"), false));
    } else if (name == u"valAx") {
        put(valued(QStringLiteral("crossBetween"), midCat ? QStringLiteral("midCat") : QStringLiteral("between")));
    }
    return a;
}

XmlElementPtr plotShell(const ChartKind &kind, const QString &name)
{
    XmlElementPtr plot = make(name);
    const auto put = [&plot, &name](const XmlElementPtr &e) { insertOrdered(*plot, e, name); };
    if (name == u"barChart" || name == u"bar3DChart") {
        put(valued(QStringLiteral("barDir"), kind.barDir.isEmpty() ? QStringLiteral("col") : kind.barDir));
        put(valued(QStringLiteral("grouping"), kind.grouping.isEmpty() ? QStringLiteral("clustered") : kind.grouping));
        put(flag(QStringLiteral("varyColors"), false));
    } else if (name == u"lineChart" || name == u"line3DChart" || name == u"areaChart" || name == u"area3DChart") {
        put(valued(QStringLiteral("grouping"), kind.grouping.isEmpty() ? QStringLiteral("standard") : kind.grouping));
        put(flag(QStringLiteral("varyColors"), false));
    } else if (name == u"scatterChart") {
        put(valued(QStringLiteral("scatterStyle"), kind.smooth ? QStringLiteral("smoothMarker") : QStringLiteral("lineMarker")));
        put(flag(QStringLiteral("varyColors"), false));
    } else if (name == u"radarChart") {
        put(valued(QStringLiteral("radarStyle"), kind.filled ? QStringLiteral("filled") : (kind.markers ? QStringLiteral("marker") : QStringLiteral("standard"))));
        put(flag(QStringLiteral("varyColors"), false));
    } else if (name == u"bubbleChart") {
        put(flag(QStringLiteral("varyColors"), false));
    } else if (name == u"ofPieChart") {
        put(valued(QStringLiteral("ofPieType"), kind.ofPieType.isEmpty() ? QStringLiteral("pie") : kind.ofPieType));
        put(flag(QStringLiteral("varyColors"), true));
    } else if (name == u"surfaceChart" || name == u"surface3DChart") {
        put(flag(QStringLiteral("wireframe"), kind.wireframe));
    } else if (name != u"stockChart") {
        put(flag(QStringLiteral("varyColors"), true)); // pie, 3-D pie, doughnut
    }
    if (name != u"stockChart" && name != u"surfaceChart" && name != u"surface3DChart") {
        put(dataLabelsOff());
    }
    if (name == u"barChart") {
        const bool clustered = kind.grouping == u"clustered" || kind.grouping.isEmpty();
        put(valued(QStringLiteral("gapWidth"), clustered ? 219 : 150));
        put(valued(QStringLiteral("overlap"), clustered ? -27 : 100));
    } else if (name == u"bar3DChart") {
        put(valued(QStringLiteral("gapWidth"), 150));
        put(valued(QStringLiteral("shape"), QStringLiteral("box")));
    } else if (name == u"lineChart") {
        put(flag(QStringLiteral("marker"), true));
    } else if (name == u"stockChart") {
        put(el(QStringLiteral("hiLowLines"), {shape({line(9525, solid(grey(75000, 25000)), false, true)})}));
        if (kind.open) {
            XmlElementPtr bars = make(QStringLiteral("upDownBars"));
            bars->appendElement(valued(QStringLiteral("gapWidth"), 150));
            bars->appendElement(el(QStringLiteral("upBars"), {shape({solid(scheme(QStringLiteral("lt1"))), line(9525, solid(grey(15000, 85000)), false)})}));
            bars->appendElement(el(QStringLiteral("downBars"), {shape({solid(grey(65000, 35000)), line(9525, solid(grey(65000, 35000)), false)})}));
            put(bars);
        }
    } else if (name == u"pieChart") {
        put(valued(QStringLiteral("firstSliceAng"), 0));
    } else if (name == u"doughnutChart") {
        put(valued(QStringLiteral("firstSliceAng"), 0));
        put(valued(QStringLiteral("holeSize"), 75));
    } else if (name == u"ofPieChart") {
        put(valued(QStringLiteral("gapWidth"), 100));
        put(valued(QStringLiteral("secondPieSize"), 75));
        put(el(QStringLiteral("serLines"), {shape({line(9525, solid(grey(35000, 65000)), false, true)})}));
    } else if (name == u"bubbleChart") {
        put(valued(QStringLiteral("bubbleScale"), 100));
        put(flag(QStringLiteral("showNegBubbles"), false));
    } else if (name == u"area3DChart" || name == u"line3DChart") {
        // gapDepth is optional; Excel writes none for these.
    } else if (name == u"surfaceChart" || name == u"surface3DChart") {
        XmlElementPtr bands = make(QStringLiteral("bandFmts"));
        put(bands);
    }
    return plot;
}

} // namespace QindaOffice::Chart::Build
