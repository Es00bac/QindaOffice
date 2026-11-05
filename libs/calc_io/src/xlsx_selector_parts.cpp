// SPDX-License-Identifier: GPL-3.0-or-later
#include "xlsx_selector_parts.h"
#include "xlsx_selector_xml.h"
#include "xlsx_xml.h"
namespace QindaOffice::Calc::IO::SelectorParts {
using namespace SelectorXml;
QList<Link> links(const QHash<QString, QByteArray> &parts, const QString &owner)
{
    QList<Link> out;
    const auto root = Ooxml::parseXml(parts.value(Ooxml::relationshipsPartFor(owner)));
    if (root) for (const auto *rel : root->elements()) {
        if (rel->attr(u"TargetMode") == u"External") continue;
        out.append({rel->attr(u"Id"), rel->attr(u"Type"), Ooxml::Package::resolveTarget(owner, rel->attr(u"Target"))});
    }
    return out;
}
QString addLink(QHash<QString, QByteArray> &parts, const QString &owner, const QString &target, const QString &type)
{
    for (const auto &link : links(parts, owner)) if (link.type == type && link.target == target) return link.id;
    return appendRelationship(&parts[Ooxml::relationshipsPartFor(owner)], type,
        Ooxml::relativeTargetFor(owner, target));
}
namespace {
void removeReference(Ooxml::XmlElement &root, const QString &id)
{
    root.children.removeIf([&](const auto &child) { return child.element && child.element->attribute(R, u"id") == id; });
    for (auto &child : root.children) if (child.element) removeReference(*child.element, id);
    static const QSet<QString> lists{QStringLiteral("slicerList"), QStringLiteral("slicerCaches"), QStringLiteral("timelineRefs"), QStringLiteral("timelineCacheRefs"), QStringLiteral("ext"), QStringLiteral("extLst")};
    root.children.removeIf([&](const auto &child) { return child.element && lists.contains(child.element->name) && child.element->children.isEmpty(); });
}
}
void removeLink(QHash<QString, QByteArray> &parts, const QString &owner, const QString &id)
{
    const auto path = Ooxml::relationshipsPartFor(owner);
    auto rels = Ooxml::parseXml(parts.value(path));
    if (rels) { rels->children.removeIf([&](const auto &child) { return child.element && child.element->attr(u"Id") == id; }); parts.insert(path, Ooxml::serializeDocument(*rels)); }
    auto root = Ooxml::parseXml(parts.value(owner));
    if (root) { removeReference(*root, id); parts.insert(owner, Ooxml::serializeDocument(*root)); }
}
QString uniquePart(const QHash<QString, QByteArray> &parts, const QString &stem)
{
    for (int i = 1;; ++i) { const auto name = stem + QString::number(i) + QStringLiteral(".xml"); if (!parts.contains(name)) return name; }
}
void addReference(QHash<QString, QByteArray> &parts, const QString &owner, const QString &id, bool timeline, bool cache)
{
    auto root = Ooxml::parseXml(parts.value(owner)); if (!root) return;
    const auto ns = timeline ? X15 : X14;
    const QString listName = timeline ? (cache ? QStringLiteral("timelineCacheRefs") : QStringLiteral("timelineRefs"))
        : (cache ? QStringLiteral("slicerCaches") : QStringLiteral("slicerList"));
    const QString refName = timeline ? (cache ? QStringLiteral("timelineCacheRef") : QStringLiteral("timelineRef"))
        : (cache ? QStringLiteral("slicerCache") : QStringLiteral("slicer"));
    Ooxml::XmlElementPtr list;
    if (const auto *old = root->descendant(ns, listName)) list = old->clone();
    else list = std::make_shared<Ooxml::XmlElement>(ns, listName);
    for (const auto *child : list->elements()) if (child->attribute(R, u"id") == id) return;
    list->appendElement(ns, refName).setAttribute(R, QStringLiteral("id"), id);
    const QString uri = timeline ? (cache ? QStringLiteral("{D0CA8CA8-9F24-4464-BF8E-62219DCF47F9}") : QStringLiteral("{7E03D99C-DC04-49d9-9315-930204A7B6E9}"))
        : (cache ? QStringLiteral("{BBE1A952-AA13-448e-AADC-164F8A28A991}") : QStringLiteral("{A8765BA9-456A-4dab-B4F3-ACF838C121DE}"));
    extension(*root, S, uri, list); parts.insert(owner, Ooxml::serializeDocument(*root));
}
}
