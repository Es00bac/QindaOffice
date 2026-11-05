// SPDX-License-Identifier: GPL-3.0-or-later
#include "xlsx_selector_xml.h"
#include "pivot_edit.h"
#include "pivot_cache.h"
#include "pivot_source_filters.h"
#include "selector_edit.h"
#include "workbook.h"
#include <QCryptographicHash>
#include <QDataStream>
#include <QIODevice>
namespace QindaOffice::Calc::IO::SelectorXml {
void inheritCompatibility(const Ooxml::XmlElement &parent, Ooxml::XmlElement &child)
{
    for (const auto &attribute : parent.attributes) {
        if (attribute.ns != MC) continue;
        auto tokens = child.attribute(MC, attribute.name).simplified().split(QLatin1Char(' '), Qt::SkipEmptyParts);
        for (const auto &token : attribute.value.simplified().split(QLatin1Char(' '), Qt::SkipEmptyParts))
            if (!tokens.contains(token)) tokens.append(token);
        child.setAttribute(MC, attribute.name, tokens.join(QLatin1Char(' ')));
    }
}
void extension(Ooxml::XmlElement &owner, const QString &listNamespace, const QString &uri, Ooxml::XmlElementPtr element)
{
    auto *list = owner.child(listNamespace, u"extLst");
    if (!list && !element) return;
    if (!list) list = &owner.appendElement(listNamespace, QStringLiteral("extLst"));
    auto *ext = static_cast<Ooxml::XmlElement *>(nullptr);
    for (auto &child : list->children)
        if (child.element && child.element->attr(u"uri").compare(uri, Qt::CaseInsensitive) == 0) ext = child.element.get();
    if (!element) {
        list->children.removeIf([&](const auto &child) { return child.element.get() == ext; });
    } else {
        if (!ext) { ext = &list->appendElement(S, QStringLiteral("ext")); attr(*ext, QStringLiteral("uri"), uri); }
        ext->removeChildren(element->ns, element->name);
        ext->appendElement(std::move(element));
    }
    if (list->elements().isEmpty()) owner.removeChildren(listNamespace, u"extLst");
}
QByteArray cacheFingerprint(const Workbook &book, const SelectorCache &cache)
{
    QByteArray bytes; QDataStream out(&bytes, QIODevice::WriteOnly);
    out << cache.id << cache.name << quint8(cache.kind) << cache.cacheId << cache.timelineCacheId << cache.tableName
        << cache.fieldName << cache.nativeIdentity << cache.all << cache.includeNewItems << cache.descending
        << cache.customListSort << quint8(cache.crossFilter) << cache.hideItemsWithNoData << cache.showMissing
        << cache.minimalRefreshVersion << cache.lastRefreshVersion << cache.extensions;
    for (const auto &item : cache.selected) out << pivotSourceItemKey(item);
    out << bool(cache.dateSelection);
    if (cache.dateSelection) out << cache.dateSelection->first << cache.dateSelection->last;
    out << bool(cache.timelineFilter);
    if (cache.timelineFilter) out << cache.timelineFilter->dateType << cache.timelineFilter->value1 << cache.timelineFilter->value2;
    for (const auto &id : cache.pivotIds) {
        const auto ref = pivotById(book, id); const auto *pivot = pivotOf(book, ref);
        out << id << ref.sheet << (pivot ? pivot->name : QString());
    }
    for (const auto &item : selectorItems(book, cache)) out << pivotSourceItemKey(item.value) << item.selected << item.hasData;
    if (const auto *source = pivotCacheOf(book, cache.cacheId)) out << pivotCacheFingerprint(*source);
    if (const auto *source = pivotCacheOf(book, cache.timelineCacheId)) out << pivotCacheFingerprint(*source);
    return QCryptographicHash::hash(bytes, QCryptographicHash::Sha256);
}
QByteArray viewFingerprint(const SelectorView &view)
{
    QByteArray bytes; QDataStream out(&bytes, QIODevice::WriteOnly);
    // Definition-only identity. Geometry edits affect the drawing, not the
    // worksheet's selector-definition part, which can remain byte-identical.
    out << view.id << view.cache << view.sheet << view.name << view.nativeIdentity << view.caption << view.style
        << view.showHeader << view.columns << view.itemHeight << view.startItem << view.lockedPosition
        << quint8(view.level) << quint8(view.selectionLevel) << view.showSelectionLabel << view.showTimeLevel
        << view.showScrollbar << view.scrollPosition << view.extensions;
    return QCryptographicHash::hash(bytes, QCryptographicHash::Sha256);
}
Ooxml::XmlElementPtr viewDefinition(const SelectorView &view, const SelectorCache &cache, Ooxml::XmlElementPtr original)
{
    const bool timeline = cache.kind == SelectorKind::Timeline;
    auto root = original ? original->clone() : std::make_shared<Ooxml::XmlElement>(timeline ? X15 : X14,
        timeline ? QStringLiteral("timeline") : QStringLiteral("slicer"));
    attr(*root, QStringLiteral("name"), encodeXString(view.name));
    attr(*root, QStringLiteral("cache"), encodeXString(cache.name));
    if (!view.caption.isEmpty()) attr(*root, QStringLiteral("caption"), encodeXString(view.caption));
    else root->removeAttribute({}, u"caption");
    if (!view.style.isEmpty()) attr(*root, QStringLiteral("style"), encodeXString(view.style));
    else root->removeAttribute({}, u"style");
    if (view.nativeIdentity) root->setAttribute(XR10, QStringLiteral("uid"), view.id.toString().toUpper());
    if (timeline) {
        attr(*root, QStringLiteral("level"), qint64(view.level));
        attr(*root, QStringLiteral("selectionLevel"), qint64(view.selectionLevel));
        attr(*root, QStringLiteral("showHeader"), view.showHeader);
        attr(*root, QStringLiteral("showSelectionLabel"), view.showSelectionLabel);
        attr(*root, QStringLiteral("showTimeLevel"), view.showTimeLevel);
        attr(*root, QStringLiteral("showHorizontalScrollbar"), view.showScrollbar);
        if (view.scrollPosition.isValid()) attr(*root, QStringLiteral("scrollPosition"), isoDate(view.scrollPosition));
        else root->removeAttribute({}, u"scrollPosition");
    } else {
        attr(*root, QStringLiteral("columnCount"), view.columns);
        attr(*root, QStringLiteral("rowHeight"), qRound64(view.itemHeight * 9525.0));
        attr(*root, QStringLiteral("startItem"), view.startItem);
        attr(*root, QStringLiteral("lockedPosition"), view.lockedPosition);
        attr(*root, QStringLiteral("showCaption"), view.showHeader);
        root->removeAttribute({}, u"level");
    }
    return root;
}
}
