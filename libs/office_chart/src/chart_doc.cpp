// SPDX-License-Identifier: GPL-3.0-or-later
// Chart edit operations, part 1 (chart_doc.h; M105, D-122): the Doc object,
// element lookup, titles, the legend, axes (visibility, titles, gridlines,
// scale, crossing, number format, ticks, display units) and the chart and
// plot areas.

#include "chart_ex.h"
#include "chart_ex_axis.h"
#include "chart_doc_internal.h"

namespace QindaOffice::Chart {

using namespace DocImpl;
using namespace Build;

Doc::Doc(const Ooxml::XmlElement &chartSpace)
    : m_root(chartSpace.clone())
{
}

Doc::Doc(Ooxml::XmlElementPtr ownedTree)
    : m_root(std::move(ownedTree))
{
}

namespace DocImpl {

XmlElement *chartEl(XmlElement &root)
{
    return chartOf(root);
}

XmlElement *plotAreaEl(XmlElement &root)
{
    return plotAreaOf(root);
}

XmlElement *plotAt(XmlElement &root, int plot)
{
    XmlElement *area = plotAreaOf(root);
    if (area == nullptr) {
        return nullptr;
    }
    const QList<XmlElement *> list = plotsOf(*area);
    return plot >= 0 && plot < list.size() ? list.at(plot) : nullptr;
}

QList<XmlElement *> allSeries(XmlElement &root)
{
    QList<XmlElement *> out;
    XmlElement *area = plotAreaOf(root);
    if (area == nullptr) {
        return out;
    }
    for (XmlElement *plot : plotsOf(*area)) {
        for (XmlChild &c : plot->children) {
            if (c.element && c.element->is(nsC(), u"ser")) {
                out.append(c.element.get());
            }
        }
    }
    return out;
}

XmlElement *plotOfSeries(XmlElement &root, const XmlElement *ser)
{
    XmlElement *area = plotAreaOf(root);
    if (area == nullptr) {
        return nullptr;
    }
    for (XmlElement *plot : plotsOf(*area)) {
        for (const XmlChild &c : plot->children) {
            if (c.element.get() == ser) {
                return plot;
            }
        }
    }
    return nullptr;
}

XmlElement *seriesAt(XmlElement &root, const Model &model, int series, XmlElement **plotOut)
{
    if (series < 0 || series >= model.series.size()) {
        return nullptr;
    }
    const int idx = model.series.at(series).index;
    for (XmlElement *ser : allSeries(root)) {
        if (int(numVal(ser->child(nsC(), u"idx"), -1)) == idx) {
            if (plotOut != nullptr) {
                *plotOut = plotOfSeries(root, ser);
            }
            return ser;
        }
    }
    return nullptr;
}

QList<XmlElement *> targetSeries(XmlElement &root, const Model &model, int series)
{
    if (series >= 0) {
        XmlElement *ser = seriesAt(root, model, series);
        return ser != nullptr ? QList<XmlElement *>{ser} : QList<XmlElement *>();
    }
    return allSeries(root);
}

XmlElement *axisFor(XmlElement &root, AxisRole role)
{
    XmlElement *area = plotAreaOf(root);
    if (area == nullptr) {
        return nullptr;
    }
    const QList<XmlElement *> axes = axesOf(*area);
    const auto byId = [&axes](const QString &id) -> XmlElement * {
        for (XmlElement *a : axes) {
            if (val(a->child(nsC(), u"axId")) == id) {
                return a;
            }
        }
        return nullptr;
    };
    if (role == AxisRole::Depth) {
        for (XmlElement *a : axes) {
            if (a->name == u"serAx") {
                return a;
            }
        }
        return nullptr;
    }
    // The axis pairs, in the order their plots first name them.
    QList<QStringList> pairs;
    for (XmlElement *plot : plotsOf(*area)) {
        QStringList ids;
        for (const XmlElement *id : plot->elements(nsC(), u"axId")) {
            ids.append(id->attr(u"val"));
        }
        if (ids.size() >= 2 && !pairs.contains(ids.mid(0, 2))) {
            pairs.append(ids.mid(0, 2));
        }
    }
    const bool secondary = role == AxisRole::SecondaryHorizontal || role == AxisRole::SecondaryVertical;
    const int pair = secondary ? 1 : 0;
    if (pair >= pairs.size()) {
        return nullptr;
    }
    const bool horizontal = role == AxisRole::PrimaryHorizontal || role == AxisRole::SecondaryHorizontal;
    XmlElement *found = nullptr;
    for (const QString &id : pairs.at(pair)) {
        XmlElement *a = byId(id);
        if (a == nullptr) {
            continue;
        }
        const QString pos = val(a->child(nsC(), u"axPos"));
        const bool isHorizontal = pos == u"b" || pos == u"t";
        if (isHorizontal == horizontal) {
            found = a;
            break;
        }
    }
    return found;
}

XmlElement *shapeOf(XmlElement &parent, QStringView plotName)
{
    if (parent.ns == Ex::ns()) {
        if (!parent.child(Ex::ns(), u"spPr")) Ex::put(parent, QStringLiteral("spPr"), Ex::element(QStringLiteral("spPr")));
        return parent.child(Ex::ns(), u"spPr");
    }
    return ensureChild(parent, QStringLiteral("spPr"), plotName);
}

namespace {

const QList<QStringView> &fillNames()
{
    static const QList<QStringView> names{u"noFill", u"solidFill", u"gradFill", u"blipFill", u"pattFill", u"grpFill"};
    return names;
}

} // namespace

void setFill(XmlElement &spPr, const Fill &fill)
{
    for (const QStringView name : fillNames()) {
        spPr.removeChildren(nsA(), name);
    }
    if (XmlElementPtr e = fillElement(fill)) {
        // Fills come before the outline.
        spPr.insertElementBefore(e, {u"ln", u"effectLst", u"effectDag", u"scene3d", u"sp3d", u"extLst"});
    }
}

void setStroke(XmlElement &spPr, const Stroke &stroke)
{
    spPr.removeChildren(nsA(), u"ln");
    if (XmlElementPtr e = strokeElement(stroke)) {
        spPr.insertElementBefore(e, {u"effectLst", u"effectDag", u"scene3d", u"sp3d", u"extLst"});
    }
}

XmlElementPtr lineShape(int widthEmu, int lumMod, int lumOff)
{
    return shape({line(widthEmu, solid(grey(lumMod, lumOff)), false, true)});
}

} // namespace DocImpl

// ---- titles ----------------------------------------------------------------------

bool Doc::setChartTitle(TitleMode mode, const QString &text)
{
    if (Ex::isChart(*m_root)) {
        const QString existing = model().title.text;
        const QString shown = text.isEmpty() ? (existing.isEmpty() ? QStringLiteral("Chart Title") : existing) : text;
        return Ex::setTitle(*m_root, mode == TitleMode::None ? QString() : shown, mode == TitleMode::Overlay);
    }
    XmlElement *chart = chartEl(*m_root);
    if (chart == nullptr) {
        return false;
    }
    if (mode == TitleMode::None) {
        removeChildren(*chart, u"title");
        setValued(*chart, QStringLiteral("autoTitleDeleted"), QStringLiteral("1"));
        return true;
    }
    XmlElement *title = ensureChild(*chart, QStringLiteral("title"));
    if (!text.isEmpty()) {
        replaceChild(*title, QStringLiteral("tx"), richText(text, 1400, false));
    } else if (title->child(nsC(), u"tx") == nullptr && title->child(nsC(), u"txPr") == nullptr) {
        replaceChild(*title, QStringLiteral("tx"), richText(QStringLiteral("Chart Title"), 1400, false));
    }
    setValued(*title, QStringLiteral("overlay"), mode == TitleMode::Overlay ? QStringLiteral("1") : QStringLiteral("0"));
    if (title->child(nsC(), u"spPr") == nullptr) {
        insertOrdered(*title, shape({aEl(QStringLiteral("noFill")), noLine()}));
    }
    setValued(*chart, QStringLiteral("autoTitleDeleted"), QStringLiteral("0"));
    return true;
}

bool Doc::setAxisTitle(AxisRole role, const QString &text)
{
    if (Ex::isChart(*m_root)) return Ex::axisTitle(*m_root, role, text);
    XmlElement *axis = axisFor(*m_root, role);
    if (axis == nullptr) {
        return false;
    }
    if (text.isEmpty()) {
        removeChildren(*axis, u"title");
        return true;
    }
    const bool vertical = val(axis->child(nsC(), u"axPos")) == u"l" || val(axis->child(nsC(), u"axPos")) == u"r";
    XmlElement *title = ensureChild(*axis, QStringLiteral("title"));
    replaceChild(*title, QStringLiteral("tx"), richText(text, 1000, false, vertical ? -5400000 : 0, false));
    setValued(*title, QStringLiteral("overlay"), QStringLiteral("0"));
    if (title->child(nsC(), u"spPr") == nullptr) {
        insertOrdered(*title, shape({aEl(QStringLiteral("noFill")), noLine()}));
    }
    return true;
}

bool Doc::setLegend(LegendMode mode)
{
    if (Ex::isChart(*m_root)) {
        QString pos = QStringLiteral("r");
        if (mode == LegendMode::None) pos.clear();
        else if (mode == LegendMode::Top || mode == LegendMode::TopRight) pos = QStringLiteral("t");
        else if (mode == LegendMode::Left || mode == LegendMode::OverlayLeft) pos = QStringLiteral("l");
        else if (mode == LegendMode::Bottom) pos = QStringLiteral("b");
        return Ex::setLegend(*m_root, pos, mode == LegendMode::OverlayLeft || mode == LegendMode::OverlayRight);
    }
    XmlElement *chart = chartEl(*m_root);
    if (chart == nullptr) {
        return false;
    }
    if (mode == LegendMode::None) {
        removeChildren(*chart, u"legend");
        return true;
    }
    XmlElement *legend = ensureChild(*chart, QStringLiteral("legend"));
    QString pos = QStringLiteral("r");
    bool overlay = false;
    switch (mode) {
    case LegendMode::Top: pos = QStringLiteral("t"); break;
    case LegendMode::Left: pos = QStringLiteral("l"); break;
    case LegendMode::Bottom: pos = QStringLiteral("b"); break;
    case LegendMode::TopRight: pos = QStringLiteral("tr"); break;
    case LegendMode::OverlayRight: overlay = true; break;
    case LegendMode::OverlayLeft: pos = QStringLiteral("l"); overlay = true; break;
    default: break;
    }
    setValued(*legend, QStringLiteral("legendPos"), pos);
    setValued(*legend, QStringLiteral("overlay"), overlay ? QStringLiteral("1") : QStringLiteral("0"));
    removeChildren(*legend, u"layout"); // a chosen position replaces a dragged one
    if (legend->child(nsC(), u"spPr") == nullptr) {
        insertOrdered(*legend, shape({aEl(QStringLiteral("noFill")), noLine()}));
    }
    if (legend->child(nsC(), u"txPr") == nullptr) {
        insertOrdered(*legend, textProps(900));
    }
    return true;
}

// ---- axes ------------------------------------------------------------------------

bool Doc::setAxisVisible(AxisRole role, bool visible)
{
    if (Ex::isChart(*m_root)) return Ex::axisVisible(*m_root, role, visible);
    XmlElement *axis = axisFor(*m_root, role);
    if (axis == nullptr) {
        return false;
    }
    setValued(*axis, QStringLiteral("delete"), visible ? QStringLiteral("0") : QStringLiteral("1"));
    return true;
}

bool Doc::setGridlines(AxisRole role, bool major, bool minor)
{
    if (Ex::isChart(*m_root)) return Ex::axisGridlines(*m_root, role, major, minor);
    XmlElement *axis = axisFor(*m_root, role);
    if (axis == nullptr || axis->name == u"serAx") {
        return false;
    }
    const auto apply = [axis](const QString &name, bool on, int lumOff) {
        if (!on) {
            removeChildren(*axis, name);
        } else if (axis->child(nsC(), name) == nullptr) {
            insertOrdered(*axis, el(name, {lineShape(9525, 15000, lumOff)}));
        }
    };
    apply(QStringLiteral("majorGridlines"), major, 85000);
    apply(QStringLiteral("minorGridlines"), minor, 85000);
    return true;
}

namespace {

XmlElement *scalingOf(XmlElement &axis)
{
    return ensureChild(axis, QStringLiteral("scaling"));
}

bool setScalingNumber(XmlElement *axis, const QString &name, std::optional<double> value)
{
    if (axis == nullptr) {
        return false;
    }
    XmlElement *scaling = scalingOf(*axis);
    if (value) {
        replaceChild(*scaling, name, numberOf(name, *value));
    } else {
        removeChildren(*scaling, name);
    }
    return true;
}

} // namespace

bool Doc::setAxisMin(AxisRole role, std::optional<double> value)
{
    if (Ex::isChart(*m_root)) return Ex::axisNumber(*m_root, role, QStringLiteral("min"), value);
    return setScalingNumber(axisFor(*m_root, role), QStringLiteral("min"), value);
}

bool Doc::setAxisMax(AxisRole role, std::optional<double> value)
{
    if (Ex::isChart(*m_root)) return Ex::axisNumber(*m_root, role, QStringLiteral("max"), value);
    return setScalingNumber(axisFor(*m_root, role), QStringLiteral("max"), value);
}

bool Doc::setAxisMajorUnit(AxisRole role, std::optional<double> value)
{
    if (Ex::isChart(*m_root)) return Ex::axisNumber(*m_root, role, QStringLiteral("majorUnit"), value);
    XmlElement *axis = axisFor(*m_root, role);
    if (axis == nullptr || (axis->name != u"valAx" && axis->name != u"dateAx")) {
        return false;
    }
    if (value && *value > 0) {
        replaceChild(*axis, QStringLiteral("majorUnit"), numberOf(QStringLiteral("majorUnit"), *value));
    } else {
        removeChildren(*axis, u"majorUnit");
    }
    return true;
}

bool Doc::setAxisMinorUnit(AxisRole role, std::optional<double> value)
{
    if (Ex::isChart(*m_root)) return Ex::axisNumber(*m_root, role, QStringLiteral("minorUnit"), value);
    XmlElement *axis = axisFor(*m_root, role);
    if (axis == nullptr || (axis->name != u"valAx" && axis->name != u"dateAx")) {
        return false;
    }
    if (value && *value > 0) {
        replaceChild(*axis, QStringLiteral("minorUnit"), numberOf(QStringLiteral("minorUnit"), *value));
    } else {
        removeChildren(*axis, u"minorUnit");
    }
    return true;
}

bool Doc::setAxisLogBase(AxisRole role, double base)
{
    XmlElement *axis = axisFor(*m_root, role);
    if (axis == nullptr || axis->name != u"valAx" || (base != 0 && (base < 2 || base > 1000))) {
        return false;
    }
    XmlElement *scaling = scalingOf(*axis);
    if (base == 0) {
        removeChildren(*scaling, u"logBase");
    } else {
        replaceChild(*scaling, QStringLiteral("logBase"), numberOf(QStringLiteral("logBase"), base));
        // A log scale cannot start at zero or below.
        for (const char16_t *name : {u"min", u"max"}) {
            const XmlElement *bound = scaling->child(nsC(), name);
            if (bound != nullptr && numVal(bound, 1) <= 0) {
                removeChildren(*scaling, name);
            }
        }
    }
    return true;
}

bool Doc::setAxisReversed(AxisRole role, bool reversed)
{
    XmlElement *axis = axisFor(*m_root, role);
    if (axis == nullptr) {
        return false;
    }
    setValued(*scalingOf(*axis), QStringLiteral("orientation"), reversed ? QStringLiteral("maxMin") : QStringLiteral("minMax"));
    return true;
}

bool Doc::setAxisCrosses(AxisRole role, const QString &crosses, std::optional<double> at)
{
    XmlElement *axis = axisFor(*m_root, role);
    if (axis == nullptr) {
        return false;
    }
    removeChildren(*axis, u"crosses");
    removeChildren(*axis, u"crossesAt");
    if (at) {
        insertOrdered(*axis, numberOf(QStringLiteral("crossesAt"), *at));
    } else {
        insertOrdered(*axis, valued(QStringLiteral("crosses"), crosses.isEmpty() ? QStringLiteral("autoZero") : crosses));
    }
    return true;
}

bool Doc::setAxisNumberFormat(AxisRole role, const QString &code, bool sourceLinked)
{
    if (Ex::isChart(*m_root)) return Ex::axisFormat(*m_root, role, code, sourceLinked);
    XmlElement *axis = axisFor(*m_root, role);
    if (axis == nullptr || axis->name == u"serAx") {
        return false;
    }
    XmlElement *fmt = ensureChild(*axis, QStringLiteral("numFmt"));
    fmt->setAttribute(QString(), QStringLiteral("formatCode"), code.isEmpty() ? QStringLiteral("General") : code);
    fmt->setAttribute(QString(), QStringLiteral("sourceLinked"), sourceLinked ? QStringLiteral("1") : QStringLiteral("0"));
    return true;
}

bool Doc::setAxisTickLabels(AxisRole role, const QString &position)
{
    static const QStringList allowed{QStringLiteral("high"), QStringLiteral("low"), QStringLiteral("nextTo"), QStringLiteral("none")};
    XmlElement *axis = axisFor(*m_root, role);
    if (axis == nullptr || !allowed.contains(position)) {
        return false;
    }
    setValued(*axis, QStringLiteral("tickLblPos"), position);
    return true;
}

bool Doc::setAxisTickMarks(AxisRole role, const QString &major, const QString &minor)
{
    static const QStringList allowed{QStringLiteral("none"), QStringLiteral("in"), QStringLiteral("out"), QStringLiteral("cross")};
    XmlElement *axis = axisFor(*m_root, role);
    if (axis == nullptr || !allowed.contains(major) || !allowed.contains(minor)) {
        return false;
    }
    setValued(*axis, QStringLiteral("majorTickMark"), major);
    setValued(*axis, QStringLiteral("minorTickMark"), minor);
    return true;
}

bool Doc::setDisplayUnits(AxisRole role, const QString &unit, bool showLabel)
{
    static const QStringList allowed{QStringLiteral("hundreds"), QStringLiteral("thousands"), QStringLiteral("tenThousands"),
                                     QStringLiteral("hundredThousands"), QStringLiteral("millions"), QStringLiteral("tenMillions"),
                                     QStringLiteral("hundredMillions"), QStringLiteral("billions"), QStringLiteral("trillions")};
    XmlElement *axis = axisFor(*m_root, role);
    if (axis == nullptr || axis->name != u"valAx") {
        return false;
    }
    if (unit.isEmpty()) {
        removeChildren(*axis, u"dispUnits");
        return true;
    }
    if (!allowed.contains(unit)) {
        return false;
    }
    XmlElementPtr units = make(QStringLiteral("dispUnits"));
    units->appendElement(valued(QStringLiteral("builtInUnit"), unit));
    if (showLabel) {
        units->appendElement(el(QStringLiteral("dispUnitsLbl")));
    }
    replaceChild(*axis, QStringLiteral("dispUnits"), units);
    return true;
}

// ---- areas -----------------------------------------------------------------------

bool Doc::setChartAreaFill(const Fill &fill)
{
    setFill(*shapeOf(*m_root), fill);
    return true;
}

bool Doc::setChartAreaLine(const Stroke &stroke)
{
    setStroke(*shapeOf(*m_root), stroke);
    return true;
}

bool Doc::setPlotAreaFill(const Fill &fill)
{
    XmlElement *chart = Ex::isChart(*m_root) ? m_root->child(Ex::ns(), u"chart") : nullptr;
    XmlElement *area = chart ? chart->child(Ex::ns(), u"plotArea") : plotAreaEl(*m_root);
    if (area == nullptr) {
        return false;
    }
    setFill(*shapeOf(*area), fill);
    return true;
}

} // namespace QindaOffice::Chart
