// SPDX-License-Identifier: GPL-3.0-or-later
#include "chart_ex.h"
#include <QHash>
#include <QSet>
#include <cmath>

namespace QindaOffice::Chart::Ex {
using Ooxml::XmlElement;
using Ooxml::XmlElementPtr;
XmlElementPtr element(const QString &name) { return std::make_shared<XmlElement>(ns(), name); }
namespace {
void attribute(XmlElement &e, const QString &key, const QString &value) { e.setAttribute({}, key, value); }
XmlElementPtr value(const QString &name, const QString &v)
{
    auto e = element(name); attribute(*e, QStringLiteral("val"), v); return e;
}
XmlElementPtr literal(const QString &name, const QString &v)
{
    auto e = element(name); e->appendText(v); return e;
}
XmlElementPtr tx(const QString &text, const QString &formula = {})
{
    auto e = element(QStringLiteral("tx")); auto d = element(QStringLiteral("txData"));
    if (!formula.isEmpty()) d->appendElement(literal(QStringLiteral("f"), formula));
    d->appendElement(literal(QStringLiteral("v"), text)); e->appendElement(d); return e;
}
XmlElementPtr level(const QStringList &values, const QString &format = {})
{
    auto e = element(QStringLiteral("lvl")); attribute(*e, QStringLiteral("ptCount"), QString::number(values.size()));
    if (!format.isEmpty()) attribute(*e, QStringLiteral("formatCode"), format);
    for (int i = 0; i < values.size(); ++i) {
        if (values[i].isEmpty()) continue;
        auto p = literal(QStringLiteral("pt"), values[i]); attribute(*p, QStringLiteral("idx"), QString::number(i)); e->appendElement(p);
    }
    return e;
}
QStringList numbers(const QList<double> &values)
{
    QStringList out;
    for (double v : values) out.append(std::isfinite(v) ? QString::number(v, 'g', 17) : QString());
    return out;
}
XmlElementPtr data(const NewSeries &s, int id, bool hierarchy = false)
{
    auto e = element(QStringLiteral("data")); attribute(*e, QStringLiteral("id"), QString::number(id));
    if (!s.categories.isEmpty() || !s.categoryFormula.isEmpty()) {
        auto d = element(QStringLiteral("strDim")); attribute(*d, QStringLiteral("type"), QStringLiteral("cat"));
        if (!s.categoryFormula.isEmpty()) d->appendElement(literal(QStringLiteral("f"), s.categoryFormula));
        d->appendElement(level(s.categories));
        for (const auto &outer : s.outerLevels) d->appendElement(level(outer));
        e->appendElement(d);
    }
    auto d = element(QStringLiteral("numDim")); attribute(*d, QStringLiteral("type"), hierarchy ? QStringLiteral("size") : QStringLiteral("val"));
    if (!s.valueFormula.isEmpty()) d->appendElement(literal(QStringLiteral("f"), s.valueFormula));
    d->appendElement(level(numbers(s.values), s.valueFormat.isEmpty() ? QStringLiteral("General") : s.valueFormat));
    e->appendElement(d); return e;
}
XmlElementPtr layout(const QString &kind, const ModernOptions &o)
{
    auto e = element(QStringLiteral("layoutPr"));
    if (kind == u"treemap") e->appendElement(value(QStringLiteral("parentLabelLayout"), o.parentLabels));
    if (kind == u"boxWhisker" || kind == u"waterfall") {
        auto v = element(QStringLiteral("visibility"));
        for (const auto &pair : QList<std::pair<QString, bool>>{{QStringLiteral("connectorLines"), o.connectors}, {QStringLiteral("meanMarker"), o.showMean},
                  {QStringLiteral("meanLine"), o.showMeanLine}, {QStringLiteral("outliers"), o.showOutliers}, {QStringLiteral("nonoutliers"), o.showInnerPoints}})
            attribute(*v, pair.first, pair.second ? QStringLiteral("1") : QStringLiteral("0"));
        e->appendElement(v);
    }
    if (kind == u"clusteredColumn") {
        if (o.aggregateCategories) e->appendElement(element(QStringLiteral("aggregation")));
        else {
            auto b = element(QStringLiteral("binning")); attribute(*b, QStringLiteral("intervalClosed"), o.closedRight ? QStringLiteral("r") : QStringLiteral("l"));
            if (o.underflow) attribute(*b, QStringLiteral("underflow"), QString::number(*o.underflow, 'g', 17));
            if (o.overflow) attribute(*b, QStringLiteral("overflow"), QString::number(*o.overflow, 'g', 17));
            if (o.binWidth) b->appendElement(literal(QStringLiteral("binSize"), QString::number(*o.binWidth, 'g', 17)));
            else if (o.binCount > 0) b->appendElement(literal(QStringLiteral("binCount"), QString::number(o.binCount)));
            e->appendElement(b);
        }
    }
    if (kind == u"boxWhisker") { auto s = element(QStringLiteral("statistics")); attribute(*s, QStringLiteral("quartileMethod"), o.inclusiveMedian ? QStringLiteral("inclusive") : QStringLiteral("exclusive")); e->appendElement(s); }
    if (kind == u"waterfall" && !o.totals.isEmpty()) {
        auto s = element(QStringLiteral("subtotals"));
        for (int i : o.totals) s->appendElement(value(QStringLiteral("idx"), QString::number(i)));
        e->appendElement(s);
    }
    return e;
}
XmlElement *region(XmlElement &root)
{
    auto *c = root.child(ns(), u"chart"); auto *a = c ? c->child(ns(), u"plotArea") : nullptr;
    return a ? a->child(ns(), u"plotAreaRegion") : nullptr;
}
}
void put(XmlElement &parent, const QString &name, XmlElementPtr child)
{
    static const QHash<QString, QStringList> order{
        {QStringLiteral("title"), {QStringLiteral("tx"), QStringLiteral("spPr"), QStringLiteral("txPr"), QStringLiteral("offset"), QStringLiteral("extLst")}},
        {QStringLiteral("txData"), {QStringLiteral("f"), QStringLiteral("v")}},
        {QStringLiteral("chartData"), {QStringLiteral("externalData"), QStringLiteral("data"), QStringLiteral("extLst")}},
        {QStringLiteral("chartSpace"), {QStringLiteral("chartData"), QStringLiteral("chart"), QStringLiteral("spPr"), QStringLiteral("txPr"), QStringLiteral("clrMapOvr"), QStringLiteral("fmtOvrs"), QStringLiteral("printSettings"), QStringLiteral("extLst")}},
        {QStringLiteral("chart"), {QStringLiteral("title"), QStringLiteral("plotArea"), QStringLiteral("legend"), QStringLiteral("extLst")}},
        {QStringLiteral("series"), {QStringLiteral("tx"), QStringLiteral("spPr"), QStringLiteral("valueColors"), QStringLiteral("valueColorPositions"), QStringLiteral("dataPt"), QStringLiteral("dataLabels"), QStringLiteral("dataId"), QStringLiteral("layoutPr"), QStringLiteral("axisId"), QStringLiteral("extLst")}},
        {QStringLiteral("plotArea"), {QStringLiteral("plotAreaRegion"), QStringLiteral("axis"), QStringLiteral("spPr"), QStringLiteral("extLst")}},
        {QStringLiteral("layoutPr"), {QStringLiteral("parentLabelLayout"), QStringLiteral("regionLabelLayout"), QStringLiteral("visibility"), QStringLiteral("aggregation"), QStringLiteral("binning"), QStringLiteral("geography"), QStringLiteral("statistics"), QStringLiteral("subtotals"), QStringLiteral("extLst")}},
        {QStringLiteral("axis"), {QStringLiteral("catScaling"), QStringLiteral("valScaling"), QStringLiteral("title"), QStringLiteral("units"), QStringLiteral("majorGridlines"), QStringLiteral("minorGridlines"), QStringLiteral("majorTickMarks"), QStringLiteral("minorTickMarks"), QStringLiteral("tickLabels"), QStringLiteral("numFmt"), QStringLiteral("spPr"), QStringLiteral("txPr"), QStringLiteral("extLst")}},
        {QStringLiteral("legend"), {QStringLiteral("spPr"), QStringLiteral("txPr"), QStringLiteral("extLst")}},
        {QStringLiteral("dataLabels"), {QStringLiteral("numFmt"), QStringLiteral("spPr"), QStringLiteral("txPr"), QStringLiteral("visibility"), QStringLiteral("separator"), QStringLiteral("dataLabel"), QStringLiteral("dataLabelHidden"), QStringLiteral("extLst")}},
        {QStringLiteral("dataLabel"), {QStringLiteral("numFmt"), QStringLiteral("spPr"), QStringLiteral("txPr"), QStringLiteral("visibility"), QStringLiteral("separator"), QStringLiteral("extLst")}},
        {QStringLiteral("dataPt"), {QStringLiteral("spPr"), QStringLiteral("extLst")}}
    };
    parent.removeChildren(ns(), name);
    if (!child) return;
    const auto names = order.value(parent.name);
    const int rank = int(names.indexOf(name));
    qsizetype at = parent.children.size();
    if (rank >= 0) for (qsizetype i = 0; i < parent.children.size(); ++i) {
        const auto &e = parent.children[i].element;
        if (e && e->ns == ns() && names.indexOf(e->name) > rank) { at = i; break; }
    }
    parent.children.insert(at, {child, {}});
}
XmlElement *series(XmlElement &root, int index)
{
    auto *r = region(root); if (!r) return nullptr;
    int i = 0;
    for (auto &c : r->children) if (c.element && c.element->is(ns(), u"series") && c.element->attr(u"layoutId") != u"paretoLine") {
        if (c.element->attr(u"layoutId") == u"regionMap" || c.element->attr(u"hidden") == u"1" || c.element->attr(u"hidden") == u"true") continue;
        if (i++ == index) return c.element.get();
    }
    return nullptr;
}
bool setTitle(XmlElement &root, const QString &text, bool overlay)
{
    auto *c = root.child(ns(), u"chart"); if (!c) return false;
    auto e = element(QStringLiteral("title")); attribute(*e, QStringLiteral("pos"), QStringLiteral("t")); attribute(*e, QStringLiteral("align"), QStringLiteral("ctr"));
    attribute(*e, QStringLiteral("overlay"), overlay ? QStringLiteral("1") : QStringLiteral("0")); e->appendElement(tx(text));
    if (const auto *old = c->child(ns(), u"title")) { e = old->clone(); put(*e, QStringLiteral("tx"), tx(text)); attribute(*e, QStringLiteral("overlay"), overlay ? QStringLiteral("1") : QStringLiteral("0")); }
    put(*c, QStringLiteral("title"), text.isEmpty() ? nullptr : e); return true;
}
bool setLegend(XmlElement &root, const QString &position, bool overlay)
{
    auto *c = root.child(ns(), u"chart"); if (!c) return false;
    auto e = element(QStringLiteral("legend"));
    if (const auto *old = c->child(ns(), u"legend")) e = old->clone();
    attribute(*e, QStringLiteral("pos"), position); attribute(*e, QStringLiteral("align"), QStringLiteral("ctr"));
    attribute(*e, QStringLiteral("overlay"), overlay ? QStringLiteral("1") : QStringLiteral("0"));
    put(*c, QStringLiteral("legend"), position.isEmpty() ? nullptr : e); return true;
}
bool setOptions(XmlElement &root, const ModernOptions &o, int seriesIndex)
{
    if ((o.binWidth && (!std::isfinite(*o.binWidth) || *o.binWidth <= 0)) || o.binCount < 0 || o.binCount > 10000
        || (o.underflow && !std::isfinite(*o.underflow)) || (o.overflow && !std::isfinite(*o.overflow))
        || (o.underflow && o.overflow && *o.underflow >= *o.overflow)) return false;
    if (o.binCount > 0 && o.binCount <= int(o.underflow.has_value()) + int(o.overflow.has_value())) return false;
    if (o.parentLabels != u"none" && o.parentLabels != u"banner" && o.parentLabels != u"overlapping") return false;
    for (int point : o.totals) if (point < 0) return false;
    auto *r = region(root); if (!r) return false;
    if (seriesIndex < -1 || (seriesIndex >= 0 && !series(root, seriesIndex))) return false;
    int index = 0;
    bool changed = false;
    for (auto &c : r->children) if (c.element && c.element->is(ns(), u"series") && c.element->attr(u"layoutId") != u"paretoLine") {
        if (c.element->attr(u"layoutId") == u"regionMap" || c.element->attr(u"hidden") == u"1" || c.element->attr(u"hidden") == u"true") continue;
        if (seriesIndex >= 0 && index++ != seriesIndex) continue;
        const QString kind = c.element->attr(u"layoutId");
        const auto generated = layout(kind, o);
        const auto *old = c.element->child(ns(), u"layoutPr");
        auto updated = old ? old->clone() : element(QStringLiteral("layoutPr"));
        // Only the layout fields this editor owns change. Region labels,
        // geography and extension markup belong to their producer and survive.
        QStringList owned;
        if (kind == u"treemap") owned.append(QStringLiteral("parentLabelLayout"));
        if (kind == u"boxWhisker" || kind == u"waterfall") owned.append(QStringLiteral("visibility"));
        if (kind == u"clusteredColumn") owned << QStringLiteral("aggregation") << QStringLiteral("binning");
        if (kind == u"boxWhisker") owned.append(QStringLiteral("statistics"));
        if (kind == u"waterfall") owned.append(QStringLiteral("subtotals"));
        for (const auto &name : owned) {
            const auto *replacement = generated->child(ns(), name);
            const auto *existing = updated->child(ns(), name);
            auto merged = replacement ? replacement->clone() : nullptr;
            if (merged && existing) {
                // Leaf settings carry producer extensions too. Binning owns
                // its size/count choice, but never its extension list.
                for (const auto &a : existing->attributes) if (!merged->hasAttribute(a.ns, a.name)
                    && !(name == u"binning" && a.ns.isEmpty() && (a.name == u"underflow" || a.name == u"overflow"))) merged->setAttribute(a.ns, a.name, a.value);
                for (const auto &child : existing->children) if (child.element
                    && (child.element->ns != ns() || child.element->name == u"extLst")) merged->appendElement(child.element->clone());
            }
            put(*updated, name, merged);
        }
        put(*c.element, QStringLiteral("layoutPr"), updated);
        changed = true;
    }
    return changed;
}
XmlElementPtr create(const NewChart &spec)
{
    const auto *kind = kindById(spec.kindId);
    if (!kind || !kind->extended || spec.series.isEmpty()) return nullptr;
    auto root = element(QStringLiteral("chartSpace"));
    auto cd = element(QStringLiteral("chartData")); root->appendElement(cd);
    auto chart = element(QStringLiteral("chart")); root->appendElement(chart);
    auto area = element(QStringLiteral("plotArea")); chart->appendElement(area);
    auto r = element(QStringLiteral("plotAreaRegion")); area->appendElement(r);
    const bool axes = kind->family == u"statistical" || spec.kindId == u"waterfall";
    for (int i = 0; i < spec.series.size(); ++i) {
        const auto &s = spec.series[i]; cd->appendElement(data(s, i, kind->family == u"hierarchy"));
        auto ser = element(QStringLiteral("series"));
        attribute(*ser, QStringLiteral("layoutId"), spec.kindId == u"pareto" ? QStringLiteral("clusteredColumn") : kind->element);
        attribute(*ser, QStringLiteral("formatIdx"), QString::number(i));
        ser->appendElement(tx(s.name, s.nameFormula));
        // Explicit defaults keep the preview and the saved file aligned;
        // removing labels later is represented by visibility, not lost XML.
        if (kind->family == u"hierarchy" || spec.kindId == u"funnel") {
            auto labels = element(QStringLiteral("dataLabels")); auto visible = element(QStringLiteral("visibility"));
            attribute(*visible, QStringLiteral("categoryName"), kind->family == u"hierarchy" ? QStringLiteral("1") : QStringLiteral("0"));
            attribute(*visible, QStringLiteral("value"), spec.kindId == u"funnel" ? QStringLiteral("1") : QStringLiteral("0"));
            attribute(*visible, QStringLiteral("seriesName"), QStringLiteral("0")); labels->appendElement(visible); ser->appendElement(labels);
        }
        ser->appendElement(value(QStringLiteral("dataId"), QString::number(i)));
        ser->appendElement(layout(ser->attr(u"layoutId"), s.modern.value_or(spec.modern)));
        if (axes) { ser->appendElement(literal(QStringLiteral("axisId"), QStringLiteral("0"))); ser->appendElement(literal(QStringLiteral("axisId"), QStringLiteral("1"))); }
        r->appendElement(ser);
        if (spec.kindId == u"pareto") {
            auto line = element(QStringLiteral("series")); attribute(*line, QStringLiteral("layoutId"), QStringLiteral("paretoLine")); attribute(*line, QStringLiteral("ownerIdx"), QString::number(i * 2));
            line->appendElement(value(QStringLiteral("dataId"), QString::number(i)));
            line->appendElement(literal(QStringLiteral("axisId"), QStringLiteral("0"))); line->appendElement(literal(QStringLiteral("axisId"), QStringLiteral("2")));
            r->appendElement(line);
        }
    }
    if (axes) for (int i = 0; i < (spec.kindId == u"pareto" ? 3 : 2); ++i) {
        auto a = element(QStringLiteral("axis")); attribute(*a, QStringLiteral("id"), QString::number(i));
        auto scale = element(i == 0 ? QStringLiteral("catScaling") : QStringLiteral("valScaling"));
        if (i == 2) { attribute(*scale, QStringLiteral("min"), QStringLiteral("0")); attribute(*scale, QStringLiteral("max"), QStringLiteral("1")); }
        a->appendElement(scale);
        if (i == 1) a->appendElement(element(QStringLiteral("majorGridlines")));
        area->appendElement(a);
    }
    setTitle(*root, spec.title); setLegend(*root, spec.legendPosition);
    return root;
}
bool refresh(XmlElement &root, const Resolver &resolve)
{
    bool changed = false;
    std::function<void(XmlElement &)> visit = [&](XmlElement &e) {
        if (e.ns == ns() && (e.name == u"numDim" || e.name == u"strDim" || e.name == u"txData")) {
            auto *f = e.child(ns(), u"f"); CellData d;
            if (f && resolve(f->text(), true, &d)) {
                const QByteArray before = Ooxml::serializeDocument(e);
                if (e.name == u"txData") { put(e, QStringLiteral("v"), literal(QStringLiteral("v"), d.texts.join(u' '))); }
                else {
                    e.removeChildren(ns(), u"lvl");
                    auto cached = level(e.name == u"numDim" ? numbers(d.rawNumbers.size() == d.numbers.size() ? d.rawNumbers : d.numbers) : d.texts, e.name == u"numDim" ? (d.formatCode.isEmpty() ? QStringLiteral("General") : d.formatCode) : QString());
                    CellData name;
                    if (const auto *nf = e.child(ns(), u"nf"); nf && resolve(nf->text(), true, &name)) attribute(*cached, QStringLiteral("name"), name.texts.join(u' '));
                    e.appendElement(cached);
                    if (e.name == u"strDim") for (const auto &outer : d.outer) e.appendElement(level(outer));
                }
                changed = changed || before != Ooxml::serializeDocument(e);
            }
            return;
        }
        for (auto &c : e.children) if (c.element) visit(*c.element);
    };
    visit(root); return changed;
}
bool setRefs(XmlElement &root, const QList<SeriesRef> &refs)
{
    auto *r = region(root); auto *cd = root.child(ns(), u"chartData");
    if (!r || !cd || refs.isEmpty()) return false;
    QList<XmlElementPtr> originals;
    for (const auto &c : r->children) if (c.element && c.element->is(ns(), u"series") && c.element->attr(u"layoutId") != u"paretoLine") originals.append(c.element);
    if (originals.isEmpty()) return false;
    const auto plotKind = read(root, {}).plots.value(0).kind;
    const bool pareto = plotKind == PlotKind::Pareto;
    const bool hierarchy = plotKind == PlotKind::Treemap || plotKind == PlotKind::Sunburst;
    r->removeChildren(ns(), u"series"); cd->removeChildren(ns(), u"data");
    for (int i = 0; i < refs.size(); ++i) {
        const auto &ref = refs[i]; NewSeries s; s.name = ref.name; s.nameFormula = ref.nameFormula; s.categoryFormula = ref.categoryFormula; s.valueFormula = ref.valueFormula;
        cd->appendElement(data(s, i, hierarchy));
        auto ser = originals.value(ref.index, originals.first())->clone();
        put(*ser, QStringLiteral("tx"), tx(ref.name, ref.nameFormula)); put(*ser, QStringLiteral("dataId"), value(QStringLiteral("dataId"), QString::number(i)));
        r->appendElement(ser);
        if (pareto) {
            auto line = element(QStringLiteral("series")); attribute(*line, QStringLiteral("layoutId"), QStringLiteral("paretoLine")); attribute(*line, QStringLiteral("ownerIdx"), QString::number(i * 2));
            line->appendElement(value(QStringLiteral("dataId"), QString::number(i))); line->appendElement(literal(QStringLiteral("axisId"), QStringLiteral("0"))); line->appendElement(literal(QStringLiteral("axisId"), QStringLiteral("2"))); r->appendElement(line);
        }
    }
    return true;
}
} // namespace QindaOffice::Chart::Ex
