// SPDX-License-Identifier: GPL-3.0-or-later
// Reading a chart part as a whole (chart_read.h; M105, D-122): its plots
// of every kind, axes, legend, data table and the chart space's own
// formatting, with the series of every plot in c:order order.

#include "chart_ex.h"
#include "chart_read_internal.h"

#include <algorithm>

namespace QindaOffice::Chart {

using namespace Xml;
using Read::Ctx;

namespace {

PlotKind kindOf(const QString &element, bool *threeD)
{
    *threeD = element.contains(QLatin1String("3D"));
    if (element.startsWith(u"bar")) {
        return PlotKind::Bar;
    }
    if (element.startsWith(u"line")) {
        return PlotKind::Line;
    }
    if (element.startsWith(u"area")) {
        return PlotKind::Area;
    }
    if (element.startsWith(u"doughnut")) {
        return PlotKind::Doughnut;
    }
    if (element.startsWith(u"ofPie")) {
        return PlotKind::OfPie;
    }
    if (element.startsWith(u"pie")) {
        return PlotKind::Pie;
    }
    if (element.startsWith(u"scatter")) {
        return PlotKind::Scatter;
    }
    if (element.startsWith(u"bubble")) {
        return PlotKind::Bubble;
    }
    if (element.startsWith(u"radar")) {
        return PlotKind::Radar;
    }
    if (element.startsWith(u"stock")) {
        return PlotKind::Stock;
    }
    return PlotKind::Surface;
}

Plot plotOf(const XmlElement &e, const Ctx &ctx)
{
    Plot plot;
    plot.element = e.name;
    plot.kind = kindOf(e.name, &plot.threeD);
    plot.barDir = val(e.child(nsC(), u"barDir"), QStringLiteral("col"));
    const bool stacking = plot.kind == PlotKind::Bar || plot.kind == PlotKind::Line || plot.kind == PlotKind::Area;
    plot.grouping = val(e.child(nsC(), u"grouping"), stacking ? (plot.kind == PlotKind::Bar ? QStringLiteral("clustered")
                                                                                              : QStringLiteral("standard"))
                                                             : QString());
    plot.varyColors = boolVal(e.child(nsC(), u"varyColors"), plot.kind == PlotKind::Pie || plot.kind == PlotKind::Doughnut);
    plot.gapWidth = int(numVal(e.child(nsC(), u"gapWidth"), 150));
    plot.overlap = int(numVal(e.child(nsC(), u"overlap"), 0));
    plot.gapDepth = int(numVal(e.child(nsC(), u"gapDepth"), 150));
    plot.lineMarkers = boolVal(e.child(nsC(), u"marker"), true);
    plot.scatterStyle = val(e.child(nsC(), u"scatterStyle"), QStringLiteral("lineMarker"));
    plot.radarStyle = val(e.child(nsC(), u"radarStyle"), QStringLiteral("standard"));
    plot.firstSliceAngle = int(numVal(e.child(nsC(), u"firstSliceAng"), 0));
    plot.holeSize = int(numVal(e.child(nsC(), u"holeSize"), 50));
    plot.ofPieType = val(e.child(nsC(), u"ofPieType"), QStringLiteral("pie"));
    plot.splitType = val(e.child(nsC(), u"splitType"), QStringLiteral("auto"));
    plot.splitPos = numVal(e.child(nsC(), u"splitPos"), 0);
    plot.secondPieSize = int(numVal(e.child(nsC(), u"secondPieSize"), 75));
    plot.bubbleScale = int(numVal(e.child(nsC(), u"bubbleScale"), 100));
    plot.showNegativeBubbles = boolVal(e.child(nsC(), u"showNegBubbles"), false);
    plot.sizeRepresents = val(e.child(nsC(), u"sizeRepresents"), QStringLiteral("area"));
    // Excel writes the 3-D flag on the series (and, rarely, on the plot).
    plot.bubble3D = boolVal(e.child(nsC(), u"bubble3D"), false);
    for (const XmlElement *ser : e.elements(nsC(), u"ser")) {
        plot.bubble3D = plot.bubble3D || boolVal(ser->child(nsC(), u"bubble3D"), false);
    }
    plot.wireframe = boolVal(e.child(nsC(), u"wireframe"), false);
    if (const XmlElement *bands = e.child(nsC(), u"bandFmts")) {
        for (const XmlElement *band : bands->elements(nsC(), u"bandFmt")) {
            plot.bandColors.append(Read::shapeFormat(band->child(nsC(), u"spPr"), ctx).fill.color);
        }
    }
    if (const XmlElement *lines = e.child(nsC(), u"hiLowLines")) {
        plot.hiLowLines = true;
        plot.hiLowLineFormat = Read::shapeFormat(lines->child(nsC(), u"spPr"), ctx);
    }
    if (const XmlElement *lines = e.child(nsC(), u"dropLines")) {
        plot.dropLines = true;
        plot.dropLineFormat = Read::shapeFormat(lines->child(nsC(), u"spPr"), ctx);
    }
    if (const XmlElement *bars = e.child(nsC(), u"upDownBars")) {
        plot.upDownBars = true;
        plot.upDownGapWidth = int(numVal(bars->child(nsC(), u"gapWidth"), 150));
        if (const XmlElement *up = bars->child(nsC(), u"upBars")) {
            plot.upBarFormat = Read::shapeFormat(up->child(nsC(), u"spPr"), ctx);
        }
        if (const XmlElement *down = bars->child(nsC(), u"downBars")) {
            plot.downBarFormat = Read::shapeFormat(down->child(nsC(), u"spPr"), ctx);
        }
    }
    if (const XmlElement *lines = e.child(nsC(), u"serLines")) {
        plot.serLines = true;
        plot.serLineFormat = Read::shapeFormat(lines->child(nsC(), u"spPr"), ctx);
    }
    plot.labels = Read::dataLabelsOf(e.child(nsC(), u"dLbls"), ctx);
    for (const XmlElement *id : e.elements(nsC(), u"axId")) {
        plot.axisIds.append(id->attr(u"val").toInt());
    }
    return plot;
}

Axis axisOf(const XmlElement &e, const Ctx &ctx)
{
    Axis axis;
    axis.kind = e.name == u"catAx" ? Axis::Kind::Category
        : e.name == u"dateAx"      ? Axis::Kind::Date
        : e.name == u"serAx"       ? Axis::Kind::Series
                                   : Axis::Kind::Value;
    axis.id = int(numVal(e.child(nsC(), u"axId"), 0));
    axis.deleted = boolVal(e.child(nsC(), u"delete"), false);
    axis.position = val(e.child(nsC(), u"axPos"), QStringLiteral("l"));
    axis.crossAxisId = int(numVal(e.child(nsC(), u"crossAx"), 0));
    axis.crosses = val(e.child(nsC(), u"crosses"), QStringLiteral("autoZero"));
    if (const XmlElement *at = e.child(nsC(), u"crossesAt")) {
        axis.crossesAt = at->attr(u"val").toDouble();
    }
    if (const XmlElement *scaling = e.child(nsC(), u"scaling")) {
        axis.logBase = numVal(scaling->child(nsC(), u"logBase"), 0);
        axis.reversed = val(scaling->child(nsC(), u"orientation")) == u"maxMin";
        if (const XmlElement *max = scaling->child(nsC(), u"max")) {
            axis.max = max->attr(u"val").toDouble();
        }
        if (const XmlElement *min = scaling->child(nsC(), u"min")) {
            axis.min = min->attr(u"val").toDouble();
        }
    }
    if (const XmlElement *grid = e.child(nsC(), u"majorGridlines")) {
        axis.majorGridlines = true;
        axis.majorGridFormat = Read::shapeFormat(grid->child(nsC(), u"spPr"), ctx);
    }
    if (const XmlElement *grid = e.child(nsC(), u"minorGridlines")) {
        axis.minorGridlines = true;
        axis.minorGridFormat = Read::shapeFormat(grid->child(nsC(), u"spPr"), ctx);
    }
    axis.title = Read::titleOf(e.child(nsC(), u"title"), ctx);
    axis.numFmt = Read::numberFormat(e.child(nsC(), u"numFmt"));
    axis.majorTick = val(e.child(nsC(), u"majorTickMark"), QStringLiteral("cross"));
    axis.minorTick = val(e.child(nsC(), u"minorTickMark"), QStringLiteral("cross"));
    axis.tickLabelPosition = val(e.child(nsC(), u"tickLblPos"), QStringLiteral("nextTo"));
    axis.shape = Read::shapeFormat(e.child(nsC(), u"spPr"), ctx);
    axis.text = Read::textStyle(e.child(nsC(), u"txPr"), ctx);
    if (const XmlElement *unit = e.child(nsC(), u"majorUnit")) {
        axis.majorUnit = unit->attr(u"val").toDouble();
    }
    if (const XmlElement *unit = e.child(nsC(), u"minorUnit")) {
        axis.minorUnit = unit->attr(u"val").toDouble();
    }
    if (const XmlElement *units = e.child(nsC(), u"dispUnits")) {
        axis.displayUnit = val(units->child(nsC(), u"builtInUnit"));
        axis.customUnit = numVal(units->child(nsC(), u"custUnit"), 0);
        if (const XmlElement *label = units->child(nsC(), u"dispUnitsLbl")) {
            axis.displayUnitLabel = true;
            axis.displayUnitTitle = Read::titleOf(label, ctx);
            axis.displayUnitTitle.present = true;
        }
    }
    axis.crossBetween = val(e.child(nsC(), u"crossBetween"), QStringLiteral("between"));
    axis.autoCategories = boolVal(e.child(nsC(), u"auto"), true);
    axis.labelOffset = int(numVal(e.child(nsC(), u"lblOffset"), 100));
    axis.tickLabelSkip = int(numVal(e.child(nsC(), u"tickLblSkip"), 0));
    axis.tickMarkSkip = int(numVal(e.child(nsC(), u"tickMarkSkip"), 0));
    axis.noMultiLevelLabels = boolVal(e.child(nsC(), u"noMultiLvlLbl"), false);
    axis.baseTimeUnit = val(e.child(nsC(), u"baseTimeUnit"));
    axis.majorTimeUnit = val(e.child(nsC(), u"majorTimeUnit"));
    axis.minorTimeUnit = val(e.child(nsC(), u"minorTimeUnit"));
    return axis;
}

// The c:style of the chart space: c:style, or c14:style inside the
// mc:AlternateContent Excel writes (101..148 = style 1..48).
int styleOf(const XmlElement &chartSpace)
{
    if (const XmlElement *style = chartSpace.child(nsC(), u"style")) {
        return style->attr(u"val").toInt();
    }
    for (const XmlElement *alt : chartSpace.elements(nsMc(), u"AlternateContent")) {
        if (const XmlElement *choice = alt->child(nsMc(), u"Choice")) {
            for (const XmlElement *s : choice->elements()) {
                if (s->name == u"style") {
                    const int v = s->attr(u"val").toInt();
                    return v > 100 ? v - 100 : v;
                }
            }
        }
        if (const XmlElement *fallback = alt->child(nsMc(), u"Fallback")) {
            if (const XmlElement *style = fallback->child(nsC(), u"style")) {
                return style->attr(u"val").toInt();
            }
        }
    }
    return 2;
}

} // namespace

QColor accentColor(const ReadOptions &options, int accent)
{
    const QString slot = QStringLiteral("accent%1").arg(accent);
    const Ooxml::Theme &theme = options.theme.isValid() ? options.theme : Ooxml::defaultOfficeTheme();
    return theme.colors.value(slot, Ooxml::defaultOfficeTheme().colors.value(slot));
}

Model readModel(const Ooxml::XmlElement &chartSpace, const ReadOptions &options)
{
    if (Ex::isChart(chartSpace)) return Ex::read(chartSpace, options);
    Model model;
    const XmlElement *chart = chartSpace.child(nsC(), u"chart");
    const XmlElement *plotArea = chart != nullptr ? chart->child(nsC(), u"plotArea") : nullptr;
    if (plotArea == nullptr) {
        return model;
    }
    Ctx ctx;
    ctx.theme = options.theme.isValid() ? options.theme : Ooxml::defaultOfficeTheme();
    ctx.map = options.colorMap;
    if (const XmlElement *override = chartSpace.child(nsC(), u"clrMapOvr")) {
        for (const Ooxml::XmlAttribute &a : override->attributes) {
            ctx.map.insert(a.name, a.value);
        }
    }
    for (int i = 1; i <= 6; ++i) {
        XmlElement accent(nsA(), QStringLiteral("schemeClr"));
        accent.setAttribute(QString(), QStringLiteral("val"), QStringLiteral("accent%1").arg(i));
        model.palette.append(ctx.color(&accent));
    }
    model.date1904 = boolVal(chartSpace.child(nsC(), u"date1904"), false);
    model.roundedCorners = boolVal(chartSpace.child(nsC(), u"roundedCorners"), false);
    model.style = styleOf(chartSpace);
    model.chartShape = Read::shapeFormat(chartSpace.child(nsC(), u"spPr"), ctx);
    model.text = Read::textStyle(chartSpace.child(nsC(), u"txPr"), ctx);
    if (const XmlElement *pivot = chartSpace.child(nsC(), u"pivotSource")) {
        model.pivotSource = pivot->child(nsC(), u"name") != nullptr ? pivot->child(nsC(), u"name")->text() : QStringLiteral(" ");
    }
    model.title = Read::titleOf(chart->child(nsC(), u"title"), ctx);
    model.autoTitleDeleted = boolVal(chart->child(nsC(), u"autoTitleDeleted"), false);
    if (const XmlElement *view = chart->child(nsC(), u"view3D")) {
        model.view3D.present = true;
        model.view3D.rotX = int(numVal(view->child(nsC(), u"rotX"), 15));
        model.view3D.rotY = int(numVal(view->child(nsC(), u"rotY"), 20));
        model.view3D.hPercent = int(numVal(view->child(nsC(), u"hPercent"), 100));
        model.view3D.depthPercent = int(numVal(view->child(nsC(), u"depthPercent"), 100));
        model.view3D.rightAngleAxes = boolVal(view->child(nsC(), u"rAngAx"), true);
        model.view3D.perspective = int(numVal(view->child(nsC(), u"perspective"), 30));
    }
    model.floor = Read::shapeFormat(chart->child(nsC(), u"floor") != nullptr ? chart->child(nsC(), u"floor")->child(nsC(), u"spPr") : nullptr, ctx);
    model.sideWall = Read::shapeFormat(chart->child(nsC(), u"sideWall") != nullptr ? chart->child(nsC(), u"sideWall")->child(nsC(), u"spPr") : nullptr, ctx);
    model.backWall = Read::shapeFormat(chart->child(nsC(), u"backWall") != nullptr ? chart->child(nsC(), u"backWall")->child(nsC(), u"spPr") : nullptr, ctx);
    model.plotLayout = Read::manualLayout(plotArea->child(nsC(), u"layout"));
    model.plotShape = Read::shapeFormat(plotArea->child(nsC(), u"spPr"), ctx);
    // Axes, plots, then every plot's series in the order the file draws them.
    for (const XmlElement *e : plotArea->elements()) {
        if (isAxisElement(*e)) {
            model.axes.append(axisOf(*e, ctx));
        }
    }
    QList<Series> series;
    for (const XmlElement *e : plotsOf(*plotArea)) {
        const int plotIndex = int(model.plots.size());
        model.plots.append(plotOf(*e, ctx));
        for (const XmlElement *ser : e->elements(nsC(), u"ser")) {
            Series s = Read::seriesOf(*ser, e->name, ctx);
            s.plot = plotIndex;
            series.append(s);
        }
    }
    std::stable_sort(series.begin(), series.end(), [](const Series &a, const Series &b) { return a.order < b.order; });
    model.series = series;
    if (const XmlElement *legend = chart->child(nsC(), u"legend")) {
        model.legend.present = true;
        model.legend.position = val(legend->child(nsC(), u"legendPos"), QStringLiteral("r"));
        model.legend.overlay = boolVal(legend->child(nsC(), u"overlay"), false);
        model.legend.shape = Read::shapeFormat(legend->child(nsC(), u"spPr"), ctx);
        model.legend.text = Read::textStyle(legend->child(nsC(), u"txPr"), ctx);
        model.legend.layout = Read::manualLayout(legend->child(nsC(), u"layout"));
        for (const XmlElement *entry : legend->elements(nsC(), u"legendEntry")) {
            if (boolVal(entry->child(nsC(), u"delete"), false)) {
                model.legend.deletedEntries.append(int(numVal(entry->child(nsC(), u"idx"), 0)));
            }
        }
    }
    if (const XmlElement *table = plotArea->child(nsC(), u"dTable")) {
        model.dataTable.present = true;
        model.dataTable.horizontalBorder = boolVal(table->child(nsC(), u"showHorzBorder"), true);
        model.dataTable.verticalBorder = boolVal(table->child(nsC(), u"showVertBorder"), true);
        model.dataTable.outline = boolVal(table->child(nsC(), u"showOutline"), true);
        model.dataTable.legendKeys = boolVal(table->child(nsC(), u"showKeys"), true);
        model.dataTable.shape = Read::shapeFormat(table->child(nsC(), u"spPr"), ctx);
        model.dataTable.text = Read::textStyle(table->child(nsC(), u"txPr"), ctx);
    }
    model.plotVisibleOnly = boolVal(chart->child(nsC(), u"plotVisOnly"), true);
    model.blanksAs = val(chart->child(nsC(), u"dispBlanksAs"), QStringLiteral("gap"));
    model.showLabelsOverMax = boolVal(chart->child(nsC(), u"showDLblsOverMax"), true);
    return model;
}

Model readModel(const QByteArray &chartXml, const ReadOptions &options)
{
    const Ooxml::XmlElementPtr root = Ooxml::parseXml(chartXml);
    return root ? readModel(*root, options) : Model();
}

} // namespace QindaOffice::Chart
