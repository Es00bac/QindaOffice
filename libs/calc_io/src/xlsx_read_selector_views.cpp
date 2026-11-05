// SPDX-License-Identifier: GPL-3.0-or-later
#include "xlsx_selectors.h"
#include "xlsx_selector_xml.h"
#include "xlsx_drawing_anchor.h"
#include "xlsx_drawing_info.h"
#include "selector_edit.h"
#include "pivot_edit.h"
#include "workbook.h"
#include <QObject>
#include <cmath>
namespace QindaOffice::Calc::IO {
namespace {
using namespace SelectorXml;
const Ooxml::XmlElement *nativeFrame(const Ooxml::XmlElement &anchor)
{
    const auto *frame = anchor.is(XDR, u"graphicFrame") ? &anchor : anchor.child(XDR, u"graphicFrame");
    if (frame && (frame->descendant(SLE, u"slicer") || frame->descendant(TSLE, u"timeslicer"))) return frame;
    for (const auto *child : anchor.elements())
        if (child->ns == MC) if (const auto *found = nativeFrame(*child)) return found;
    if (anchor.ns == MC) for (const auto *child : anchor.elements())
        if (const auto *found = nativeFrame(*child)) return found;
    return nullptr;
}
bool readView(const Ooxml::XmlElement &xml, const SelectorCache &cache, SelectorView &view)
{
    view.cache = cache.id;
    view.name = decodeXString(xml.attr(u"name")); view.sourceName = view.name;
    const QUuid nativeId(xml.attribute(XR10, u"uid"));
    if (!nativeId.isNull()) { view.id = nativeId; view.nativeIdentity = true; }
    view.caption = decodeXString(xml.attr(u"caption", cache.fieldName));
    view.style = decodeXString(xml.attr(u"style"));
    if (const auto *ext = xml.child(xml.ns, u"extLst")) view.extensions = Ooxml::serializeFragment(*ext).toUtf8();
    if (cache.kind == SelectorKind::Slicer) {
        if (xml.hasAttribute({}, u"level")) return false; // OLAP-only attribute
        view.columns = xml.attr(u"columnCount", QStringLiteral("1")).toInt();
        view.itemHeight = xml.attr(u"rowHeight").toDouble() / 9525.0;
        view.startItem = xml.attr(u"startItem", QStringLiteral("0")).toInt();
        view.showHeader = flag(xml, u"showCaption", true);
        view.lockedPosition = flag(xml, u"lockedPosition", false);
        return view.columns > 0 && view.columns <= 20000 && view.startItem >= 0
            && std::isfinite(view.itemHeight) && view.itemHeight > 0;
    }
    const int level = xml.attr(u"level", QStringLiteral("-1")).toInt();
    const int selection = xml.attr(u"selectionLevel", QStringLiteral("-1")).toInt();
    if (level < 0 || level > 3 || selection < 0 || selection > 3) return false;
    view.level = TimelineLevel(level); view.selectionLevel = TimelineLevel(selection);
    view.showHeader = flag(xml, u"showHeader", true);
    view.showSelectionLabel = flag(xml, u"showSelectionLabel", true);
    view.showTimeLevel = flag(xml, u"showTimeLevel", true);
    view.showScrollbar = flag(xml, u"showHorizontalScrollbar", true);
    view.scrollPosition = date(xml.attr(u"scrollPosition"));
    return !view.name.isEmpty();
}
}
const Ooxml::XmlElement *findSelectorAnchor(const Ooxml::XmlElement &element)
{
    using namespace SelectorXml;
    if (element.ns == XDR && (element.name == u"oneCellAnchor" || element.name == u"twoCellAnchor" || element.name == u"absoluteAnchor")
        && nativeFrame(element)) return &element;
    if (element.ns == MC) for (const auto *child : element.elements())
        if (const auto *anchor = findSelectorAnchor(*child)) return anchor;
    return nullptr;
}
void validateSelectorConnections(Workbook &book)
{
    for (auto &cache : book.selectorCaches) {
        if (!cache.modelled) continue;
        if (cache.pivotIds.size() != cache.sourcePivotParts.size()) {
            cache.modelled = false;
            cache.unsupportedReason = QObject::tr("A selector's connected PivotTable could not be resolved.");
        }
        if (cache.kind == SelectorKind::Timeline && !cache.pivotIds.isEmpty()) {
            const auto *report = pivotOf(book, pivotById(book, cache.pivotIds.front()));
            if (report) cache.cacheId = report->cacheId;
        }
    }
    for (qint32 s = 0; s < book.sheetCount(); ++s) for (auto &pivot : book.sheetAt(s).mutablePivots()) {
        pivot.sourceFilters.removeIf([&](const auto &filter) {
            const auto *cache = selectorCacheOf(book, filter.selector); return !cache || !cache->modelled;
        });
        pivot.readFingerprint = pivotTableFingerprint(pivot);
    }
}
void finishSelectorRead(const Ooxml::Package &package, Workbook &book, QStringList *warnings)
{
    using namespace SelectorXml;
    QSet<QString> names;
    QSet<QUuid> ids;
    for (auto &cache : book.selectorCaches) {
        for (const auto &id : cache.pivotIds) {
            const auto *pivot = pivotOf(book, pivotById(book, id));
            if (!pivot || !pivot->modelled) {
                cache.modelled = false; cache.unsupportedReason = QObject::tr("A connected PivotTable cannot be edited.");
            }
        }
        if (!cache.modelled) book.source.selectorCacheParts.removeAll(cache.sourcePart);
        cache.sourceFingerprint = cacheFingerprint(book, cache);
    }
    for (qint32 s = 0; s < book.sheetCount(); ++s) {
        auto &sheet = book.sheetAt(s);
        const auto sheetPart = sheet.source().part;
        QHash<QString, QPair<QString, Ooxml::XmlElementPtr>> definitions;
        QString drawingPart;
        for (const auto &rel : package.relationships(sheetPart)) {
            if (rel.external) continue;
            const auto part = package.targetPart(sheetPart, rel);
            if (rel.type.endsWith(u"/drawing")) drawingPart = part;
            if (!rel.type.endsWith(u"/slicer") && !rel.type.endsWith(u"/timeline")) continue;
            const auto xml = package.xml(part);
            if (!xml) continue;
            for (const auto *element : xml->elements())
                if (element->is(X14, u"slicer") || element->is(X15, u"timeline")) {
                    const auto name = decodeXString(element->attr(u"name"));
                    definitions.insert(name.toCaseFolded(), {part, element->clone()});
                    if (!book.source.selectorReservedViewNames.contains(name, Qt::CaseInsensitive)) book.source.selectorReservedViewNames.append(name);
                    if (!QUuid(element->attribute(XR10, u"uid")).isNull()) book.source.selectorViewIdentityKinds |= element->ns == X15 ? 2 : 1;
                }
        }
        const auto drawing = package.xml(drawingPart);
        if (!drawing || sheet.isChartSheet()) continue;
        auto source = sheet.source();
        const auto anchors = drawing->elements();
        for (qsizetype i = 0; i < anchors.size(); ++i) {
            const auto *anchor = findSelectorAnchor(*anchors.at(i));
            const auto *frame = anchor ? nativeFrame(*anchor) : nullptr;
            if (!frame) continue;
            const auto *reference = frame->descendant(SLE, u"slicer");
            const bool timeline = !reference;
            if (timeline) reference = frame->descendant(TSLE, u"timeslicer");
            const auto name = decodeXString(reference->attr(u"name"));
            const auto definition = definitions.value(name.toCaseFolded());
            if (!definition.second) continue;
            const auto cacheName = decodeXString(definition.second->attr(u"cache"));
            const SelectorCache *cache = nullptr;
            for (const auto &candidate : book.selectorCaches)
                if (candidate.name.compare(cacheName, Qt::CaseInsensitive) == 0) cache = &candidate;
            if (!cache || !cache->modelled || (cache->kind == SelectorKind::Timeline) != timeline) continue;
            SelectorView view;
            if (!readView(*definition.second, *cache, view) || !readDrawingAnchor(*anchor, sheet, &view)) continue;
            view.info = readDrawingInfo(*frame);
            if (const auto *nv = frame->child(XDR, u"nvGraphicFramePr")) {
                if (const auto *props = nv->child(XDR, u"cNvPr")) view.hidden = flag(*props, u"hidden", false);
                if (const auto *locks = nv->descendant(A, u"graphicFrameLocks")) view.lockAspect = flag(*locks, u"noChangeAspect", false);
            }
            if (const auto *transform = frame->child(XDR, u"xfrm")) {
                view.rotation = transform->attr(u"rot").toDouble() / 60000.0;
                view.flipH = flag(*transform, u"flipH", false); view.flipV = flag(*transform, u"flipV", false);
            }
            view.sheet = s; view.sourceSheet = sheetPart; view.sourceObject = qint32(i); view.sourcePart = definition.first;
            if (names.contains(view.name.toCaseFolded()) || ids.contains(view.id)) continue;
            names.insert(view.name.toCaseFolded()); ids.insert(view.id);
            view.sourceFingerprint = viewFingerprint(view);
            book.selectorViews.append(view);
            book.source.selectorReservedViewNames.removeIf([&](const auto &name) { return name.compare(view.name, Qt::CaseInsensitive) == 0; });
            source.modelledObjects.append(qint32(i));
            book.source.selectorViewParts[view.sourcePart].append(view.sourceName);
        }
        sheet.setSource(source);
    }
    if (warnings) for (const auto &cache : book.selectorCaches)
        if (!cache.modelled) warnings->append(QObject::tr("Selector “%1” was kept read-only: %2").arg(cache.name, cache.unsupportedReason));
}
}
