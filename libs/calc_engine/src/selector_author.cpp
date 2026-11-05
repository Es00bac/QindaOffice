// SPDX-License-Identifier: GPL-3.0-or-later
#include "selector_author.h"
#include "defined_names.h"
#include "drawing_geometry.h"
#include "drawing_order.h"
#include "filter_apply.h"
#include "filter_dates.h"
#include "number_format.h"
#include "pivot_source_filters.h"
#include "pivot_cache.h"
#include "workbook.h"
#include <QObject>
#include <algorithm>
#include <iterator>

namespace QindaOffice::Calc {
namespace {
QString nameBase(const QString &field, const QString &prefix)
{
    QString base = prefix;
    for (const QChar ch : field) base += ch.isLetterOrNumber() || ch == QLatin1Char('_') ? ch : QLatin1Char('_');
    return base.left(240);
}
QString cacheName(const Workbook &book, const QList<SelectorCache> &caches, const QString &base)
{
    auto candidate = base;
    for (int number = 2;; ++number) {
        const bool taken = std::any_of(caches.cbegin(), caches.cend(), [&](const auto &cache) {
            return cache.name.compare(candidate, Qt::CaseInsensitive) == 0;
        });
        if (!taken && nameProblem(book, candidate, -1).isEmpty()) return candidate;
        candidate = base + QString::number(number);
    }
}
QString viewName(const Workbook &book, const QList<SelectorView> &views, const QString &base)
{
    auto candidate = base;
    for (int number = 2;; ++number) {
        if (!book.source.selectorReservedViewNames.contains(candidate, Qt::CaseInsensitive) && std::none_of(views.cbegin(), views.cend(), [&](const auto &view) {
                return view.name.compare(candidate, Qt::CaseInsensitive) == 0;
            })) return candidate;
        candidate = base + QString::number(number);
    }
}
qint32 fieldIndex(const PivotCache &cache, const QString &name)
{
    for (qsizetype f = 0; f < cache.fields.size(); ++f)
        if (cache.fields.at(f).name.compare(name, Qt::CaseInsensitive) == 0) return qint32(f);
    return -1;
}
void initialPivotSelection(SelectorCache &selector, const PivotTable &pivot, const PivotCache &cache, qint32 field)
{
    const auto &settings = pivot.fields.at(field);
    selector.includeNewItems = settings.includeNewItems;
    if (selector.kind == SelectorKind::Timeline) {
        for (const auto &filter : settings.filters) if (filter.kind == PivotFilter::Kind::Date) {
            selector.timelineFilter = filter;
            selector.all = false;
        }
    }
    const auto displayed = pivotDisplayItems(cache, field);
    QSet<qint32> chosen;
    if (pivot.pageFields.contains(field) && !settings.multipleSelection && settings.pageItem >= 0) chosen.insert(settings.pageItem);
    else for (qsizetype i = 0; i < displayed.size(); ++i) if (!settings.hidden.contains(qint32(i))) chosen.insert(qint32(i));
    if (chosen.size() == displayed.size()) return;
    selector.all = false;
    if (selector.kind == SelectorKind::Slicer) {
        for (qsizetype i = 0; i < displayed.size(); ++i) if (chosen.contains(qint32(i))) selector.selected.append(displayed.at(i));
    } else {
        const auto &source = cache.fields.at(field);
        for (qsizetype i = 0; i < source.items.size(); ++i) {
            const qint32 item = source.grouped() ? pivotGroupIndex(source.group, source.items.at(i), qint32(i)) : qint32(i);
            if (chosen.contains(item)) selector.selected.append(source.items.at(i));
        }
    }
}
}

QList<QUuid> createSelectors(Workbook &book, const QList<SelectorRequest> &requests, QString *error)
{
    if (error) error->clear();
    const auto refuse = [&](const QString &message) { if (error) *error = message; return QList<QUuid>{}; };
    if (requests.isEmpty()) return refuse(QObject::tr("Choose at least one field for the selector."));
    auto caches = book.selectorCaches;
    auto views = book.selectorViews;
    QList<SelectorChange> changes;
    QList<QUuid> inserted;
    qint32 nextCacheId = nextPivotCacheId(book);
    for (const auto &request : requests) {
        if (request.fieldName.isEmpty()) return refuse(QObject::tr("Choose a source field for the selector."));
        const auto *pivot = request.tableName.isEmpty() ? pivotOf(book, request.pivot) : nullptr;
        const auto *source = pivot ? pivotCacheOf(book, pivot->cacheId) : nullptr;
        qint32 field = -1;
        qint32 tableSheet = -1;
        const TableSpec *table = nullptr;
        if (request.tableName.isEmpty()) {
            field = source ? fieldIndex(*source, request.fieldName) : -1;
            if (!pivot || !pivot->modelled || !source || !source->modelled || source->timelineData
                || field < 0 || field >= pivot->fields.size() || !source->fields.at(field).formula.isEmpty())
                return refuse(QObject::tr("Choose an editable PivotTable source field."));
            if (request.kind == SelectorKind::Timeline && (!source->fields.at(field).database
                || !isDateFormatCode(source->fields.at(field).numberFormat)))
                return refuse(QObject::tr("A timeline needs a source field formatted as dates."));
        } else {
            table = book.tableNamed(request.tableName, &tableSheet);
            if (!table || request.kind != SelectorKind::Slicer)
                return refuse(QObject::tr("Choose a table for the slicer; timelines filter PivotTables."));
            for (qsizetype c = 0; c < table->columnNames.size(); ++c)
                if (table->columnNames.at(c).compare(request.fieldName, Qt::CaseInsensitive) == 0) field = qint32(c);
            if (field < 0) return refuse(QObject::tr("The table column is no longer available."));
        }
        auto found = std::find_if(caches.begin(), caches.end(), [&](const auto &cache) {
            return cache.modelled && cache.kind == request.kind && cache.tableName.compare(request.tableName, Qt::CaseInsensitive) == 0
                && (table || cache.cacheId == source->id) && cache.fieldName.compare(request.fieldName, Qt::CaseInsensitive) == 0;
        });
        SelectorCache cache;
        std::optional<PivotCache> timeline;
        if (found != caches.end()) cache = *found;
        else {
            cache.kind = request.kind;
            cache.nativeIdentity = std::any_of(caches.cbegin(), caches.cend(), [&](const auto &item) { return item.kind == request.kind && item.nativeIdentity; });
            cache.tableName = request.tableName;
            cache.cacheId = source ? source->id : -1;
            cache.fieldName = request.fieldName;
            cache.name = cacheName(book, caches, nameBase(request.fieldName,
                request.kind == SelectorKind::Timeline ? QStringLiteral("Timeline_") : QStringLiteral("Slicer_")));
            if (pivot) initialPivotSelection(cache, *pivot, *source, field);
            else {
                auto range = table->range;
                if (table->totalsRow) --range.bottomRight.row;
                const auto criteria = effectiveCriteria(table->filter, range);
                const auto criterion = criteria.value(range.topLeft.col + field);
                cache.all = criterion.kind == FilterColumn::Kind::None;
                if (!cache.all) for (const auto &item : selectorItems(book, cache))
                    if (item.selected) cache.selected.append(item.value);
            }
            if (request.kind == SelectorKind::Timeline) {
                QString problem;
                if (!selectorDateBounds(book, cache, &problem)) return refuse(problem.isEmpty() ? QObject::tr("The date field has no dates to show.") : problem);
                timeline = *source;
                timeline->id = nextCacheId++;
                timeline->timelineData = true;
                timeline->sourcePart.clear();
                timeline->readFingerprint.clear();
                timeline->extensions.clear();
                timeline->calculatedItems.clear();
                timeline->fields.removeIf([](const auto &one) { return !one.database; });
                for (auto &one : timeline->fields) { one.group = {}; one.calculated.clear(); }
                cache.timelineCacheId = timeline->id;
            }
            caches.append(cache);
            found = std::prev(caches.end());
        }
        if (pivot && !cache.pivotIds.contains(pivot->id)) cache.pivotIds.append(pivot->id);
        *found = cache;
        SelectorView view;
        static_cast<DrawingAnchor &>(view) = request.placement;
        view.id = QUuid::createUuid();
        view.zOrder = nextDrawingZOrder(book, view.sheet);
        for (const auto &other : views) if (other.sheet == view.sheet) view.zOrder = qMax(view.zOrder, other.zOrder + 1);
        view.cache = cache.id;
        view.nativeIdentity = (book.source.selectorViewIdentityKinds & (request.kind == SelectorKind::Timeline ? 2 : 1)) != 0;
        for (const auto &other : views) if (other.nativeIdentity)
            for (const auto &candidate : caches) if (candidate.id == other.cache && candidate.kind == request.kind) view.nativeIdentity = true;
        view.name = viewName(book, views, nameBase(request.fieldName, request.kind == SelectorKind::Timeline ? QStringLiteral("Timeline_") : QStringLiteral("Slicer_")));
        view.caption = request.fieldName;
        view.lockAspect = false;
        view.widthPx = view.widthPx > 0 ? view.widthPx : request.kind == SelectorKind::Timeline ? 500 : 240;
        view.heightPx = view.heightPx > 0 ? view.heightPx : request.kind == SelectorKind::Timeline ? 150 : 270;
        view.style = request.kind == SelectorKind::Timeline ? QStringLiteral("TimelineStyleLight1") : QStringLiteral("SlicerStyleLight1");
        view.info.name = view.name;
        if (view.sheet < 0 || view.sheet >= book.sheetCount()
            || !setDrawingFrame(view, book.sheetAt(view.sheet), drawingFrame(view, book.sheetAt(view.sheet))))
            return refuse(QObject::tr("The selector does not fit at this worksheet position."));
        views.append(view);
        inserted.append(view.id);
        auto change = std::find_if(changes.begin(), changes.end(), [&](const auto &entry) { return entry.cache.id == cache.id; });
        if (change == changes.end()) changes.append({cache, {view}, timeline, true});
        else { change->cache = cache; change->newViews.append(view); }
    }
    return applySelectorChanges(book, changes, error) ? inserted : QList<QUuid>{};
}
bool copySheetSelectors(Workbook &book, qint32 source, qint32 target,
                         const QHash<QUuid, QUuid> &pivots, const QHash<QString, QString> &tables,
                         QString *error)
{
    auto caches = book.selectorCaches;
    auto views = book.selectorViews;
    const auto originals = book.selectorViews;
    QList<SelectorChange> changes;
    QHash<QUuid, QUuid> copiedCaches;
    const auto ensureChange = [&](const SelectorCache &cache) -> SelectorChange & {
        for (auto &change : changes) if (change.cache.id == cache.id) return change;
        changes.append({cache, {}, {}});
        return changes.last();
    };
    for (const auto &original : book.selectorCaches) {
        if (!original.modelled) continue;
        auto cache = original;
        for (const auto &[oldId, newId] : pivots.asKeyValueRange())
            if (cache.pivotIds.contains(oldId) && !cache.pivotIds.contains(newId)) cache.pivotIds.append(newId);
        if (cache.pivotIds != original.pivotIds) ensureChange(cache).cache = cache;
    }
    for (const auto &original : originals) {
        if (original.sheet != source) continue;
        const auto *sourceCache = selectorCacheOf(book, original.cache);
        if (!sourceCache || !sourceCache->modelled) {
            if (error) *error = QObject::tr("This sheet has a selector whose source cannot be copied.");
            return false;
        }
        auto cache = *sourceCache;
        QString copiedTable;
        for (const auto &[from, to] : tables.asKeyValueRange())
            if (from.compare(cache.tableName, Qt::CaseInsensitive) == 0) copiedTable = to;
        if (!copiedTable.isEmpty()) {
            const auto existing = copiedCaches.constFind(cache.id);
            if (existing != copiedCaches.cend()) {
                const auto found = std::find_if(caches.cbegin(), caches.cend(), [&](const auto &item) { return item.id == *existing; });
                cache = *found;
            } else {
                const auto oldId = cache.id;
                cache.id = QUuid::createUuid();
                cache.tableName = copiedTable;
                cache.name = cacheName(book, caches, (cache.name + QStringLiteral("_copy")).left(240));
                cache.sourceFingerprint.clear();
                cache.sourcePivotParts.clear();
                caches.append(cache);
                copiedCaches.insert(oldId, cache.id);
            }
        }
        auto &change = ensureChange(cache);
        change.preserveTableFilter = true;
        auto view = original;
        view.id = QUuid::createUuid();
        view.sheet = target;
        view.cache = cache.id;
        view.name = viewName(book, views, (original.name + QStringLiteral("_copy")).left(240));
        if (view.info.name == original.name) view.info.name = view.name;
        view.sourceFingerprint.clear();
        views.append(view);
        change.newViews.append(view);
    }
    return applySelectorChanges(book, changes, error);
}
} // namespace QindaOffice::Calc
