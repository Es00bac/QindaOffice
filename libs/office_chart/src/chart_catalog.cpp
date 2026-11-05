// SPDX-License-Identifier: GPL-3.0-or-later
#include "chart_catalog.h"

#include <QCoreApplication>
#include <QHash>

#include <functional>

namespace QindaOffice::Chart {

namespace {

ChartKind make(const char *id, const char *family, const char *label, const char *icon, const char *element,
               const char *barDir = "", const char *grouping = "")
{
    ChartKind k;
    k.id = QLatin1String(id);
    k.family = QLatin1String(family);
    k.label = QCoreApplication::translate("ChartKind", label);
    k.icon = QLatin1String(icon);
    k.element = QLatin1String(element);
    k.barDir = QLatin1String(barDir);
    k.grouping = QLatin1String(grouping);
    return k;
}

QList<ChartKind> build()
{
    QList<ChartKind> kinds;
    const auto add = [&kinds](ChartKind k, const std::function<void(ChartKind &)> &tweak = {}) {
        if (tweak) {
            tweak(k);
        }
        kinds.append(k);
    };
    // Column and bar.
    add(make("column.clustered", "column", "Clustered Column", "chart-column", "barChart", "col", "clustered"));
    add(make("column.stacked", "column", "Stacked Column", "square-stack", "barChart", "col", "stacked"));
    add(make("column.percent", "column", "100% Stacked Column", "layers", "barChart", "col", "percentStacked"));
    add(make("column3d.clustered", "column", "3-D Clustered Column", "box", "bar3DChart", "col", "clustered"),
        [](ChartKind &k) { k.threeD = true; });
    add(make("column3d.stacked", "column", "3-D Stacked Column", "box", "bar3DChart", "col", "stacked"),
        [](ChartKind &k) { k.threeD = true; });
    add(make("column3d.percent", "column", "3-D 100% Stacked Column", "box", "bar3DChart", "col", "percentStacked"),
        [](ChartKind &k) { k.threeD = true; });
    add(make("column3d.standard", "column", "3-D Column", "box", "bar3DChart", "col", "standard"),
        [](ChartKind &k) { k.threeD = true; });
    add(make("bar.clustered", "bar", "Clustered Bar", "chart-bar", "barChart", "bar", "clustered"));
    add(make("bar.stacked", "bar", "Stacked Bar", "square-stack", "barChart", "bar", "stacked"));
    add(make("bar.percent", "bar", "100% Stacked Bar", "layers", "barChart", "bar", "percentStacked"));
    add(make("bar3d.clustered", "bar", "3-D Clustered Bar", "box", "bar3DChart", "bar", "clustered"),
        [](ChartKind &k) { k.threeD = true; });
    add(make("bar3d.stacked", "bar", "3-D Stacked Bar", "box", "bar3DChart", "bar", "stacked"),
        [](ChartKind &k) { k.threeD = true; });
    add(make("bar3d.percent", "bar", "3-D 100% Stacked Bar", "box", "bar3DChart", "bar", "percentStacked"),
        [](ChartKind &k) { k.threeD = true; });
    // Line.
    add(make("line.standard", "line", "Line", "chart-line", "lineChart", "", "standard"));
    add(make("line.stacked", "line", "Stacked Line", "chart-line", "lineChart", "", "stacked"));
    add(make("line.percent", "line", "100% Stacked Line", "chart-line", "lineChart", "", "percentStacked"));
    add(make("line.markers", "line", "Line with Markers", "chart-line", "lineChart", "", "standard"), [](ChartKind &k) { k.markers = true; });
    add(make("line.stackedMarkers", "line", "Stacked Line with Markers", "chart-line", "lineChart", "", "stacked"),
        [](ChartKind &k) { k.markers = true; });
    add(make("line.percentMarkers", "line", "100% Stacked Line with Markers", "chart-line", "lineChart", "", "percentStacked"),
        [](ChartKind &k) { k.markers = true; });
    add(make("line3d", "line", "3-D Line", "box", "line3DChart", "", "standard"), [](ChartKind &k) { k.threeD = true; });
    // Pie.
    add(make("pie.standard", "pie", "Pie", "chart-pie", "pieChart"));
    add(make("pie3d", "pie", "3-D Pie", "box", "pie3DChart"), [](ChartKind &k) { k.threeD = true; });
    add(make("pie.exploded", "pie", "Exploded Pie", "chart-pie", "pieChart"), [](ChartKind &k) { k.exploded = true; });
    add(make("pie3d.exploded", "pie", "3-D Exploded Pie", "box", "pie3DChart"), [](ChartKind &k) { k.threeD = true; k.exploded = true; });
    add(make("pie.ofPie", "pie", "Pie of Pie", "chart-pie", "ofPieChart"), [](ChartKind &k) { k.ofPieType = QStringLiteral("pie"); });
    add(make("pie.barOfPie", "pie", "Bar of Pie", "chart-pie", "ofPieChart"), [](ChartKind &k) { k.ofPieType = QStringLiteral("bar"); });
    add(make("doughnut.standard", "pie", "Doughnut", "circle-dot", "doughnutChart"));
    add(make("doughnut.exploded", "pie", "Exploded Doughnut", "circle-dot", "doughnutChart"), [](ChartKind &k) { k.exploded = true; });
    // Area.
    add(make("area.standard", "area", "Area", "chart-area", "areaChart", "", "standard"));
    add(make("area.stacked", "area", "Stacked Area", "chart-area", "areaChart", "", "stacked"));
    add(make("area.percent", "area", "100% Stacked Area", "chart-area", "areaChart", "", "percentStacked"));
    add(make("area3d.standard", "area", "3-D Area", "box", "area3DChart", "", "standard"), [](ChartKind &k) { k.threeD = true; });
    add(make("area3d.stacked", "area", "3-D Stacked Area", "box", "area3DChart", "", "stacked"), [](ChartKind &k) { k.threeD = true; });
    add(make("area3d.percent", "area", "3-D 100% Stacked Area", "box", "area3DChart", "", "percentStacked"),
        [](ChartKind &k) { k.threeD = true; });
    // XY (Scatter) and bubble.
    add(make("scatter.markers", "scatter", "Scatter", "chart-scatter", "scatterChart"), [](ChartKind &k) { k.markers = true; k.lines = false; });
    add(make("scatter.smoothMarkers", "scatter", "Scatter with Smooth Lines and Markers", "chart-scatter", "scatterChart"),
        [](ChartKind &k) { k.markers = true; k.smooth = true; });
    add(make("scatter.smooth", "scatter", "Scatter with Smooth Lines", "chart-scatter", "scatterChart"), [](ChartKind &k) { k.smooth = true; });
    add(make("scatter.linesMarkers", "scatter", "Scatter with Straight Lines and Markers", "chart-scatter", "scatterChart"),
        [](ChartKind &k) { k.markers = true; });
    add(make("scatter.lines", "scatter", "Scatter with Straight Lines", "chart-scatter", "scatterChart"), [](ChartKind &) {});
    add(make("bubble.standard", "bubble", "Bubble", "circle", "bubbleChart"));
    add(make("bubble.3d", "bubble", "3-D Bubble", "circle", "bubbleChart"), [](ChartKind &k) { k.threeD = true; });
    // Radar.
    add(make("radar.standard", "radar", "Radar", "hexagon", "radarChart"));
    add(make("radar.markers", "radar", "Radar with Markers", "hexagon", "radarChart"), [](ChartKind &k) { k.markers = true; });
    add(make("radar.filled", "radar", "Filled Radar", "hexagon", "radarChart"), [](ChartKind &k) { k.filled = true; });
    // Stock.
    add(make("stock.hlc", "stock", "High-Low-Close", "activity", "stockChart"));
    add(make("stock.ohlc", "stock", "Open-High-Low-Close", "activity", "stockChart"), [](ChartKind &k) { k.open = true; });
    add(make("stock.vhlc", "stock", "Volume-High-Low-Close", "activity", "stockChart"), [](ChartKind &k) { k.volume = true; });
    add(make("stock.vohlc", "stock", "Volume-Open-High-Low-Close", "activity", "stockChart"),
        [](ChartKind &k) { k.volume = true; k.open = true; });
    // Surface.
    add(make("surface.3d", "surface", "3-D Surface", "layers-2", "surface3DChart"), [](ChartKind &k) { k.threeD = true; });
    add(make("surface.wireframe3d", "surface", "Wireframe 3-D Surface", "layers-2", "surface3DChart"),
        [](ChartKind &k) { k.threeD = true; k.wireframe = true; });
    add(make("surface.contour", "surface", "Contour", "target", "surfaceChart"), [](ChartKind &k) { k.contour = true; });
    add(make("surface.wireframeContour", "surface", "Wireframe Contour", "target", "surfaceChart"),
        [](ChartKind &k) { k.contour = true; k.wireframe = true; });
    for (const auto &k : QList<ChartKind>{
             make("histogram", "statistical", "Histogram", "chart-column", "clusteredColumn"),
             make("pareto", "statistical", "Pareto", "chart-column", "paretoLine"),
             make("boxWhisker", "statistical", "Box and Whisker", "chart-column", "boxWhisker"),
             make("waterfall", "waterfall", "Waterfall", "chart-column", "waterfall"),
             make("funnel", "waterfall", "Funnel", "filter", "funnel"),
             make("treemap", "hierarchy", "Treemap", "layout-grid", "treemap"),
             make("sunburst", "hierarchy", "Sunburst", "circle-dot", "sunburst")}) {
        add(k, [](ChartKind &kind) { kind.extended = true; });
    }
    return kinds;
}

} // namespace

const QList<ChartKind> &chartKinds()
{
    static const QList<ChartKind> kinds = build();
    return kinds;
}

const ChartKind *kindById(const QString &id)
{
    for (const ChartKind &k : chartKinds()) {
        if (k.id == id) {
            return &k;
        }
    }
    return nullptr;
}

QStringList chartFamilies()
{
    return {QStringLiteral("column"), QStringLiteral("line"), QStringLiteral("pie"), QStringLiteral("bar"), QStringLiteral("area"),
            QStringLiteral("scatter"), QStringLiteral("bubble"), QStringLiteral("stock"), QStringLiteral("surface"), QStringLiteral("radar"), QStringLiteral("statistical"),
            QStringLiteral("waterfall"), QStringLiteral("hierarchy")};
}

QString familyLabel(const QString &family)
{
    static const QHash<QString, QString> labels{
        {QStringLiteral("statistical"), QCoreApplication::translate("ChartKind", "Statistical")},
        {QStringLiteral("waterfall"), QCoreApplication::translate("ChartKind", "Waterfall and Funnel")},
        {QStringLiteral("hierarchy"), QCoreApplication::translate("ChartKind", "Hierarchy")},
        {QStringLiteral("column"), QCoreApplication::translate("ChartKind", "Column")},
        {QStringLiteral("bar"), QCoreApplication::translate("ChartKind", "Bar")},
        {QStringLiteral("line"), QCoreApplication::translate("ChartKind", "Line")},
        {QStringLiteral("pie"), QCoreApplication::translate("ChartKind", "Pie and Doughnut")},
        {QStringLiteral("area"), QCoreApplication::translate("ChartKind", "Area")},
        {QStringLiteral("scatter"), QCoreApplication::translate("ChartKind", "X Y (Scatter)")},
        {QStringLiteral("bubble"), QCoreApplication::translate("ChartKind", "Bubble")},
        {QStringLiteral("radar"), QCoreApplication::translate("ChartKind", "Radar")},
        {QStringLiteral("stock"), QCoreApplication::translate("ChartKind", "Stock")},
        {QStringLiteral("surface"), QCoreApplication::translate("ChartKind", "Surface")},
    };
    return labels.value(family, family);
}

QList<const ChartKind *> kindsOfFamily(const QString &family)
{
    QList<const ChartKind *> out;
    for (const ChartKind &k : chartKinds()) {
        if (k.family == family) {
            out.append(&k);
        }
    }
    return out;
}

int minimumSeries(const ChartKind &kind)
{
    if (kind.family == u"stock") {
        return kind.open ? (kind.volume ? 5 : 4) : (kind.volume ? 4 : 3);
    }
    if (kind.family == u"surface") {
        return 2;
    }
    return 1;
}

QString kindIdOf(const Model &model, int p)
{
    if (p < 0 || p >= model.plots.size()) {
        return {};
    }
    const Plot &plot = model.plots.at(p);
    const QList<int> members = model.seriesOfPlot(p);
    bool markers = false;
    bool anyLine = false;
    for (const int s : members) {
        const Series &series = model.series.at(s);
        markers = markers || (series.marker.present && series.marker.symbol != u"none");
        anyLine = anyLine || series.shape.line.kind != Stroke::Kind::None;
    }
    QString best;
    int bestScore = -1;
    for (const ChartKind &k : chartKinds()) {
        if (k.element != plot.element) {
            continue;
        }
        int score = 1;
        if (plot.kind == PlotKind::Bar) {
            if (k.barDir != plot.barDir) {
                continue;
            }
            score += k.grouping == plot.grouping ? 4 : 0;
        } else if (plot.kind == PlotKind::Line || plot.kind == PlotKind::Area) {
            score += k.grouping == plot.grouping ? 4 : 0;
            if (plot.kind == PlotKind::Line) {
                score += (k.markers == (plot.lineMarkers && (members.isEmpty() || markers || !model.series.at(members.first()).marker.present))) ? 2 : 0;
            }
        } else if (plot.kind == PlotKind::Scatter) {
            const bool smooth = plot.scatterStyle == u"smooth" || plot.scatterStyle == u"smoothMarker"
                || (!members.isEmpty() && model.series.at(members.first()).smooth);
            score += k.smooth == smooth ? 2 : 0;
            score += k.lines == anyLine ? 2 : 0;
            score += k.markers == (members.isEmpty() || model.series.at(members.first()).marker.symbol != u"none") ? 1 : 0;
        } else if (plot.kind == PlotKind::Radar) {
            score += k.filled == (plot.radarStyle == u"filled") ? 3 : 0;
            score += k.markers == (plot.radarStyle == u"marker") ? 2 : 0;
        } else if (plot.kind == PlotKind::OfPie) {
            score += k.ofPieType == plot.ofPieType ? 4 : 0;
        } else if (plot.kind == PlotKind::Surface) {
            score += k.wireframe == plot.wireframe ? 4 : 0;
            score += k.contour == (plot.element == u"surfaceChart") ? 2 : 0;
        } else if (plot.kind == PlotKind::Bubble) {
            score += k.threeD == plot.bubble3D ? 3 : 0;
        } else if (plot.kind == PlotKind::Stock) {
            score += k.open == (members.size() >= 4) ? 3 : 0;
        } else if (plot.kind == PlotKind::Pie || plot.kind == PlotKind::Doughnut) {
            bool exploded = false;
            for (const int s : members) {
                exploded = exploded || model.series.at(s).explosion > 0;
            }
            score += k.exploded == exploded ? 3 : 0;
        }
        if (score > bestScore) {
            bestScore = score;
            best = k.id;
        }
    }
    return best;
}

} // namespace QindaOffice::Chart
