// SPDX-License-Identifier: GPL-3.0-or-later
// Charts for the renderer (render_parts.h), drawn from the values the chart
// part caches (c:numCache / c:strCache).
//
// M105 (D-122): the drawing is office_chart's — the one painter of the
// suite, shared with QindaCalc. ChartData is the series-by-categories table
// Show and Write edit, so it is turned into the read model (a flat chart of
// its kinds with the axes a kind needs) and painted from that; the chart
// part itself still travels untouched (shape.preserved), and what the table
// does not hold (axis scaling, formats, labels) is what the writer keeps by
// copying the source part.

#include "render_parts.h"

#include "chart_paint.h"

#include <QPainter>

namespace QindaOffice::Show::Render {

namespace {

Chart::Plot plotOf(const QString &type, const QString &grouping)
{
    Chart::Plot plot;
    plot.grouping = grouping;
    plot.axisIds = {1, 2};
    if (type == u"column" || type == u"bar") {
        plot.kind = Chart::PlotKind::Bar;
        plot.element = QStringLiteral("barChart");
        plot.barDir = type == u"bar" ? QStringLiteral("bar") : QStringLiteral("col");
        plot.grouping = grouping.isEmpty() ? QStringLiteral("clustered") : grouping;
    } else if (type == u"line") {
        plot.kind = Chart::PlotKind::Line;
        plot.element = QStringLiteral("lineChart");
        plot.grouping = grouping.isEmpty() ? QStringLiteral("standard") : grouping;
    } else if (type == u"area") {
        plot.kind = Chart::PlotKind::Area;
        plot.element = QStringLiteral("areaChart");
        plot.grouping = grouping.isEmpty() ? QStringLiteral("standard") : grouping;
    } else if (type == u"pie") {
        plot.kind = Chart::PlotKind::Pie;
        plot.element = QStringLiteral("pieChart");
        plot.varyColors = true;
        plot.axisIds.clear();
    } else if (type == u"doughnut") {
        plot.kind = Chart::PlotKind::Doughnut;
        plot.element = QStringLiteral("doughnutChart");
        plot.varyColors = true;
        plot.axisIds.clear();
    } else {
        plot.kind = Chart::PlotKind::Scatter;
        plot.element = QStringLiteral("scatterChart");
        plot.scatterStyle = QStringLiteral("marker");
    }
    return plot;
}

Chart::Axis axis(int id, Chart::Axis::Kind kind, const char *position, bool grid)
{
    Chart::Axis a;
    a.id = id;
    a.kind = kind;
    a.position = QLatin1String(position);
    a.crossAxisId = id == 1 ? 2 : 1;
    a.majorGridlines = grid;
    return a;
}

// The read model of what ChartData holds: its plots and series with the cached
// data, drawn with the automatic look.
Chart::Model modelOf(const ChartData &chart)
{
    Chart::Model m;
    m.palette = chart.palette;
    m.title.present = !chart.title.isEmpty();
    m.title.text = chart.title;
    m.legend.present = chart.legend;
    m.legend.position = chart.legendPosition.isEmpty() ? QStringLiteral("r") : chart.legendPosition;
    for (int p = 0; p < chart.plotCount(); ++p) {
        const ChartPlot kind = chart.plotAt(p);
        m.plots.append(plotOf(kind.type, kind.grouping));
    }
    for (int i = 0; i < chart.series.size(); ++i) {
        const ChartSeries &source = chart.series.at(i);
        Chart::Series s;
        s.index = i;
        s.order = i;
        s.plot = qBound(0, source.plot, int(m.plots.size()) - 1);
        s.name = source.name;
        s.categories = source.categories;
        if (i == 0) {
            s.outerLevels = chart.categoryLevels;
        }
        s.values = source.values;
        s.xValues = source.xValues;
        if (source.color.isValid()) {
            s.shape.present = true;
            s.shape.fill.kind = Chart::Fill::Kind::Solid;
            s.shape.fill.color = source.color;
            s.shape.line.kind = Chart::Stroke::Kind::Solid;
            s.shape.line.color = source.color;
            if (m.plots.at(s.plot).kind == Chart::PlotKind::Bar || m.plots.at(s.plot).kind == Chart::PlotKind::Area) {
                s.shape.line.kind = Chart::Stroke::Kind::None;
            }
        }
        for (int k = 0; k < source.pointColors.size(); ++k) {
            if (!source.pointColors.at(k).isValid()) {
                continue;
            }
            Chart::PointFormat point;
            point.index = k;
            point.shape.present = true;
            point.shape.fill.kind = Chart::Fill::Kind::Solid;
            point.shape.fill.color = source.pointColors.at(k);
            s.points.append(point);
        }
        m.series.append(s);
    }
    const Chart::Plot &first = m.plots.first();
    if (first.kind == Chart::PlotKind::Scatter) {
        Chart::Axis x = axis(1, Chart::Axis::Kind::Value, "b", false);
        Chart::Axis y = axis(2, Chart::Axis::Kind::Value, "l", true);
        x.crossBetween = y.crossBetween = QStringLiteral("midCat");
        m.axes = {x, y};
    } else if (first.hasAxes()) {
        const bool horizontal = first.horizontal();
        m.axes = {axis(1, Chart::Axis::Kind::Category, horizontal ? "l" : "b", false), axis(2, Chart::Axis::Kind::Value, horizontal ? "b" : "l", true)};
        m.axes[1].crossBetween = first.kind == Chart::PlotKind::Area ? QStringLiteral("midCat") : QStringLiteral("between");
    }
    return m;
}

} // namespace

void paintChart(QPainter *painter, const QRectF &rect, const ChartData &chart)
{
    if (chart.type.isEmpty() || chart.series.isEmpty()) {
        paintPlaceholderBox(painter, rect, QStringLiteral("Chart"));
        return;
    }
    Chart::paint(painter, rect, modelOf(chart));
}

} // namespace QindaOffice::Show::Render
