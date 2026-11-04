// SPDX-License-Identifier: GPL-3.0-or-later
// Chart edit operations, part 3b (chart_doc.h; M105, D-122): what Change Chart
// Type needs to turn a series of one plot kind into a series of another —
// its index, name, colour, per-point formats, data labels, trendlines and error
// bars kept where the new kind has them — and the validity tables of a kind.

#include "chart_doc_internal.h"

namespace QindaOffice::Chart {

using namespace Build;

namespace DocImpl {

bool pieLike(const ChartKind &kind)
{
    return kind.family == u"pie";
}

bool xyKind(const ChartKind &kind)
{
    return kind.element == u"scatterChart" || kind.element == u"bubbleChart";
}

// A Plot with the kind's options, for the validity tables of chart_doc.
Plot plotFor(const ChartKind &kind)
{
    Plot p;
    const QString &e = kind.element;
    p.element = e;
    p.threeD = kind.threeD;
    p.grouping = kind.grouping;
    p.barDir = kind.barDir;
    p.kind = e.startsWith(u"bar")       ? PlotKind::Bar
        : e.startsWith(u"line")         ? PlotKind::Line
        : e.startsWith(u"area")         ? PlotKind::Area
        : e.startsWith(u"doughnut")     ? PlotKind::Doughnut
        : e.startsWith(u"ofPie")        ? PlotKind::OfPie
        : e.startsWith(u"pie")          ? PlotKind::Pie
        : e.startsWith(u"scatter")      ? PlotKind::Scatter
        : e.startsWith(u"bubble")       ? PlotKind::Bubble
        : e.startsWith(u"radar")        ? PlotKind::Radar
        : e.startsWith(u"stock")        ? PlotKind::Stock
                                        : PlotKind::Surface;
    return p;
}

// The first colour of a series' spPr: its fill, a gradient's first stop, or its line.
XmlElementPtr colourOf(const XmlElement *spPr)
{
    if (spPr == nullptr) {
        return nullptr;
    }
    const XmlElement *fill = spPr->child(nsA(), u"solidFill");
    if (fill == nullptr) {
        const XmlElement *grad = spPr->child(nsA(), u"gradFill");
        const XmlElement *stops = grad != nullptr ? grad->child(nsA(), u"gsLst") : nullptr;
        fill = stops != nullptr ? stops->child(nsA(), u"gs") : nullptr;
    }
    if (fill == nullptr) {
        const XmlElement *ln = spPr->child(nsA(), u"ln");
        fill = ln != nullptr ? ln->child(nsA(), u"solidFill") : nullptr;
    }
    const QList<const XmlElement *> kids = fill != nullptr ? fill->elements() : QList<const XmlElement *>();
    return kids.isEmpty() ? nullptr : kids.first()->clone();
}

namespace {

XmlElementPtr numLiteralOnes(int count)
{
    XmlElementPtr lit = make(QStringLiteral("numLit"));
    lit->appendElement(make(QStringLiteral("formatCode"))).appendText(QStringLiteral("General"));
    lit->appendElement(valued(QStringLiteral("ptCount"), count));
    for (int i = 0; i < count; ++i) {
        XmlElementPtr pt = make(QStringLiteral("pt"));
        pt->setAttribute(QString(), QStringLiteral("idx"), QString::number(i));
        pt->appendElement(make(QStringLiteral("v"))).appendText(QStringLiteral("1"));
        lit->appendElement(pt);
    }
    return lit;
}

int pointCountOf(const XmlElement &ser)
{
    for (const char16_t *name : {u"val", u"yVal", u"cat", u"xVal"}) {
        if (const XmlElement *holder = ser.child(nsC(), name)) {
            if (const XmlElement *count = holder->descendant(nsC(), u"ptCount")) {
                return int(numVal(count, 0));
            }
        }
    }
    return 0;
}

} // namespace

XmlElementPtr convertSeries(const XmlElement &src, const ChartKind &kind, const QString &plotName)
{
    XmlElementPtr out = make(QStringLiteral("ser"));
    const auto put = [&out, &plotName](const XmlElementPtr &e) { insertOrdered(*out, e, plotName); };
    for (const char16_t *name : {u"idx", u"order", u"tx"}) {
        if (const XmlElement *child = src.child(nsC(), name)) {
            put(child->clone());
        }
    }
    const int index = int(numVal(src.child(nsC(), u"idx"), 0));
    XmlElementPtr colour = colourOf(src.child(nsC(), u"spPr"));
    if (!colour) {
        colour = accent(index);
    }
    const bool lineKind = plotName == u"lineChart" || plotName == u"line3DChart" || (plotName == u"radarChart" && !kind.filled);
    if (lineKind) {
        put(shape({line(28575, solid(colour), true, true)}));
    } else if (plotName == u"scatterChart") {
        put(kind.lines ? shape({line(19050, solid(colour), true, true)}) : shape({line(25400, aEl(QStringLiteral("noFill")), true, true)}));
    } else if (plotName == u"stockChart") {
        put(shape({line(19050, aEl(QStringLiteral("noFill")), true, true)}));
    } else if (plotName.startsWith(u"pie") || plotName == u"ofPieChart" || plotName == u"doughnutChart") {
        put(shape({solid(colour), line(19050, solid(scheme(QStringLiteral("lt1"))), false)}));
    } else if (plotName == u"bubbleChart") {
        XmlElementPtr tint = colour->clone();
        tint->removeChildren(nsA(), u"alpha");
        tint->appendElement(aVal(QStringLiteral("alpha"), 75000));
        put(shape({solid(tint), line(9525, solid(colour->clone()), false)}));
    } else if (plotName.startsWith(u"surface")) {
        // no own format
    } else {
        put(shape({solid(colour), noLine()}));
    }
    // Markers and smoothing, where the new kind has them.
    const bool markers = plotName == u"lineChart" || plotName == u"scatterChart" || (plotName == u"radarChart" && !kind.filled)
        || plotName == u"stockChart";
    if (markers) {
        XmlElementPtr m = make(QStringLiteral("marker"));
        const bool shown = kind.markers && plotName != u"stockChart";
        m->appendElement(valued(QStringLiteral("symbol"), shown ? QStringLiteral("circle") : QStringLiteral("none")));
        if (shown) {
            m->appendElement(valued(QStringLiteral("size"), 5));
            m->appendElement(shape({solid(colour->clone()), line(9525, solid(colour->clone()), false)}));
        }
        put(m);
    }
    if (plotName == u"lineChart" || plotName == u"scatterChart" || plotName == u"stockChart") {
        put(valued(QStringLiteral("smooth"), kind.smooth ? QStringLiteral("1") : QStringLiteral("0")));
    }
    if (plotName == u"barChart" || plotName == u"bar3DChart" || plotName == u"bubbleChart") {
        put(valued(QStringLiteral("invertIfNegative"), QStringLiteral("0")));
    }
    if (plotName == u"bubbleChart") {
        put(valued(QStringLiteral("bubble3D"), kind.threeD ? QStringLiteral("1") : QStringLiteral("0")));
    }
    if (kind.exploded && pieLike(kind)) {
        put(valued(QStringLiteral("explosion"), 25));
    }
    // Per-point formats, labels, trendlines and error bars come along.
    const Plot target = plotFor(kind);
    const bool surface = plotName.startsWith(u"surface");
    if (!surface) {
        for (const XmlElement *point : src.elements(nsC(), u"dPt")) {
            XmlElementPtr copy = point->clone();
            if (!markers) {
                removeChildren(*copy, u"marker");
            }
            put(copy);
        }
        if (const XmlElement *labels = src.child(nsC(), u"dLbls")) {
            XmlElementPtr copy = labels->clone();
            const QStringList allowed = labelPositions(target);
            const auto strip = [&allowed](XmlElement &e) {
                if (const XmlElement *pos = e.child(nsC(), u"dLblPos")) {
                    if (!allowed.contains(val(pos))) {
                        e.removeChildren(nsC(), u"dLblPos");
                    }
                }
            };
            strip(*copy);
            for (XmlChild &c : copy->children) {
                if (c.element && c.element->is(nsC(), u"dLbl")) {
                    strip(*c.element);
                }
            }
            put(copy);
        }
        if (trendlineAllowed(target)) {
            for (const XmlElement *t : src.elements(nsC(), u"trendline")) {
                put(t->clone());
            }
        }
        if (errorBarsAllowed(target)) {
            for (const XmlElement *bars : src.elements(nsC(), u"errBars")) {
                put(bars->clone());
            }
        }
    }
    // The data.
    const bool xy = xyKind(kind);
    const XmlElement *cat = src.child(nsC(), u"cat");
    const XmlElement *xVal = src.child(nsC(), u"xVal");
    const XmlElement *val1 = src.child(nsC(), u"val");
    const XmlElement *yVal = src.child(nsC(), u"yVal");
    const auto copyAs = [&put](const XmlElement *from, const QString &as) {
        if (from == nullptr) {
            return;
        }
        XmlElementPtr e = from->clone();
        e->name = as;
        put(e);
    };
    if (xy) {
        copyAs(xVal != nullptr ? xVal : cat, QStringLiteral("xVal"));
        copyAs(yVal != nullptr ? yVal : val1, QStringLiteral("yVal"));
        if (plotName == u"bubbleChart") {
            if (const XmlElement *old = src.child(nsC(), u"bubbleSize")) {
                put(old->clone());
            } else {
                XmlElementPtr fresh = make(QStringLiteral("bubbleSize"));
                fresh->appendElement(numLiteralOnes(pointCountOf(src)));
                put(fresh);
            }
        }
    } else {
        copyAs(cat != nullptr ? cat : xVal, QStringLiteral("cat"));
        copyAs(val1 != nullptr ? val1 : yVal, QStringLiteral("val"));
    }
    return out;
}

} // namespace DocImpl

} // namespace QindaOffice::Chart
