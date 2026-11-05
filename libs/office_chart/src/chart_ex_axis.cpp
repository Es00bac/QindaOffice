// SPDX-License-Identifier: GPL-3.0-or-later
#include "chart_ex_axis.h"
#include "chart_ex.h"
#include <cmath>
namespace QindaOffice::Chart::Ex {
using Ooxml::XmlElement;
namespace {
XmlElement *axis(XmlElement &root, AxisRole role)
{
    auto *chart = root.child(ns(), u"chart");
    auto *area = chart ? chart->child(ns(), u"plotArea") : nullptr;
    if (!area) return nullptr;
    const auto model = read(root, {});
    const auto *selected = axisOfRole(model, role);
    if (!selected) return nullptr;
    const int id = selected->id;
    for (auto &child : area->children) if (child.element && child.element->is(ns(), u"axis") && child.element->attr(u"id").toInt() == id) return child.element.get();
    return nullptr;
}
void putAxis(XmlElement &parent, Ooxml::XmlElementPtr e)
{
    const QStringList order{QStringLiteral("catScaling"), QStringLiteral("valScaling"), QStringLiteral("title"), QStringLiteral("units"), QStringLiteral("majorGridlines"), QStringLiteral("minorGridlines"), QStringLiteral("majorTickMarks"), QStringLiteral("minorTickMarks"), QStringLiteral("tickLabels"), QStringLiteral("numFmt"), QStringLiteral("spPr"), QStringLiteral("txPr"), QStringLiteral("extLst")};
    parent.removeChildren(ns(), e->name);
    const auto rank = order.indexOf(e->name);
    qsizetype at = parent.children.size();
    for (qsizetype i = 0; i < parent.children.size(); ++i) if (parent.children[i].element && order.indexOf(parent.children[i].element->name) > rank) { at = i; break; }
    parent.children.insert(at, {e, {}});
}
}
bool axisNumber(XmlElement &root, AxisRole role, const QString &name, std::optional<double> value)
{
    auto *a = axis(root, role); auto *scaling = a ? a->child(ns(), u"valScaling") : nullptr;
    if (!scaling || (value && (!std::isfinite(*value) || ((name == u"majorUnit" || name == u"minorUnit") && *value <= 0)))) return false;
    if (value) scaling->setAttribute({}, name, QString::number(*value, 'g', 17)); else scaling->removeAttribute({}, name);
    return true;
}
bool axisTitle(XmlElement &root, AxisRole role, const QString &text)
{
    auto *a = axis(root, role); if (!a) return false;
    if (text.isEmpty()) { a->removeChildren(ns(), u"title"); return true; }
    auto title = element(QStringLiteral("title"));
    auto tx = element(QStringLiteral("tx")); auto data = element(QStringLiteral("txData")); auto value = element(QStringLiteral("v"));
    value->appendText(text); data->appendElement(value); tx->appendElement(data); title->appendElement(tx);
    putAxis(*a, title); return true;
}
bool axisVisible(XmlElement &root, AxisRole role, bool visible)
{
    auto *a = axis(root, role); if (!a) return false;
    a->setAttribute({}, QStringLiteral("hidden"), visible ? QStringLiteral("0") : QStringLiteral("1")); return true;
}
bool axisGridlines(XmlElement &root, AxisRole role, bool major, bool minor)
{
    auto *a = axis(root, role); if (!a) return false;
    for (const auto &pair : {std::pair{QStringLiteral("majorGridlines"), major}, std::pair{QStringLiteral("minorGridlines"), minor}}) {
        if (!pair.second) a->removeChildren(ns(), pair.first);
        else if (!a->child(ns(), pair.first)) putAxis(*a, element(pair.first));
    }
    return true;
}
bool axisFormat(XmlElement &root, AxisRole role, const QString &code, bool linked)
{
    auto *a = axis(root, role); if (!a) return false;
    auto fmt = element(QStringLiteral("numFmt")); fmt->setAttribute({}, QStringLiteral("formatCode"), code.isEmpty() ? QStringLiteral("General") : code);
    fmt->setAttribute({}, QStringLiteral("sourceLinked"), linked ? QStringLiteral("1") : QStringLiteral("0")); putAxis(*a, fmt); return true;
}
} // namespace QindaOffice::Chart::Ex
