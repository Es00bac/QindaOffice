// SPDX-License-Identifier: GPL-3.0-or-later
// Charts in QindaCalc (calc_charts.h, M105, D-122): the Format pane. The pane
// is QML; this is what it reads and writes for the element Current Selection
// names. `formatState(element)` answers a flat map of what the pane shows,
// `applyFormat(element, change)` takes the keys that changed. Element ids:
//   chartArea · plotArea · title · legend · dataTable
//   axis:<ph|pv|sh|sv> · axisTitle:<…> · grid:<…>:<major|minor>
//   series:<n> · labels:<n> · trend:<n> · errbars:<n>
// (n is the series' position in the chart's order; ph/pv/sh/sv the primary and
// secondary horizontal and vertical axes).

#include "calc_charts.h"

#include "calc_host.h"
#include "spreadsheet_document.h"

#include "chart_paint.h"

namespace QindaOffice::Apps::QindaCalc {

namespace Chart = QindaOffice::Chart;

namespace {

QString hex(const QColor &color)
{
    return color.isValid() ? color.name() : QString();
}

QString fillMode(const Chart::Fill &fill)
{
    switch (fill.kind) {
    case Chart::Fill::Kind::None:
        return QStringLiteral("none");
    case Chart::Fill::Kind::Solid:
        return QStringLiteral("solid");
    case Chart::Fill::Kind::Auto:
        return QStringLiteral("auto");
    default:
        return QStringLiteral("other"); // gradient, pattern, picture: shown, kept until changed
    }
}

QColor firstColor(const Chart::Fill &fill, const QColor &fallback)
{
    if (fill.kind == Chart::Fill::Kind::Solid && fill.color.isValid()) {
        return fill.color;
    }
    if (!fill.stops.isEmpty() && fill.stops.first().color.isValid()) {
        return fill.stops.first().color;
    }
    return fill.color.isValid() ? fill.color : fallback;
}

void putShape(QVariantMap &out, const Chart::ShapeFormat &shape, bool withLine, const QColor &autoFill = QColor(), const QColor &autoLine = QColor())
{
    out.insert(QStringLiteral("fillMode"), fillMode(shape.fill));
    out.insert(QStringLiteral("fillColor"), hex(firstColor(shape.fill, autoFill.isValid() ? autoFill : QColor(Qt::white))));
    if (withLine) {
        const Chart::Stroke &line = shape.line;
        out.insert(QStringLiteral("lineMode"), line.kind == Chart::Stroke::Kind::None ? QStringLiteral("none")
                                                : line.kind == Chart::Stroke::Kind::Solid ? QStringLiteral("solid") : QStringLiteral("auto"));
        out.insert(QStringLiteral("lineColor"), hex(line.color.isValid() ? line.color : (autoLine.isValid() ? autoLine : QColor(0x80, 0x80, 0x80))));
        out.insert(QStringLiteral("lineWidth"), line.width > 0 ? line.width : 0.75);
    }
}

Chart::Fill fillFrom(const Chart::Fill &old, const QVariantMap &change)
{
    Chart::Fill fill = old;
    const QString mode = change.value(QStringLiteral("fillMode")).toString();
    const bool colored = change.contains(QStringLiteral("fillColor"));
    if (mode == u"auto") {
        fill = Chart::Fill();
    } else if (mode == u"none") {
        fill = Chart::Fill();
        fill.kind = Chart::Fill::Kind::None;
    } else if (mode == u"solid" || colored) {
        fill = Chart::Fill();
        fill.kind = Chart::Fill::Kind::Solid;
        fill.color = QColor(change.value(QStringLiteral("fillColor"), hex(firstColor(old, QColor(0x44, 0x72, 0xC4)))).toString());
    }
    return fill;
}

Chart::Stroke strokeFrom(const Chart::Stroke &old, const QVariantMap &change)
{
    Chart::Stroke line = old;
    const QString mode = change.value(QStringLiteral("lineMode")).toString();
    const bool colored = change.contains(QStringLiteral("lineColor"));
    if (mode == u"auto") {
        line = Chart::Stroke();
    } else if (mode == u"none") {
        line.kind = Chart::Stroke::Kind::None;
    } else if (mode == u"solid" || colored || change.contains(QStringLiteral("lineWidth"))) {
        line.kind = Chart::Stroke::Kind::Solid;
        if (colored || !line.color.isValid()) {
            line.color = QColor(change.value(QStringLiteral("lineColor"), QStringLiteral("#808080")).toString());
        }
    }
    if (change.contains(QStringLiteral("lineWidth"))) {
        line.width = change.value(QStringLiteral("lineWidth")).toDouble();
    }
    return line;
}

bool hasFillKeys(const QVariantMap &change)
{
    return change.contains(QStringLiteral("fillMode")) || change.contains(QStringLiteral("fillColor"));
}

bool hasLineKeys(const QVariantMap &change)
{
    return change.contains(QStringLiteral("lineMode")) || change.contains(QStringLiteral("lineColor")) || change.contains(QStringLiteral("lineWidth"));
}

std::optional<Chart::AxisRole> roleOf(const QString &key)
{
    if (key == u"ph") return Chart::AxisRole::PrimaryHorizontal;
    if (key == u"pv") return Chart::AxisRole::PrimaryVertical;
    if (key == u"sh") return Chart::AxisRole::SecondaryHorizontal;
    if (key == u"sv") return Chart::AxisRole::SecondaryVertical;
    return std::nullopt;
}

QString plotKindName(Chart::PlotKind kind)
{
    switch (kind) {
    case Chart::PlotKind::Bar: return QStringLiteral("bar");
    case Chart::PlotKind::Line: return QStringLiteral("line");
    case Chart::PlotKind::Area: return QStringLiteral("area");
    case Chart::PlotKind::Pie: return QStringLiteral("pie");
    case Chart::PlotKind::Doughnut: return QStringLiteral("doughnut");
    case Chart::PlotKind::OfPie: return QStringLiteral("ofPie");
    case Chart::PlotKind::Scatter: return QStringLiteral("scatter");
    case Chart::PlotKind::Bubble: return QStringLiteral("bubble");
    case Chart::PlotKind::Radar: return QStringLiteral("radar");
    case Chart::PlotKind::Stock: return QStringLiteral("stock");
    case Chart::PlotKind::Surface: return QStringLiteral("surface");
    case Chart::PlotKind::Histogram: return QStringLiteral("histogram");
    case Chart::PlotKind::Pareto: return QStringLiteral("pareto");
    case Chart::PlotKind::BoxWhisker: return QStringLiteral("boxWhisker");
    case Chart::PlotKind::Waterfall: return QStringLiteral("waterfall");
    case Chart::PlotKind::Funnel: return QStringLiteral("funnel");
    case Chart::PlotKind::Treemap: return QStringLiteral("treemap");
    case Chart::PlotKind::Sunburst: return QStringLiteral("sunburst");
    }
    return {};
}

QVariant optionalNumber(const std::optional<double> &value)
{
    return value ? QVariant(*value) : QVariant();
}

} // namespace

QVariantMap CalcCharts::formatState(const QString &element) const
{
    const Chart::Model model = currentModel();
    if (model.isEmpty()) {
        return {};
    }
    const QStringList parts = element.split(QLatin1Char(':'));
    const QString kind = parts.value(0);
    QVariantMap out{{QStringLiteral("kind"), kind}, {QStringLiteral("element"), element}};
    const int n = parts.size() > 1 ? parts.at(1).toInt() : -1;
    if (kind == u"chartArea") {
        putShape(out, model.chartShape, true, Qt::white, QColor(0xD9, 0xD9, 0xD9));
    } else if (kind == u"plotArea") {
        putShape(out, model.plotShape, false, Qt::white);
    } else if (kind == u"title") {
        out.insert(QStringLiteral("text"), model.title.text);
        out.insert(QStringLiteral("overlay"), model.title.overlay);
    } else if (kind == u"legend") {
        out.insert(QStringLiteral("position"), model.legend.present ? model.legend.position : QStringLiteral("none"));
        out.insert(QStringLiteral("overlay"), model.legend.overlay);
    } else if (kind == u"dataTable") {
        out.insert(QStringLiteral("legendKeys"), model.dataTable.legendKeys);
    } else if (kind == u"axis" || kind == u"axisTitle" || kind == u"grid") {
        const auto role = roleOf(parts.value(1));
        const Chart::Axis *axis = role ? Chart::axisOfRole(model, *role) : nullptr;
        if (axis == nullptr) {
            return out;
        }
        if (kind == u"axisTitle") {
            out.insert(QStringLiteral("text"), axis->title.text);
        } else if (kind == u"grid") {
            const bool major = parts.value(2) == u"major";
            out.insert(QStringLiteral("visible"), major ? axis->majorGridlines : axis->minorGridlines);
        } else {
            out.insert(QStringLiteral("modern"), Chart::isModern(model.plots.first().kind));
            out.insert(QStringLiteral("axisKind"), axis->kind == Chart::Axis::Kind::Value ? QStringLiteral("value")
                                                    : axis->kind == Chart::Axis::Kind::Date ? QStringLiteral("date") : QStringLiteral("category"));
            out.insert(QStringLiteral("visible"), !axis->deleted);
            out.insert(QStringLiteral("min"), optionalNumber(axis->min));
            out.insert(QStringLiteral("max"), optionalNumber(axis->max));
            out.insert(QStringLiteral("major"), optionalNumber(axis->majorUnit));
            out.insert(QStringLiteral("minor"), optionalNumber(axis->minorUnit));
            out.insert(QStringLiteral("logScale"), axis->logBase > 0);
            out.insert(QStringLiteral("logBase"), axis->logBase > 0 ? axis->logBase : 10.0);
            out.insert(QStringLiteral("reversed"), axis->reversed);
            out.insert(QStringLiteral("crosses"), axis->crossesAt ? QStringLiteral("at") : axis->crosses);
            out.insert(QStringLiteral("crossesAt"), axis->crossesAt.value_or(0));
            out.insert(QStringLiteral("numberFormat"), axis->numFmt.code);
            out.insert(QStringLiteral("sourceLinked"), axis->numFmt.sourceLinked || !axis->numFmt.present);
            out.insert(QStringLiteral("tickLabels"), axis->tickLabelPosition);
            out.insert(QStringLiteral("majorTick"), axis->majorTick);
            out.insert(QStringLiteral("minorTick"), axis->minorTick);
            out.insert(QStringLiteral("displayUnit"), axis->displayUnit);
            out.insert(QStringLiteral("displayUnitLabel"), axis->displayUnitLabel);
        }
    } else if (n >= 0 && n < model.series.size()) {
        const Chart::Series &series = model.series.at(n);
        const Chart::Plot &plot = model.plots.value(series.plot);
        if (kind == u"series") {
            out.insert(QStringLiteral("plotKind"), plotKindName(plot.kind));
            putShape(out, series.shape, true, Chart::automaticSeriesColor(model, n), Chart::automaticSeriesColor(model, n));
            out.insert(QStringLiteral("hasFill"), plot.kind != Chart::PlotKind::Line && plot.kind != Chart::PlotKind::Stock && plot.kind != Chart::PlotKind::Scatter);
            out.insert(QStringLiteral("hasMarker"), plot.kind == Chart::PlotKind::Line || plot.kind == Chart::PlotKind::Scatter
                                                       || (plot.kind == Chart::PlotKind::Radar));
            out.insert(QStringLiteral("markerSymbol"), series.marker.symbol.isEmpty() ? QStringLiteral("auto") : series.marker.symbol);
            out.insert(QStringLiteral("markerSize"), series.marker.size);
            out.insert(QStringLiteral("hasSmooth"), plot.kind == Chart::PlotKind::Line || plot.kind == Chart::PlotKind::Scatter);
            out.insert(QStringLiteral("smooth"), series.smooth);
            out.insert(QStringLiteral("isBar"), plot.kind == Chart::PlotKind::Bar);
            out.insert(QStringLiteral("gapWidth"), plot.gapWidth);
            out.insert(QStringLiteral("overlap"), plot.overlap);
            out.insert(QStringLiteral("hasVary"), plot.kind == Chart::PlotKind::Bar || plot.kind == Chart::PlotKind::Line || plot.kind == Chart::PlotKind::Scatter);
            out.insert(QStringLiteral("varyColors"), plot.varyColors);
            out.insert(QStringLiteral("isPie"), plot.kind == Chart::PlotKind::Pie || plot.kind == Chart::PlotKind::Doughnut || plot.kind == Chart::PlotKind::OfPie);
            out.insert(QStringLiteral("isDoughnut"), plot.kind == Chart::PlotKind::Doughnut);
            out.insert(QStringLiteral("firstSliceAngle"), plot.firstSliceAngle);
            out.insert(QStringLiteral("holeSize"), plot.holeSize);
            out.insert(QStringLiteral("explosion"), series.explosion);
            out.insert(QStringLiteral("modernKind"), Chart::isModern(plot.kind) ? plotKindName(plot.kind) : QString());
            const auto o = series.modern.value_or(plot.modern);
            out.insert(QStringLiteral("binMode"), o.aggregateCategories ? 3 : o.binWidth ? 1 : o.binCount > 0 ? 2 : 0);
            out.insert(QStringLiteral("binWidth"), o.binWidth.value_or(1));
            out.insert(QStringLiteral("binCount"), o.binCount > 0 ? o.binCount : 10);
            out.insert(QStringLiteral("underflow"), optionalNumber(o.underflow)); out.insert(QStringLiteral("overflow"), optionalNumber(o.overflow));
            out.insert(QStringLiteral("inclusiveMedian"), o.inclusiveMedian);
            out.insert(QStringLiteral("showMean"), o.showMean); out.insert(QStringLiteral("showMeanLine"), o.showMeanLine);
            out.insert(QStringLiteral("showOutliers"), o.showOutliers); out.insert(QStringLiteral("showInnerPoints"), o.showInnerPoints);
            out.insert(QStringLiteral("connectors"), o.connectors); out.insert(QStringLiteral("parentLabels"), o.parentLabels);
            QStringList totals; for (int point : o.totals) totals.append(QString::number(point + 1));
            out.insert(QStringLiteral("totals"), totals.join(QStringLiteral(", ")));
        } else if (kind == u"labels") {
            out.insert(QStringLiteral("modern"), Chart::isModern(plot.kind));
            const Chart::LabelFormat &format = series.labels.format;
            out.insert(QStringLiteral("show"), series.labels.anyShown());
            out.insert(QStringLiteral("value"), format.showValue);
            out.insert(QStringLiteral("category"), format.showCategory);
            out.insert(QStringLiteral("series"), format.showSeries);
            out.insert(QStringLiteral("percent"), format.showPercent);
            out.insert(QStringLiteral("bubbleSize"), format.showBubbleSize);
            out.insert(QStringLiteral("legendKey"), format.showLegendKey);
            out.insert(QStringLiteral("position"), format.position);
            out.insert(QStringLiteral("positions"), Chart::allowedLabelPositions(plot));
            out.insert(QStringLiteral("separator"), format.separator);
            out.insert(QStringLiteral("numberFormat"), format.numFmt.code);
            out.insert(QStringLiteral("leaderLines"), series.labels.leaderLines);
            out.insert(QStringLiteral("hasPercent"), plot.kind == Chart::PlotKind::Pie || plot.kind == Chart::PlotKind::Doughnut || plot.kind == Chart::PlotKind::OfPie);
            out.insert(QStringLiteral("hasBubble"), plot.kind == Chart::PlotKind::Bubble);
        } else if (kind == u"trend" && !series.trendlines.isEmpty()) {
            const Chart::Trendline &line = series.trendlines.first();
            out.insert(QStringLiteral("type"), line.type);
            out.insert(QStringLiteral("order"), line.order);
            out.insert(QStringLiteral("period"), line.period);
            out.insert(QStringLiteral("forward"), line.forward);
            out.insert(QStringLiteral("backward"), line.backward);
            out.insert(QStringLiteral("interceptSet"), line.intercept.has_value());
            out.insert(QStringLiteral("intercept"), line.intercept.value_or(0));
            out.insert(QStringLiteral("equation"), line.displayEquation);
            out.insert(QStringLiteral("rSquared"), line.displayRSquared);
        } else if (kind == u"errbars" && !series.errorBars.isEmpty()) {
            const Chart::ErrorBars &bars = series.errorBars.first();
            out.insert(QStringLiteral("xy"), plot.kind == Chart::PlotKind::Scatter || plot.kind == Chart::PlotKind::Bubble);
            out.insert(QStringLiteral("direction"), bars.direction.isEmpty() ? QStringLiteral("y") : bars.direction);
            out.insert(QStringLiteral("barType"), bars.barType);
            out.insert(QStringLiteral("valueType"), bars.valueType);
            out.insert(QStringLiteral("value"), bars.value);
            out.insert(QStringLiteral("noEndCap"), bars.noEndCap);
            out.insert(QStringLiteral("plusFormula"), bars.plusFormula);
            out.insert(QStringLiteral("minusFormula"), bars.minusFormula);
        }
    }
    return out;
}

QString CalcCharts::applyFormat(const QString &element, const QVariantMap &changes)
{
    const Chart::Model model = currentModel();
    if (model.isEmpty() || changes.isEmpty()) {
        return model.isEmpty() ? tr("Select a chart first.") : QString();
    }
    const QStringList parts = element.split(QLatin1Char(':'));
    const QString kind = parts.value(0);
    const int n = parts.size() > 1 ? parts.at(1).toInt() : -1;
    const auto has = [&changes](const char *key) { return changes.contains(QLatin1String(key)); };
    const auto text = [&changes](const char *key) { return changes.value(QLatin1String(key)).toString(); };
    const auto number = [&changes](const char *key) { return changes.value(QLatin1String(key)).toDouble(); };
    const auto flag = [&changes](const char *key) { return changes.value(QLatin1String(key)).toBool(); };
    Edit edit;
    QString what = tr("Format chart");
    if (kind == u"chartArea") {
        const Chart::ShapeFormat old = model.chartShape;
        edit = [=](Chart::Doc &doc) {
            bool ok = true;
            if (hasFillKeys(changes)) {
                ok = doc.setChartAreaFill(fillFrom(old.fill, changes)) && ok;
            }
            if (hasLineKeys(changes)) {
                ok = doc.setChartAreaLine(strokeFrom(old.line, changes)) && ok;
            }
            return ok;
        };
    } else if (kind == u"plotArea") {
        const Chart::ShapeFormat old = model.plotShape;
        edit = [=](Chart::Doc &doc) { return doc.setPlotAreaFill(fillFrom(old.fill, changes)); };
    } else if (kind == u"title") {
        const bool overlay = has("overlay") ? flag("overlay") : model.title.overlay;
        const QString value = has("text") ? text("text") : QString();
        edit = [=](Chart::Doc &doc) { return doc.setChartTitle(overlay ? Chart::TitleMode::Overlay : Chart::TitleMode::Above, value); };
    } else if (kind == u"legend") {
        const QString position = has("position") ? text("position") : (model.legend.present ? model.legend.position : QStringLiteral("none"));
        const bool overlay = has("overlay") ? flag("overlay") : model.legend.overlay;
        edit = [=](Chart::Doc &doc) {
            Chart::LegendMode mode = Chart::LegendMode::Right;
            if (position == u"none") {
                mode = Chart::LegendMode::None;
            } else if (position == u"t") {
                mode = Chart::LegendMode::Top;
            } else if (position == u"b") {
                mode = Chart::LegendMode::Bottom;
            } else if (position == u"l") {
                mode = overlay ? Chart::LegendMode::OverlayLeft : Chart::LegendMode::Left;
            } else if (position == u"tr") {
                mode = Chart::LegendMode::TopRight;
            } else {
                mode = overlay ? Chart::LegendMode::OverlayRight : Chart::LegendMode::Right;
            }
            return doc.setLegend(mode);
        };
    } else if (kind == u"dataTable") {
        const bool keys = flag("legendKeys");
        edit = [=](Chart::Doc &doc) { return doc.setDataTable(true, keys); };
    } else if (kind == u"axisTitle" || kind == u"grid" || kind == u"axis") {
        const auto role = roleOf(parts.value(1));
        if (!role) {
            return tr("That element is gone.");
        }
        const Chart::AxisRole r = *role;
        const Chart::Axis *current = Chart::axisOfRole(model, r);
        if (current == nullptr) {
            return tr("That axis is gone.");
        }
        const Chart::Axis old = *current;
        const bool major = parts.value(2) == u"major";
        edit = [=](Chart::Doc &doc) {
            bool ok = true;
            if (kind == u"axisTitle") {
                return doc.setAxisTitle(r, text("text"));
            }
            if (kind == u"grid") {
                return doc.setGridlines(r, major ? flag("visible") : old.majorGridlines, major ? old.minorGridlines : flag("visible"));
            }
            if (has("visible")) {
                ok = doc.setAxisVisible(r, flag("visible")) && ok;
            }
            if (has("min")) {
                ok = doc.setAxisMin(r, changes.value(QStringLiteral("min")).isNull() ? std::nullopt : std::optional<double>(number("min"))) && ok;
            }
            if (has("max")) {
                ok = doc.setAxisMax(r, changes.value(QStringLiteral("max")).isNull() ? std::nullopt : std::optional<double>(number("max"))) && ok;
            }
            if (has("major")) {
                ok = doc.setAxisMajorUnit(r, changes.value(QStringLiteral("major")).isNull() ? std::nullopt : std::optional<double>(number("major"))) && ok;
            }
            if (has("minor")) {
                ok = doc.setAxisMinorUnit(r, changes.value(QStringLiteral("minor")).isNull() ? std::nullopt : std::optional<double>(number("minor"))) && ok;
            }
            if (has("logScale") || has("logBase")) {
                const bool on = has("logScale") ? flag("logScale") : old.logBase > 0;
                ok = doc.setAxisLogBase(r, on ? qMax(2.0, has("logBase") ? number("logBase") : (old.logBase > 0 ? old.logBase : 10.0)) : 0) && ok;
            }
            if (has("reversed")) {
                ok = doc.setAxisReversed(r, flag("reversed")) && ok;
            }
            if (has("crosses") || has("crossesAt")) {
                const QString crosses = has("crosses") ? text("crosses") : (old.crossesAt ? QStringLiteral("at") : old.crosses);
                ok = doc.setAxisCrosses(r, crosses, crosses == u"at" ? std::optional<double>(has("crossesAt") ? number("crossesAt") : old.crossesAt.value_or(0)) : std::nullopt) && ok;
            }
            if (has("numberFormat") || has("sourceLinked")) {
                ok = doc.setAxisNumberFormat(r, has("numberFormat") ? text("numberFormat") : old.numFmt.code, has("sourceLinked") ? flag("sourceLinked") : old.numFmt.sourceLinked) && ok;
            }
            if (has("tickLabels")) {
                ok = doc.setAxisTickLabels(r, text("tickLabels")) && ok;
            }
            if (has("majorTick") || has("minorTick")) {
                ok = doc.setAxisTickMarks(r, has("majorTick") ? text("majorTick") : old.majorTick, has("minorTick") ? text("minorTick") : old.minorTick) && ok;
            }
            if (has("displayUnit") || has("displayUnitLabel")) {
                ok = doc.setDisplayUnits(r, has("displayUnit") ? text("displayUnit") : old.displayUnit, has("displayUnitLabel") ? flag("displayUnitLabel") : old.displayUnitLabel) && ok;
            }
            return ok;
        };
        what = tr("Format axis");
    } else if (n >= 0 && n < model.series.size()) {
        const Chart::Series series = model.series.at(n);
        const int plotIndex = series.plot;
        const Chart::Plot plot = model.plots.value(plotIndex);
        if (kind == u"series") {
            edit = [=](Chart::Doc &doc) {
                bool ok = true;
                if (hasFillKeys(changes)) {
                    ok = doc.setSeriesFill(n, fillFrom(series.shape.fill, changes)) && ok;
                }
                if (hasLineKeys(changes)) {
                    ok = doc.setSeriesLine(n, strokeFrom(series.shape.line, changes)) && ok;
                }
                if (Chart::isModern(plot.kind) && (has("binMode") || has("binWidth") || has("binCount") || has("underflow") || has("overflow")
                    || has("inclusiveMedian") || has("showMean") || has("showMeanLine") || has("showOutliers") || has("showInnerPoints")
                    || has("connectors") || has("parentLabels") || has("totals"))) {
                    auto o = series.modern.value_or(plot.modern);
                    if (has("binMode")) { o.binWidth.reset(); o.binCount = 0; o.aggregateCategories = int(number("binMode")) == 3;
                        if (int(number("binMode")) == 1) o.binWidth = 1;
                        if (int(number("binMode")) == 2) o.binCount = 10;
                    }
                    if (has("binWidth")) { o.binWidth = number("binWidth"); o.binCount = 0; }
                    if (has("binCount")) { o.binCount = int(number("binCount")); o.binWidth.reset(); }
                    if (has("underflow")) o.underflow = changes.value(QStringLiteral("underflow")).isNull() ? std::nullopt : std::optional<double>(number("underflow"));
                    if (has("overflow")) o.overflow = changes.value(QStringLiteral("overflow")).isNull() ? std::nullopt : std::optional<double>(number("overflow"));
                    if (has("inclusiveMedian")) o.inclusiveMedian = flag("inclusiveMedian");
                    if (has("showMean")) o.showMean = flag("showMean");
                    if (has("showMeanLine")) o.showMeanLine = flag("showMeanLine");
                    if (has("showOutliers")) o.showOutliers = flag("showOutliers");
                    if (has("showInnerPoints")) o.showInnerPoints = flag("showInnerPoints");
                    if (has("connectors")) o.connectors = flag("connectors");
                    if (has("parentLabels")) o.parentLabels = text("parentLabels");
                    if (has("totals")) {
                        o.totals.clear(); for (const auto &v : text("totals").split(u',', Qt::SkipEmptyParts)) {
                            bool valid = false; const int point = v.trimmed().toInt(&valid);
                            if (!valid || point < 1 || point > series.values.size()) return false;
                            if (!o.totals.contains(point - 1)) o.totals.append(point - 1);
                        }
                    }
                    ok = doc.setModernOptions(o, n) && ok;
                }
                if (has("markerSymbol") || has("markerSize")) {
                    const QString symbol = has("markerSymbol") ? (text("markerSymbol") == u"auto" ? QString() : text("markerSymbol")) : series.marker.symbol;
                    ok = doc.setSeriesMarker(n, symbol, has("markerSize") ? int(number("markerSize")) : series.marker.size) && ok;
                }
                if (has("smooth")) {
                    ok = doc.setSeriesSmooth(n, flag("smooth")) && ok;
                }
                if (has("gapWidth") || has("overlap")) {
                    ok = doc.setPlotGap(plotIndex, has("gapWidth") ? int(number("gapWidth")) : plot.gapWidth,
                                        has("overlap") ? std::optional<int>(int(number("overlap"))) : std::nullopt) && ok;
                }
                if (has("varyColors")) {
                    ok = doc.setVaryColors(plotIndex, flag("varyColors")) && ok;
                }
                if (has("firstSliceAngle") || has("holeSize") || has("explosion")) {
                    ok = doc.setPieOptions(plotIndex, has("firstSliceAngle") ? std::optional<int>(int(number("firstSliceAngle"))) : std::nullopt,
                                           has("holeSize") ? std::optional<int>(int(number("holeSize"))) : std::nullopt,
                                           has("explosion") ? std::optional<int>(int(number("explosion"))) : std::nullopt) && ok;
                }
                return ok;
            };
            what = tr("Format series");
        } else if (kind == u"labels") {
            edit = [=](Chart::Doc &doc) {
                if (has("show") && !flag("show")) {
                    return doc.setDataLabels(n, std::nullopt);
                }
                Chart::DataLabelOptions options;
                const Chart::LabelFormat &format = series.labels.format;
                const bool shown = series.labels.anyShown();
                const bool hierarchy = plot.kind == Chart::PlotKind::Treemap || plot.kind == Chart::PlotKind::Sunburst;
                options.value = has("value") ? flag("value") : (shown ? format.showValue : !hierarchy);
                options.category = has("category") ? flag("category") : (shown ? format.showCategory : hierarchy);
                options.series = has("series") ? flag("series") : (shown && format.showSeries);
                options.percent = has("percent") ? flag("percent") : (shown && format.showPercent);
                options.bubbleSize = has("bubbleSize") ? flag("bubbleSize") : (shown && format.showBubbleSize);
                options.legendKey = has("legendKey") ? flag("legendKey") : (shown && format.showLegendKey);
                options.position = has("position") ? text("position") : format.position;
                options.separator = has("separator") ? text("separator") : format.separator;
                options.numberFormat = has("numberFormat") ? text("numberFormat") : format.numFmt.code;
                options.leaderLines = has("leaderLines") ? flag("leaderLines") : series.labels.leaderLines;
                return doc.setDataLabels(n, options);
            };
            what = tr("Format data labels");
        } else if (kind == u"trend" && !series.trendlines.isEmpty()) {
            edit = [=](Chart::Doc &doc) {
                Chart::Trendline line = series.trendlines.first();
                if (has("type")) line.type = text("type");
                if (has("order")) line.order = int(number("order"));
                if (has("period")) line.period = int(number("period"));
                if (has("forward")) line.forward = number("forward");
                if (has("backward")) line.backward = number("backward");
                if (has("interceptSet") || has("intercept")) {
                    const bool set = has("interceptSet") ? flag("interceptSet") : line.intercept.has_value();
                    line.intercept = set ? std::optional<double>(has("intercept") ? number("intercept") : line.intercept.value_or(0)) : std::nullopt;
                }
                if (has("equation")) line.displayEquation = flag("equation");
                if (has("rSquared")) line.displayRSquared = flag("rSquared");
                return doc.setTrendline(n, line);
            };
            what = tr("Format trendline");
        } else if (kind == u"errbars" && !series.errorBars.isEmpty()) {
            edit = [=](Chart::Doc &doc) {
                const Chart::ErrorBars &old = series.errorBars.first();
                Chart::ErrorBarOptions options;
                options.direction = has("direction") ? text("direction") : old.direction;
                options.barType = has("barType") ? text("barType") : old.barType;
                options.valueType = has("valueType") ? text("valueType") : old.valueType;
                options.value = has("value") ? number("value") : old.value;
                options.noEndCap = has("noEndCap") ? flag("noEndCap") : old.noEndCap;
                options.plusFormula = has("plusFormula") ? text("plusFormula") : old.plusFormula;
                options.minusFormula = has("minusFormula") ? text("minusFormula") : old.minusFormula;
                return doc.setErrorBars(n, options);
            };
            what = tr("Format error bars");
        }
    }
    if (!edit) {
        return tr("That element has nothing to format.");
    }
    return this->change(edit, what) ? QString() : tr("That changes does not apply to this chart.");
}

} // namespace QindaOffice::Apps::QindaCalc
