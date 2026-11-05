// SPDX-License-Identifier: GPL-3.0-or-later
#include "xlsx_write_selector_cache.h"
#include "xlsx_selector_xml.h"
#include "xlsx_pivot_names.h"
#include "pivot_source_filters.h"
#include "filter_dates.h"
namespace QindaOffice::Calc::IO {
namespace {
using namespace SelectorXml;
void ordering(Ooxml::XmlElement &xml, const SelectorCache &cache)
{
    attr(xml, QStringLiteral("sortOrder"), cache.descending ? QStringLiteral("descending") : QStringLiteral("ascending"));
    attr(xml, QStringLiteral("customListSort"), cache.customListSort);
    attr(xml, QStringLiteral("crossFilter"), cache.crossFilter == SelectorCrossFilter::None ? QStringLiteral("none")
        : cache.crossFilter == SelectorCrossFilter::ShowDataFirst ? QStringLiteral("showItemsWithDataAtTop") : QStringLiteral("showItemsWithNoData"));
}
Ooxml::XmlElementPtr tableSource(const SelectorCache &cache, const QHash<QString, QByteArray> &parts)
{
    for (auto it = parts.cbegin(); it != parts.cend(); ++it) {
        if (!it.key().startsWith(u"xl/tables/") || !it.key().endsWith(u".xml")) continue;
        const auto table = Ooxml::parseXml(it.value());
        if (!table || decodeXString(table->attr(u"displayName")).compare(cache.tableName, Qt::CaseInsensitive) != 0) continue;
        const auto *columns = table->child(S, u"tableColumns");
        if (!columns) continue;
        for (const auto *column : columns->elements(S, u"tableColumn")) {
            if (decodeXString(column->attr(u"name")).compare(cache.fieldName, Qt::CaseInsensitive) != 0) continue;
            auto source = std::make_shared<Ooxml::XmlElement>(X15, QStringLiteral("tableSlicerCache"));
            attr(*source, QStringLiteral("tableId"), table->attr(u"id"));
            attr(*source, QStringLiteral("column"), column->attr(u"id")); ordering(*source, cache); return source;
        }
    }
    return {};
}
void dateRange(Ooxml::XmlElement &parent, const QString &name, const TimelineRange &range)
{
    auto &element = parent.appendElement(X15, name);
    attr(element, QStringLiteral("startDate"), isoDate(range.first));
    attr(element, QStringLiteral("endDate"), isoDate(range.last));
}
}
Ooxml::XmlElementPtr selectorCacheDefinition(const PatchManifest::SelectorCachePatch &patch,
    const QHash<QString, QByteArray> &parts, Ooxml::XmlElementPtr original)
{
    using namespace SelectorXml;
    const auto &cache = patch.spec;
    const bool timeline = cache.kind == SelectorKind::Timeline;
    const auto ns = timeline ? X15 : X14;
    auto root = original ? original->clone() : std::make_shared<Ooxml::XmlElement>(ns,
        timeline ? QStringLiteral("timelineCacheDefinition") : QStringLiteral("slicerCacheDefinition"));
    attr(*root, QStringLiteral("name"), encodeXString(cache.name));
    attr(*root, QStringLiteral("sourceName"), encodeXString(cache.fieldName));
    if (cache.nativeIdentity) root->setAttribute(XR10, QStringLiteral("uid"), cache.id.toString().toUpper());
    root->removeChildren(ns, u"pivotTables");
    if (!patch.reports.isEmpty()) {
        auto list = std::make_shared<Ooxml::XmlElement>(ns, QStringLiteral("pivotTables"));
        const auto book = Ooxml::parseXml(parts.value(QStringLiteral("xl/workbook.xml")));
        const auto *sheets = book ? book->child(S, u"sheets") : nullptr;
        const auto all = sheets ? sheets->elements(S, u"sheet") : QList<const Ooxml::XmlElement *>{};
        for (const auto &[sheet, name] : patch.reports) {
            if (sheet < 0 || sheet >= all.size()) continue;
            auto &report = list->appendElement(ns, QStringLiteral("pivotTable"));
            attr(report, QStringLiteral("tabId"), all.at(sheet)->attr(u"sheetId")); attr(report, QStringLiteral("name"), encodeXString(name));
        }
        root->insertElementBefore(list, {u"data", u"state", u"timelinePivotFilter", u"extLst"});
    }
    if (!timeline) {
        root->removeChildren(X14, u"data");
        extension(*root, X14, QStringLiteral("{03082B11-2C62-411c-B77F-237D8FCFBE4C}"), {});
        if (cache.tableName.isEmpty()) {
            auto data = std::make_shared<Ooxml::XmlElement>(X14, QStringLiteral("data"));
            auto &tabular = data->appendElement(X14, QStringLiteral("tabular"));
            attr(tabular, QStringLiteral("pivotCacheId"), patch.nativeCacheId);
            ordering(tabular, cache); attr(tabular, QStringLiteral("showMissing"), cache.showMissing);
            auto &items = tabular.appendElement(X14, QStringLiteral("items"));
            QHash<QString, qint32> indexes;
            for (qsizetype i = 0; i < patch.indexedValues.size(); ++i) indexes.insert(pivotSourceItemKey(patch.indexedValues.at(i)), qint32(i));
            for (const auto &item : patch.items) {
                const auto index = indexes.value(pivotSourceItemKey(item.value), -1);
                if (index < 0) continue;
                auto &child = items.appendElement(X14, QStringLiteral("i")); attr(child, QStringLiteral("x"), index);
                if (item.selected) attr(child, QStringLiteral("s"), 1);
                if (!item.hasData) attr(child, QStringLiteral("nd"), 1);
            }
            attr(items, QStringLiteral("count"), items.elements().size());
            if (items.elements().isEmpty()) tabular.removeChildren(X14, u"items");
            root->insertElementBefore(data, {u"extLst"});
            extension(*root, X14, QStringLiteral("{2F2917AC-EB37-4324-AD4E-5DD8C200BD13}"), {});
        } else {
            auto table = tableSource(cache, parts); if (!table) return {};
            extension(*root, X14, QStringLiteral("{2F2917AC-EB37-4324-AD4E-5DD8C200BD13}"), table);
        }
        extension(*root, X14, QStringLiteral("{470722E0-AACD-4C17-9CDC-17EF765DBC7E}"),
            cache.hideItemsWithNoData ? std::make_shared<Ooxml::XmlElement>(X15, QStringLiteral("slicerCacheHideItemsWithNoData")) : nullptr);
    } else {
        root->removeChildren(X15, u"state"); root->removeChildren(X15, u"timelinePivotFilter");
        auto state = std::make_shared<Ooxml::XmlElement>(X15, QStringLiteral("state"));
        attr(*state, QStringLiteral("minimalRefreshVersion"), cache.minimalRefreshVersion);
        attr(*state, QStringLiteral("lastRefreshVersion"), cache.lastRefreshVersion);
        attr(*state, QStringLiteral("pivotCacheId"), patch.nativeCacheId);
        attr(*state, QStringLiteral("singleRangeFilterState"), !cache.timelineFilter && (cache.all || bool(cache.dateSelection)));
        const auto type = cache.timelineFilter ? PivotNames::filterType(*cache.timelineFilter)
            : cache.dateSelection ? QStringLiteral("dateBetween") : QStringLiteral("unknown");
        attr(*state, QStringLiteral("filterType"), type);
        if (cache.dateSelection) dateRange(*state, QStringLiteral("selection"), *cache.dateSelection);
        if (patch.bounds) dateRange(*state, QStringLiteral("bounds"), *patch.bounds);
        else return {};
        root->insertElementBefore(state, {u"extLst"});
        if (cache.timelineFilter || (!cache.all && !cache.dateSelection)) {
            auto native = std::make_shared<Ooxml::XmlElement>(X15, QStringLiteral("timelinePivotFilter"));
            attr(*native, QStringLiteral("fld"), patch.sourceField); attr(*native, QStringLiteral("id"), 0);
            attr(*native, QStringLiteral("useWholeDay"), cache.timelineFilter.has_value());
            auto &filter = native->appendElement(X15, QStringLiteral("autoFilter")); attr(filter, QStringLiteral("ref"), QStringLiteral("A1"));
            auto &column = filter.appendElement(S, QStringLiteral("filterColumn")); attr(column, QStringLiteral("colId"), 0);
            if (!cache.timelineFilter) {
                auto &values = column.appendElement(S, QStringLiteral("filters")); QSet<QString> seen;
                for (const auto &value : cache.selected) {
                    if (isBlank(value)) { attr(values, QStringLiteral("blank"), 1); continue; }
                    const auto *number = std::get_if<double>(&value); if (!number) continue;
                    const auto item = dateItemOf(*number, FilterDateItem::Grouping::Second);
                    const auto identity = QStringLiteral("%1/%2/%3/%4/%5/%6").arg(item.year).arg(item.month).arg(item.day).arg(item.hour).arg(item.minute).arg(item.second);
                    if (seen.contains(identity)) continue;
                    seen.insert(identity);
                    auto &date = values.appendElement(S, QStringLiteral("dateGroupItem"));
                    attr(date, QStringLiteral("year"), item.year); attr(date, QStringLiteral("month"), item.month); attr(date, QStringLiteral("day"), item.day);
                    attr(date, QStringLiteral("hour"), item.hour); attr(date, QStringLiteral("minute"), item.minute); attr(date, QStringLiteral("second"), item.second);
                    attr(date, QStringLiteral("dateTimeGrouping"), QStringLiteral("second"));
                }
            } else if (!type.startsWith(QLatin1String("date"))) {
                attr(column.appendElement(S, QStringLiteral("dynamicFilter")), QStringLiteral("type"), type);
            } else {
                auto &custom = column.appendElement(S, QStringLiteral("customFilters"));
                const bool between = type == u"dateBetween" || type == u"dateNotBetween";
                attr(custom, QStringLiteral("and"), type != u"dateNotBetween");
                auto &one = custom.appendElement(S, QStringLiteral("customFilter"));
                const QString op = type == u"dateNotEqual" ? QStringLiteral("notEqual") : type == u"dateOlderThan" ? QStringLiteral("lessThan")
                    : type == u"dateOlderThanOrEqual" ? QStringLiteral("lessThanOrEqual") : type == u"dateNewerThan" ? QStringLiteral("greaterThan")
                    : type == u"dateNewerThanOrEqual" || type == u"dateBetween" ? QStringLiteral("greaterThanOrEqual")
                    : type == u"dateNotBetween" ? QStringLiteral("lessThan") : QStringLiteral("equal");
                attr(one, QStringLiteral("operator"), op); attr(one, QStringLiteral("val"), PivotNames::isoDate(cache.timelineFilter->value1));
                if (between) {
                    auto &two = custom.appendElement(S, QStringLiteral("customFilter"));
                    attr(two, QStringLiteral("operator"), type == u"dateBetween" ? QStringLiteral("lessThanOrEqual") : QStringLiteral("greaterThan"));
                    attr(two, QStringLiteral("val"), PivotNames::isoDate(cache.timelineFilter->value2));
                }
            }
            root->insertElementBefore(native, {u"extLst"});
        }
    }
    return root;
}
}
