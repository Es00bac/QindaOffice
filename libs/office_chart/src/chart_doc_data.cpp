// SPDX-License-Identifier: GPL-3.0-or-later
// Chart edit operations, part 4 (chart_doc.h; M105, D-122): Select Data —
// the series list as references into the workbook — and the hidden and
// empty cells settings.

#include "chart_ex.h"
#include "chart_doc_internal.h"

namespace QindaOffice::Chart {

using namespace DocImpl;
using namespace Build;

namespace {

// A reference element (c:strRef / c:numRef) without a cache: refreshCaches
// fills it from the cells.
XmlElementPtr bareRef(const QString &element, const QString &formula)
{
    XmlElementPtr ref = make(element);
    ref->appendElement(make(QStringLiteral("f"))).appendText(formula);
    // An empty cache: refreshCaches fills it from the cells at the next save.
    ref->appendElement(element == u"numRef" ? numCache({}, QString()) : strCache({}));
    return ref;
}

void setHolder(XmlElement &ser, const QString &holderName, const QString &refKind, const QString &formula, QStringView plotName)
{
    if (formula.isEmpty()) {
        removeChildren(ser, holderName);
        return;
    }
    XmlElementPtr holder = make(holderName);
    holder->appendElement(bareRef(refKind, formula));
    replaceChild(ser, holderName, holder, plotName);
}

// A copy of `last` for a new series: its look, in the next accent, without
// per-point formats, labels, trendlines and error bars.
XmlElementPtr newSeriesLike(const XmlElement &last, int idx, int colourIndex, const QString &plotName)
{
    XmlElementPtr ser = last.clone();
    for (const char16_t *name : {u"dPt", u"dLbl", u"trendline", u"errBars", u"extLst"}) {
        ser->removeChildren(nsC(), name);
    }
    if (XmlElement *labels = ser->child(nsC(), u"dLbls")) {
        labels->removeChildren(nsC(), u"dLbl");
    }
    replaceChild(*ser, QStringLiteral("idx"), valued(QStringLiteral("idx"), idx), plotName);
    replaceChild(*ser, QStringLiteral("order"), valued(QStringLiteral("order"), idx), plotName);
    // Every theme accent it carries moves on to the new series'.
    std::function<void(XmlElement &)> advance = [&](XmlElement &e) {
        if (e.ns == nsA() && e.name == u"schemeClr" && e.attr(u"val").startsWith(QLatin1String("accent"))) {
            e.setAttribute(QString(), QStringLiteral("val"), QStringLiteral("accent%1").arg(colourIndex % 6 + 1));
        }
        for (XmlChild &c : e.children) {
            if (c.element) {
                advance(*c.element);
            }
        }
    };
    if (XmlElement *spPr = ser->child(nsC(), u"spPr")) {
        advance(*spPr);
    }
    if (XmlElement *marker = ser->child(nsC(), u"marker")) {
        advance(*marker);
    }
    return ser;
}

} // namespace

bool Doc::setModernOptions(const ModernOptions &options, int seriesIndex)
{
    return Ex::isChart(*m_root) && Ex::setOptions(*m_root, options, seriesIndex);
}

bool Doc::setSeries(const QList<SeriesRef> &refs)
{
    if (Ex::isChart(*m_root)) return Ex::setRefs(*m_root, refs);
    XmlElement *area = plotAreaEl(*m_root);
    if (area == nullptr || refs.isEmpty()) {
        return false;
    }
    const QList<XmlElement *> plots = plotsOf(*area);
    if (plots.isEmpty()) {
        return false;
    }
    struct Entry {
        XmlElementPtr ser;
        XmlElement *plot = nullptr;
    };
    QHash<int, Entry> existing;
    int nextIdx = 0;
    for (XmlElement *plot : plots) {
        for (const XmlChild &c : plot->children) {
            if (c.element && c.element->is(nsC(), u"ser")) {
                const int idx = int(numVal(c.element->child(nsC(), u"idx"), -1));
                existing.insert(idx, {c.element, plot});
                nextIdx = qMax(nextIdx, idx + 1);
            }
        }
    }
    // The plot new series join, and the series they copy.
    XmlElement *home = plots.first();
    XmlElementPtr model;
    for (const XmlChild &c : home->children) {
        if (c.element && c.element->is(nsC(), u"ser")) {
            model = c.element;
        }
    }
    if (!model) {
        return false;
    }
    QHash<XmlElement *, QList<XmlElementPtr>> placed;
    QSet<int> kept;
    int order = 0;
    for (const SeriesRef &ref : refs) {
        XmlElementPtr ser;
        XmlElement *plot = home;
        if (ref.index >= 0 && existing.contains(ref.index)) {
            ser = existing.value(ref.index).ser;
            plot = existing.value(ref.index).plot;
            kept.insert(ref.index);
        } else {
            ser = newSeriesLike(*model, nextIdx, order, home->name);
            ++nextIdx;
        }
        const QString plotName = plot->name;
        replaceChild(*ser, QStringLiteral("order"), valued(QStringLiteral("order"), order), plotName);
        // The name.
        XmlElementPtr tx = make(QStringLiteral("tx"));
        if (!ref.nameFormula.isEmpty()) {
            tx->appendElement(bareRef(QStringLiteral("strRef"), ref.nameFormula));
        } else if (!ref.name.isEmpty()) {
            tx->appendElement(make(QStringLiteral("v"))).appendText(Ooxml::xmlSafeText(ref.name));
        } else {
            tx = nullptr;
        }
        replaceChild(*ser, QStringLiteral("tx"), tx, plotName);
        const bool xy = plotName == u"scatterChart" || plotName == u"bubbleChart";
        if (xy) {
            setHolder(*ser, QStringLiteral("xVal"), QStringLiteral("numRef"), ref.xFormula, plotName);
            setHolder(*ser, QStringLiteral("yVal"), QStringLiteral("numRef"), ref.valueFormula, plotName);
            if (plotName == u"bubbleChart" && !ref.sizeFormula.isEmpty()) {
                setHolder(*ser, QStringLiteral("bubbleSize"), QStringLiteral("numRef"), ref.sizeFormula, plotName);
            }
        } else {
            setHolder(*ser, QStringLiteral("cat"), QStringLiteral("strRef"), ref.categoryFormula, plotName);
            setHolder(*ser, QStringLiteral("val"), QStringLiteral("numRef"), ref.valueFormula, plotName);
        }
        placed[plot].append(ser);
        ++order;
    }
    // Rebuild each plot's series list in the new order; plots left without
    // series go.
    for (XmlElement *plot : plots) {
        qsizetype at = -1;
        for (qsizetype i = 0; i < plot->children.size(); ++i) {
            if (plot->children.at(i).element && plot->children.at(i).element->is(nsC(), u"ser")) {
                at = at < 0 ? i : at;
            }
        }
        plot->children.removeIf([](const XmlChild &c) { return c.element && c.element->is(nsC(), u"ser"); });
        const QList<XmlElementPtr> list = placed.value(plot);
        if (list.isEmpty()) {
            continue;
        }
        if (at < 0) {
            at = plot->children.size();
        }
        for (qsizetype i = 0; i < list.size(); ++i) {
            plot->children.insert(qMin(at + i, plot->children.size()), XmlChild{list.at(i), QString()});
        }
    }
    area->children.removeIf([&placed](const XmlChild &c) {
        return c.element && isPlotElement(*c.element) && placed.value(c.element.get()).isEmpty();
    });
    QSet<QString> used;
    for (const XmlElement *p : plotsOf(*area)) {
        for (const XmlElement *id : p->elements(nsC(), u"axId")) {
            used.insert(id->attr(u"val"));
        }
    }
    area->children.removeIf([&used](const XmlChild &c) {
        return c.element && isAxisElement(*c.element) && !used.contains(val(c.element->child(nsC(), u"axId")));
    });
    return true;
}

bool Doc::setBlanks(const QString &mode)
{
    if (Ex::isChart(*m_root)) return mode == u"gap";
    static const QStringList allowed{QStringLiteral("gap"), QStringLiteral("zero"), QStringLiteral("span")};
    XmlElement *chart = chartEl(*m_root);
    if (chart == nullptr || !allowed.contains(mode)) {
        return false;
    }
    setValued(*chart, QStringLiteral("dispBlanksAs"), mode);
    return true;
}

bool Doc::setPlotVisibleOnly(bool on)
{
    if (Ex::isChart(*m_root)) return on;
    XmlElement *chart = chartEl(*m_root);
    if (chart == nullptr) {
        return false;
    }
    setValued(*chart, QStringLiteral("plotVisOnly"), on ? QStringLiteral("1") : QStringLiteral("0"));
    return true;
}

} // namespace QindaOffice::Chart
