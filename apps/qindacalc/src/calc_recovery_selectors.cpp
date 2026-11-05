// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_recovery_selectors.h"
#include "calc_recovery_values.h"
#include "drawing_anchor_json.h"
#include <QJsonObject>
#include <cmath>

namespace QindaOffice::Apps::QindaCalc {
namespace {
QString bytes(const QByteArray &value) { return QString::fromLatin1(value.toBase64()); }
QByteArray fromBytes(const QJsonValue &value) { return QByteArray::fromBase64(value.toString().toLatin1()); }
QJsonObject dateFilterToJson(const Calc::PivotFilter &filter)
{
    return {{QStringLiteral("dateType"), filter.dateType}, {QStringLiteral("op"), int(filter.op)},
        {QStringLiteral("text1"), filter.text1}, {QStringLiteral("text2"), filter.text2},
        {QStringLiteral("value1"), filter.value1}, {QStringLiteral("value2"), filter.value2}};
}
Calc::PivotFilter dateFilterFromJson(const QJsonObject &object)
{
    Calc::PivotFilter filter;
    filter.kind = Calc::PivotFilter::Kind::Date;
    filter.dateType = object.value(QStringLiteral("dateType")).toString();
    filter.op = Calc::PivotFilter::Op(object.value(QStringLiteral("op")).toInt());
    filter.text1 = object.value(QStringLiteral("text1")).toString();
    filter.text2 = object.value(QStringLiteral("text2")).toString();
    filter.value1 = object.value(QStringLiteral("value1")).toDouble();
    filter.value2 = object.value(QStringLiteral("value2")).toDouble();
    return filter;
}
}
QJsonArray selectorCachesToJson(const QList<Calc::SelectorCache> &caches)
{
    QJsonArray result;
    for (const auto &cache : caches) {
        QJsonArray selected;
        for (const auto &value : cache.selected) selected.append(valueToJson(value));
        QJsonArray pivots;
        for (const auto &id : cache.pivotIds) pivots.append(id.toString(QUuid::WithoutBraces));
        QJsonObject object{{QStringLiteral("id"), cache.id.toString(QUuid::WithoutBraces)},
            {QStringLiteral("name"), cache.name}, {QStringLiteral("kind"), int(cache.kind)},
            {QStringLiteral("nativeIdentity"), cache.nativeIdentity},
            {QStringLiteral("cacheId"), cache.cacheId}, {QStringLiteral("tableName"), cache.tableName},
            {QStringLiteral("fieldName"), cache.fieldName}, {QStringLiteral("pivots"), pivots},
            {QStringLiteral("sourcePivotParts"), QJsonArray::fromStringList(cache.sourcePivotParts)},
            {QStringLiteral("all"), cache.all}, {QStringLiteral("selected"), selected},
            {QStringLiteral("includeNewItems"), cache.includeNewItems}, {QStringLiteral("descending"), cache.descending},
            {QStringLiteral("customListSort"), cache.customListSort}, {QStringLiteral("crossFilter"), int(cache.crossFilter)},
            {QStringLiteral("hideItemsWithNoData"), cache.hideItemsWithNoData}, {QStringLiteral("showMissing"), cache.showMissing},
            {QStringLiteral("timelineCacheId"), cache.timelineCacheId},
            {QStringLiteral("minimalRefreshVersion"), qint64(cache.minimalRefreshVersion)},
            {QStringLiteral("lastRefreshVersion"), qint64(cache.lastRefreshVersion)},
            {QStringLiteral("extensions"), bytes(cache.extensions)}, {QStringLiteral("sourcePart"), cache.sourcePart},
            {QStringLiteral("sourceFingerprint"), bytes(cache.sourceFingerprint)}, {QStringLiteral("modelled"), cache.modelled},
            {QStringLiteral("unsupportedReason"), cache.unsupportedReason}};
        if (cache.dateSelection) object.insert(QStringLiteral("dateSelection"), QJsonArray{
            cache.dateSelection->first.toString(Qt::ISODate), cache.dateSelection->last.toString(Qt::ISODate)});
        if (cache.timelineFilter) object.insert(QStringLiteral("timelineFilter"), dateFilterToJson(*cache.timelineFilter));
        result.append(object);
    }
    return result;
}
std::optional<QList<Calc::SelectorCache>> selectorCachesFromJson(const QJsonArray &array)
{
    QList<Calc::SelectorCache> caches;
    QSet<QUuid> identities;
    QSet<QString> names;
    for (const auto &entry : array) {
        const auto object = entry.toObject();
        Calc::SelectorCache cache;
        cache.id = QUuid(object.value(QStringLiteral("id")).toString());
        cache.name = object.value(QStringLiteral("name")).toString();
        const int kind = object.value(QStringLiteral("kind")).toInt();
        const int cross = object.value(QStringLiteral("crossFilter")).toInt(1);
        if (cache.id.isNull() || identities.contains(cache.id) || cache.name.isEmpty() || names.contains(cache.name.toCaseFolded())
            || kind < 0 || kind > int(Calc::SelectorKind::Timeline) || cross < 0 || cross > int(Calc::SelectorCrossFilter::ShowDataInOrder)) return {};
        identities.insert(cache.id);
        names.insert(cache.name.toCaseFolded());
        cache.nativeIdentity = object.value(QStringLiteral("nativeIdentity")).toBool();
        cache.kind = Calc::SelectorKind(kind);
        cache.crossFilter = Calc::SelectorCrossFilter(cross);
        cache.cacheId = object.value(QStringLiteral("cacheId")).toInt(-1);
        cache.tableName = object.value(QStringLiteral("tableName")).toString();
        cache.fieldName = object.value(QStringLiteral("fieldName")).toString();
        for (const auto &value : object.value(QStringLiteral("pivots")).toArray()) {
            const QUuid id(value.toString());
            if (id.isNull() || cache.pivotIds.contains(id)) return {};
            cache.pivotIds.append(id);
        }
        for (const auto &value : object.value(QStringLiteral("sourcePivotParts")).toArray()) cache.sourcePivotParts.append(value.toString());
        cache.all = object.value(QStringLiteral("all")).toBool(true);
        for (const auto &value : object.value(QStringLiteral("selected")).toArray()) cache.selected.append(valueFromJson(value.toObject()));
        cache.includeNewItems = object.value(QStringLiteral("includeNewItems")).toBool(true);
        cache.descending = object.value(QStringLiteral("descending")).toBool(false);
        cache.customListSort = object.value(QStringLiteral("customListSort")).toBool(true);
        cache.hideItemsWithNoData = object.value(QStringLiteral("hideItemsWithNoData")).toBool(false);
        cache.showMissing = object.value(QStringLiteral("showMissing")).toBool(true);
        cache.timelineCacheId = object.value(QStringLiteral("timelineCacheId")).toInt(-1);
        cache.minimalRefreshVersion = quint32(object.value(QStringLiteral("minimalRefreshVersion")).toInteger());
        cache.lastRefreshVersion = quint32(object.value(QStringLiteral("lastRefreshVersion")).toInteger());
        cache.extensions = fromBytes(object.value(QStringLiteral("extensions")));
        cache.sourcePart = object.value(QStringLiteral("sourcePart")).toString();
        cache.sourceFingerprint = fromBytes(object.value(QStringLiteral("sourceFingerprint")));
        cache.modelled = object.value(QStringLiteral("modelled")).toBool(true);
        cache.unsupportedReason = object.value(QStringLiteral("unsupportedReason")).toString();
        if (object.contains(QStringLiteral("dateSelection"))) {
            const auto dates = object.value(QStringLiteral("dateSelection")).toArray();
            if (dates.size() != 2) return {};
            const Calc::TimelineRange range{QDate::fromString(dates.at(0).toString(), Qt::ISODate), QDate::fromString(dates.at(1).toString(), Qt::ISODate)};
            if (!range.first.isValid() || !range.last.isValid() || range.first > range.last) return {};
            cache.dateSelection = range;
        }
        if (object.contains(QStringLiteral("timelineFilter"))) cache.timelineFilter = dateFilterFromJson(object.value(QStringLiteral("timelineFilter")).toObject());
        caches.append(cache);
    }
    return caches;
}
QJsonArray selectorViewsToJson(const QList<Calc::SelectorView> &views)
{
    QJsonArray result;
    for (const auto &view : views) {
        auto object = Calc::drawingAnchorToJson(view);
        object.insert(QStringLiteral("cache"), view.cache.toString(QUuid::WithoutBraces));
        object.insert(QStringLiteral("name"), view.name);
        object.insert(QStringLiteral("nativeIdentity"), view.nativeIdentity);
        object.insert(QStringLiteral("lockedPosition"), view.lockedPosition);
        object.insert(QStringLiteral("sourceName"), view.sourceName);
        object.insert(QStringLiteral("caption"), view.caption);
        object.insert(QStringLiteral("style"), view.style);
        object.insert(QStringLiteral("showHeader"), view.showHeader);
        object.insert(QStringLiteral("columns"), view.columns);
        object.insert(QStringLiteral("itemHeight"), view.itemHeight);
        object.insert(QStringLiteral("startItem"), view.startItem);
        object.insert(QStringLiteral("multiSelect"), view.multiSelect);
        object.insert(QStringLiteral("level"), int(view.level));
        object.insert(QStringLiteral("selectionLevel"), int(view.selectionLevel));
        object.insert(QStringLiteral("showSelectionLabel"), view.showSelectionLabel);
        object.insert(QStringLiteral("showTimeLevel"), view.showTimeLevel);
        object.insert(QStringLiteral("showScrollbar"), view.showScrollbar);
        object.insert(QStringLiteral("scrollPosition"), view.scrollPosition.toString(Qt::ISODate));
        object.insert(QStringLiteral("extensions"), bytes(view.extensions));
        object.insert(QStringLiteral("sourcePart"), view.sourcePart);
        object.insert(QStringLiteral("sourceFingerprint"), bytes(view.sourceFingerprint));
        result.append(object);
    }
    return result;
}
std::optional<QList<Calc::SelectorView>> selectorViewsFromJson(const QJsonArray &array)
{
    QList<Calc::SelectorView> views;
    for (const auto &entry : array) {
        const auto object = entry.toObject();
        Calc::SelectorView view;
        static_cast<Calc::DrawingAnchor &>(view) = Calc::drawingAnchorFromJson(object);
        view.cache = QUuid(object.value(QStringLiteral("cache")).toString());
        view.name = object.value(QStringLiteral("name")).toString();
        view.nativeIdentity = object.value(QStringLiteral("nativeIdentity")).toBool();
        view.lockedPosition = object.value(QStringLiteral("lockedPosition")).toBool();
        view.sourceName = object.value(QStringLiteral("sourceName")).toString();
        view.caption = object.value(QStringLiteral("caption")).toString();
        view.style = object.value(QStringLiteral("style")).toString();
        view.showHeader = object.value(QStringLiteral("showHeader")).toBool(true);
        view.columns = object.value(QStringLiteral("columns")).toInt(1);
        view.itemHeight = object.value(QStringLiteral("itemHeight")).toDouble(24);
        view.startItem = object.value(QStringLiteral("startItem")).toInt();
        view.multiSelect = object.value(QStringLiteral("multiSelect")).toBool();
        const int level = object.value(QStringLiteral("level")).toInt(2);
        const int selectionLevel = object.value(QStringLiteral("selectionLevel")).toInt(2);
        if (view.id.isNull() || view.cache.isNull() || view.name.isEmpty() || view.columns < 1 || view.columns > 20000
            || !std::isfinite(view.itemHeight) || view.itemHeight <= 0 || view.startItem < 0 || level < 0 || level > 3
            || selectionLevel < 0 || selectionLevel > 3 || !std::isfinite(view.widthPx) || !std::isfinite(view.heightPx)
            || view.widthPx <= 0 || view.heightPx <= 0) return {};
        view.level = Calc::TimelineLevel(level);
        view.selectionLevel = Calc::TimelineLevel(selectionLevel);
        view.showSelectionLabel = object.value(QStringLiteral("showSelectionLabel")).toBool(true);
        view.showTimeLevel = object.value(QStringLiteral("showTimeLevel")).toBool(true);
        view.showScrollbar = object.value(QStringLiteral("showScrollbar")).toBool(true);
        view.scrollPosition = QDate::fromString(object.value(QStringLiteral("scrollPosition")).toString(), Qt::ISODate);
        view.extensions = fromBytes(object.value(QStringLiteral("extensions")));
        view.sourcePart = object.value(QStringLiteral("sourcePart")).toString();
        view.sourceFingerprint = fromBytes(object.value(QStringLiteral("sourceFingerprint")));
        views.append(view);
    }
    return views;
}
} // namespace QindaOffice::Apps::QindaCalc
