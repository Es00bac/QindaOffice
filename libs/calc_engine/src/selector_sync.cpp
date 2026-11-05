// SPDX-License-Identifier: GPL-3.0-or-later
#include "selector_sync.h"
#include "pivot_source_filters.h"
#include "pivot_cache.h"
#include "workbook.h"
#include <QObject>
namespace QindaOffice::Calc {
namespace {
qint32 fieldNamed(const PivotCache &cache, const QString &name)
{
    for (qsizetype i = 0; i < cache.fields.size(); ++i) if (cache.fields.at(i).name.compare(name, Qt::CaseInsensitive) == 0) return qint32(i);
    return -1;
}
bool selectionEqual(const SelectorCache &a, const SelectorCache &b)
{
    if (a.all != b.all || a.dateSelection != b.dateSelection || a.timelineFilter != b.timelineFilter
        || a.includeNewItems != b.includeNewItems) return false;
    if (a.all || a.dateSelection || a.timelineFilter) return true;
    QSet<QString> left, right;
    for (const auto &value : a.selected) left.insert(pivotSourceItemKey(value));
    for (const auto &value : b.selected) right.insert(pivotSourceItemKey(value));
    return left == right;
}
void copySelection(const SelectorCache &from, SelectorCache &to)
{
    to.all = from.all; to.selected = from.selected; to.dateSelection = from.dateSelection;
    to.timelineFilter = from.timelineFilter; to.includeNewItems = from.includeNewItems;
}
}
QList<SelectorChange> selectorChangesForPivot(const Workbook &book, const PivotTable &before, const PivotTable &after)
{
    QList<SelectorChange> changes;
    const auto *source = pivotCacheOf(book, after.cacheId); if (!source) return changes;
    for (const auto &cache : book.selectorCaches) {
        if (!cache.modelled || !cache.pivotIds.contains(before.id)) continue;
        const auto field = fieldNamed(*source, cache.fieldName);
        if (field < 0 || field >= before.fields.size() || field >= after.fields.size()) continue;
        const auto &old = before.fields.at(field); const auto &next = after.fields.at(field);
        const bool manual = old.hidden != next.hidden || old.pageItem != next.pageItem || old.multipleSelection != next.multipleSelection;
        std::optional<PivotFilter> oldDate, newDate;
        for (const auto &filter : old.filters) if (filter.kind == PivotFilter::Kind::Date) oldDate = filter;
        for (const auto &filter : next.filters) if (filter.kind == PivotFilter::Kind::Date) newDate = filter;
        if (!manual && old.includeNewItems == next.includeNewItems && (cache.kind != SelectorKind::Timeline || oldDate == newDate)) continue;
        auto changed = cache; changed.includeNewItems = next.includeNewItems;
        if (manual) {
            const auto values = pivotDisplayItems(*source, field);
            QSet<qint32> selected;
            if (after.pageFields.contains(field) && !next.multipleSelection && next.pageItem >= 0) selected.insert(next.pageItem);
            else for (qsizetype i = 0; i < values.size(); ++i) if (!next.hidden.contains(qint32(i))) selected.insert(qint32(i));
            changed.all = selected.size() == values.size(); changed.selected.clear(); changed.dateSelection.reset(); changed.timelineFilter.reset();
            if (cache.kind == SelectorKind::Slicer) {
                for (qsizetype i = 0; i < values.size(); ++i) if (selected.contains(qint32(i))) changed.selected.append(values.at(i));
            } else {
                const auto &raw = source->fields.at(field);
                for (qsizetype i = 0; i < raw.items.size(); ++i)
                    if (selected.contains(raw.grouped() ? pivotGroupIndex(raw.group, raw.items.at(i), qint32(i)) : qint32(i))) changed.selected.append(raw.items.at(i));
            }
        }
        if (cache.kind == SelectorKind::Timeline && oldDate != newDate) {
            changed.timelineFilter = newDate; changed.dateSelection.reset(); changed.all = !newDate;
        }
        changes.append({changed, {}, {}});
    }
    return changes;
}
bool expandSelectorChanges(const Workbook &book, const QList<SelectorChange> &requested, QList<SelectorChange> *out, QString *error)
{
    *out = requested;
    for (const auto &request : requested) {
        const auto *old = selectorCacheOf(book, request.cache.id);
        if (old && selectionEqual(*old, request.cache) && old->pivotIds == request.cache.pivotIds) continue;
        QList<SelectorCache> pending{request.cache}; QSet<QUuid> seen;
        for (qsizetype at = 0; at < pending.size(); ++at) {
            const auto current = pending.at(at); if (seen.contains(current.id)) continue;
            seen.insert(current.id);
            for (const auto &other : book.selectorCaches) {
                if (!other.modelled || other.id == current.id || other.kind != current.kind
                    || other.fieldName.compare(current.fieldName, Qt::CaseInsensitive) != 0) continue;
                bool linked = !current.tableName.isEmpty() && other.tableName.compare(current.tableName, Qt::CaseInsensitive) == 0;
                if (current.tableName.isEmpty() && other.tableName.isEmpty())
                    for (const auto &pivot : current.pivotIds) linked |= other.pivotIds.contains(pivot);
                if (!linked) continue;
                qsizetype existing = -1;
                for (qsizetype i = 0; i < out->size(); ++i) if (out->at(i).cache.id == other.id) existing = i;
                if (existing >= 0 && !selectionEqual(out->at(existing).cache, current)) {
                    if (error) *error = QObject::tr("Connected selectors cannot apply different selections to the same report field.");
                    return false;
                }
                auto changed = existing >= 0 ? out->at(existing).cache : other;
                copySelection(current, changed);
                if (existing < 0 && !selectionEqual(other, changed)) out->append({changed, {}, {}});
                // Equal intermediate nodes still join the traversal: a third
                // selector may share a report only with this intermediate one.
                if (!seen.contains(changed.id)) pending.append(changed);
            }
        }
    }
    return true;
}
}
