// SPDX-License-Identifier: GPL-3.0-or-later
// A chart made here (chart_new.h; M105, D-122): the part Excel 2016 writes
// for each kind of the catalogue, from the series the caller names.

#include "chart_ex.h"
#include "chart_new.h"

#include "chart_build.h"
#include "chart_xml.h"

#include <QLocale>

#include <cmath>

namespace QindaOffice::Chart {

using namespace Xml;
using namespace Build;

namespace {

// Axis ids: Excel's are random 9-digit numbers; these are stable ones.
constexpr int kCatId = 509001001;
constexpr int kValId = 509001002;
constexpr int kSerId = 509001003;
constexpr int kCat2Id = 509001004;
constexpr int kVal2Id = 509001005;

struct Builder {
    const NewChart &spec;
    const ChartKind &kind;
    XmlElementPtr plotArea = make(QStringLiteral("plotArea"));
    int serial = 0;

    // ---- one series ----
    XmlElementPtr series(const QString &plot, int index, const NewSeries &s) const
    {
        XmlElementPtr ser = make(QStringLiteral("ser"));
        const auto put = [&ser, &plot](const XmlElementPtr &e) { insertOrdered(*ser, e, plot); };
        put(valued(QStringLiteral("idx"), index));
        put(valued(QStringLiteral("order"), index));
        XmlElementPtr tx = make(QStringLiteral("tx"));
        if (!s.nameFormula.isEmpty()) {
            tx->appendElement(strRef(s.nameFormula, {s.name}));
        } else {
            tx->appendElement(make(QStringLiteral("v"))).appendText(Ooxml::xmlSafeText(s.name));
        }
        put(tx);
        const bool xy = plot == u"scatterChart" || plot == u"bubbleChart";
        const QString family = plot;
        if (family == u"barChart" || family == u"bar3DChart") {
            put(shape({solid(accent(index)), noLine()}));
            put(valued(QStringLiteral("invertIfNegative"), QStringLiteral("0")));
        } else if (family == u"lineChart" || family == u"line3DChart") {
            put(shape({line(28575, solid(accent(index)), true, true)}));
            if (family == u"lineChart") {
                put(kind.markers ? marker(QStringLiteral("circle"), 5, index) : marker(QStringLiteral("none"), 0, index));
                put(valued(QStringLiteral("smooth"), QStringLiteral("0")));
            }
        } else if (family == u"areaChart" || family == u"area3DChart") {
            put(shape({solid(accent(index)), noLine()}));
        } else if (family == u"scatterChart") {
            if (kind.lines) {
                put(shape({line(19050, solid(accent(index)), true, true)}));
            } else {
                put(shape({line(25400, aEl(QStringLiteral("noFill")), true, true)}));
            }
            put(kind.markers ? marker(QStringLiteral("circle"), 5, index) : marker(QStringLiteral("none"), 0, index));
            put(valued(QStringLiteral("smooth"), kind.smooth ? QStringLiteral("1") : QStringLiteral("0")));
        } else if (family == u"bubbleChart") {
            put(shape({solid(scheme(QStringLiteral("accent%1").arg(index % 6 + 1), {{"alpha", 75000}})), line(9525, solid(accent(index)), false)}));
            put(valued(QStringLiteral("invertIfNegative"), QStringLiteral("0")));
            put(valued(QStringLiteral("bubble3D"), kind.threeD ? QStringLiteral("1") : QStringLiteral("0")));
        } else if (family == u"radarChart") {
            if (kind.filled) {
                put(shape({solid(accent(index)), noLine()}));
            } else {
                put(shape({line(28575, solid(accent(index)), true, true)}));
                put(kind.markers ? marker(QStringLiteral("circle"), 5, index) : marker(QStringLiteral("none"), 0, index));
            }
        } else if (family == u"stockChart") {
            put(shape({aEl(QStringLiteral("ln"), {makeA(QStringLiteral("noFill"))})}));
            const bool last = index == spec.series.size() - 1;
            put(last ? marker(QStringLiteral("dash"), 5, 1) : marker(QStringLiteral("none"), 0, index));
            put(valued(QStringLiteral("smooth"), QStringLiteral("0")));
        } else if (family == u"pieChart" || family == u"pie3DChart" || family == u"doughnutChart" || family == u"ofPieChart") {
            if (kind.exploded) {
                put(valued(QStringLiteral("explosion"), 25));
            }
            const int points = int(qMax(s.values.size(), s.categories.size()));
            for (int i = 0; i < points; ++i) {
                XmlElementPtr dPt = make(QStringLiteral("dPt"));
                dPt->appendElement(valued(QStringLiteral("idx"), i));
                dPt->appendElement(valued(QStringLiteral("bubble3D"), QStringLiteral("0")));
                dPt->appendElement(shape({solid(accent(i)), line(19050, solid(scheme(QStringLiteral("lt1"))), false)}));
                insertOrdered(*ser, dPt, plot);
            }
        } else if (family == u"surfaceChart" || family == u"surface3DChart") {
            // A surface's series carry no format of their own.
        }
        // The data.
        if (xy) {
            XmlElementPtr x = make(QStringLiteral("xVal"));
            if (!s.xFormula.isEmpty()) {
                x->appendElement(numRef(s.xFormula, s.xValues, s.categoryFormat));
            }
            XmlElementPtr y = make(QStringLiteral("yVal"));
            y->appendElement(numRef(s.valueFormula, s.values, s.valueFormat));
            put(x);
            put(y);
            if (family == u"bubbleChart") {
                XmlElementPtr size = make(QStringLiteral("bubbleSize"));
                size->appendElement(numRef(s.sizeFormula, s.sizes, QString()));
                put(size);
            }
        } else {
            XmlElementPtr cat = make(QStringLiteral("cat"));
            if (!s.categoryFormula.isEmpty()) {
                cat->appendElement(s.categoriesNumeric ? numRef(s.categoryFormula, [&] {
                    QList<double> n;
                    for (const QString &t : s.categories) {
                        bool ok = false;
                        const double v = t.toDouble(&ok);
                        n.append(ok ? v : std::nan(""));
                    }
                    return n;
                }(), s.categoryFormat)
                                                       : strRef(s.categoryFormula, s.categories));
                put(cat);
            }
            XmlElementPtr val = make(QStringLiteral("val"));
            val->appendElement(numRef(s.valueFormula, s.values, s.valueFormat));
            put(val);
        }
        return ser;
    }

};

XmlElementPtr plotElement(const Builder &b, const QString &name, int firstSeries, int count, const QList<int> &axisIds)
{
    XmlElementPtr plot = plotShell(b.kind, name);
    for (int i = 0; i < count; ++i) {
        insertOrdered(*plot, b.series(name, firstSeries + i, b.spec.series.at(firstSeries + i)), name);
    }
    for (const int id : axisIds) {
        insertOrdered(*plot, valued(QStringLiteral("axId"), id), name);
    }
    return plot;
}

} // namespace

QString defaultLegendPosition(const ChartKind &kind)
{
    return kind.family == u"pie" ? QStringLiteral("r") : QStringLiteral("b");
}

XmlElementPtr newChartSpace(const NewChart &spec)
{
    const ChartKind *kindPtr = kindById(spec.kindId);
    if (kindPtr == nullptr || spec.series.isEmpty()) {
        return nullptr;
    }
    const ChartKind &kind = *kindPtr;
    if (kind.extended) return Ex::create(spec);
    Builder b{spec, kind};
    XmlElementPtr root = make(QStringLiteral("chartSpace"));
    root->appendElement(flag(QStringLiteral("date1904"), spec.date1904));
    XmlElementPtr lang = valued(QStringLiteral("lang"), QStringLiteral("en-US"));
    root->appendElement(lang);
    root->appendElement(flag(QStringLiteral("roundedCorners"), false));
    root->appendElement(valued(QStringLiteral("style"), 2));
    XmlElementPtr chart = make(QStringLiteral("chart"));
    root->appendElement(chart);
    if (!spec.title.isEmpty()) {
        XmlElementPtr title = make(QStringLiteral("title"));
        XmlElementPtr rich = make(QStringLiteral("rich"));
        rich->appendElement(aEl(QStringLiteral("bodyPr")));
        rich->appendElement(aEl(QStringLiteral("lstStyle")));
        XmlElementPtr run = aEl(QStringLiteral("r"));
        XmlElementPtr rPr = makeA(QStringLiteral("rPr"));
        rPr->setAttribute(QString(), QStringLiteral("lang"), QStringLiteral("en-US"));
        run->appendElement(rPr);
        run->appendElement(makeA(QStringLiteral("t"))).appendText(Ooxml::xmlSafeText(spec.title));
        rich->appendElement(aEl(QStringLiteral("p"), {run}));
        insertOrdered(*title, el(QStringLiteral("tx"), {rich}));
        insertOrdered(*title, flag(QStringLiteral("overlay"), false));
        insertOrdered(*title, shape({aEl(QStringLiteral("noFill")), noLine()}));
        insertOrdered(*title, textProps(1400));
        chart->appendElement(title);
    }
    chart->appendElement(flag(QStringLiteral("autoTitleDeleted"), spec.title.isEmpty()));
    if (kind.threeD || kind.contour || kind.element == u"surface3DChart") {
        XmlElementPtr view = make(QStringLiteral("view3D"));
        view->appendElement(valued(QStringLiteral("rotX"), kind.contour ? 90 : (kind.family == u"pie" ? 30 : 15)));
        view->appendElement(valued(QStringLiteral("rotY"), kind.contour || kind.family == u"pie" ? 0 : 20));
        view->appendElement(flag(QStringLiteral("rAngAx"), kind.family == u"column" || kind.family == u"bar"));
        if (!(kind.family == u"column" || kind.family == u"bar")) {
            view->appendElement(valued(QStringLiteral("perspective"), kind.contour ? 0 : 30));
        }
        chart->appendElement(view);
        if (kind.family != u"pie") {
            for (const char *wall : {"floor", "sideWall", "backWall"}) {
                chart->appendElement(el(QLatin1String(wall), {valued(QStringLiteral("thickness"), 0), shape({aEl(QStringLiteral("noFill")), noLine()})}));
            }
        }
    }
    XmlElementPtr plotArea = b.plotArea;
    chart->appendElement(plotArea);
    plotArea->appendElement(el(QStringLiteral("layout")));
    const int n = int(spec.series.size());
    const bool serAxis = kind.element == u"surfaceChart" || kind.element == u"surface3DChart"
        || (kind.element == u"bar3DChart" && kind.grouping == u"standard") || kind.element == u"line3DChart"
        || (kind.element == u"area3DChart" && kind.grouping == u"standard");
    if (kind.family == u"pie") {
        plotArea->appendElement(plotElement(b, kind.element, 0, n, {}));
    } else if (kind.family == u"scatter" || kind.family == u"bubble") {
        plotArea->appendElement(plotElement(b, kind.element, 0, n, {kCatId, kValId}));
        plotArea->appendElement(axisElement(QStringLiteral("valAx"), kCatId, kValId, QStringLiteral("b"), true, false, false, false, true));
        plotArea->appendElement(axisElement(QStringLiteral("valAx"), kValId, kCatId, QStringLiteral("l"), true, true, false, false, true));
    } else if (kind.family == u"stock" && kind.volume) {
        // The volume series is a column plot on the primary axes, the price
        // series a stock plot on the secondary ones.
        plotArea->appendElement(plotElement(b, QStringLiteral("barChart"), 0, 1, {kCatId, kValId}));
        plotArea->appendElement(plotElement(b, QStringLiteral("stockChart"), 1, n - 1, {kCat2Id, kVal2Id}));
        plotArea->appendElement(axisElement(QStringLiteral("catAx"), kCatId, kValId, QStringLiteral("b"), false, false));
        plotArea->appendElement(axisElement(QStringLiteral("valAx"), kValId, kCatId, QStringLiteral("l"), true, true));
        plotArea->appendElement(axisElement(QStringLiteral("valAx"), kVal2Id, kCat2Id, QStringLiteral("r"), true, false, false, true));
        plotArea->appendElement(axisElement(QStringLiteral("catAx"), kCat2Id, kVal2Id, QStringLiteral("b"), false, false, true));
    } else {
        QList<int> ids{kCatId, kValId};
        if (serAxis) {
            ids.append(kSerId);
        }
        plotArea->appendElement(plotElement(b, kind.element, 0, n, ids));
        const bool areaLike = kind.family == u"area";
        plotArea->appendElement(axisElement(QStringLiteral("catAx"), kCatId, kValId, kind.barDir == u"bar" ? QStringLiteral("l") : QStringLiteral("b"), false, false));
        plotArea->appendElement(axisElement(QStringLiteral("valAx"), kValId, kCatId, kind.barDir == u"bar" ? QStringLiteral("b") : QStringLiteral("l"), true, true,
                                       false, false, areaLike));
        if (serAxis) {
            XmlElementPtr ser = axisElement(QStringLiteral("serAx"), kSerId, kValId, QStringLiteral("b"), false, false);
            plotArea->appendElement(ser);
        }
    }
    plotArea->appendElement(shape({aEl(QStringLiteral("noFill")), noLine()}));
    const QString legend = spec.legendPosition;
    if (!legend.isEmpty()) {
        XmlElementPtr l = make(QStringLiteral("legend"));
        insertOrdered(*l, valued(QStringLiteral("legendPos"), legend));
        insertOrdered(*l, flag(QStringLiteral("overlay"), false));
        insertOrdered(*l, shape({aEl(QStringLiteral("noFill")), noLine()}));
        insertOrdered(*l, textProps(900));
        chart->appendElement(l);
    }
    chart->appendElement(flag(QStringLiteral("plotVisOnly"), true));
    chart->appendElement(valued(QStringLiteral("dispBlanksAs"), QStringLiteral("gap")));
    // The chart area, Excel 2013+'s flat look.
    insertOrdered(*root, shape({solid(scheme(QStringLiteral("bg1"))), line(9525, solid(grey(15000, 85000)), false, true)}));
    XmlElementPtr tx = make(QStringLiteral("txPr"));
    tx->appendElement(aEl(QStringLiteral("bodyPr")));
    tx->appendElement(aEl(QStringLiteral("lstStyle")));
    tx->appendElement(aEl(QStringLiteral("p"), {aEl(QStringLiteral("pPr"), {aEl(QStringLiteral("defRPr"))}), aEl(QStringLiteral("endParaRPr"))}));
    insertOrdered(*root, tx);
    XmlElementPtr print = make(QStringLiteral("printSettings"));
    print->appendElement(el(QStringLiteral("headerFooter")));
    XmlElementPtr margins = make(QStringLiteral("pageMargins"));
    static const char *const kMargins[][2] = {{"b", "0.75"}, {"l", "0.7"}, {"r", "0.7"}, {"t", "0.75"}, {"header", "0.3"}, {"footer", "0.3"}};
    for (const auto &entry : kMargins) {
        margins->setAttribute(QString(), QLatin1String(entry[0]), QLatin1String(entry[1]));
    }
    print->appendElement(margins);
    print->appendElement(el(QStringLiteral("pageSetup")));
    insertOrdered(*root, print);
    return root;
}

} // namespace QindaOffice::Chart
