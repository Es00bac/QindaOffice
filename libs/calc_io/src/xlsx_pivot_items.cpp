// SPDX-License-Identifier: GPL-3.0-or-later
#include "xlsx_pivot_items.h"
#include "xlsx_text.h"
#include "xlsx_xml.h"
#include "ooxml_namespaces.h"

#include <QObject>
#include <limits>

namespace QindaOffice::Calc::IO {
namespace {
const QString ns = QString::fromUtf16(Ooxml::Ns::S);
bool flag(const Ooxml::XmlElement &element, QStringView name, bool fallback)
{
    if (!element.hasAttribute(QStringView(), name)) return fallback;
    const auto value = element.attr(name);
    return value == QLatin1String("1") || value.compare(QLatin1String("true"), Qt::CaseInsensitive) == 0;
}
QByteArray attr(const char *name, const QString &value)
{
    return QByteArray(" ") + name + "=\"" + xmlAttribute(encodeXString(value)) + '"';
}
}

bool readPivotCalculatedItems(const Ooxml::XmlElement &root, PivotCache &cache, QString *problem)
{
    const auto *items = root.child(ns, u"calculatedItems");
    if (!items) return true;
    const auto refuse = [&] {
        if (problem) *problem = QObject::tr("has calculated-item areas QindaCalc cannot edit");
        return false;
    };
    for (const auto *element : items->elements(ns, u"calculatedItem")) {
        PivotCalculatedItem rule;
        bool valid = true;
        if (element->hasAttribute(QStringView(), u"field")) {
            rule.dataField = element->attr(u"field").toInt(&valid);
            if (!valid || rule.dataField < 0 || rule.dataField >= cache.fields.size()) return refuse();
        }
        rule.formula = decodeXString(element->attr(u"formula"));
        const auto *area = element->child(ns, u"pivotArea");
        if (!area || !flag(*area, u"cacheIndex", false) || flag(*area, u"labelOnly", false)
            || flag(*area, u"grandRow", false) || flag(*area, u"grandCol", false)
            || area->hasAttribute(QStringView(), u"offset") || area->child(ns, u"extLst")) return refuse();
        const auto type = area->attr(u"type", QStringLiteral("normal"));
        if (type != QLatin1String("normal") && type != QLatin1String("data") && type != QLatin1String("all")) return refuse();
        if (area->hasAttribute(QStringView(), u"field")) {
            const qint32 measure = area->attr(u"field").toInt(&valid);
            if (!valid || measure < 0 || measure >= cache.fields.size() || (rule.dataField >= 0 && rule.dataField != measure)) return refuse();
            rule.dataField = measure;
        }
        const auto *references = area->child(ns, u"references");
        if (!references) return refuse();
        for (const auto *reference : references->elements(ns, u"reference")) {
            PivotItemScope scope;
            scope.field = reference->attr(u"field").toInt(&valid);
            if (!valid || scope.field < 0 || scope.field >= cache.fields.size()
                || flag(*reference, u"byPosition", false) || flag(*reference, u"relative", false)
                || reference->child(ns, u"extLst")) return refuse();
            for (const char16_t *subtotal : {u"defaultSubtotal", u"sumSubtotal", u"countASubtotal", u"avgSubtotal", u"maxSubtotal",
                    u"minSubtotal", u"productSubtotal", u"countSubtotal", u"stdDevSubtotal", u"stdDevPSubtotal", u"varSubtotal", u"varPSubtotal"})
                if (flag(*reference, subtotal, false)) return refuse();
            scope.selected = flag(*reference, u"selected", true);
            for (const auto *member : reference->elements(ns, u"x")) {
                const qint32 item = member->attr(u"v").toInt(&valid);
                if (!valid || item < 0 || item >= pivotDisplayItems(cache, scope.field).size()) return refuse();
                if (!scope.items.contains(item)) scope.items.append(item);
            }
            if (scope.items.isEmpty()) return refuse();
            rule.scope.append(scope);
        }
        if (rule.scope.isEmpty()) return refuse();
        if (const auto *extension = element->child(ns, u"extLst")) rule.extensions = Ooxml::serializeFragment(*extension).toUtf8();
        cache.calculatedItems.append(rule);
    }
    return true;
}

QByteArray pivotCalculatedItemsXml(const PivotCache &cache)
{
    if (cache.calculatedItems.isEmpty()) return {};
    QByteArray xml = "<calculatedItems count=\"" + QByteArray::number(cache.calculatedItems.size()) + "\">";
    for (const auto &rule : cache.calculatedItems) {
        xml += "<calculatedItem";
        if (rule.dataField >= 0) xml += " field=\"" + QByteArray::number(rule.dataField) + '"';
        xml += attr("formula", rule.formula.startsWith(QLatin1Char('=')) ? rule.formula.mid(1) : rule.formula);
        xml += "><pivotArea cacheIndex=\"1\" outline=\"0\" fieldPosition=\"0\"";
        if (rule.dataField >= 0) xml += " field=\"" + QByteArray::number(rule.dataField) + '"';
        xml += "><references count=\"" + QByteArray::number(rule.scope.size()) + "\">";
        for (const auto &scope : rule.scope) {
            xml += "<reference field=\"" + QByteArray::number(scope.field) + "\" count=\"" + QByteArray::number(scope.items.size()) + '"';
            if (!scope.selected) xml += " selected=\"0\"";
            xml += '>';
            for (const qint32 item : scope.items) xml += "<x v=\"" + QByteArray::number(item) + "\"/>";
            xml += "</reference>";
        }
        xml += "</references></pivotArea>" + rule.extensions + "</calculatedItem>";
    }
    return xml + "</calculatedItems>";
}
} // namespace QindaOffice::Calc::IO
