// SPDX-License-Identifier: GPL-3.0-or-later
#include "xlsx_selector_parts.h"
#include "xlsx_selector_xml.h"
#include "xlsx_xml.h"
#include <QObject>
namespace QindaOffice::Calc::IO::SelectorParts {
bool writeViews(QHash<QString, QByteArray> &parts, const PatchManifest &manifest,
                const std::shared_ptr<const Ooxml::Package> &source, QString *error)
{
    using namespace SelectorXml;
    QSet<QString> dirtySources;
    QHash<QString, QStringList> current;
    for (const auto &view : manifest.selectorViews) {
        if (!view.spec.sourcePart.isEmpty()) {
            current[view.spec.sourcePart].append(view.spec.sourceName);
            if (!view.unchanged) dirtySources.insert(view.spec.sourcePart);
        }
    }
    for (const auto &[part, names] : manifest.source.selectorViewParts.asKeyValueRange()) {
        auto expected = names, actual = current.value(part); expected.sort(); actual.sort();
        if (expected != actual) dirtySources.insert(part);
    }
    QSet<QString> removeNames;
    for (const auto &part : dirtySources)
        for (const auto &name : manifest.source.selectorViewParts.value(part)) removeNames.insert(name.toCaseFolded());
    // Remove only owned definitions. Unknown native entries sharing the part
    // remain with their existing relationship and extension-reference identity.
    QSet<QString> touchedParts;
    for (const auto &sheet : manifest.sheets) for (const auto &link : links(parts, sheet.sheetPart)) {
        if (!link.type.endsWith(u"/slicer") && !link.type.endsWith(u"/timeline")) continue;
        auto tree = Ooxml::parseXml(parts.value(link.target)); if (!tree) continue;
        const auto count = tree->children.size();
        tree->children.removeIf([&](const auto &child) { return child.element && removeNames.contains(decodeXString(child.element->attr(u"name")).toCaseFolded()); });
        if (tree->children.size() != count) { parts.insert(link.target, Ooxml::serializeDocument(*tree)); touchedParts.insert(link.target); }
    }
    for (const auto &patch : manifest.selectorViews) {
        const auto &view = patch.spec;
        const SelectorCache *cache = nullptr;
        for (const auto &candidate : manifest.selectorCaches) if (candidate.spec.id == view.cache) cache = &candidate.spec;
        if (!cache) continue;
        const bool timeline = cache->kind == SelectorKind::Timeline;
        const QString kind = timeline ? QStringLiteral("timeline") : QStringLiteral("slicer");
        bool present = false;
        QString destination;
        for (const auto &link : links(parts, patch.sheetPart)) {
            if (!link.type.endsWith(QLatin1Char('/') + kind)) continue;
            if (destination.isEmpty()) destination = link.target;
            const auto tree = Ooxml::parseXml(parts.value(link.target));
            if (tree) for (const auto *element : tree->elements())
                if (decodeXString(element->attr(u"name")).compare(view.name, Qt::CaseInsensitive) == 0) present = true;
        }
        if (present && patch.unchanged && !dirtySources.contains(view.sourcePart)) continue;
        if (destination.isEmpty()) {
            destination = uniquePart(parts, timeline ? QStringLiteral("xl/timelines/timeline") : QStringLiteral("xl/slicers/slicer"));
            Ooxml::XmlElement root(timeline ? X15 : X14, timeline ? QStringLiteral("timelines") : QStringLiteral("slicers"));
            parts.insert(destination, Ooxml::serializeDocument(root));
            appendContentTypeOverride(&parts[QStringLiteral("[Content_Types].xml")], QLatin1Char('/') + destination,
                timeline ? QStringLiteral("application/vnd.ms-excel.timeline+xml") : QStringLiteral("application/vnd.ms-excel.slicer+xml"));
            const auto type = QStringLiteral("http://schemas.microsoft.com/office/") + (timeline ? QStringLiteral("2011/relationships/timeline") : QStringLiteral("2007/relationships/slicer"));
            const auto id = addLink(parts, patch.sheetPart, destination, type);
            if (id.isEmpty()) { if (error) *error = QObject::tr("The selector view relationship could not be written."); return false; }
            addReference(parts, patch.sheetPart, id, timeline, false);
        }
        auto tree = Ooxml::parseXml(parts.value(destination));
        if (!tree) { if (error) *error = QObject::tr("The selector definition part cannot be read."); return false; }
        Ooxml::XmlElementPtr original;
        if (source && !view.sourcePart.isEmpty()) if (auto part = source->xml(view.sourcePart))
            for (const auto *element : part->elements())
                if (decodeXString(element->attr(u"name")).compare(view.sourceName, Qt::CaseInsensitive) == 0) { original = element->clone(); inheritCompatibility(*part, *original); }
        tree->children.removeIf([&](const auto &child) { return child.element && decodeXString(child.element->attr(u"name")).compare(view.name, Qt::CaseInsensitive) == 0; });
        tree->appendElement(viewDefinition(view, *cache, original)); parts.insert(destination, Ooxml::serializeDocument(*tree));
        touchedParts.insert(destination);
    }
    for (const auto &sheet : manifest.sheets) for (const auto &link : links(parts, sheet.sheetPart)) {
        if (!touchedParts.contains(link.target)) continue;
        const auto tree = Ooxml::parseXml(parts.value(link.target));
        if (tree && tree->elements().isEmpty()) removeLink(parts, sheet.sheetPart, link.id);
    }
    return true;
}
}
