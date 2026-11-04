// SPDX-License-Identifier: GPL-3.0-or-later
// Reading a chart's series (chart_read_internal.h; M105, D-122): the data
// caches, the series' look, markers and per-point formats, data labels,
// error bars and trendlines.

#include "chart_read_internal.h"

#include <algorithm>

namespace QindaOffice::Chart::Read {

using namespace Xml;

namespace {

constexpr int kMaxPoints = 200000; // a hostile ptCount must not allocate gigabytes

// The cache element a reference holds (c:strCache, c:numCache, literals).
const XmlElement *cacheOf(const XmlElement *holder)
{
    if (holder == nullptr) {
        return nullptr;
    }
    for (const QStringView name : {u"strCache", u"numCache", u"strLit", u"numLit"}) {
        if (const XmlElement *cache = holder->descendant(nsC(), name)) {
            return cache;
        }
    }
    return nullptr;
}

int pointCountOf(const XmlElement *cache)
{
    const XmlElement *count = cache != nullptr ? cache->child(nsC(), u"ptCount") : nullptr;
    return count != nullptr ? qBound(0, count->attr(u"val").toInt(), kMaxPoints) : 0;
}

QStringList levelStrings(const XmlElement *level, int count)
{
    QStringList values(count, QString());
    for (const XmlElement *pt : level->elements(nsC(), u"pt")) {
        const int idx = pt->attr(u"idx").toInt();
        if (idx < 0 || idx >= kMaxPoints) {
            continue;
        }
        while (values.size() <= idx) {
            values.append(QString());
        }
        const XmlElement *v = pt->child(nsC(), u"v");
        values[idx] = v != nullptr ? v->text() : QString();
    }
    return values;
}

// The outer levels of a multi-level cache, nearest first.
QList<QStringList> outerLevelsOf(const XmlElement *holder)
{
    QList<QStringList> levels;
    const XmlElement *multi = holder != nullptr ? holder->descendant(nsC(), u"multiLvlStrCache") : nullptr;
    if (multi == nullptr) {
        return levels;
    }
    const int count = pointCountOf(multi);
    const QList<const XmlElement *> lvls = multi->elements(nsC(), u"lvl");
    for (qsizetype l = 1; l < lvls.size(); ++l) {
        levels.append(levelStrings(lvls.at(l), count));
    }
    return levels;
}

QList<double> numbersOf(const QStringList &texts)
{
    QList<double> numbers;
    numbers.reserve(texts.size());
    for (const QString &text : texts) {
        bool ok = false;
        const double v = text.toDouble(&ok);
        numbers.append(ok ? v : kNaN);
    }
    return numbers;
}

LabelFormat labelFormatOf(const XmlElement &e, const Ctx &ctx)
{
    LabelFormat format;
    format.numFmt = numberFormat(e.child(nsC(), u"numFmt"));
    format.shape = shapeFormat(e.child(nsC(), u"spPr"), ctx);
    format.text = textStyle(e.child(nsC(), u"txPr"), ctx);
    format.position = val(e.child(nsC(), u"dLblPos"));
    format.showLegendKey = boolVal(e.child(nsC(), u"showLegendKey"), false);
    format.showValue = boolVal(e.child(nsC(), u"showVal"), false);
    format.showCategory = boolVal(e.child(nsC(), u"showCatName"), false);
    format.showSeries = boolVal(e.child(nsC(), u"showSerName"), false);
    format.showPercent = boolVal(e.child(nsC(), u"showPercent"), false);
    format.showBubbleSize = boolVal(e.child(nsC(), u"showBubbleSize"), false);
    if (const XmlElement *separator = e.child(nsC(), u"separator")) {
        format.separator = separator->text();
    }
    return format;
}

ErrorBars errorBarsOf(const XmlElement &e, const Ctx &ctx)
{
    ErrorBars bars;
    bars.present = true;
    bars.direction = val(e.child(nsC(), u"errDir"));
    bars.barType = val(e.child(nsC(), u"errBarType"), QStringLiteral("both"));
    bars.valueType = val(e.child(nsC(), u"errValType"), QStringLiteral("fixedVal"));
    bars.noEndCap = boolVal(e.child(nsC(), u"noEndCap"), false);
    bars.value = numVal(e.child(nsC(), u"val"), 1.0);
    const XmlElement *plus = e.child(nsC(), u"plus");
    const XmlElement *minus = e.child(nsC(), u"minus");
    bars.plusFormula = formulaOf(plus);
    bars.minusFormula = formulaOf(minus);
    bars.plus = cachedNumbers(plus);
    bars.minus = cachedNumbers(minus);
    bars.line = shapeFormat(e.child(nsC(), u"spPr"), ctx);
    return bars;
}

Trendline trendlineOf(const XmlElement &e, const Ctx &ctx)
{
    Trendline line;
    line.name = val(e.child(nsC(), u"name"));
    if (const XmlElement *name = e.child(nsC(), u"name")) {
        line.name = name->text();
    }
    line.type = val(e.child(nsC(), u"trendlineType"), QStringLiteral("linear"));
    line.order = qBound(2, int(numVal(e.child(nsC(), u"order"), 2)), 6);
    line.period = qMax(2, int(numVal(e.child(nsC(), u"period"), 2)));
    line.forward = numVal(e.child(nsC(), u"forward"), 0);
    line.backward = numVal(e.child(nsC(), u"backward"), 0);
    if (const XmlElement *intercept = e.child(nsC(), u"intercept")) {
        line.intercept = intercept->attr(u"val").toDouble();
    }
    line.displayRSquared = boolVal(e.child(nsC(), u"dispRSqr"), false);
    line.displayEquation = boolVal(e.child(nsC(), u"dispEq"), false);
    line.line = shapeFormat(e.child(nsC(), u"spPr"), ctx);
    if (const XmlElement *label = e.child(nsC(), u"trendlineLbl")) {
        line.labelFormat = numberFormat(label->child(nsC(), u"numFmt"));
        line.labelLayout = manualLayout(label->child(nsC(), u"layout"));
        line.labelText = textStyle(label->child(nsC(), u"txPr"), ctx);
    }
    return line;
}

PointFormat pointFormatOf(const XmlElement &e, const Ctx &ctx)
{
    PointFormat point;
    point.index = int(numVal(e.child(nsC(), u"idx"), 0));
    point.shape = shapeFormat(e.child(nsC(), u"spPr"), ctx);
    point.marker = markerOf(e.child(nsC(), u"marker"), ctx);
    if (const XmlElement *explosion = e.child(nsC(), u"explosion")) {
        point.explosion = explosion->attr(u"val").toInt();
    }
    if (const XmlElement *invert = e.child(nsC(), u"invertIfNegative")) {
        point.invertIfNegative = boolVal(invert, true) ? 1 : 0;
    }
    return point;
}

} // namespace

QString formulaOf(const XmlElement *holder)
{
    const XmlElement *f = holder != nullptr ? holder->descendant(nsC(), u"f") : nullptr;
    return f != nullptr ? f->text().trimmed() : QString();
}

QString formatCodeOf(const XmlElement *holder)
{
    const XmlElement *code = holder != nullptr ? holder->descendant(nsC(), u"formatCode") : nullptr;
    return code != nullptr ? code->text() : QString();
}

QStringList cachedStrings(const XmlElement *holder)
{
    if (holder == nullptr) {
        return {};
    }
    if (const XmlElement *cache = cacheOf(holder)) {
        return levelStrings(cache, pointCountOf(cache));
    }
    // c:multiLvlStrCache: its innermost level labels the categories.
    if (const XmlElement *multi = holder->descendant(nsC(), u"multiLvlStrCache")) {
        if (const XmlElement *level = multi->child(nsC(), u"lvl")) {
            return levelStrings(level, pointCountOf(multi));
        }
        return {};
    }
    if (const XmlElement *v = holder->child(nsC(), u"v")) {
        return {v->text()};
    }
    return {};
}

QList<double> cachedNumbers(const XmlElement *holder)
{
    return numbersOf(cachedStrings(holder));
}

DataLabels dataLabelsOf(const XmlElement *dLbls, const Ctx &ctx)
{
    DataLabels labels;
    if (dLbls == nullptr) {
        return labels;
    }
    labels.present = true;
    labels.deleted = boolVal(dLbls->child(nsC(), u"delete"), false);
    labels.format = labelFormatOf(*dLbls, ctx);
    labels.leaderLines = boolVal(dLbls->child(nsC(), u"showLeaderLines"), false);
    labels.leaderLine = shapeFormat(dLbls->child(nsC(), u"leaderLines") != nullptr
                                        ? dLbls->child(nsC(), u"leaderLines")->child(nsC(), u"spPr")
                                        : nullptr,
                                    ctx);
    for (const XmlElement *dLbl : dLbls->elements(nsC(), u"dLbl")) {
        PointLabel point;
        point.index = int(numVal(dLbl->child(nsC(), u"idx"), 0));
        point.deleted = boolVal(dLbl->child(nsC(), u"delete"), false);
        point.format = labelFormatOf(*dLbl, ctx);
        point.text = textOf(dLbl->child(nsC(), u"tx"));
        point.layout = manualLayout(dLbl->child(nsC(), u"layout"));
        labels.points.append(point);
    }
    return labels;
}

Series seriesOf(const XmlElement &ser, const QString &plotElement, const Ctx &ctx)
{
    Series out;
    out.index = int(numVal(ser.child(nsC(), u"idx"), 0));
    out.order = int(numVal(ser.child(nsC(), u"order"), out.index));
    out.name = textOf(ser.child(nsC(), u"tx"), &out.nameFormula);
    out.shape = shapeFormat(ser.child(nsC(), u"spPr"), ctx);
    out.marker = markerOf(ser.child(nsC(), u"marker"), ctx);
    if (const XmlElement *smooth = ser.child(nsC(), u"smooth")) {
        out.hasSmooth = true;
        out.smooth = boolVal(smooth, true);
    }
    if (const XmlElement *explosion = ser.child(nsC(), u"explosion")) {
        out.explosion = explosion->attr(u"val").toInt();
    }
    if (const XmlElement *invert = ser.child(nsC(), u"invertIfNegative")) {
        out.invertIfNegative = boolVal(invert, true) ? 1 : 0;
    }
    const bool xy = plotElement == u"scatterChart" || plotElement == u"bubbleChart";
    const XmlElement *categories = ser.child(nsC(), xy ? u"xVal" : u"cat");
    const XmlElement *values = ser.child(nsC(), xy ? u"yVal" : u"val");
    if (xy) {
        out.xFormula = formulaOf(categories);
        out.xValues = cachedNumbers(categories);
        out.categories = cachedStrings(categories); // a text x column: the labels
        out.categoryFormat = formatCodeOf(categories);
    } else {
        out.categoryFormula = formulaOf(categories);
        out.categories = cachedStrings(categories);
        out.outerLevels = outerLevelsOf(categories);
        out.categoryFormat = formatCodeOf(categories);
        if (categories != nullptr && categories->child(nsC(), u"numRef") != nullptr) {
            out.categoryNumbers = cachedNumbers(categories);
        } else if (categories != nullptr && categories->child(nsC(), u"numLit") != nullptr) {
            out.categoryNumbers = cachedNumbers(categories);
        }
    }
    out.valueFormula = formulaOf(values);
    out.values = cachedNumbers(values);
    out.valueFormat = formatCodeOf(values);
    if (const XmlElement *sizes = ser.child(nsC(), u"bubbleSize")) {
        out.sizeFormula = formulaOf(sizes);
        out.sizes = cachedNumbers(sizes);
    }
    for (const XmlElement *point : ser.elements(nsC(), u"dPt")) {
        out.points.append(pointFormatOf(*point, ctx));
    }
    out.labels = dataLabelsOf(ser.child(nsC(), u"dLbls"), ctx);
    for (const XmlElement *bars : ser.elements(nsC(), u"errBars")) {
        out.errorBars.append(errorBarsOf(*bars, ctx));
    }
    for (const XmlElement *line : ser.elements(nsC(), u"trendline")) {
        out.trendlines.append(trendlineOf(*line, ctx));
    }
    return out;
}

} // namespace QindaOffice::Chart::Read
