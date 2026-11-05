// SPDX-License-Identifier: GPL-3.0-or-later
// Chart edit operations, part 2 (chart_doc.h; M105, D-122): data labels,
// the data table, error bars, trendlines, up/down bars and the lines of a
// plot, and the formatting of series, points and plots.

#include "chart_doc_internal.h"
#include "chart_ex.h"

namespace QindaOffice::Chart {

using namespace DocImpl;
using namespace Build;

bool Doc::setDataLabels(int series, const std::optional<DataLabelOptions> &options)
{
    if (Ex::isChart(*m_root)) {
        const int count = int(model().series.size()); if (series < -1 || series >= count) return false;
        const QStringList positions{QStringLiteral("bestFit"), QStringLiteral("b"), QStringLiteral("ctr"), QStringLiteral("inBase"), QStringLiteral("inEnd"), QStringLiteral("l"), QStringLiteral("outEnd"), QStringLiteral("r"), QStringLiteral("t")};
        if (options && (options->percent || options->bubbleSize || options->legendKey || options->leaderLines
            || (!options->position.isEmpty() && !positions.contains(options->position)))) return false;
        for (int i = 0; i < count; ++i) {
            if (series >= 0 && series != i) continue;
            auto *s = Ex::series(*m_root, i); if (!s) continue;
            auto labels = s->child(Ex::ns(), u"dataLabels") ? s->child(Ex::ns(), u"dataLabels")->clone() : Ex::element(QStringLiteral("dataLabels"));
            if (options) {
                if (!options->position.isEmpty()) labels->setAttribute({}, QStringLiteral("pos"), options->position); else labels->removeAttribute({}, u"pos");
                if (!options->numberFormat.isEmpty()) {
                    const auto *old = labels->child(Ex::ns(), u"numFmt");
                    auto fmt = old ? old->clone() : Ex::element(QStringLiteral("numFmt"));
                    if (!old || old->attr(u"formatCode") != options->numberFormat) fmt->setAttribute({}, QStringLiteral("sourceLinked"), QStringLiteral("0"));
                    fmt->setAttribute({}, QStringLiteral("formatCode"), options->numberFormat); Ex::put(*labels, QStringLiteral("numFmt"), fmt);
                } else Ex::put(*labels, QStringLiteral("numFmt"), nullptr);
                auto separator = Ex::element(QStringLiteral("separator")); separator->appendText(options->separator);
                Ex::put(*labels, QStringLiteral("separator"), options->separator.isEmpty() ? nullptr : separator);
            }
            const auto visibility = [&] {
                auto visible = Ex::element(QStringLiteral("visibility"));
                visible->setAttribute({}, QStringLiteral("value"), options && options->value ? QStringLiteral("1") : QStringLiteral("0"));
                visible->setAttribute({}, QStringLiteral("categoryName"), options && options->category ? QStringLiteral("1") : QStringLiteral("0"));
                visible->setAttribute({}, QStringLiteral("seriesName"), options && options->series ? QStringLiteral("1") : QStringLiteral("0"));
                return visible;
            };
            Ex::put(*labels, QStringLiteral("visibility"), visibility());
            // A series-level label command changes what all its labels show,
            // but keeps point shapes/text/number formats and explicit hides.
            for (auto &child : labels->children) if (child.element && child.element->is(Ex::ns(), u"dataLabel"))
                Ex::put(*child.element, QStringLiteral("visibility"), visibility());
            Ex::put(*s, QStringLiteral("dataLabels"), labels);
        }
        return true;
    }
    const Model m = model();
    const QList<XmlElement *> targets = targetSeries(*m_root, m, series);
    if (targets.isEmpty()) {
        return false;
    }
    bool any = false;
    for (XmlElement *ser : targets) {
        XmlElement *plotEl = plotOfSeries(*m_root, ser);
        if (plotEl == nullptr) {
            continue;
        }
        removeChildren(*ser, u"dLbls");
        any = true;
        if (!options) {
            continue;
        }
        // The plot this series belongs to decides which positions are valid.
        Plot plot;
        const QList<XmlElement *> plots = plotsOf(*plotAreaEl(*m_root));
        const int plotIndex = int(plots.indexOf(plotEl));
        if (plotIndex >= 0 && plotIndex < m.plots.size()) {
            plot = m.plots.at(plotIndex);
        }
        XmlElementPtr labels = make(QStringLiteral("dLbls"));
        if (!options->numberFormat.isEmpty()) {
            XmlElementPtr fmt = make(QStringLiteral("numFmt"));
            fmt->setAttribute(QString(), QStringLiteral("formatCode"), options->numberFormat);
            fmt->setAttribute(QString(), QStringLiteral("sourceLinked"), QStringLiteral("0"));
            insertOrdered(*labels, fmt);
        }
        insertOrdered(*labels, shape({aEl(QStringLiteral("noFill")), noLine()}));
        insertOrdered(*labels, textProps(900));
        const QStringList allowed = labelPositions(plot);
        QString position = options->position;
        if (!allowed.contains(position)) {
            position.clear();
        }
        if (!position.isEmpty()) {
            insertOrdered(*labels, valued(QStringLiteral("dLblPos"), position));
        }
        insertOrdered(*labels, flag(QStringLiteral("showLegendKey"), options->legendKey));
        insertOrdered(*labels, flag(QStringLiteral("showVal"), options->value));
        insertOrdered(*labels, flag(QStringLiteral("showCatName"), options->category));
        insertOrdered(*labels, flag(QStringLiteral("showSerName"), options->series));
        insertOrdered(*labels, flag(QStringLiteral("showPercent"), options->percent && (plot.kind == PlotKind::Pie || plot.kind == PlotKind::Doughnut || plot.kind == PlotKind::OfPie)));
        insertOrdered(*labels, flag(QStringLiteral("showBubbleSize"), options->bubbleSize && plot.kind == PlotKind::Bubble));
        if (!options->separator.isEmpty()) {
            XmlElementPtr sep = make(QStringLiteral("separator"));
            sep->appendText(options->separator);
            insertOrdered(*labels, sep);
        }
        if (options->leaderLines && (plot.kind == PlotKind::Pie || plot.kind == PlotKind::OfPie || plot.kind == PlotKind::Doughnut)) {
            insertOrdered(*labels, flag(QStringLiteral("showLeaderLines"), true));
        }
        insertOrdered(*ser, labels, plotEl->name);
    }
    return any;
}

bool Doc::setDataTable(bool on, bool legendKeys)
{
    XmlElement *area = plotAreaEl(*m_root);
    if (area == nullptr) {
        return false;
    }
    removeChildren(*area, u"dTable");
    if (!on) {
        return true;
    }
    const Model m = model();
    if (m.plots.isEmpty() || !m.plots.first().hasAxes() || m.plots.first().kind == PlotKind::Radar || m.plots.first().kind == PlotKind::Surface
        || m.plots.first().kind == PlotKind::Scatter || m.plots.first().kind == PlotKind::Bubble) {
        return false;
    }
    XmlElementPtr table = make(QStringLiteral("dTable"));
    insertOrdered(*table, flag(QStringLiteral("showHorzBorder"), true));
    insertOrdered(*table, flag(QStringLiteral("showVertBorder"), true));
    insertOrdered(*table, flag(QStringLiteral("showOutline"), true));
    insertOrdered(*table, flag(QStringLiteral("showKeys"), legendKeys));
    insertOrdered(*table, shape({aEl(QStringLiteral("noFill")), line(9525, solid(grey(15000, 85000)), false, true)}));
    insertOrdered(*table, textProps(900));
    insertOrdered(*area, table);
    return true;
}

bool Doc::setErrorBars(int series, const std::optional<ErrorBarOptions> &options)
{
    const Model m = model();
    const QList<XmlElement *> targets = targetSeries(*m_root, m, series);
    bool any = false;
    for (XmlElement *ser : targets) {
        XmlElement *plotEl = plotOfSeries(*m_root, ser);
        const QList<XmlElement *> plots = plotsOf(*plotAreaEl(*m_root));
        const int plotIndex = plotEl != nullptr ? int(plots.indexOf(plotEl)) : -1;
        if (plotIndex < 0 || plotIndex >= m.plots.size() || !errorBarsAllowed(m.plots.at(plotIndex))) {
            continue;
        }
        any = true;
        removeChildren(*ser, u"errBars");
        if (!options) {
            continue;
        }
        const Plot &plot = m.plots.at(plotIndex);
        const bool xy = plot.kind == PlotKind::Scatter || plot.kind == PlotKind::Bubble;
        // A scatter chart takes an x and a y bar set; others only y.
        QStringList directions;
        if (xy && options->direction.isEmpty()) {
            directions = {QStringLiteral("y")};
        } else if (xy) {
            directions = {options->direction};
        } else {
            directions = {QStringLiteral("y")};
        }
        for (const QString &direction : directions) {
            XmlElementPtr bars = make(QStringLiteral("errBars"));
            insertOrdered(*bars, valued(QStringLiteral("errDir"), direction));
            insertOrdered(*bars, valued(QStringLiteral("errBarType"), options->barType));
            insertOrdered(*bars, valued(QStringLiteral("errValType"), options->valueType));
            insertOrdered(*bars, flag(QStringLiteral("noEndCap"), options->noEndCap));
            if (options->valueType == u"cust") {
                const auto custom = [&](const QString &name, const QString &formula) {
                    XmlElementPtr holder = make(name);
                    XmlElementPtr ref = make(QStringLiteral("numRef"));
                    ref->appendElement(make(QStringLiteral("f"))).appendText(formula.isEmpty() ? QStringLiteral("0") : formula);
                    holder->appendElement(ref);
                    insertOrdered(*bars, holder);
                };
                if (options->barType != u"minus") {
                    custom(QStringLiteral("plus"), options->plusFormula);
                }
                if (options->barType != u"plus") {
                    custom(QStringLiteral("minus"), options->minusFormula);
                }
            } else if (options->valueType != u"stdErr") {
                insertOrdered(*bars, numberOf(QStringLiteral("val"), options->value));
            }
            insertOrdered(*bars, shape({line(9525, solid(grey(65000, 35000)), false, true)}));
            insertOrdered(*ser, bars, plotEl->name);
        }
    }
    return any;
}

bool Doc::setTrendline(int series, const std::optional<Trendline> &line)
{
    const Model m = model();
    XmlElement *plotEl = nullptr;
    XmlElement *ser = seriesAt(*m_root, m, series, &plotEl);
    if (ser == nullptr || plotEl == nullptr) {
        return false;
    }
    const QList<XmlElement *> plots = plotsOf(*plotAreaEl(*m_root));
    const int plotIndex = int(plots.indexOf(plotEl));
    if (plotIndex < 0 || !trendlineAllowed(m.plots.at(plotIndex))) {
        return false;
    }
    removeChildren(*ser, u"trendline");
    return !line || addTrendline(series, *line);
}

bool Doc::addTrendline(int series, const Trendline &line)
{
    static const QStringList types{QStringLiteral("linear"), QStringLiteral("exp"), QStringLiteral("log"), QStringLiteral("poly"),
                                   QStringLiteral("power"), QStringLiteral("movingAvg")};
    const Model m = model();
    XmlElement *plotEl = nullptr;
    XmlElement *ser = seriesAt(*m_root, m, series, &plotEl);
    if (ser == nullptr || plotEl == nullptr || !types.contains(line.type)) {
        return false;
    }
    const QList<XmlElement *> plots = plotsOf(*plotAreaEl(*m_root));
    const int plotIndex = int(plots.indexOf(plotEl));
    if (plotIndex < 0 || !trendlineAllowed(m.plots.at(plotIndex))) {
        return false;
    }
    XmlElementPtr t = make(QStringLiteral("trendline"));
    if (!line.name.isEmpty()) {
        XmlElementPtr name = make(QStringLiteral("name"));
        name->appendText(line.name);
        insertOrdered(*t, name);
    }
    const int accentIndex = m.series.value(series).index;
    insertOrdered(*t, shape({[&] {
        XmlElementPtr ln = Build::line(19050, solid(accent(accentIndex)), false, true);
        XmlElementPtr dash = aEl(QStringLiteral("prstDash"));
        dash->setAttribute(QString(), QStringLiteral("val"), QStringLiteral("sysDot"));
        ln->appendElement(dash);
        return ln;
    }()}));
    insertOrdered(*t, valued(QStringLiteral("trendlineType"), line.type));
    if (line.type == u"poly") {
        insertOrdered(*t, valued(QStringLiteral("order"), qBound(2, line.order, 6)));
    }
    if (line.type == u"movingAvg") {
        insertOrdered(*t, valued(QStringLiteral("period"), qMax(2, line.period)));
    } else {
        if (line.forward != 0) {
            insertOrdered(*t, numberOf(QStringLiteral("forward"), line.forward));
        }
        if (line.backward != 0) {
            insertOrdered(*t, numberOf(QStringLiteral("backward"), line.backward));
        }
        if (line.intercept && (line.type == u"linear" || line.type == u"exp" || line.type == u"poly")) {
            insertOrdered(*t, numberOf(QStringLiteral("intercept"), *line.intercept));
        }
        insertOrdered(*t, flag(QStringLiteral("dispRSqr"), line.displayRSquared));
        insertOrdered(*t, flag(QStringLiteral("dispEq"), line.displayEquation));
        if (line.displayRSquared || line.displayEquation) {
            XmlElementPtr label = make(QStringLiteral("trendlineLbl"));
            XmlElementPtr fmt = make(QStringLiteral("numFmt"));
            fmt->setAttribute(QString(), QStringLiteral("formatCode"), QStringLiteral("General"));
            fmt->setAttribute(QString(), QStringLiteral("sourceLinked"), QStringLiteral("0"));
            insertOrdered(*label, el(QStringLiteral("layout")));
            insertOrdered(*label, fmt);
            insertOrdered(*t, label);
        }
    }
    insertOrdered(*ser, t, plotEl->name);
    return true;
}

namespace {

// Up/down bars, high-low and drop lines live in line, stock and (drop lines)
// area plots.
bool lineLikePlot(const XmlElement &plot, bool wantsBars)
{
    return plot.name == u"lineChart" || plot.name == u"stockChart" || (!wantsBars && plot.name == u"areaChart");
}

bool toggle(XmlElement &root, const QString &name, bool on, bool barsOnly, bool seriesLines = false)
{
    XmlElement *area = plotAreaOf(root);
    if (area == nullptr) {
        return false;
    }
    bool any = false;
    for (XmlElement *plot : plotsOf(*area)) {
        const bool fits = seriesLines ? (plot->name == u"barChart" || plot->name == u"ofPieChart") : lineLikePlot(*plot, barsOnly);
        if (!fits || (name == u"hiLowLines" && plot->name == u"areaChart")) {
            continue;
        }
        any = true;
        removeChildren(*plot, name);
        if (!on) {
            continue;
        }
        XmlElementPtr e = make(name);
        if (name == u"upDownBars") {
            e->appendElement(valued(QStringLiteral("gapWidth"), 150));
            e->appendElement(el(QStringLiteral("upBars"), {shape({solid(scheme(QStringLiteral("lt1"))), line(9525, solid(grey(15000, 85000)), false)})}));
            e->appendElement(el(QStringLiteral("downBars"), {shape({solid(grey(65000, 35000)), line(9525, solid(grey(65000, 35000)), false)})}));
        } else {
            e->appendElement(lineShape(9525, name == u"dropLines" ? 35000 : 75000, name == u"dropLines" ? 65000 : 25000));
        }
        insertOrdered(*plot, e, plot->name);
    }
    return any;
}

} // namespace

bool Doc::setUpDownBars(bool on)
{
    return toggle(*m_root, QStringLiteral("upDownBars"), on, true);
}

bool Doc::setHighLowLines(bool on)
{
    return toggle(*m_root, QStringLiteral("hiLowLines"), on, false);
}

bool Doc::setDropLines(bool on)
{
    return toggle(*m_root, QStringLiteral("dropLines"), on, false);
}

bool Doc::setSeriesLines(bool on)
{
    return toggle(*m_root, QStringLiteral("serLines"), on, false, true);
}

// ---- formatting -------------------------------------------------------------------

bool Doc::setSeriesFill(int series, const Fill &fill)
{
    if (Ex::isChart(*m_root)) { auto *s = Ex::series(*m_root, series); if (!s) return false; setFill(*shapeOf(*s), fill); return true; }
    const Model m = model();
    XmlElement *plotEl = nullptr;
    XmlElement *ser = seriesAt(*m_root, m, series, &plotEl);
    if (ser == nullptr) {
        return false;
    }
    setFill(*shapeOf(*ser, plotEl->name), fill);
    return true;
}

bool Doc::setSeriesLine(int series, const Stroke &stroke)
{
    if (Ex::isChart(*m_root)) { auto *s = Ex::series(*m_root, series); if (!s) return false; setStroke(*shapeOf(*s), stroke); return true; }
    const Model m = model();
    XmlElement *plotEl = nullptr;
    XmlElement *ser = seriesAt(*m_root, m, series, &plotEl);
    if (ser == nullptr) {
        return false;
    }
    setStroke(*shapeOf(*ser, plotEl->name), stroke);
    return true;
}

bool Doc::setSeriesMarker(int series, const QString &symbol, int size)
{
    static const QStringList symbols{QStringLiteral("none"), QStringLiteral("circle"), QStringLiteral("dash"), QStringLiteral("diamond"),
                                     QStringLiteral("dot"), QStringLiteral("plus"), QStringLiteral("square"), QStringLiteral("star"),
                                     QStringLiteral("triangle"), QStringLiteral("x"), QStringLiteral("auto")};
    const Model m = model();
    XmlElement *plotEl = nullptr;
    XmlElement *ser = seriesAt(*m_root, m, series, &plotEl);
    if (ser == nullptr || !symbols.contains(symbol)
        || !(plotEl->name == u"lineChart" || plotEl->name == u"scatterChart" || plotEl->name == u"radarChart" || plotEl->name == u"stockChart")) {
        return false;
    }
    const XmlElement *old = ser->child(nsC(), u"marker");
    XmlElementPtr marker = make(QStringLiteral("marker"));
    marker->appendElement(valued(QStringLiteral("symbol"), symbol));
    if (symbol != u"none") {
        marker->appendElement(valued(QStringLiteral("size"), qBound(2, size > 0 ? size : (old != nullptr ? int(numVal(old->child(nsC(), u"size"), 5)) : 5), 72)));
        if (old != nullptr && old->child(nsC(), u"spPr") != nullptr) {
            marker->appendElement(old->child(nsC(), u"spPr")->clone());
        }
    }
    replaceChild(*ser, QStringLiteral("marker"), marker, plotEl->name);
    return true;
}

bool Doc::setSeriesSmooth(int series, bool smooth)
{
    const Model m = model();
    XmlElement *plotEl = nullptr;
    XmlElement *ser = seriesAt(*m_root, m, series, &plotEl);
    if (ser == nullptr || !(plotEl->name == u"lineChart" || plotEl->name == u"scatterChart")) {
        return false;
    }
    setValued(*ser, QStringLiteral("smooth"), smooth ? QStringLiteral("1") : QStringLiteral("0"), plotEl->name);
    return true;
}

namespace DocImpl {

XmlElement *pointElement(XmlElement &ser, QStringView plotName, int point)
{
    for (XmlChild &c : ser.children) {
        if (c.element && c.element->is(nsC(), u"dPt") && int(numVal(c.element->child(nsC(), u"idx"), -1)) == point) {
            return c.element.get();
        }
    }
    XmlElementPtr fresh = make(QStringLiteral("dPt"));
    fresh->appendElement(valued(QStringLiteral("idx"), point));
    if (plotName == u"barChart" || plotName == u"bar3DChart") {
        insertOrdered(*fresh, valued(QStringLiteral("invertIfNegative"), QStringLiteral("0")));
    }
    insertOrdered(*fresh, valued(QStringLiteral("bubble3D"), QStringLiteral("0")));
    // After the series' earlier points.
    qsizetype at = -1;
    for (qsizetype i = 0; i < ser.children.size(); ++i) {
        if (ser.children.at(i).element && ser.children.at(i).element->is(nsC(), u"dPt")
            && numVal(ser.children.at(i).element->child(nsC(), u"idx"), -1) < point) {
            at = i + 1;
        }
    }
    if (at >= 0) {
        ser.children.insert(at, XmlChild{fresh, QString()});
    } else {
        insertOrdered(ser, fresh, plotName);
    }
    return fresh.get();
}

XmlElementPtr firstColour(const XmlElement &spPr, int index)
{
    const XmlElement *fill = spPr.child(nsA(), u"solidFill");
    if (fill == nullptr) {
        const XmlElement *grad = spPr.child(nsA(), u"gradFill");
        const XmlElement *stops = grad != nullptr ? grad->child(nsA(), u"gsLst") : nullptr;
        fill = stops != nullptr ? stops->child(nsA(), u"gs") : nullptr;
    }
    if (fill == nullptr) {
        const XmlElement *ln = spPr.child(nsA(), u"ln");
        fill = ln != nullptr ? ln->child(nsA(), u"solidFill") : nullptr;
    }
    const QList<const XmlElement *> kids = fill != nullptr ? fill->elements() : QList<const XmlElement *>();
    return kids.isEmpty() ? accent(index) : kids.first()->clone();
}

} // namespace DocImpl

bool Doc::setPointFill(int series, int point, const Fill &fill)
{
    if (Ex::isChart(*m_root)) {
        auto *s = Ex::series(*m_root, series); if (!s || point < 0) return false;
        XmlElement *target = nullptr;
        for (auto &c : s->children) if (c.element && c.element->is(Ex::ns(), u"dataPt") && c.element->attr(u"idx").toInt() == point) target = c.element.get();
        if (!target) { auto p = Ex::element(QStringLiteral("dataPt")); p->setAttribute({}, QStringLiteral("idx"), QString::number(point)); target = p.get(); s->insertElementBefore(p, {u"dataLabels", u"dataId", u"layoutPr", u"axisId", u"extLst"}); }
        setFill(*shapeOf(*target), fill); return true;
    }
    const Model m = model();
    XmlElement *plotEl = nullptr;
    XmlElement *ser = seriesAt(*m_root, m, series, &plotEl);
    if (ser == nullptr || point < 0) {
        return false;
    }
    setFill(*shapeOf(*pointElement(*ser, plotEl->name, point)), fill);
    return true;
}

bool Doc::setPlotGap(int plot, int gapWidth, std::optional<int> overlap)
{
    XmlElement *p = plotAt(*m_root, plot);
    if (p == nullptr || !(p->name == u"barChart" || p->name == u"bar3DChart" || p->name == u"ofPieChart")) {
        return false;
    }
    setValued(*p, QStringLiteral("gapWidth"), QString::number(qBound(0, gapWidth, 500)), p->name);
    if (overlap && p->name == u"barChart") {
        setValued(*p, QStringLiteral("overlap"), QString::number(qBound(-100, *overlap, 100)), p->name);
    }
    return true;
}

bool Doc::setVaryColors(int plot, bool vary)
{
    XmlElement *p = plotAt(*m_root, plot);
    if (p == nullptr || p->name == u"stockChart" || p->name == u"surfaceChart" || p->name == u"surface3DChart") {
        return false;
    }
    setValued(*p, QStringLiteral("varyColors"), vary ? QStringLiteral("1") : QStringLiteral("0"), p->name);
    return true;
}

bool Doc::setPieOptions(int plot, std::optional<int> firstSliceAngle, std::optional<int> holeSize, std::optional<int> explosion)
{
    XmlElement *p = plotAt(*m_root, plot);
    if (p == nullptr || !(p->name == u"pieChart" || p->name == u"doughnutChart" || p->name == u"ofPieChart" || p->name == u"pie3DChart")) {
        return false;
    }
    if (firstSliceAngle && (p->name == u"pieChart" || p->name == u"doughnutChart")) {
        setValued(*p, QStringLiteral("firstSliceAng"), QString::number(qBound(0, *firstSliceAngle, 360)), p->name);
    }
    if (holeSize && p->name == u"doughnutChart") {
        setValued(*p, QStringLiteral("holeSize"), QString::number(qBound(10, *holeSize, 90)), p->name);
    }
    if (explosion) {
        for (XmlChild &c : p->children) {
            if (c.element && c.element->is(nsC(), u"ser")) {
                if (*explosion > 0) {
                    setValued(*c.element, QStringLiteral("explosion"), QString::number(qBound(0, *explosion, 400)), p->name);
                } else {
                    removeChildren(*c.element, u"explosion");
                }
            }
        }
    }
    return true;
}

} // namespace QindaOffice::Chart
