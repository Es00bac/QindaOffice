// SPDX-License-Identifier: GPL-3.0-or-later
#include "selector_remap.h"
#include "selector_edit.h"
#include "pivot_cache.h"
#include "pivot_edit_internal.h"
#include "pivot_source_filters.h"
#include "workbook.h"
#include <QObject>
#include <algorithm>
namespace QindaOffice::Calc {
namespace {
qint32 fieldNamed(const PivotCache &cache, const QString &name)
{
    for (qsizetype f = 0; f < cache.fields.size(); ++f)
        if (cache.fields.at(f).name.compare(name, Qt::CaseInsensitive) == 0) return qint32(f);
    return -1;
}
QSet<QString> keys(const QList<Value> &values)
{
    QSet<QString> out; for (const auto &value : values) out.insert(pivotSourceItemKey(value)); return out;
}
void remapSelection(SelectorCache &selector, const PivotCache &old, const PivotCache &base, const PivotCache &fresh, bool includeNew)
{
    const auto from = fieldNamed(old, selector.fieldName), mapped = fieldNamed(base, selector.fieldName), to = fieldNamed(fresh, selector.fieldName);
    if (from < 0 || mapped < 0 || to < 0 || selector.all) return;
    const bool raw = selector.kind == SelectorKind::Timeline;
    const auto oldValues = raw ? old.fields.at(from).items : pivotDisplayItems(old, from);
    const auto baseValues = raw ? base.fields.at(mapped).items : pivotDisplayItems(base, mapped);
    const auto newValues = raw ? fresh.fields.at(to).items : pivotDisplayItems(fresh, to);
    auto selected = keys(selector.selected);
    // Calculated-item rename uses a mapping cache with that member renamed at
    // its old index, preserving identity across the simultaneous formula edit.
    for (qsizetype i = 0; i < qMin(oldValues.size(), baseValues.size()); ++i) {
        const auto was = pivotSourceItemKey(oldValues.at(i));
        if (selected.contains(was)) selected.insert(pivotSourceItemKey(baseValues.at(i)));
    }
    if (!raw && old.fields.at(from).group != fresh.fields.at(to).group) {
        const auto &before = old.fields.at(from); const auto &after = fresh.fields.at(to);
        QHash<QString, qint32> rawIndexes;
        for (qsizetype i = 0; i < before.items.size(); ++i) rawIndexes.insert(pivotSourceItemKey(before.items.at(i)), qint32(i));
        for (qsizetype i = 0; i < after.items.size(); ++i) {
            const auto prior = rawIndexes.value(pivotSourceItemKey(after.items.at(i)), -1);
            if (prior < 0) continue;
            const auto oldItem = before.grouped() ? pivotGroupIndex(before.group, before.items.at(prior), prior) : prior;
            const auto newItem = after.grouped() ? pivotGroupIndex(after.group, after.items.at(i), qint32(i)) : qint32(i);
            if (oldItem >= 0 && oldItem < oldValues.size() && newItem >= 0 && newItem < newValues.size()
                && selected.contains(pivotSourceItemKey(oldValues.at(oldItem)))) selected.insert(pivotSourceItemKey(newValues.at(newItem)));
        }
    }
    const auto previous = keys(baseValues);
    selector.selected.clear();
    for (const auto &value : newValues)
        if (selected.contains(pivotSourceItemKey(value)) || (includeNew && selector.includeNewItems && !previous.contains(pivotSourceItemKey(value))))
            selector.selected.append(value);
}
}
void retainSelectorItems(const Workbook &book, const PivotCache &old, PivotCache &fresh)
{
    for (const auto &selector : book.selectorCaches) {
        if (!selector.modelled || selector.cacheId != old.id || selector.kind != SelectorKind::Slicer || !selector.showMissing) continue;
        const auto from = fieldNamed(old, selector.fieldName), to = fieldNamed(fresh, selector.fieldName);
        if (from < 0 || to < 0) continue;
        auto seen = keys(fresh.fields.at(to).items);
        for (qsizetype i = 0; i < old.fields.at(from).items.size(); ++i) {
            if (old.fields.at(from).calculated.contains(qint32(i))) continue;
            const auto &value = old.fields.at(from).items.at(i); const auto key = pivotSourceItemKey(value);
            if (!seen.contains(key)) { fresh.fields[to].items.append(value); seen.insert(key); }
        }
    }
}
bool prepareSelectorRemap(const Workbook &book, const PivotCache &old, const PivotCache &mappingBase,
                          const PivotCache &fresh, bool includeNew, SelectorRemap *plan, QString *error)
{
    plan->caches = book.selectorCaches; plan->timelines.clear();
    QSet<qint32> rebuilt;
    for (auto &selector : plan->caches) {
        if (!selector.modelled || !selector.tableName.isEmpty()) continue;
        const bool own = selector.cacheId == old.id;
        const auto *timeline = selector.kind == SelectorKind::Timeline ? pivotCacheOf(book, selector.timelineCacheId) : nullptr;
        const bool sameTimelineSource = timeline && timeline->source == old.source;
        if (!own && !sameTimelineSource) continue;
        if (fieldNamed(fresh, selector.fieldName) < 0) {
            if (error) *error = QObject::tr("The refreshed source no longer contains the selector field “%1”. Disconnect or remove that selector before replacing this source field.").arg(selector.fieldName);
            return false;
        }
        if (own) remapSelection(selector, old, mappingBase, fresh, includeNew);
        if (sameTimelineSource && !rebuilt.contains(timeline->id)) {
            auto next = fresh;
            next.id = timeline->id; next.timelineData = true; next.sourcePart = timeline->sourcePart;
            next.readFingerprint = timeline->readFingerprint; next.extensions = timeline->extensions;
            next.calculatedItems.clear(); next.fields.removeIf([](const auto &field) { return !field.database; });
            for (auto &field : next.fields) { field.group = {}; field.calculated.clear(); }
            plan->timelines.append(next); rebuilt.insert(next.id);
        }
    }
    return true;
}
void remapSelectorFilters(PivotTable &pivot, const PivotCache &source, const SelectorRemap &plan)
{
    for (const auto &cache : plan.caches) {
        if (!cache.modelled || !cache.pivotIds.contains(pivot.id)) continue;
        pivot.sourceFilters.removeIf([&](const auto &filter) { return filter.selector == cache.id; });
        const auto filter = selectorReportFilter(cache, source); pivot.sourceFilters.append(filter);
        const auto field = fieldNamed(source, cache.fieldName);
        if (field < 0 || field >= pivot.fields.size() || cache.kind == SelectorKind::Timeline) continue;
        auto &settings = pivot.fields[field]; settings.hidden.clear(); settings.pageItem = -1;
        settings.multipleSelection = true; settings.includeNewItems = cache.includeNewItems;
        const auto chosen = keys(cache.selected); const auto values = pivotDisplayItems(source, field);
        for (qsizetype i = 0; !cache.all && i < values.size(); ++i) if (!chosen.contains(pivotSourceItemKey(values.at(i)))) settings.hidden.insert(qint32(i));
    }
    std::sort(pivot.sourceFilters.begin(), pivot.sourceFilters.end(), [](const auto &a, const auto &b) { return a.selector.toRfc4122() < b.selector.toRfc4122(); });
}
void commitSelectorRemap(Workbook &book, const SelectorRemap &plan)
{
    book.selectorCaches = plan.caches;
    for (const auto &timeline : plan.timelines)
        if (auto *cache = PivotInternal::mutableCache(book, timeline.id)) *cache = timeline;
}
void pruneSelectorConnections(Workbook &book)
{
    QSet<QUuid> removed;
    for (const auto &cache : book.selectorCaches) {
        if (!cache.modelled || cache.tableName.isEmpty()) continue;
        const auto *table = book.tableNamed(cache.tableName, nullptr);
        bool field = false;
        if (table) for (const auto &name : table->columnNames) field |= name.compare(cache.fieldName, Qt::CaseInsensitive) == 0;
        if (!table || !field) removed.insert(cache.id);
    }
    book.selectorCaches.removeIf([&](const auto &cache) { return removed.contains(cache.id); });
    book.selectorViews.removeIf([&](const auto &view) { return removed.contains(view.cache); });
    for (auto &cache : book.selectorCaches) {
        cache.pivotIds.removeIf([&](const auto &id) { return !pivotById(book, id).isValid(); });
        if (cache.kind == SelectorKind::Timeline && !cache.pivotIds.isEmpty())
            if (const auto *pivot = pivotOf(book, pivotById(book, cache.pivotIds.first()))) cache.cacheId = pivot->cacheId;
    }
}
}
