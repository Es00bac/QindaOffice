// SPDX-License-Identifier: GPL-3.0-or-later
#include "selector_edit.h"
#include "selector_sync.h"
#include "pivot_dates.h"
#include "defined_names.h"
#include "filter_apply.h"
#include "functions/functions.h"
#include "pivot_edit_internal.h"
#include "pivot_compute.h"
#include "drawing_geometry.h"
#include "pivot_source_filters.h"
#include "workbook.h"
#include <QObject>
#include <algorithm>
#include <iterator>
#include <cmath>

namespace QindaOffice::Calc {
const SelectorCache *selectorCacheOf(const Workbook &book, const QUuid &id)
{
    for (const auto &cache : book.selectorCaches) if (cache.id == id) return &cache;
    return nullptr;
}
const SelectorView *selectorViewOf(const Workbook &book, const QUuid &id)
{
    for (const auto &view : book.selectorViews) if (view.id == id) return &view;
    return nullptr;
}
PivotRef pivotById(const Workbook &book, const QUuid &id)
{
    if (id.isNull()) return {};
    for (qint32 s = 0; s < book.sheetCount(); ++s)
        for (qsizetype p = 0; p < book.sheetAt(s).pivots().size(); ++p)
            if (book.sheetAt(s).pivots().at(p).id == id) return {s, qint32(p)};
    return {};
}
namespace {
bool fail(QString *error, const QString &message)
{
    if (error) *error = message;
    return false;
}
qint32 fieldNamed(const PivotCache &cache, const QString &name)
{
    for (qsizetype f = 0; f < cache.fields.size(); ++f)
        if (cache.fields.at(f).name.compare(name, Qt::CaseInsensitive) == 0) return qint32(f);
    return -1;
}
bool overlap(const CellRange &a, const CellRange &b)
{
    return a.isValid() && b.isValid() && a.topLeft.row <= b.bottomRight.row && b.topLeft.row <= a.bottomRight.row
        && a.topLeft.col <= b.bottomRight.col && b.topLeft.col <= a.bottomRight.col;
}
PivotSourceFilter reportFilterImpl(const SelectorCache &cache, const PivotCache &source)
{
    PivotSourceFilter filter;
    filter.selector = cache.id;
    filter.field = cache.fieldName;
    filter.all = cache.all;
    filter.selected = cache.selected;
    filter.rawValues = cache.kind == SelectorKind::Timeline;
    if (cache.kind == SelectorKind::Timeline && cache.timelineFilter) {
        filter.all = false;
        filter.selected.clear();
        const qint32 field = fieldNamed(source, cache.fieldName);
        if (field >= 0) for (const auto &value : source.fields.at(field).items)
            if (pivotDateAccepts(*cache.timelineFilter, value)) filter.selected.append(value);
    } else if (cache.kind == SelectorKind::Timeline && cache.dateSelection) {
        filter.dateFrom = serialFromDate(cache.dateSelection->first);
        filter.dateUntil = serialFromDate(cache.dateSelection->last.addDays(1));
    }
    return filter;
}
struct TableChange { qint32 sheet = -1; qsizetype index = -1; TableSpec table; };
}

PivotSourceFilter selectorReportFilter(const SelectorCache &cache, const PivotCache &source)
{
    return reportFilterImpl(cache, source);
}

bool applySelectorChanges(Workbook &book, const QList<SelectorChange> &requested, QString *error,
                          const QHash<QUuid, PivotTable> &reportEdits)
{
    if (error) error->clear();
    if (requested.isEmpty() && reportEdits.isEmpty()) return true;
    QList<SelectorChange> changes;
    if (!expandSelectorChanges(book, requested, &changes, error)) return false;
    auto caches = book.selectorCaches;
    auto views = book.selectorViews;
    auto names = book.definedNames();
    QList<PivotCache> addedCaches;
    QHash<QUuid, PivotTable> reports = reportEdits;
    QList<TableChange> tables;
    QSet<QUuid> changedIds;
    bool mutated = !reports.isEmpty();
    bool newNames = false;
    for (const auto &change : changes) {
        const auto &next = change.cache;
        if (next.id.isNull() || changedIds.contains(next.id) || !next.modelled || next.fieldName.isEmpty())
            return fail(error, QObject::tr("The selector cache is not editable or appears twice in this operation."));
        changedIds.insert(next.id);
        const auto *old = selectorCacheOf(book, next.id);
        if (old && *old == next && change.newViews.isEmpty() && !change.timelineCache
            && (next.tableName.isEmpty() || change.preserveTableFilter)) continue;
        mutated = true;
        if (old && (old->name != next.name || old->kind != next.kind || old->cacheId != next.cacheId
            || old->tableName != next.tableName || old->fieldName != next.fieldName))
            return fail(error, QObject::tr("A selector's source identity cannot be replaced by a settings edit."));
        if (!old) {
            const auto problem = nameProblem(book, next.name, -1);
            if (!problem.isEmpty()) return fail(error, problem);
            for (const auto &cache : caches)
                if (cache.name.compare(next.name, Qt::CaseInsensitive) == 0)
                    return fail(error, QObject::tr("A selector cache already has that name."));
            DefinedName name;
            name.name = next.name;
            name.formula = QStringLiteral("#N/A");
            name.hidden = true;
            names.append(name);
            newNames = true;
            caches.append(next);
        } else for (auto &cache : caches) if (cache.id == next.id) { cache = next; break; }
        if (next.dateSelection && (!next.dateSelection->first.isValid() || !next.dateSelection->last.isValid()
            || next.dateSelection->first > next.dateSelection->last || next.dateSelection->first.year() < 1900
            || next.dateSelection->last.year() > 9999))
            return fail(error, QObject::tr("Choose a valid timeline date range."));
        if (next.tableName.isEmpty()) {
            const auto *source = pivotCacheOf(book, next.cacheId);
            if (!source || !source->modelled || (source->timelineData && next.kind != SelectorKind::Timeline) || fieldNamed(*source, next.fieldName) < 0)
                return fail(error, QObject::tr("The selector's source PivotTable field is no longer available."));
            if (next.kind == SelectorKind::Timeline) {
                const auto *timeline = change.timelineCache ? &*change.timelineCache : pivotCacheOf(book, next.timelineCacheId);
                if (!timeline || !timeline->timelineData || timeline->source != source->source)
                    return fail(error, QObject::tr("A timeline needs its own cache over the same data source."));
            }
            QSet<QUuid> affected(next.pivotIds.cbegin(), next.pivotIds.cend());
            if (old) affected.unite(QSet<QUuid>(old->pivotIds.cbegin(), old->pivotIds.cend()));
            for (const auto &id : affected) {
                const auto ref = pivotById(book, id);
                const auto *original = pivotOf(book, ref);
                const auto *reportCache = original ? pivotCacheOf(book, original->cacheId) : nullptr;
                if (!original || !original->modelled || !reportCache || !reportCache->modelled)
                    return fail(error, QObject::tr("A connected PivotTable is missing or cannot be edited."));
                const bool connected = next.pivotIds.contains(id);
                if (connected && (next.kind == SelectorKind::Slicer ? original->cacheId != next.cacheId : reportCache->source != source->source || reportCache->timelineData))
                    return fail(error, QObject::tr("Connected slicers need the same PivotTable cache; timelines need the same data source."));
                auto candidate = reports.value(id, *original);
                candidate.sourceFilters.removeIf([&](const auto &filter) { return filter.selector == next.id; });
                if (connected) {
                    const qint32 field = fieldNamed(*reportCache, next.fieldName);
                    if (field < 0 || field >= candidate.fields.size())
                        return fail(error, QObject::tr("A connected PivotTable does not contain the selector field."));
                    const auto filter = selectorReportFilter(next, *reportCache);
                    candidate.sourceFilters.append(filter);
                    auto &settings = candidate.fields[field];
                    settings.pageItem = -1;
                    settings.multipleSelection = true;
                    settings.includeNewItems = next.includeNewItems;
                    settings.hidden.clear();
                    if (filter.rawValues) settings.filters.removeIf([](const auto &one) { return one.kind == PivotFilter::Kind::Date; });
                    if (!filter.rawValues) {
                        QSet<QString> chosen;
                        for (const auto &value : filter.selected) chosen.insert(pivotSourceItemKey(value));
                        const auto items = pivotDisplayItems(*reportCache, field);
                        for (qsizetype i = 0; !filter.all && i < items.size(); ++i)
                            if (!chosen.contains(pivotSourceItemKey(items.at(i)))) settings.hidden.insert(qint32(i));
                    }
                }
                std::stable_sort(candidate.sourceFilters.begin(), candidate.sourceFilters.end(), [](const auto &a, const auto &b) {
                    if (a.selector != b.selector) return a.selector.toRfc4122() < b.selector.toRfc4122();
                    return a.field < b.field;
                });
                if (pivotTableFingerprint(candidate) == pivotTableFingerprint(*original)) reports.remove(id);
                else reports.insert(id, candidate);
            }
        } else {
            qint32 sheet = -1;
            const auto *table = book.tableNamed(next.tableName, &sheet);
            if (!table || next.kind != SelectorKind::Slicer || !next.pivotIds.isEmpty())
                return fail(error, QObject::tr("A table slicer needs an existing table and no PivotTable connections."));
            const auto &allTables = book.sheetAt(sheet).tables();
            const qsizetype index = std::find_if(allTables.cbegin(), allTables.cend(), [&](const auto &item) { return &item == table; }) - allTables.cbegin();
            if (index >= allTables.size()) return fail(error, QObject::tr("The source table could not be found."));
            qint32 column = -1;
            for (qsizetype c = 0; c < table->columnNames.size(); ++c)
                if (table->columnNames.at(c).compare(next.fieldName, Qt::CaseInsensitive) == 0) column = qint32(c);
            if (column < 0) return fail(error, QObject::tr("The source table column could not be found."));
            if (!change.preserveTableFilter) {
            auto pending = std::find_if(tables.begin(), tables.end(), [&](const auto &item) { return item.sheet == sheet && item.index == index; });
            if (pending == tables.end()) { tables.append({sheet, index, *table}); pending = std::prev(tables.end()); }
            QStringList selected;
            bool blank = false;
            for (const auto &value : next.selected) { const auto text = toText(value); if (text.isEmpty()) blank = true; else selected.append(text); }
            auto criterion = next.all ? FilterColumn{} : valuesFilter(selected, blank);
            criterion.showButton = pending->table.filter.columns.value(column).showButton;
            pending->table.filter.columns.insert(column, criterion);
            pending->table.filter.allowed.remove(table->range.topLeft.col + column);
            }
        }
        for (const auto &view : change.newViews) {
            if (view.id.isNull() || view.cache != next.id || view.sheet < 0 || view.sheet >= book.sheetCount()
                || book.sheetAt(view.sheet).isChartSheet() || view.name.isEmpty()
                || !std::isfinite(view.widthPx) || !std::isfinite(view.heightPx) || view.widthPx <= 0 || view.heightPx <= 0)
                return fail(error, QObject::tr("The selector needs a named view with a valid worksheet position and size."));
            if (book.source.selectorReservedViewNames.contains(view.name, Qt::CaseInsensitive))
                return fail(error, QObject::tr("A retained native selector already has that name."));
            for (const auto &other : views)
                if (other.id == view.id || other.name.compare(view.name, Qt::CaseInsensitive) == 0)
                    return fail(error, QObject::tr("A selector view already has that name or identity."));
            const auto frame = drawingFrame(view, book.sheetAt(view.sheet));
            if (!std::isfinite(frame.x()) || !std::isfinite(frame.y()) || !frame.isValid())
                return fail(error, QObject::tr("The selector's worksheet geometry is not valid."));
            views.append(view);
        }
        if (change.timelineCache) {
            const auto &cache = *change.timelineCache;
            if (next.kind != SelectorKind::Timeline || cache.id != next.timelineCacheId || pivotCacheOf(book, cache.id))
                return fail(error, QObject::tr("The dedicated timeline cache identity is not available."));
            for (const auto &added : addedCaches) if (added.id == cache.id)
                return fail(error, QObject::tr("Two timelines cannot create the same cache identity."));
            addedCaches.append(cache);
        }
    }
    if (!mutated) return true;
    QList<PivotInternal::Prepared> prepared;
    for (const auto &[id, candidate] : reports.asKeyValueRange()) {
        const auto ref = pivotById(book, id);
        const auto *cache = pivotCacheOf(book, candidate.cacheId);
        const auto next = PivotInternal::prepare(book, ref, candidate, *cache, false, error);
        if (!next) return false;
        for (const auto &other : prepared)
            if (ref.sheet == other.ref.sheet && overlap(next->render->extent, other.render->extent))
                return fail(error, QObject::tr("The selector change would make connected PivotTables overlap."));
        prepared.append(*next);
    }
    book.beginBatch();
    book.selectorCaches = caches;
    book.selectorViews = views;
    if (newNames) book.setDefinedNames(names);
    book.pivotCaches.append(addedCaches);
    QSet<qint32> filteredSheets;
    for (const auto &table : tables) {
        auto changed = book.sheetAt(table.sheet).tables();
        changed[table.index] = table.table;
        book.sheetAt(table.sheet).setTables(changed);
        filteredSheets.insert(table.sheet);
    }
    for (const auto &report : prepared) PivotInternal::commit(book, report);
    for (const qint32 sheet : filteredSheets) applyFilters(book, sheet);
    book.endBatch();
    if (newNames) book.reindexAll();
    else if (!filteredSheets.isEmpty()) book.recalcAll();
    return true;
}

bool setSelectorSelection(Workbook &book, const QUuid &id, const QList<Value> &selected, bool all, QString *error)
{
    const auto *cache = selectorCacheOf(book, id);
    if (!cache) return fail(error, QObject::tr("The selected slicer no longer exists."));
    auto changed = *cache;
    changed.selected = selected;
    changed.all = all;
    changed.dateSelection.reset();
    changed.timelineFilter.reset();
    return applySelectorChanges(book, {{changed, {}, {}}}, error);
}
bool setTimelineSelection(Workbook &book, const QUuid &id, const std::optional<TimelineRange> &range, QString *error)
{
    const auto *cache = selectorCacheOf(book, id);
    if (!cache || cache->kind != SelectorKind::Timeline) return fail(error, QObject::tr("Select a timeline first."));
    auto changed = *cache;
    changed.dateSelection = range;
    changed.timelineFilter.reset();
    changed.selected.clear();
    changed.all = !range.has_value();
    return applySelectorChanges(book, {{changed, {}, {}}}, error);
}
bool connectSelectorReports(Workbook &book, const QUuid &id, const QList<QUuid> &reports, QString *error)
{
    const auto *cache = selectorCacheOf(book, id);
    if (!cache || !cache->tableName.isEmpty()) return fail(error, QObject::tr("Select a PivotTable slicer or timeline first."));
    auto changed = *cache;
    changed.pivotIds.clear();
    for (const auto &report : reports) if (!changed.pivotIds.contains(report)) changed.pivotIds.append(report);
    return applySelectorChanges(book, {{changed, {}, {}}}, error);
}
bool removeSelectorView(Workbook &book, const QUuid &id)
{
    return book.selectorViews.removeIf([&](const auto &view) { return view.id == id; }) > 0;
}
} // namespace QindaOffice::Calc
