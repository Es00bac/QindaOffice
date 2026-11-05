// SPDX-License-Identifier: GPL-3.0-or-later
#include "xlsx_selectors.h"
#include "xlsx_selector_xml.h"
#include "xlsx_read_pivot.h"
#include "xlsx_pivot_names.h"
#include "xlsx_filter.h"
#include "filter_dates.h"
#include "selector_edit.h"
#include "pivot_cache.h"
#include "pivot_edit.h"
#include "pivot_source_filters.h"
#include "filter_eval.h"
#include "workbook.h"
#include <QObject>
#include <algorithm>
namespace QindaOffice::Calc::IO {
namespace {
using namespace SelectorXml;
void readOrdering(const Ooxml::XmlElement &xml, SelectorCache &cache)
{
    cache.descending = xml.attr(u"sortOrder") == u"descending";
    cache.customListSort = flag(xml, u"customListSort", true);
    cache.showMissing = flag(xml, u"showMissing", true);
    const auto cross = xml.attr(u"crossFilter", QStringLiteral("showItemsWithDataAtTop"));
    cache.crossFilter = cross == u"none" ? SelectorCrossFilter::None
        : cross == u"showItemsWithNoData" ? SelectorCrossFilter::ShowDataInOrder : SelectorCrossFilter::ShowDataFirst;
}
QStringList reportParts(const Ooxml::Package &package, const Ooxml::XmlElement &cache)
{
    QHash<QString, QString> sheets;
    if (const auto book = package.xml(package.mainPart())) if (const auto *list = book->child(S, u"sheets"))
        for (const auto *sheet : list->elements(S, u"sheet"))
            if (const auto rel = package.relationship(package.mainPart(), sheet->attribute(R, u"id")))
                sheets.insert(sheet->attr(u"sheetId"), package.targetPart(package.mainPart(), *rel));
    QStringList out;
    const auto *pivots = cache.child(cache.ns, u"pivotTables");
    if (!pivots) pivots = cache.descendant(X15, u"slicerCachePivotTables");
    if (!pivots) return out;
    for (const auto *pivot : pivots->elements()) {
        const auto sheet = sheets.value(pivot->attr(u"tabId"));
        QString match;
        for (const auto &rel : package.relationships(sheet)) {
            if (rel.external || !rel.type.endsWith(u"/pivotTable")) continue;
            const auto target = package.targetPart(sheet, rel);
            const auto root = package.xml(target);
            if (root && decodeXString(root->attr(u"name")).compare(decodeXString(pivot->attr(u"name")), Qt::CaseInsensitive) == 0)
                match = target;
        }
        // Keep an unresolved sentinel so validation cannot silently disconnect.
        out.append(match.isEmpty() ? QStringLiteral("?%1!%2").arg(pivot->attr(u"tabId"), pivot->attr(u"name")) : match);
    }
    return out;
}
bool readTableSource(const Ooxml::Package &package, Workbook &book, const Ooxml::XmlElement &xml, SelectorCache &cache)
{
    for (qint32 s = 0; s < book.sheetCount(); ++s) for (const auto &table : book.sheetAt(s).tables()) {
        const auto root = package.xml(table.sourcePart);
        if (!root || root->attr(u"id") != xml.attr(u"tableId")) continue;
        const auto *columns = root->child(S, u"tableColumns");
        if (!columns) return false;
        for (const auto *column : columns->elements(S, u"tableColumn")) {
            if (column->attr(u"id") != xml.attr(u"column")) continue;
            cache.tableName = table.name;
            cache.fieldName = decodeXString(column->attr(u"name"));
            const qint32 index = qint32(table.columnNames.indexOf(cache.fieldName));
            if (index < 0) return false;
            const auto criteria = effectiveCriteria(table.filter, table.range);
            const auto criterion = criteria.value(table.range.topLeft.col + index);
            cache.all = criterion.kind == FilterColumn::Kind::None;
            // Selector query consults AutoFilter for all native filter kinds;
            // typed selected text is the editable values-filter state.
            auto range = table.range;
            if (table.totalsRow) --range.bottomRight.row;
            if (!table.headerRow) --range.topLeft.row;
            const FilterEvaluator evaluator(book, s, {true, table.range.topLeft.row, range}, QDate::currentDate());
            const auto selected = evaluator.run({{table.range.topLeft.col + index, criterion}});
            for (qint32 r = range.topLeft.row + 1; r <= range.bottomRight.row; ++r)
                if (selected.value(r - range.topLeft.row - 1)) {
                    const Value text = evaluator.text(r, table.range.topLeft.col + index);
                    if (!cache.selected.contains(text)) cache.selected.append(text);
                }
            return true;
        }
    }
    return false;
}
}
void readSelectorCaches(const Ooxml::Package &package, Workbook &book, const QHash<QString, qint32> &cacheIds,
                        QHash<QString, qint32> &cacheIndex, QHash<qint32, QString> &cacheReasons)
{
    using namespace SelectorXml;
    const auto formats = readPivotNumberFormats(package);
    QHash<qint32, QString> nativeCaches;
    for (const auto &[part, id] : cacheIds.asKeyValueRange()) nativeCaches.insert(id, part); // older files use workbook cacheId
    for (const auto &[part, id] : cacheIds.asKeyValueRange()) {
        Q_UNUSED(id);
        if (const auto root = package.xml(part)) if (const auto *ext = root->descendant(X14, u"pivotCacheDefinition"))
            if (ext->hasAttribute({}, u"pivotCacheId")) nativeCaches.insert(ext->attr(u"pivotCacheId").toInt(), part);
    }
    const auto loadCache = [&](qint32 native) -> const PivotCache * {
        const auto part = nativeCaches.value(native);
        if (part.isEmpty()) return nullptr;
        if (!cacheIndex.contains(part)) {
            QString reason;
            auto cache = readPivotCachePart(package, part, formats, &reason);
            cache.id = cacheIds.value(part);
            cache.readFingerprint = pivotCacheFingerprint(cache);
            if (!cache.modelled) cacheReasons.insert(cache.id, reason);
            cacheIndex.insert(part, qint32(book.pivotCaches.size()));
            book.pivotCaches.append(cache);
        }
        return &book.pivotCaches.at(cacheIndex.value(part));
    };
    for (const auto &rel : package.relationships(package.mainPart())) {
        const bool timeline = rel.type.endsWith(u"/timelineCache", Qt::CaseInsensitive);
        if (rel.external || (!timeline && !rel.type.endsWith(u"/slicerCache"))) continue;
        const auto part = package.targetPart(package.mainPart(), rel);
        const auto xml = package.xml(part);
        if (!xml) continue;
        SelectorCache cache;
        cache.kind = timeline ? SelectorKind::Timeline : SelectorKind::Slicer;
        cache.sourcePart = part;
        cache.name = decodeXString(xml->attr(u"name"));
        cache.fieldName = decodeXString(xml->attr(u"sourceName"));
        const QUuid nativeId(xml->attribute(XR10, u"uid"));
        if (!nativeId.isNull()) { cache.id = nativeId; cache.nativeIdentity = true; }
        cache.sourcePivotParts = reportParts(package, *xml);
        if (const auto *ext = xml->child(xml->ns, u"extLst")) cache.extensions = Ooxml::serializeFragment(*ext).toUtf8();
        cache.hideItemsWithNoData = xml->descendant(X15, u"slicerCacheHideItemsWithNoData");
        const auto *tabular = xml->descendant(X14, u"tabular");
        const auto *table = xml->descendant(X15, u"tableSlicerCache");
        const auto *state = xml->child(X15, u"state");
        const PivotCache *source = nullptr;
        if (table && !timeline) {
            readOrdering(*table, cache);
            cache.modelled = readTableSource(package, book, *table, cache);
        } else if ((!timeline && tabular) || (timeline && state)) {
            source = loadCache((timeline ? state : tabular)->attr(u"pivotCacheId").toInt());
            cache.modelled = source && source->modelled;
            if (source) cache.cacheId = source->id;
        } else cache.modelled = false;
        const qint32 field = source ? fieldNamed(*source, cache.fieldName) : -1;
        if (source && field < 0) cache.modelled = false;
        if (cache.modelled && tabular) {
            readOrdering(*tabular, cache);
            const auto values = pivotDisplayItems(*source, field);
            const auto *items = tabular->child(X14, u"items");
            QSet<qint32> seen;
            if (items) for (const auto *item : items->elements(X14, u"i")) {
                bool ok = false; const auto index = item->attr(u"x").toInt(&ok);
                if (!ok || index < 0 || index >= values.size() || seen.contains(index)) { cache.modelled = false; break; }
                seen.insert(index);
                if (flag(*item, u"s", false)) cache.selected.append(values.at(index));
            }
            cache.all = !items || cache.selected.size() == values.size();
        }
        if (cache.modelled && timeline) {
            cache.timelineCacheId = source->id;
            cache.modelled = source->timelineData;
            cache.minimalRefreshVersion = state->attr(u"minimalRefreshVersion").toUInt();
            cache.lastRefreshVersion = state->attr(u"lastRefreshVersion").toUInt();
            if (const auto *selection = state->child(X15, u"selection")) {
                const TimelineRange range{date(selection->attr(u"startDate")), date(selection->attr(u"endDate"))};
                cache.modelled = cache.modelled && range.first.isValid() && range.last.isValid() && range.first <= range.last;
                cache.dateSelection = range; cache.all = false;
            }
            const auto type = state->attr(u"filterType");
            if (!flag(*state, u"singleRangeFilterState", true) || (!type.isEmpty() && type != u"unknown" && type != u"dateBetween")) {
                auto filter = PivotNames::filterFrom(type);
                const auto *native = xml->child(X15, u"timelinePivotFilter");
                const auto *autoFilter = native ? native->child(X15, u"autoFilter") : nullptr;
                if (native && native->attr(u"fld").toInt() != field) cache.modelled = false;
                if (type == u"unknown" && autoFilter) {
                    const auto conditions = readAutoFilter(Ooxml::serializeFragment(*autoFilter).toUtf8());
                    const auto criterion = conditions.columns.value(0);
                    cache.all = false; cache.selected.clear(); cache.dateSelection.reset();
                    if (criterion.kind != FilterColumn::Kind::Values) cache.modelled = false;
                    else for (const auto &value : source->fields.at(field).items) {
                        if (isBlank(value) && criterion.blank) cache.selected.append(value);
                        const auto *number = std::get_if<double>(&value); if (!number) continue;
                        for (const auto &date : criterion.dates) if (dateItemMatches(date, *number)) { cache.selected.append(value); break; }
                    }
                } else if (!filter || filter->kind != PivotFilter::Kind::Date) cache.modelled = false;
                else {
                    QList<double> operands;
                    if (native) if (const auto *custom = native->descendant(S, u"customFilters"))
                        for (const auto *operand : custom->elements(S, u"customFilter"))
                            operands.append(PivotNames::serialFromIso(operand->attr(u"val")).value_or(operand->attr(u"val").toDouble()));
                    filter->value1 = operands.value(0); filter->value2 = operands.value(1);
                    cache.timelineFilter = *filter; cache.all = false;
                }
            }
        }
        if (!cache.modelled) cache.unsupportedReason = QObject::tr("This selector uses an unsupported source or invalid native cache relationship.");
        else book.source.selectorCacheParts.append(part);
        book.selectorCaches.append(cache);
    }
}
void attachSelectorFilters(Workbook &book, PivotTable &pivot)
{
    using namespace SelectorXml;
    const auto *source = pivotCacheOf(book, pivot.cacheId);
    if (!source) return;
    for (auto &cache : book.selectorCaches) {
        if (!cache.modelled || !cache.sourcePivotParts.contains(pivot.sourcePart)) continue;
        const auto *own = pivotCacheOf(book, cache.cacheId);
        if (!own || (cache.kind == SelectorKind::Slicer ? own->id != source->id
            : !own->timelineData || own->id == source->id || own->source != source->source)) {
            cache.modelled = false; cache.unsupportedReason = QObject::tr("The connected reports do not match the selector's cache."); continue;
        }
        const auto field = fieldNamed(*source, cache.fieldName);
        if (field < 0 || field >= pivot.fields.size()) { cache.modelled = false; continue; }
        cache.pivotIds.append(pivot.id);
        cache.includeNewItems = pivot.fields.at(field).includeNewItems;
        pivot.sourceFilters.append(selectorReportFilter(cache, *source));
    }
    std::sort(pivot.sourceFilters.begin(), pivot.sourceFilters.end(), [](const auto &a, const auto &b) {
        return a.selector.toRfc4122() < b.selector.toRfc4122();
    });
}
}
