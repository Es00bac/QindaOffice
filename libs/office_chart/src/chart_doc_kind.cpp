// SPDX-License-Identifier: GPL-3.0-or-later
// Chart edit operations, part 3 (chart_doc.h; M105, D-122): Change Chart
// Type. A plot is rebuilt as the new kind — within one plot element only
// its options change (clustered ↔ stacked, markers on and off); across
// elements each series is converted (index, name, colour, per-point
// formats, data labels, trendlines and error bars kept where the new kind
// has them) and the axes made what the kind needs. A combo chart draws each
// series as its own kind, on the primary or a secondary value axis.

#include "chart_ex.h"
#include "chart_new.h"
#include "chart_doc_internal.h"

namespace QindaOffice::Chart {

using namespace DocImpl;
using namespace Build;

namespace {

// Two kinds share a plot element when these agree.
QString signature(const ChartKind &kind)
{
    return kind.element + QLatin1Char('|') + kind.barDir + QLatin1Char('|') + kind.grouping + QLatin1Char('|') + kind.ofPieType
        + QLatin1Char('|') + (kind.filled ? QStringLiteral("f") : QString()) + (kind.wireframe ? QStringLiteral("w") : QString())
        + (kind.element == u"radarChart" && kind.markers ? QStringLiteral("m") : QString());
}

QString signatureOf(const XmlElement &plot)
{
    const QString grouping = val(plot.child(nsC(), u"grouping"));
    const QString filled = val(plot.child(nsC(), u"radarStyle")) == u"filled" ? QStringLiteral("f") : QString();
    const QString wire = boolVal(plot.child(nsC(), u"wireframe"), false) ? QStringLiteral("w") : QString();
    const QString radarMarkers = val(plot.child(nsC(), u"radarStyle")) == u"marker" ? QStringLiteral("m") : QString();
    return plot.name + QLatin1Char('|') + val(plot.child(nsC(), u"barDir")) + QLatin1Char('|') + grouping + QLatin1Char('|')
        + val(plot.child(nsC(), u"ofPieType")) + QLatin1Char('|') + filled + wire + radarMarkers;
}

// ---- axes ---------------------------------------------------------------------------

struct AxisNeed {
    QString element;
    QString position;
    bool value = false;
};

QList<AxisNeed> axesFor(const ChartKind &kind, bool secondary)
{
    if (pieLike(kind)) {
        return {};
    }
    if (xyKind(kind)) {
        return {{QStringLiteral("valAx"), QStringLiteral("b"), true}, {QStringLiteral("valAx"), secondary ? QStringLiteral("r") : QStringLiteral("l"), true}};
    }
    const bool horizontal = kind.barDir == u"bar";
    QList<AxisNeed> needs{{QStringLiteral("catAx"), horizontal ? QStringLiteral("l") : QStringLiteral("b"), false},
                          {QStringLiteral("valAx"), secondary ? (horizontal ? QStringLiteral("t") : QStringLiteral("r")) : (horizontal ? QStringLiteral("b") : QStringLiteral("l")), true}};
    const bool depth = kind.family == u"surface" || (kind.threeD && kind.grouping == u"standard" && kind.element != u"pie3DChart");
    if (depth) {
        needs.append({QStringLiteral("serAx"), QStringLiteral("b"), false});
    }
    return needs;
}

XmlElement *axisWithId(XmlElement &area, const QString &id)
{
    for (XmlElement *a : axesOf(area)) {
        if (val(a->child(nsC(), u"axId")) == id) {
            return a;
        }
    }
    return nullptr;
}

int freshAxisId(XmlElement &area)
{
    int next = 509002001;
    for (XmlElement *a : axesOf(area)) {
        next = qMax(next, int(numVal(a->child(nsC(), u"axId"), 0)) + 1);
    }
    return next;
}

// The plot's axes made what `kind` needs (keeping those whose element fits),
// and axes no plot names any more removed.
void fitAxes(XmlElement &root, XmlElement &plot, const ChartKind &kind, const QStringList &candidates, bool secondary)
{
    XmlElement &area = *plotAreaEl(root);
    const QList<AxisNeed> needs = axesFor(kind, secondary);
    plot.removeChildren(nsC(), u"axId");
    QStringList chosen;
    QStringList pool = candidates;
    for (const AxisNeed &need : needs) {
        QString id;
        for (const QString &candidate : std::as_const(pool)) {
            const XmlElement *axis = axisWithId(area, candidate);
            const QString element = axis != nullptr ? (axis->name == u"dateAx" ? QStringLiteral("catAx") : axis->name) : QString();
            if (element == need.element) {
                id = candidate;
                break;
            }
        }
        if (id.isEmpty()) {
            id = QString::number(freshAxisId(area));
            // Reserve it now so the next need does not take the same number.
            XmlElementPtr placeholder = make(need.element);
            placeholder->appendElement(valued(QStringLiteral("axId"), id));
            insertOrdered(area, placeholder);
        }
        pool.removeAll(id);
        chosen.append(id);
    }
    const QString valueId = [&] {
        for (int i = 0; i < needs.size(); ++i) {
            if (needs.at(i).value) {
                return chosen.at(i);
            }
        }
        return QString();
    }();
    for (int i = 0; i < needs.size(); ++i) {
        const AxisNeed &need = needs.at(i);
        const QString cross = need.value ? (needs.size() > 1 ? chosen.at(0) : QString()) : valueId;
        const QString crossFor = xyKind(kind) ? chosen.at(1 - i) : (need.element == u"valAx" ? chosen.at(0) : valueId);
        XmlElement *axis = axisWithId(area, chosen.at(i));
        const bool midCat = kind.family == u"area" || xyKind(kind);
        const bool deleted = secondary && !need.value;
        const bool fits = axis != nullptr && axis->child(nsC(), u"crossAx") != nullptr
            && (axis->name == need.element || (axis->name == u"dateAx" && need.element == u"catAx"));
        if (fits) {
            setValued(*axis, QStringLiteral("axPos"), need.position);
            setValued(*axis, QStringLiteral("crossAx"), crossFor);
            if (axis->name == u"valAx") {
                setValued(*axis, QStringLiteral("crossBetween"), midCat ? QStringLiteral("midCat") : QStringLiteral("between"));
            }
            if (secondary && need.value) {
                setValued(*axis, QStringLiteral("crosses"), QStringLiteral("max"));
            }
            continue;
        }
        XmlElementPtr fresh = axisElement(need.element, chosen.at(i).toInt(), crossFor.toInt(), need.position, need.value,
                                          need.value && !secondary && (i == 1 || xyKind(kind)), deleted, secondary && need.value, midCat);
        (void)cross;
        bool replaced = false;
        for (XmlChild &c : area.children) {
            if (c.element.get() == axis && axis != nullptr) {
                c.element = fresh;
                replaced = true;
            }
        }
        if (!replaced) {
            insertOrdered(area, fresh);
        }
    }
    // A placeholder reserved above that no need used would be invalid: all were used.
    for (const QString &id : std::as_const(chosen)) {
        insertOrdered(plot, valued(QStringLiteral("axId"), id), plot.name);
    }
    // Axes no plot refers to any more.
    QSet<QString> used;
    for (const XmlElement *p : plotsOf(area)) {
        for (const XmlElement *id : p->elements(nsC(), u"axId")) {
            used.insert(id->attr(u"val"));
        }
    }
    area.children.removeIf([&used](const XmlChild &c) {
        return c.element && isAxisElement(*c.element) && !used.contains(val(c.element->child(nsC(), u"axId")));
    });
}

QStringList axisIdsOf(const XmlElement &plot)
{
    QStringList ids;
    for (const XmlElement *id : plot.elements(nsC(), u"axId")) {
        ids.append(id->attr(u"val"));
    }
    return ids;
}

// Whether a plot is on the secondary axes (its axes differ from the first plot's).
bool isSecondary(XmlElement &root, const XmlElement &plot)
{
    const QList<XmlElement *> plots = plotsOf(*plotAreaEl(root));
    if (plots.isEmpty() || plots.first() == &plot) {
        return false;
    }
    return axisIdsOf(*plots.first()).mid(0, 2) != axisIdsOf(plot).mid(0, 2);
}

// The options of a plot element that stay while only they change.
void adjustInPlace(XmlElement &plot, const ChartKind &kind)
{
    const QString name = plot.name;
    if (name == u"barChart" || name == u"bar3DChart") {
        setValued(plot, QStringLiteral("barDir"), kind.barDir.isEmpty() ? QStringLiteral("col") : kind.barDir, name);
        setValued(plot, QStringLiteral("grouping"), kind.grouping.isEmpty() ? QStringLiteral("clustered") : kind.grouping, name);
        if (name == u"barChart") {
            plot.removeChildren(nsC(), u"overlap");
            if (kind.grouping != u"clustered") {
                insertOrdered(plot, valued(QStringLiteral("overlap"), 100), name);
            } else {
                insertOrdered(plot, valued(QStringLiteral("overlap"), -27), name);
            }
        }
    } else if (name == u"lineChart" || name == u"line3DChart" || name == u"areaChart" || name == u"area3DChart") {
        setValued(plot, QStringLiteral("grouping"), kind.grouping.isEmpty() ? QStringLiteral("standard") : kind.grouping, name);
    } else if (name == u"radarChart") {
        setValued(plot, QStringLiteral("radarStyle"), kind.filled ? QStringLiteral("filled") : (kind.markers ? QStringLiteral("marker") : QStringLiteral("standard")), name);
    } else if (name == u"scatterChart") {
        setValued(plot, QStringLiteral("scatterStyle"), kind.smooth ? QStringLiteral("smoothMarker") : QStringLiteral("lineMarker"), name);
    } else if (name == u"ofPieChart") {
        setValued(plot, QStringLiteral("ofPieType"), kind.ofPieType.isEmpty() ? QStringLiteral("pie") : kind.ofPieType, name);
    } else if (name == u"surfaceChart" || name == u"surface3DChart") {
        setValued(plot, QStringLiteral("wireframe"), kind.wireframe ? QStringLiteral("1") : QStringLiteral("0"), name);
    }
    // The series follow the kind's look: markers, smoothing, lines, explosion.
    for (XmlChild &c : plot.children) {
        if (!c.element || !c.element->is(nsC(), u"ser")) {
            continue;
        }
        XmlElement &ser = *c.element;
        if (name == u"lineChart" || name == u"scatterChart" || (name == u"radarChart" && !kind.filled)) {
            const XmlElement *old = ser.child(nsC(), u"marker");
            XmlElementPtr m = make(QStringLiteral("marker"));
            m->appendElement(valued(QStringLiteral("symbol"), kind.markers ? QStringLiteral("circle") : QStringLiteral("none")));
            if (kind.markers) {
                m->appendElement(valued(QStringLiteral("size"), 5));
                XmlElementPtr colour = colourOf(ser.child(nsC(), u"spPr"));
                m->appendElement(shape({solid(colour ? colour : accent(int(numVal(ser.child(nsC(), u"idx"), 0)))), line(9525, solid(colour ? colour->clone() : accent(int(numVal(ser.child(nsC(), u"idx"), 0)))), false)}));
            }
            (void)old;
            replaceChild(ser, QStringLiteral("marker"), m, name);
        }
        if (name == u"lineChart" || name == u"scatterChart") {
            setValued(ser, QStringLiteral("smooth"), kind.smooth ? QStringLiteral("1") : QStringLiteral("0"), name);
        }
        if (name == u"scatterChart") {
            XmlElement *spPr = shapeOf(ser, name);
            if (!kind.lines) {
                setStroke(*spPr, Stroke{Stroke::Kind::None, {}, 25.4 / 2.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin});
            } else if (spPr->child(nsA(), u"ln") == nullptr || spPr->child(nsA(), u"ln")->child(nsA(), u"noFill") != nullptr) {
                XmlElementPtr colour = colourOf(spPr);
                spPr->removeChildren(nsA(), u"ln");
                spPr->insertElementBefore(line(19050, solid(colour ? colour : accent(int(numVal(ser.child(nsC(), u"idx"), 0)))), true, true), {u"effectLst", u"extLst"});
            }
        }
        if (name == u"pieChart" || name == u"doughnutChart" || name == u"ofPieChart" || name == u"pie3DChart") {
            if (kind.exploded) {
                setValued(ser, QStringLiteral("explosion"), QStringLiteral("25"), name);
            } else {
                ser.removeChildren(nsC(), u"explosion");
            }
        }
    }
}

} // namespace

bool Doc::changeKind(int plot, const QString &kindId)
{
    const ChartKind *kindPtr = kindById(kindId);
    if (kindPtr && (kindPtr->extended || Ex::isChart(*m_root))) {
        const Model current = model();
        // PivotCharts require classic c:pivotSource; native ChartEx cannot
        // represent that binding (also enforced by Calc's type chooser).
        if (!current.pivotSource.isEmpty()) return false;
        if (Ex::isChart(*m_root) && kindIdOf(current, plot) == kindId) return true;
        if (plot != 0 || current.plots.size() != 1 || current.series.size() < minimumSeries(*kindPtr)) return false;
        NewChart spec; spec.kindId = kindId; spec.title = current.title.text;
        spec.legendPosition = current.legend.present ? current.legend.position : QString();
        spec.modern = current.plots.first().modern;
        for (const auto &s : current.series) {
            NewSeries n; n.name = s.name; n.nameFormula = s.nameFormula; n.categoryFormula = s.categoryFormula; n.valueFormula = s.valueFormula;
            n.categories = s.categories; n.outerLevels = s.outerLevels; n.values = s.values; n.valueFormat = s.valueFormat;
            n.modern = s.modern; n.xFormula = s.xFormula; n.xValues = s.xValues; n.sizeFormula = s.sizeFormula; n.sizes = s.sizes;
            spec.series.append(n);
        }
        auto next = newChartSpace(spec); if (!next) return false;
        m_root = next; return true;
    }
    XmlElement *old = plotAt(*m_root, plot);
    XmlElement *area = plotAreaEl(*m_root);
    if (kindPtr == nullptr || old == nullptr || area == nullptr) {
        return false;
    }
    const ChartKind &kind = *kindPtr;
    const QList<XmlElement *> plots = plotsOf(*area);
    if ((pieLike(kind) || plotFor(kind).kind == PlotKind::Surface) && plots.size() > 1) {
        return false; // pies and surfaces cannot be combined
    }
    // A stock plot holds exactly three series (high-low-close) or four
    // (open-high-low-close); Excel refuses the change otherwise.
    if (kind.family == u"stock") {
        const int count = int(old->elements(nsC(), u"ser").size());
        if (count != (kind.open ? 4 : 3)) {
            return false;
        }
    }
    if (old->name == kind.element) {
        adjustInPlace(*old, kind);
        const QStringList ids = axisIdsOf(*old);
        fitAxes(*m_root, *old, kind, ids, isSecondary(*m_root, *old));
        // 3-D settings follow the kind.
        return true;
    }
    const bool secondary = isSecondary(*m_root, *old);
    const QStringList ids = axisIdsOf(*old);
    XmlElementPtr fresh = plotShell(kind, kind.element);
    for (const XmlChild &c : old->children) {
        if (c.element && c.element->is(nsC(), u"ser")) {
            insertOrdered(*fresh, convertSeries(*c.element, kind, kind.element), kind.element);
        }
    }
    // The plot's own labels move across when the new kind takes them.
    if (const XmlElement *labels = plotFor(kind).kind == PlotKind::Surface ? nullptr : old->child(nsC(), u"dLbls")) {
        XmlElementPtr copy = labels->clone();
        if (!labelPositions(plotFor(kind)).contains(val(copy->child(nsC(), u"dLblPos")))) {
            copy->removeChildren(nsC(), u"dLblPos");
        }
        replaceChild(*fresh, QStringLiteral("dLbls"), copy, kind.element);
    }
    for (XmlChild &c : area->children) {
        if (c.element.get() == old) {
            c.element = fresh;
        }
    }
    fitAxes(*m_root, *fresh, kind, ids, secondary);
    // 3-D kinds need a view; flat ones lose it.
    XmlElement *chart = chartEl(*m_root);
    if (chart != nullptr) {
        const bool any3D = [&] {
            for (const XmlElement *p : plotsOf(*area)) {
                if (p->name.contains(QLatin1String("3D"))) {
                    return true;
                }
            }
            return plotFor(kind).kind == PlotKind::Surface && kind.contour;
        }();
        if (any3D && chart->child(nsC(), u"view3D") == nullptr) {
            XmlElementPtr view = make(QStringLiteral("view3D"));
            view->appendElement(valued(QStringLiteral("rotX"), kind.contour ? 90 : (pieLike(kind) ? 30 : 15)));
            view->appendElement(valued(QStringLiteral("rotY"), kind.contour || pieLike(kind) ? 0 : 20));
            view->appendElement(flag(QStringLiteral("rAngAx"), kind.family == u"column" || kind.family == u"bar"));
            insertOrdered(*chart, view);
        } else if (!any3D) {
            for (const char16_t *name : {u"view3D", u"floor", u"sideWall", u"backWall"}) {
                chart->removeChildren(nsC(), name);
            }
        }
    }
    return true;
}

bool Doc::setSeriesKind(int series, const QString &kindId, bool secondary)
{
    const ChartKind *kindPtr = kindById(kindId);
    if (Ex::isChart(*m_root) || (kindPtr && kindPtr->extended)) return false; // ChartEx cannot be combined with classic plots.
    const Model m = model();
    XmlElement *oldPlot = nullptr;
    XmlElement *ser = seriesAt(*m_root, m, series, &oldPlot);
    XmlElement *area = plotAreaEl(*m_root);
    if (kindPtr == nullptr || ser == nullptr || oldPlot == nullptr || area == nullptr) {
        return false;
    }
    const ChartKind &kind = *kindPtr;
    if (pieLike(kind) || kind.family == u"surface" || kind.family == u"stock") {
        return false; // those take the whole chart (Change Chart Type, not a combo)
    }
    const QList<XmlElement *> plots = plotsOf(*area);
    for (const XmlElement *p : plots) {
        if (p->name.startsWith(u"pie") || p->name == u"doughnutChart" || p->name == u"ofPieChart" || p->name.startsWith(u"surface")
            || p->name == u"radarChart") {
            return false;
        }
    }
    const QString wanted = signature(kind);
    // Another plot of the same kind on the right axes?
    XmlElement *target = nullptr;
    for (XmlElement *p : plots) {
        if (signatureOf(*p) == wanted && isSecondary(*m_root, *p) == secondary && p != oldPlot) {
            target = p;
        }
    }
    const bool alone = [&] {
        int count = 0;
        for (const XmlChild &c : oldPlot->children) {
            count += c.element && c.element->is(nsC(), u"ser") ? 1 : 0;
        }
        return count == 1;
    }();
    if (target == nullptr && alone && isSecondary(*m_root, *oldPlot) == secondary) {
        // The series is its plot: change that plot's kind in place.
        const int plotIndex = int(plots.indexOf(oldPlot));
        return changeKind(plotIndex, kindId);
    }
    XmlElementPtr converted = convertSeries(*ser, kind, kind.element);
    // Take it out of its plot.
    const XmlElement *serRaw = ser;
    QStringList oldIds = axisIdsOf(*oldPlot);
    oldPlot->children.removeIf([serRaw](const XmlChild &c) { return c.element.get() == serRaw; });
    ser = nullptr;
    if (target != nullptr) {
        insertOrdered(*target, converted, target->name);
    } else {
        XmlElementPtr fresh = plotShell(kind, kind.element);
        insertOrdered(*fresh, converted, kind.element);
        insertOrdered(*area, fresh);
        // Candidate axes: those of another plot on the same side, else (primary)
        // the moved series' own.
        QStringList candidates;
        for (const XmlElement *p : plotsOf(*area)) {
            if (p != fresh.get() && p != oldPlot && isSecondary(*m_root, *p) == secondary) {
                candidates = axisIdsOf(*p);
                break;
            }
        }
        if (candidates.isEmpty() && !secondary) {
            candidates = oldIds;
        }
        fitAxes(*m_root, *fresh, kind, candidates, secondary);
    }
    // An emptied plot goes, with the axes only it used.
    bool empty = true;
    for (const XmlChild &c : oldPlot->children) {
        empty = empty && !(c.element && c.element->is(nsC(), u"ser"));
    }
    if (empty) {
        area->children.removeIf([oldPlot](const XmlChild &c) { return c.element.get() == oldPlot; });
        QSet<QString> used;
        for (const XmlElement *p : plotsOf(*area)) {
            for (const XmlElement *id : p->elements(nsC(), u"axId")) {
                used.insert(id->attr(u"val"));
            }
        }
        area->children.removeIf([&used](const XmlChild &c) {
            return c.element && isAxisElement(*c.element) && !used.contains(val(c.element->child(nsC(), u"axId")));
        });
    }
    return true;
}

} // namespace QindaOffice::Chart
