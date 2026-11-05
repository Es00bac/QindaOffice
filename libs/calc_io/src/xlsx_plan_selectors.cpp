// SPDX-License-Identifier: GPL-3.0-or-later
#include "xlsx_selectors.h"
#include "xlsx_selector_xml.h"
#include "xlsx_manifest.h"
#include "selector_edit.h"
#include "pivot_edit.h"
#include "pivot_cache.h"
#include "drawing_geometry.h"
namespace QindaOffice::Calc::IO {
void planSelectorParts(const Workbook &book, PatchManifest *manifest)
{
    using namespace SelectorXml;
    QSet<qint32> used;
    QHash<qint32, qint32> nativeIds;
    for (const auto &cache : book.pivotCaches) {
        const auto xml = Ooxml::parseXml(cache.extensions);
        const auto *native = xml ? xml->descendant(X14, u"pivotCacheDefinition") : nullptr;
        if (native && native->hasAttribute({}, u"pivotCacheId")) {
            const auto id = native->attr(u"pivotCacheId").toInt();
            nativeIds.insert(cache.id, id); used.insert(id);
        }
    }
    qint32 next = 0;
    for (const auto &cache : book.selectorCaches) {
        if (!cache.modelled) continue;
        PatchManifest::SelectorCachePatch patch; patch.spec = cache;
        patch.unchanged = !cache.sourcePart.isEmpty() && cache.sourceFingerprint == cacheFingerprint(book, cache);
        auto nativeItems = cache; nativeItems.hideItemsWithNoData = false; nativeItems.showMissing = true;
        patch.items = selectorItems(book, nativeItems);
        patch.bounds = cache.kind == SelectorKind::Timeline ? selectorDateBounds(book, cache) : std::nullopt;
        const qint32 cacheId = cache.kind == SelectorKind::Timeline ? cache.timelineCacheId : cache.cacheId;
        if (cache.tableName.isEmpty()) if (const auto *source = pivotCacheOf(book, cacheId)) {
            const auto field = fieldNamed(*source, cache.fieldName);
            patch.sourceField = field;
            if (field >= 0) {
                patch.indexedValues = cache.kind == SelectorKind::Timeline ? source->fields.at(field).items : pivotDisplayItems(*source, field);
                manifest->selectorListedFields[cacheId].insert(field);
            }
            if (!nativeIds.contains(cacheId)) {
                while (used.contains(next)) ++next;
                nativeIds.insert(cacheId, next); used.insert(next++);
                patch.unchanged = false;
            }
            patch.nativeCacheId = nativeIds.value(cacheId);
            manifest->selectorPivotCacheIds.insert(cacheId, patch.nativeCacheId);
        }
        for (const auto &id : cache.pivotIds) {
            const auto ref = pivotById(book, id);
            if (const auto *pivot = pivotOf(book, ref)) patch.reports.append({ref.sheet, pivot->name});
        }
        manifest->selectorCaches.append(patch);
    }
    for (const auto &view : book.selectorViews) {
        if (view.sheet < 0 || view.sheet >= book.sheetCount()) continue;
        const auto *cache = selectorCacheOf(book, view.cache);
        if (!cache || !cache->modelled) continue;
        PatchManifest::SelectorViewPatch patch;
        patch.sheetPart = QStringLiteral("xl/worksheets/sheet%1.xml").arg(view.sheet + 1);
        patch.spec = view; patch.frame = drawingFrame(view, book.sheetAt(view.sheet));
        patch.unchanged = !view.sourcePart.isEmpty() && view.sourceFingerprint == viewFingerprint(view);
        manifest->selectorViews.append(patch);
    }
}
}
