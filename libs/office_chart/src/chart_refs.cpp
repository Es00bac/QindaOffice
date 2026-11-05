// SPDX-License-Identifier: GPL-3.0-or-later
// A chart's formulas and caches (chart_refs.h; M105, D-122).

#include "chart_ex.h"
#include "chart_refs.h"

#include "chart_read_internal.h"
#include "chart_xml.h"

#include <QLocale>
#include <QRegularExpression>

#include <algorithm>
#include <cmath>

namespace QindaOffice::Chart {

using namespace Xml;

namespace {

bool isFormula(const XmlElement &e)
{
    return ((e.name == u"f" || e.name == u"nf") && e.ns == Ex::ns())
        || (e.name == u"f" && (e.ns == nsC() || e.ns.contains(QLatin1String("drawing/2012/chart"))));
}

void collect(const XmlElement &e, QStringList *out)
{
    if (isFormula(e)) {
        out->append(e.text().trimmed());
        return;
    }
    for (const XmlChild &c : e.children) {
        if (c.element) {
            collect(*c.element, out);
        }
    }
}

void mapAll(XmlElement &e, const std::function<QString(const QString &)> &fn)
{
    if (isFormula(e)) {
        const QString now = e.text().trimmed();
        const QString next = fn(now);
        if (!next.isEmpty() && next != now) {
            e.children.clear();
            e.appendText(next);
        }
        return;
    }
    for (XmlChild &c : e.children) {
        if (c.element) {
            mapAll(*c.element, fn);
        }
    }
}

QString numberText(double v)
{
    return QString::number(v, 'g', QLocale::FloatingPointShortest);
}

bool sameNumbers(const QList<double> &a, const QList<double> &b)
{
    if (a.size() != b.size()) {
        return false;
    }
    for (int i = 0; i < a.size(); ++i) {
        const bool fa = std::isfinite(a.at(i));
        const bool fb = std::isfinite(b.at(i));
        if (fa != fb || (fa && a.at(i) != b.at(i))) {
            return false;
        }
    }
    return true;
}

// A string cache's points: empty cells have no point.
XmlElementPtr strCacheOf(const QStringList &texts, const QString &element = QStringLiteral("strCache"))
{
    XmlElementPtr cache = make(element);
    cache->appendElement(valued(QStringLiteral("ptCount"), int(texts.size())));
    for (int i = 0; i < texts.size(); ++i) {
        if (texts.at(i).isEmpty()) {
            continue;
        }
        XmlElementPtr pt = make(QStringLiteral("pt"));
        pt->setAttribute(QString(), QStringLiteral("idx"), QString::number(i));
        pt->appendElement(make(QStringLiteral("v"))).appendText(Ooxml::xmlSafeText(texts.at(i)));
        cache->appendElement(pt);
    }
    return cache;
}

XmlElementPtr numCacheOf(const QList<double> &numbers, const QString &format)
{
    XmlElementPtr cache = make(QStringLiteral("numCache"));
    cache->appendElement(make(QStringLiteral("formatCode"))).appendText(format.isEmpty() ? QStringLiteral("General") : format);
    cache->appendElement(valued(QStringLiteral("ptCount"), int(numbers.size())));
    for (int i = 0; i < numbers.size(); ++i) {
        if (!std::isfinite(numbers.at(i))) {
            continue;
        }
        XmlElementPtr pt = make(QStringLiteral("pt"));
        pt->setAttribute(QString(), QStringLiteral("idx"), QString::number(i));
        pt->appendElement(make(QStringLiteral("v"))).appendText(numberText(numbers.at(i)));
        cache->appendElement(pt);
    }
    return cache;
}

// Puts `cache` where the reference's cache stands (after c:f, before extLst).
void setCache(XmlElement &ref, const QString &name, XmlElementPtr cache)
{
    for (XmlChild &c : ref.children) {
        if (c.element && c.element->ns == nsC() && c.element->name == name) {
            c.element = cache;
            return;
        }
    }
    ref.insertElementBefore(cache, {u"extLst"});
}

bool refreshReference(XmlElement &ref, const Resolver &resolve, bool visibleOnly)
{
    const QString formula = Read::formulaOf(&ref);
    CellData data;
    // A reference without any cache stays as it is: absent is valid, and a
    // part Excel wrote always has them (an edit that makes a reference gives
    // it an empty one, which is what asks for a refill).
    const bool hasCache = ref.child(nsC(), u"strCache") != nullptr || ref.child(nsC(), u"numCache") != nullptr
        || ref.child(nsC(), u"multiLvlStrCache") != nullptr;
    if (!hasCache || formula.isEmpty() || !resolve(formula, visibleOnly, &data)) {
        return false;
    }
    if (ref.name == u"numRef") {
        const QList<double> now = Read::cachedNumbers(&ref);
        const QString format = Read::formatCodeOf(&ref);
        if (sameNumbers(now, data.numbers) && !(format.isEmpty() && !data.formatCode.isEmpty())) {
            return false;
        }
        setCache(ref, QStringLiteral("numCache"), numCacheOf(data.numbers, !format.isEmpty() ? format : data.formatCode));
        return true;
    }
    if (ref.name == u"strRef") {
        const QStringList now = Read::cachedStrings(&ref);
        if (now == data.texts) {
            return false;
        }
        setCache(ref, QStringLiteral("strCache"), strCacheOf(data.texts));
        return true;
    }
    if (ref.name == u"multiLvlStrRef") {
        // The innermost level first, then the outer ones.
        const XmlElement *multi = ref.child(nsC(), u"multiLvlStrCache");
        QList<QStringList> now;
        if (multi != nullptr) {
            const int count = int(Xml::numVal(multi->child(nsC(), u"ptCount"), 0));
            for (const XmlElement *lvl : multi->elements(nsC(), u"lvl")) {
                QStringList level(count, QString());
                for (const XmlElement *pt : lvl->elements(nsC(), u"pt")) {
                    const int idx = pt->attr(u"idx").toInt();
                    if (idx >= 0 && idx < count) {
                        level[idx] = pt->child(nsC(), u"v") != nullptr ? pt->child(nsC(), u"v")->text() : QString();
                    }
                }
                now.append(level);
            }
        }
        QList<QStringList> next{data.texts};
        next += data.outer;
        if (now == next) {
            return false;
        }
        XmlElementPtr cache = make(QStringLiteral("multiLvlStrCache"));
        cache->appendElement(valued(QStringLiteral("ptCount"), int(data.texts.size())));
        for (const QStringList &level : next) {
            XmlElement &lvl = cache->appendElement(nsC(), QStringLiteral("lvl"));
            for (int i = 0; i < level.size(); ++i) {
                if (level.at(i).isEmpty()) {
                    continue;
                }
                XmlElement &pt = lvl.appendElement(nsC(), QStringLiteral("pt"));
                pt.setAttribute(QString(), QStringLiteral("idx"), QString::number(i));
                pt.appendElement(nsC(), QStringLiteral("v")).appendText(Ooxml::xmlSafeText(level.at(i)));
            }
        }
        setCache(ref, QStringLiteral("multiLvlStrCache"), cache);
        return true;
    }
    return false;
}

bool refreshAll(XmlElement &e, const Resolver &resolve, bool visibleOnly)
{
    bool changed = false;
    if (e.ns == nsC() && (e.name == u"numRef" || e.name == u"strRef" || e.name == u"multiLvlStrRef")) {
        return refreshReference(e, resolve, visibleOnly);
    }
    for (XmlChild &c : e.children) {
        if (c.element) {
            changed = refreshAll(*c.element, resolve, visibleOnly) || changed;
        }
    }
    return changed;
}

} // namespace

QStringList formulasOf(const Ooxml::XmlElement &chartSpace)
{
    QStringList out;
    collect(chartSpace, &out);
    return out;
}

Ooxml::XmlElementPtr mapFormulas(const Ooxml::XmlElement &chartSpace, const std::function<QString(const QString &)> &fn)
{
    Ooxml::XmlElementPtr copy = chartSpace.clone();
    mapAll(*copy, fn);
    return copy;
}

bool refreshCaches(Ooxml::XmlElement &chartSpace, const Resolver &resolve)
{
    if (Ex::isChart(chartSpace)) return Ex::refresh(chartSpace, resolve);
    const bool visibleOnly = boolVal(childOf(chartOf(chartSpace), u"plotVisOnly"), true);
    return refreshAll(chartSpace, resolve, visibleOnly);
}

void applyData(Model &model, const Resolver &resolve)
{
    const bool visible = model.plotVisibleOnly;
    for (Series &s : model.series) {
        CellData d;
        if (!s.nameFormula.isEmpty() && resolve(s.nameFormula, visible, &d)) {
            s.name = d.texts.join(QLatin1Char(' '));
        }
        const bool xy = model.plots.value(s.plot).kind == PlotKind::Scatter || model.plots.value(s.plot).kind == PlotKind::Bubble;
        if (!xy && !s.categoryFormula.isEmpty() && resolve(s.categoryFormula, visible, &d)) {
            s.categories = d.texts;
            s.outerLevels = d.outer;
            s.categoryNumbers = d.allNumbers ? d.numbers : QList<double>();
            s.categoryFormat = d.formatCode;
        }
        if (!s.valueFormula.isEmpty() && resolve(s.valueFormula, visible, &d)) {
            s.values = isModern(model.plots.value(s.plot).kind) && d.rawNumbers.size() == d.numbers.size() ? d.rawNumbers : d.numbers;
            s.valueFormat = d.formatCode;
        }
        if (xy && !s.xFormula.isEmpty() && resolve(s.xFormula, visible, &d)) {
            s.xValues = d.numbers;
            s.categories = d.texts;
            if (!d.allNumbers) {
                s.xValues.clear(); // a text column: the points are numbered 1..n
            }
        }
        if (!s.sizeFormula.isEmpty() && resolve(s.sizeFormula, visible, &d)) {
            s.sizes = d.numbers;
        }
        for (ErrorBars &bars : s.errorBars) {
            if (!bars.plusFormula.isEmpty() && resolve(bars.plusFormula, visible, &d)) {
                bars.plus = d.numbers;
            }
            if (!bars.minusFormula.isEmpty() && resolve(bars.minusFormula, visible, &d)) {
                bars.minus = d.numbers;
            }
        }
    }
}

Ooxml::XmlElementPtr detachedFromParts(const Ooxml::XmlElement &chartSpace)
{
    Ooxml::XmlElementPtr copy = chartSpace.clone();
    copy->removeChildren(nsC(), u"externalData");
    if (auto *data = copy->child(Ex::ns(), u"chartData")) data->removeChildren(Ex::ns(), u"externalData");
    copy->removeAttribute({}, u"fallbackImg");
    copy->removeChildren(nsC(), u"userShapes");
    std::function<void(XmlElement &)> walk = [&walk](XmlElement &e) {
        for (XmlChild &c : e.children) {
            if (!c.element) {
                continue;
            }
            XmlElement &child = *c.element;
            if (child.ns == nsA() && child.name == u"blipFill") {
                // A picture fill points at an image part: it becomes no fill.
                child = XmlElement(nsA(), QStringLiteral("noFill"));
                continue;
            }
            child.attributes.removeIf([](const Ooxml::XmlAttribute &a) { return a.ns == nsR(); });
            walk(child);
        }
    };
    walk(*copy);
    return copy;
}

// ---- A1 ranges ------------------------------------------------------------------

QString columnName(int zeroBasedColumn)
{
    QString name;
    for (int c = zeroBasedColumn + 1; c > 0; c = (c - 1) / 26) {
        name.prepend(QChar(u'A' + (c - 1) % 26));
    }
    return name;
}

namespace {

bool parseCell(const QString &text, int *row, int *col)
{
    static const QRegularExpression pattern(QStringLiteral("^\\$?([A-Za-z]{1,3})\\$?(\\d{1,7})$"));
    const QRegularExpressionMatch m = pattern.match(text.trimmed());
    if (!m.hasMatch()) {
        return false;
    }
    int c = 0;
    for (const QChar ch : m.captured(1).toUpper()) {
        c = c * 26 + (ch.unicode() - u'A' + 1);
    }
    *col = c - 1;
    *row = m.captured(2).toInt() - 1;
    return *col >= 0 && *row >= 0 && *col < 16384 && *row < 1048576;
}

} // namespace

RangeText parseRange(const QString &input)
{
    RangeText range;
    QString text = input.trimmed();
    if (text.startsWith(QLatin1Char('(')) && text.endsWith(QLatin1Char(')'))) {
        return range; // a union: not one block
    }
    const int bang = [&text] {
        bool quoted = false;
        for (int i = 0; i < text.size(); ++i) {
            if (text.at(i) == QLatin1Char('\'')) {
                quoted = !quoted;
            } else if (text.at(i) == QLatin1Char('!') && !quoted) {
                return i;
            }
        }
        return -1;
    }();
    if (bang >= 0) {
        QString sheet = text.left(bang);
        if (sheet.startsWith(QLatin1Char('\'')) && sheet.endsWith(QLatin1Char('\'')) && sheet.size() >= 2) {
            sheet = sheet.mid(1, sheet.size() - 2).replace(QStringLiteral("''"), QStringLiteral("'"));
        }
        range.sheet = sheet;
        text = text.mid(bang + 1);
    }
    const int colon = text.indexOf(QLatin1Char(':'));
    int r1, c1, r2, c2;
    if (colon < 0) {
        if (!parseCell(text, &r1, &c1)) {
            return range;
        }
        r2 = r1;
        c2 = c1;
    } else if (!parseCell(text.left(colon), &r1, &c1) || !parseCell(text.mid(colon + 1), &r2, &c2)) {
        return range;
    }
    range.row1 = qMin(r1, r2);
    range.row2 = qMax(r1, r2);
    range.col1 = qMin(c1, c2);
    range.col2 = qMax(c1, c2);
    range.valid = true;
    return range;
}

QString formatRange(const RangeText &range)
{
    QString out;
    if (!range.sheet.isEmpty()) {
        static const QRegularExpression plain(QStringLiteral("^[A-Za-z_][A-Za-z0-9_.]*$"));
        static const QRegularExpression looksLikeCell(QStringLiteral("^[A-Za-z]{1,3}\\d+$"));
        QString sheet = range.sheet;
        if (!plain.match(sheet).hasMatch() || looksLikeCell.match(sheet).hasMatch()) {
            sheet = QLatin1Char('\'') + sheet.replace(QLatin1Char('\''), QStringLiteral("''")) + QLatin1Char('\'');
        }
        out = sheet + QLatin1Char('!');
    }
    const auto cell = [](int row, int col) { return QStringLiteral("$%1$%2").arg(columnName(col)).arg(row + 1); };
    out += cell(range.row1, range.col1);
    if (!range.isCell()) {
        out += QLatin1Char(':') + cell(range.row2, range.col2);
    }
    return out;
}

QList<SeriesRef> seriesRefs(const Ooxml::XmlElement &chartSpace)
{
    if (Ex::isChart(chartSpace)) return Ex::refs(chartSpace);
    QList<SeriesRef> refs;
    const XmlElement *plotArea = plotAreaOf(chartSpace);
    if (plotArea == nullptr) {
        return refs;
    }
    QList<std::pair<int, SeriesRef>> ordered;
    for (const XmlElement *plot : plotsOf(*plotArea)) {
        for (const XmlElement *ser : plot->elements(nsC(), u"ser")) {
            SeriesRef r;
            r.index = int(Xml::numVal(ser->child(nsC(), u"idx"), 0));
            const XmlElement *tx = ser->child(nsC(), u"tx");
            r.nameFormula = Read::formulaOf(tx);
            if (r.nameFormula.isEmpty() && tx != nullptr) {
                r.name = Read::textOf(tx);
            } else {
                r.name = Read::textOf(tx);
            }
            const bool xy = plot->name == u"scatterChart" || plot->name == u"bubbleChart";
            r.categoryFormula = Read::formulaOf(ser->child(nsC(), xy ? u"xVal" : u"cat"));
            if (xy) {
                r.xFormula = r.categoryFormula;
                r.categoryFormula.clear();
            }
            r.valueFormula = Read::formulaOf(ser->child(nsC(), xy ? u"yVal" : u"val"));
            r.sizeFormula = Read::formulaOf(ser->child(nsC(), u"bubbleSize"));
            ordered.append({int(Xml::numVal(ser->child(nsC(), u"order"), r.index)), r});
        }
    }
    std::stable_sort(ordered.begin(), ordered.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
    for (const auto &entry : ordered) {
        refs.append(entry.second);
    }
    return refs;
}

RangeText plottedBlock(const QList<SeriesRef> &refs)
{
    RangeText block;
    for (const SeriesRef &r : refs) {
        for (const QString &formula : {r.nameFormula, r.categoryFormula, r.valueFormula, r.xFormula, r.sizeFormula}) {
            if (formula.isEmpty()) {
                continue;
            }
            const RangeText range = parseRange(formula);
            if (!range.valid) {
                return {};
            }
            if (!block.valid) {
                block = range;
            } else if (block.sheet != range.sheet) {
                return {};
            } else {
                block.row1 = qMin(block.row1, range.row1);
                block.col1 = qMin(block.col1, range.col1);
                block.row2 = qMax(block.row2, range.row2);
                block.col2 = qMax(block.col2, range.col2);
            }
        }
    }
    return block;
}

QList<SeriesRef> switchedRefs(const QList<SeriesRef> &refs, bool xy)
{
    if (xy || refs.isEmpty()) {
        return {};
    }
    QList<RangeText> values;
    QList<RangeText> names;
    for (const SeriesRef &r : refs) {
        const RangeText v = parseRange(r.valueFormula);
        const RangeText n = parseRange(r.nameFormula);
        if (!v.valid || !n.valid || !n.isCell() || r.categoryFormula != refs.first().categoryFormula) {
            return {};
        }
        values.append(v);
        names.append(n);
    }
    const RangeText categories = parseRange(refs.first().categoryFormula);
    if (!categories.valid) {
        return {};
    }
    const bool vertical = values.first().columns() == 1 && values.first().rows() >= 1;
    for (int i = 0; i < values.size(); ++i) {
        if (values.at(i).sheet != values.first().sheet || (vertical ? values.at(i).columns() != 1 : values.at(i).rows() != 1)
            || (vertical ? values.at(i).row1 != values.first().row1 || values.at(i).row2 != values.first().row2
                         : values.at(i).col1 != values.first().col1 || values.at(i).col2 != values.first().col2)) {
            return {};
        }
        if (i > 0 && (vertical ? values.at(i).col1 != values.at(i - 1).col1 + 1 : values.at(i).row1 != values.at(i - 1).row1 + 1)) {
            return {}; // the series are not neighbours
        }
        if (i > 0 && (vertical ? names.at(i).row1 != names.first().row1 || names.at(i).col1 != names.at(i - 1).col1 + 1
                               : names.at(i).col1 != names.first().col1 || names.at(i).row1 != names.at(i - 1).row1 + 1)) {
            return {};
        }
    }
    const int count = vertical ? values.first().rows() : values.first().columns();
    QList<SeriesRef> out;
    RangeText newCategories = names.first();
    if (vertical) {
        newCategories.col2 = names.last().col1;
    } else {
        newCategories.row2 = names.last().row1;
    }
    for (int k = 0; k < count; ++k) {
        SeriesRef r;
        RangeText v = values.first();
        RangeText n = categories;
        if (vertical) {
            v.row1 = v.row2 = values.first().row1 + k;
            v.col1 = values.first().col1;
            v.col2 = values.last().col1;
            n.row1 = n.row2 = categories.row1 + k;
        } else {
            v.col1 = v.col2 = values.first().col1 + k;
            v.row1 = values.first().row1;
            v.row2 = values.last().row1;
            n.col1 = n.col2 = categories.col1 + k;
        }
        r.valueFormula = formatRange(v);
        r.nameFormula = formatRange(n);
        r.categoryFormula = formatRange(newCategories);
        out.append(r);
    }
    return out;
}

} // namespace QindaOffice::Chart
