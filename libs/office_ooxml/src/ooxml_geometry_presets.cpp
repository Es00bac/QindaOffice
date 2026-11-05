// SPDX-License-Identifier: GPL-3.0-or-later
#include "ooxml_geometry_definition.h"
#include "ooxml_namespaces.h"
#include <QFile>
#include <QHash>
#include <QResource>

static void initializeShapeCatalogue()
{
    Q_INIT_RESOURCE(office_shape_catalogue);
}

namespace QindaOffice::Ooxml::Geometry {
namespace {
const QHash<QString, XmlElementPtr> &definitions()
{
    static const auto catalogue = [] {
        initializeShapeCatalogue();
        QHash<QString, XmlElementPtr> out;
        QFile file(QStringLiteral(":/qindaoffice/drawings/presetShapeDefinitions.xml"));
        if (!file.open(QIODevice::ReadOnly)) return out;
        const auto root = parseXml(file.readAll());
        if (root) for (const auto *shape : root->elements()) out.insert(shape->name, shape->clone());
        return out;
    }();
    return catalogue;
}
}
QStringList presetNames()
{
    auto names = definitions().keys(); names.sort(); return names;
}
Adjustments presetDefaults(const QString &name)
{
    Adjustments out;
    const auto shape = definitions().value(name);
    const auto *list = shape ? shape->child(Ns::A, u"avLst") : nullptr;
    if (list) for (const auto *guide : list->elements(Ns::A, u"gd")) {
        const auto formula = guide->attr(u"fmla").split(QLatin1Char(' '), Qt::SkipEmptyParts);
        if (formula.size() == 2 && formula.first() == u"val") out.append({guide->attr(u"name"), formula.last().toLongLong()});
    }
    return out;
}
Outline presetOutline(const QString &name, const QRectF &rect, const Adjustments &adjust)
{
    if (rect.isEmpty() && !isOpenPreset(name)) return {};
    const auto shape = definitions().value(name);
    return shape ? definitionOutline(*shape, rect, adjust) : Outline{};
}
QRectF textRect(const QString &name, const QRectF &rect, const Adjustments &adjust)
{
    return presetOutline(name, rect, adjust).textBounds.value_or(rect.normalized());
}
bool isOpenPreset(const QString &name)
{
    return name == u"line" || name == u"lineInv" || name == u"arc"
        || name.endsWith(u"Brace") || name.endsWith(u"Bracket")
        || name == u"bracePair" || name == u"bracketPair"
        || name.startsWith(u"straightConnector") || name.startsWith(u"bentConnector") || name.startsWith(u"curvedConnector");
}
}
