// SPDX-License-Identifier: GPL-3.0-or-later
// A chart part (c:chartSpace) for the pptx reader (pptx_read_shapes.h): every
// plot's type and grouping (the first one's is the chart's), the title, the
// legend and every series' cached names, categories and values, in the order
// the file gives them (c:order), each with its c:idx and plot (M82, D-091);
// multi-level categories keep their outer levels.
//
// M105 (D-122): the part is read by office_chart's reader — the one
// DrawingML chart reader of the suite — and this file projects what it read
// onto ChartData, the series-by-categories table QindaShow and QindaWrite
// edit. Colours resolve against the slide's theme (a chart's own
// c:clrMapOvr is honoured).

#include "pptx_read_shapes.h"

#include "chart_read.h"

namespace QindaOffice::Show::Pptx {

namespace {

QString typeOf(const Chart::Plot &plot)
{
    switch (plot.kind) {
    case Chart::PlotKind::Bar:
        return plot.barDir == u"bar" ? QStringLiteral("bar") : QStringLiteral("column");
    case Chart::PlotKind::Line:
    case Chart::PlotKind::Radar:
    case Chart::PlotKind::Stock:
        return QStringLiteral("line");
    case Chart::PlotKind::Area:
        return QStringLiteral("area");
    case Chart::PlotKind::Pie:
    case Chart::PlotKind::OfPie:
        return QStringLiteral("pie");
    case Chart::PlotKind::Doughnut:
        return QStringLiteral("doughnut");
    case Chart::PlotKind::Scatter:
    case Chart::PlotKind::Bubble:
        return QStringLiteral("scatter");
    case Chart::PlotKind::Surface:
        break;
    }
    return {};
}

// What a series (or point) is drawn in: its fill, else — line charts — its line.
QColor shapeColor(const Chart::ShapeFormat &shape)
{
    if (shape.fill.kind == Chart::Fill::Kind::Solid && shape.fill.color.alpha() > 0) {
        return shape.fill.color;
    }
    if (shape.fill.kind == Chart::Fill::Kind::Gradient && !shape.fill.stops.isEmpty() && shape.fill.stops.first().color.alpha() > 0) {
        return shape.fill.stops.first().color;
    }
    if (shape.line.kind == Chart::Stroke::Kind::Solid && shape.line.color.alpha() > 0) {
        return shape.line.color;
    }
    return {};
}

} // namespace

ChartData readChart(const PartContext &slideCtx, const QString &chartPart)
{
    ChartData chart;
    const Ooxml::XmlElementPtr root = slideCtx.package ? slideCtx.package->xml(chartPart) : nullptr;
    if (!root) {
        return chart;
    }
    Chart::ReadOptions options;
    options.theme = slideCtx.theme != nullptr ? slideCtx.theme->theme : Ooxml::defaultOfficeTheme();
    options.colorMap = slideCtx.map;
    const Chart::Model model = Chart::readModel(*root, options);
    if (model.plots.isEmpty()) {
        return chart;
    }
    chart.palette = model.palette;
    chart.title = QString(model.title.text).replace(QLatin1Char('\n'), QLatin1Char(' ')).trimmed();
    chart.legend = model.legend.present;
    if (model.legend.present) {
        chart.legendPosition = model.legend.position;
    }
    for (const Chart::Plot &plot : model.plots) {
        chart.plots.append({typeOf(plot), plot.grouping});
    }
    for (const Chart::Series &source : model.series) {
        ChartSeries series;
        series.name = source.name;
        series.color = shapeColor(source.shape);
        series.sourceIdx = source.index;
        series.plot = source.plot;
        series.categories = source.categories;
        series.values = source.values;
        if (chart.plots.value(source.plot).type == u"scatter") {
            series.xValues = source.xValues;
        }
        for (const Chart::PointFormat &point : source.points) {
            if (point.index < 0 || point.index > 100000) {
                continue;
            }
            while (series.pointColors.size() <= point.index) {
                series.pointColors.append(QColor());
            }
            series.pointColors[point.index] = shapeColor(point.shape);
        }
        // A last point without a colour of its own is no point colour at all
        // (chart_edit.cpp's setTable leaves such entries out too).
        while (!series.pointColors.isEmpty() && !series.pointColors.last().isValid()) {
            series.pointColors.removeLast();
        }
        if (chart.categoryLevels.isEmpty() && chart.plots.value(source.plot).type != u"scatter") {
            chart.categoryLevels = source.outerLevels;
        }
        chart.series.append(series);
    }
    chart.type = chart.plots.first().type;
    chart.grouping = chart.plots.first().grouping;
    if (chart.plots.size() == 1) {
        chart.plots.clear(); // one plot: the chart's own type says it
    }
    int points = 0;
    for (const ChartSeries &series : chart.series) {
        points = qMax(points, int(qMax(series.values.size(), series.categories.size())));
    }
    for (QStringList &level : chart.categoryLevels) {
        level.resize(points);
    }
    for (int k = 0; k < points; ++k) {
        chart.categorySource.append(k);
    }
    // A single series titles its chart unless the title was deleted.
    if (chart.title.isEmpty() && !model.autoTitleDeleted && model.title.present && chart.series.size() == 1) {
        chart.title = chart.series.first().name;
    }
    return chart;
}

} // namespace QindaOffice::Show::Pptx
