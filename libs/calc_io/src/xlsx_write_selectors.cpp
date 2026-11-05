// SPDX-License-Identifier: GPL-3.0-or-later
#include "xlsx_selectors.h"
#include "xlsx_selector_parts.h"
#include "xlsx_selector_xml.h"
#include "xlsx_write_selector_cache.h"
#include "xlsx_carry_context.h"
#include "xlsx_xml.h"
#include <QObject>
namespace QindaOffice::Calc::IO {
namespace {
using namespace SelectorXml;
using namespace SelectorParts;
const QString Book = QStringLiteral("xl/workbook.xml");
void timelineCacheList(QHash<QString, QByteArray> &parts)
{
    auto book = Ooxml::parseXml(parts.value(Book)); if (!book) return;
    auto *ordinary = book->child(S, u"pivotCaches");
    if (!ordinary) return;
    auto timelines = book->descendant(X15, u"timelineCachePivotCaches")
        ? book->descendant(X15, u"timelineCachePivotCaches")->clone()
        : std::make_shared<Ooxml::XmlElement>(X15, QStringLiteral("timelineCachePivotCaches"));
    const auto relations = links(parts, Book);
    QSet<QString> moved;
    for (const auto *cache : ordinary->elements(S, u"pivotCache")) {
        const auto id = cache->attribute(R, u"id"); QString part;
        for (const auto &rel : relations) if (rel.id == id) part = rel.target;
        const auto root = Ooxml::parseXml(parts.value(part));
        const auto *native = root ? root->descendant(X15, u"timelinePivotCacheDefinition") : nullptr;
        if (native && flag(*native, u"timelineData", false)) {
            bool exists = false; for (const auto *existing : timelines->elements()) exists |= existing->attribute(R, u"id") == id;
            if (!exists) timelines->appendElement(cache->clone());
            moved.insert(id);
        }
    }
    ordinary->children.removeIf([&](const auto &child) { return child.element && moved.contains(child.element->attribute(R, u"id")); });
    if (ordinary->elements().isEmpty()) book->removeChildren(S, u"pivotCaches");
    if (!timelines->elements().isEmpty()) extension(*book, S, QStringLiteral("{A2CB5862-8E78-49c6-8D9D-AF26E26ADB89}"), timelines);
    parts.insert(Book, Ooxml::serializeDocument(*book));
}
}
bool applySelectorParts(QHash<QString, QByteArray> *target, const PatchManifest &manifest, QString *error)
{
    using namespace SelectorXml;
    using namespace SelectorParts;
    if (manifest.selectorCaches.isEmpty() && manifest.source.selectorCacheParts.isEmpty() && manifest.source.selectorViewParts.isEmpty()) return true;
    auto &parts = *target;
    const auto source = manifest.source.carried.isEmpty() ? std::shared_ptr<const Ooxml::Package>{}
                                                        : Ooxml::Package::fromData(manifest.source.carried);
    QSet<QString> ownedNames, retained;
    if (source) for (const auto &part : manifest.source.selectorCacheParts)
        if (const auto xml = source->xml(part)) ownedNames.insert(decodeXString(xml->attr(u"name")).toCaseFolded());
    for (const auto &cache : manifest.selectorCaches) retained.insert(cache.spec.name.toCaseFolded());
    for (const auto &link : links(parts, Book)) {
        if (!link.type.endsWith(u"/slicerCache") && !link.type.endsWith(u"/timelineCache", Qt::CaseInsensitive)) continue;
        const auto root = Ooxml::parseXml(parts.value(link.target)); if (!root) continue;
        const auto name = decodeXString(root->attr(u"name")).toCaseFolded();
        if (ownedNames.contains(name) && !retained.contains(name)) removeLink(parts, Book, link.id);
    }
    for (const auto &patch : manifest.selectorCaches) {
        const auto &cache = patch.spec;
        const bool timeline = cache.kind == SelectorKind::Timeline;
        QString destination, relationship;
        Ooxml::XmlElementPtr original;
        for (const auto &link : links(parts, Book)) {
            if (!link.type.endsWith(timeline ? u"/timelineCache" : u"/slicerCache", Qt::CaseInsensitive)) continue;
            const auto root = Ooxml::parseXml(parts.value(link.target));
            if (root && decodeXString(root->attr(u"name")).compare(cache.name, Qt::CaseInsensitive) == 0) {
                destination = link.target; relationship = link.id; original = root; break;
            }
        }
        if (!destination.isEmpty() && patch.unchanged) continue;
        if (destination.isEmpty() && source && !cache.sourcePart.isEmpty()) {
            Carry::Context context(target, manifest, source);
            destination = context.copyPart(cache.sourcePart);
            if (!context.flush(error)) return false;
            original = Ooxml::parseXml(parts.value(destination));
        }
        if (destination.isEmpty()) destination = uniquePart(parts, timeline ? QStringLiteral("xl/timelineCaches/timelineCache") : QStringLiteral("xl/slicerCaches/slicerCache"));
        const auto xml = selectorCacheDefinition(patch, parts, original);
        if (!xml) { if (error) *error = QObject::tr("Selector “%1” cannot be saved because its source is unavailable.").arg(cache.name); return false; }
        parts.insert(destination, Ooxml::serializeDocument(*xml));
        appendContentTypeOverride(&parts[QStringLiteral("[Content_Types].xml")], QLatin1Char('/') + destination,
            timeline ? QStringLiteral("application/vnd.ms-excel.timelineCache+xml") : QStringLiteral("application/vnd.ms-excel.slicerCache+xml"));
        if (relationship.isEmpty()) relationship = addLink(parts, Book, destination, QStringLiteral("http://schemas.microsoft.com/office/")
            + (timeline ? QStringLiteral("2011/relationships/timelineCache") : QStringLiteral("2007/relationships/slicerCache")));
        if (relationship.isEmpty()) { if (error) *error = QObject::tr("The selector cache relationship could not be written."); return false; }
        addReference(parts, Book, relationship, timeline, true);
    }
    timelineCacheList(parts);
    return writeViews(parts, manifest, source, error);
}
}
