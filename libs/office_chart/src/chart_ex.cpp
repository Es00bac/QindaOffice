// SPDX-License-Identifier: GPL-3.0-or-later
#include "chart_ex.h"
#include "chart_ex_series.h"
#include "chart_read_internal.h"
#include <QHash>
#include <QSet>
#include <cmath>

namespace QindaOffice::Chart::Ex {
using Ooxml::XmlElement;
using Ooxml::XmlElementPtr;
namespace {
const XmlElement *child(const XmlElement *e, QStringView name) { return e ? e->child(ns(), name) : nullptr; }
QString attr(const XmlElement *e, QStringView name, const QString &fallback = {}) { return e ? e->attr(name, fallback) : fallback; }
QString text(const XmlElement *e) { return e ? e->text() : QString(); }
bool flag(const XmlElement *e, QStringView name, bool fallback) { const auto v = attr(e, name); return v.isEmpty() ? fallback : v == u"1" || v == u"true"; }
std::optional<double> number(const XmlElement *e, QStringView name)
{
    bool ok = false; const double v = attr(e, name).toDouble(&ok);
    return ok && std::isfinite(v) ? std::optional<double>(v) : std::nullopt;
}
QString titleText(const XmlElement *e, QString *formula = nullptr)
{
    const auto *tx = child(e, u"tx");
    const auto *data = child(tx, u"txData");
    if (data) { if (formula) *formula = text(child(data, u"f")); return text(child(data, u"v")); }
    const QString rich = text(child(tx, u"rich"));
    if (!rich.isEmpty()) return rich;
    // Some producers store the title's rich text in txPr without a tx node.
    return e && e->name == u"title" ? text(child(e, u"txPr")) : QString();
}
ModernOptions optionsOf(const XmlElement *layout)
{
    ModernOptions o;
    const auto *bin = child(layout, u"binning");
    o.binWidth = child(bin, u"binSize") ? std::optional<double>(text(child(bin, u"binSize")).toDouble()) : std::nullopt;
    o.binCount = text(child(bin, u"binCount")).toInt();
    o.underflow = number(bin, u"underflow"); o.overflow = number(bin, u"overflow");
    o.closedRight = attr(bin, u"intervalClosed") != u"l";
    o.aggregateCategories = child(layout, u"aggregation") != nullptr;
    o.inclusiveMedian = attr(child(layout, u"statistics"), u"quartileMethod") == u"inclusive";
    const auto *visible = child(layout, u"visibility");
    o.showMean = flag(visible, u"meanMarker", true); o.showMeanLine = flag(visible, u"meanLine", false);
    o.showOutliers = flag(visible, u"outliers", true); o.showInnerPoints = flag(visible, u"nonoutliers", false);
    o.connectors = flag(visible, u"connectorLines", true);
    const auto *totals = child(layout, u"subtotals");
    if (totals) for (const auto *idx : totals->elements(ns(), u"idx")) o.totals.append(idx->attr(u"val").toInt());
    o.parentLabels = attr(child(layout, u"parentLabelLayout"), u"val", QStringLiteral("banner"));
    return o;
}
LabelFormat labelFormat(const XmlElement *element, const Read::Ctx &ctx, LabelFormat base)
{
    if (!element) return base;
    if (const auto *fmt = child(element, u"numFmt")) base.numFmt = Read::numberFormat(fmt);
    if (const auto *shape = child(element, u"spPr")) {
        const auto own = Read::shapeFormat(shape, ctx);
        base.shape.present = true;
        if (!own.fill.isAuto()) base.shape.fill = own.fill;
        if (own.line.kind != Stroke::Kind::Auto || own.line.width >= 0) base.shape.line = own.line;
        base.shape.shadow = base.shape.shadow || own.shadow;
    }
    if (const auto *style = child(element, u"txPr")) {
        const auto own = Read::textStyle(style, ctx); base.text.present = true;
        if (!own.family.isEmpty()) base.text.family = own.family;
        if (own.size > 0) base.text.size = own.size;
        if (own.bold >= 0) base.text.bold = own.bold;
        if (own.italic >= 0) base.text.italic = own.italic;
        if (!own.underline.isEmpty()) base.text.underline = own.underline;
        if (own.color.isValid()) base.text.color = own.color;
        if (own.rotation) base.text.rotation = own.rotation;
        if (!own.vert.isEmpty()) base.text.vert = own.vert;
    }
    if (element->hasAttribute({}, u"pos")) base.position = element->attr(u"pos");
    if (const auto *separator = child(element, u"separator")) base.separator = separator->text();
    const auto *visible = child(element, u"visibility");
    base.showValue = flag(visible, u"value", base.showValue);
    base.showCategory = flag(visible, u"categoryName", base.showCategory);
    base.showSeries = flag(visible, u"seriesName", base.showSeries);
    return base;
}
DataLabels labelsOf(const XmlElement *element, const Read::Ctx &ctx, bool hierarchy)
{
    DataLabels labels;
    if (!element) return labels;
    labels.present = true;
    LabelFormat defaults; defaults.showCategory = hierarchy; defaults.showValue = !hierarchy;
    labels.format = labelFormat(element, ctx, defaults);
    for (const auto *item : element->elements(ns(), u"dataLabel")) {
        bool valid = false; const int index = item->attr(u"idx").toInt(&valid);
        if (!valid || index < 0) continue;
        PointLabel point; point.index = index; point.format = labelFormat(item, ctx, labels.format); labels.points.append(point);
    }
    for (const auto *item : element->elements(ns(), u"dataLabelHidden")) {
        bool valid = false; const int index = item->attr(u"idx").toInt(&valid);
        if (!valid || index < 0) continue;
        bool found = false;
        for (auto &point : labels.points) if (point.index == index) { point.deleted = true; found = true; }
        if (!found) { PointLabel point; point.index = index; point.deleted = true; labels.points.append(point); }
    }
    const auto shown = [](const LabelFormat &format) { return format.showValue || format.showCategory || format.showSeries; };
    bool any = shown(labels.format);
    for (const auto &point : labels.points) any |= !point.deleted && shown(point.format);
    labels.deleted = !any;
    return labels;
}
PlotKind kind(const QString &id)
{
    if (id == u"boxWhisker") return PlotKind::BoxWhisker;
    if (id == u"waterfall") return PlotKind::Waterfall;
    if (id == u"funnel") return PlotKind::Funnel;
    if (id == u"treemap") return PlotKind::Treemap;
    if (id == u"sunburst") return PlotKind::Sunburst;
    return PlotKind::Histogram;
}
QStringList strings(const XmlElement *level)
{
    QStringList out;
    if (!level) return out;
    const int count = qBound(0, level->attr(u"ptCount").toInt(), 2000000);
    out.resize(count);
    for (const auto *pt : level->elements(ns(), u"pt")) {
        bool ok = false; const int i = pt->attr(u"idx").toInt(&ok);
        if (ok && i >= 0 && i < count) out[i] = pt->text();
    }
    return out;
}
void dataOf(const XmlElement *data, Series &s, bool hierarchy)
{
    if (!data) return;
    const XmlElement *value = nullptr, *fallback = nullptr;
    const QString wanted = hierarchy ? QStringLiteral("size") : QStringLiteral("val");
    for (const auto *dim : data->elements()) {
        if (dim->ns != ns()) continue;
        const auto levels = dim->elements(ns(), u"lvl");
        if (dim->name == u"strDim" && dim->attr(u"type") == u"cat") {
            s.categoryFormula = text(child(dim, u"f"));
            s.categories = levels.isEmpty() ? QStringList() : strings(levels.first());
            s.outerLevels.clear(); s.categoryNumbers.clear();
            for (qsizetype i = 1; i < levels.size(); ++i) s.outerLevels.append(strings(levels[i]));

        } else if (dim->name == u"numDim" && (dim->attr(u"type") == u"val" || dim->attr(u"type") == u"size")) {
            if (!fallback) fallback = dim;
            if (dim->attr(u"type") == wanted && !value) value = dim;
        }
    }
    if (!value) value = fallback;
    if (!value) return;
    const auto *level = value->child(ns(), u"lvl");
    s.valueFormula = text(child(value, u"f")); s.valueFormat = attr(level, u"formatCode");
    if (s.nameFormula.isEmpty() && s.name.isEmpty()) { s.nameFormula = text(child(value, u"nf")); s.name = attr(level, u"name"); }
    for (const auto &v : strings(level)) { bool ok = false; const double n = v.toDouble(&ok); s.values.append(ok && std::isfinite(n) ? n : kNaN); }
}
}
Model read(const XmlElement &root, const ReadOptions &options)
{
    Model m;
    const auto *chart = child(&root, u"chart");
    const auto *area = child(chart, u"plotArea");
    const auto *region = child(area, u"plotAreaRegion");
    if (!region) return m;
    Read::Ctx ctx{options.theme.isValid() ? options.theme : Ooxml::defaultOfficeTheme(), options.colorMap};
    if (const auto *map = child(&root, u"clrMapOvr")) for (const auto &a : map->attributes) ctx.map.insert(a.name, a.value);
    for (int i = 1; i <= 6; ++i) {
        XmlElement accent(Xml::nsA(), QStringLiteral("schemeClr"));
        accent.setAttribute({}, QStringLiteral("val"), QStringLiteral("accent%1").arg(i));
        m.palette.append(ctx.color(&accent));
    }
    m.chartShape = Read::shapeFormat(child(&root, u"spPr"), ctx);
    m.plotShape = Read::shapeFormat(child(area, u"spPr"), ctx);
    m.text = Read::textStyle(child(&root, u"txPr"), ctx);
    if (const auto *title = child(chart, u"title")) {
        m.title.present = true; m.title.text = titleText(title, &m.title.formula); m.title.overlay = flag(title, u"overlay", false);
        m.title.shape = Read::shapeFormat(child(title, u"spPr"), ctx);
        m.title.style = Read::textStyle(child(title, u"txPr"), ctx);
    }
    if (const auto *legend = child(chart, u"legend")) {
        m.legend.present = true; m.legend.position = attr(legend, u"pos", QStringLiteral("b")); m.legend.overlay = flag(legend, u"overlay", false);
        m.legend.shape = Read::shapeFormat(child(legend, u"spPr"), ctx); m.legend.text = Read::textStyle(child(legend, u"txPr"), ctx);
    }
    QHash<quint32, const XmlElement *> data;
    if (const auto *all = child(&root, u"chartData")) for (const auto *d : all->elements(ns(), u"data"))
        if (const auto id = Detail::id(d, u"id")) data.insert(*id, d);
    const auto allSeries = region->elements(ns(), u"series"); QSet<int> pareto;
    for (int i = 0; i < allSeries.size(); ++i) if (allSeries[i]->attr(u"layoutId") == u"paretoLine" && !Detail::hidden(*allSeries[i])) {
        const int owner = Detail::owner(allSeries, i);
        if (owner >= 0 && Detail::editable(*allSeries[owner]) && allSeries[owner]->attr(u"layoutId") == u"clusteredColumn") pareto.insert(owner);
    }
    for (int rawIndex = 0; rawIndex < allSeries.size(); ++rawIndex) {
        const auto *ser = allSeries[rawIndex]; if (!Detail::editable(*ser)) continue;
        const QString layout = ser->attr(u"layoutId");
        Plot p; p.kind = pareto.contains(rawIndex) ? PlotKind::Pareto : kind(layout); p.element = p.kind == PlotKind::Pareto ? QStringLiteral("paretoLine") : layout; p.modern = optionsOf(child(ser, u"layoutPr"));
        for (const auto *id : ser->elements(ns(), u"axisId")) p.axisIds.append(id->text().toInt());
        p.varyColors = p.kind == PlotKind::Funnel;
        int plot = -1;
        for (int i = 0; i < m.plots.size(); ++i) if (m.plots[i].kind == p.kind) { plot = i; break; }
        if (plot < 0) { plot = int(m.plots.size()); m.plots.append(p); }
        Series s; s.index = int(m.series.size()); s.order = s.index; s.plot = plot; s.modern = p.modern;
        s.name = titleText(ser, &s.nameFormula);
        s.shape = Read::shapeFormat(child(ser, u"spPr"), ctx);
        for (const auto *pt : ser->elements(ns(), u"dataPt")) {
            PointFormat f; f.index = pt->attr(u"idx").toInt(); f.shape = Read::shapeFormat(child(pt, u"spPr"), ctx); s.points.append(f);
        }
        s.labels = labelsOf(child(ser, u"dataLabels"), ctx, p.kind == PlotKind::Treemap || p.kind == PlotKind::Sunburst);
        const auto dataId = Detail::dataId(*ser);
        dataOf(dataId ? data.value(*dataId) : nullptr, s, p.kind == PlotKind::Treemap || p.kind == PlotKind::Sunburst);
        m.series.append(s);
    }
    int valueAxisCount = 0;
    for (const auto *ax : area->elements(ns(), u"axis")) {
        Axis a; a.id = ax->attr(u"id").toInt(); a.deleted = flag(ax, u"hidden", false);
        const auto *scale = child(ax, u"valScaling");
        a.kind = scale ? Axis::Kind::Value : Axis::Kind::Category;
        a.position = scale ? (valueAxisCount++ > 0 ? QStringLiteral("r") : QStringLiteral("l")) : QStringLiteral("b");
        a.minorUnit = number(scale, u"minorUnit");
        a.min = number(scale, u"min"); a.max = number(scale, u"max"); a.majorUnit = number(scale, u"majorUnit");
        a.title.text = titleText(child(ax, u"title")); a.title.present = !a.title.text.isEmpty();
        a.majorGridlines = child(ax, u"majorGridlines"); a.minorGridlines = child(ax, u"minorGridlines");
        a.majorGridFormat = Read::shapeFormat(child(child(ax, u"majorGridlines"), u"spPr"), ctx);
        a.minorGridFormat = Read::shapeFormat(child(child(ax, u"minorGridlines"), u"spPr"), ctx);
        a.text = Read::textStyle(child(ax, u"txPr"), ctx);
        a.title.style = Read::textStyle(child(child(ax, u"title"), u"txPr"), ctx);
        a.numFmt = Read::numberFormat(child(ax, u"numFmt"));
        m.axes.append(a);
    }
    return m;
}
QList<SeriesRef> refs(const XmlElement &root)
{
    QList<SeriesRef> result;
    for (const auto &s : read(root, {}).series) result.append({s.index, s.name, s.nameFormula, s.categoryFormula, s.valueFormula, {}, {}});
    return result;
}
} // namespace QindaOffice::Chart::Ex
