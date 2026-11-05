// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_selectors.h"
#include "calc_host.h"
#include "spreadsheet_document.h"
#include "spreadsheet_item.h"
#include "selector_paint.h"
#include "drawing_geometry.h"
#include <cmath>
namespace QindaOffice::Apps::QindaCalc {
using namespace Calc;
QVariantMap CalcSelectors::state() const
{
    const auto *shown = view(); if (!shown) return {};
    const auto &book = *m_host->spreadsheetDocument()->workbook(); const auto *cache = selectorCacheOf(book, shown->cache); if (!cache) return {};
    const auto frame = drawingFrame(*shown, book.sheetAt(shown->sheet), {}, book.sheetAt(shown->sheet).filteredOutRows());
    return {{QStringLiteral("id"), shown->id.toString()}, {QStringLiteral("timeline"), cache->kind == SelectorKind::Timeline},
        {QStringLiteral("name"), shown->name}, {QStringLiteral("caption"), shown->caption}, {QStringLiteral("field"), cache->fieldName},
        {QStringLiteral("style"), shown->style}, {QStringLiteral("showHeader"), shown->showHeader}, {QStringLiteral("columns"), shown->columns},
        {QStringLiteral("itemHeight"), shown->itemHeight}, {QStringLiteral("multiSelect"), shown->multiSelect}, {QStringLiteral("level"), int(shown->level)},
        {QStringLiteral("showSelectionLabel"), shown->showSelectionLabel}, {QStringLiteral("showTimeLevel"), shown->showTimeLevel},
        {QStringLiteral("showScrollbar"), shown->showScrollbar}, {QStringLiteral("descending"), cache->descending}, {QStringLiteral("customListSort"), cache->customListSort},
        {QStringLiteral("crossFilter"), int(cache->crossFilter)}, {QStringLiteral("hideItemsWithNoData"), cache->hideItemsWithNoData},
        {QStringLiteral("showMissing"), cache->showMissing}, {QStringLiteral("includeNewItems"), cache->includeNewItems},
        {QStringLiteral("width"), frame.width()}, {QStringLiteral("height"), frame.height()}, {QStringLiteral("x"), frame.x()}, {QStringLiteral("y"), frame.y()},
        {QStringLiteral("placement"), int(shown->placement)}, {QStringLiteral("locked"), shown->locked}, {QStringLiteral("lockedPosition"), shown->lockedPosition},
        {QStringLiteral("printable"), shown->printable}, {QStringLiteral("hidden"), shown->hidden},
        {QStringLiteral("startDate"), cache->dateSelection ? cache->dateSelection->first.toString(Qt::ISODate) : QString()},
        {QStringLiteral("endDate"), cache->dateSelection ? cache->dateSelection->last.toString(Qt::ISODate) : QString()},
        {QStringLiteral("connections"), cache->tableName.isEmpty()}, {QStringLiteral("problem"), viewProblem(*shown)}};
}
QStringList CalcSelectors::styles() const
{
    const auto *shown = view(); if (!shown) return {};
    const auto &book = *m_host->spreadsheetDocument()->workbook(); const auto *cache = selectorCacheOf(book, shown->cache);
    return cache ? selectorStyleNames(book, cache->kind) : QStringList{};
}
QString CalcSelectors::applySettings(const QVariantMap &options)
{
    const auto *shown = view(); if (!shown) return tr("Select a slicer or timeline first.");
    if (options.contains(QStringLiteral("id")) && QUuid(options.value(QStringLiteral("id")).toString()) != shown->id) return tr("The selected selector changed. Open its settings again.");
    if (const auto problem = viewProblem(*shown); !problem.isEmpty()) return problem;
    const auto &book = *m_host->spreadsheetDocument()->workbook(); const auto *source = selectorCacheOf(book, shown->cache);
    if (!source) return tr("The selector source is unavailable.");
    auto next = *shown; auto cache = *source;
    const auto string = [&](const char *key, QString &value) { const auto name = QString::fromLatin1(key); if (options.contains(name)) value = options.value(name).toString(); };
    const auto flag = [&](const char *key, bool &value) { const auto name = QString::fromLatin1(key); if (options.contains(name)) value = options.value(name).toBool(); };
    string("name", next.name); string("caption", next.caption); string("style", next.style);
    if (next.name.trimmed().isEmpty() || next.name.size() > 32767) return tr("Enter a selector name.");
    if (next.name != shown->name && book.source.selectorReservedViewNames.contains(next.name, Qt::CaseInsensitive)) return tr("A retained native selector already has that name.");
    for (const auto &other : book.selectorViews) if (other.id != next.id && other.name.compare(next.name, Qt::CaseInsensitive) == 0) return tr("Another selector already has that name.");
    if (next.style != shown->style && !selectorStyleNames(book, source->kind).contains(next.style)) return tr("Choose a style from this workbook.");
    if (next.info.name == shown->name) { next.info.name = next.name; next.info.edited = true; }
    flag("showHeader", next.showHeader); flag("multiSelect", next.multiSelect); flag("showSelectionLabel", next.showSelectionLabel);
    flag("showTimeLevel", next.showTimeLevel); flag("showScrollbar", next.showScrollbar); flag("locked", next.locked);
    flag("lockedPosition", next.lockedPosition); flag("printable", next.printable); flag("hidden", next.hidden);
    flag("descending", cache.descending); flag("customListSort", cache.customListSort); flag("hideItemsWithNoData", cache.hideItemsWithNoData);
    flag("showMissing", cache.showMissing); flag("includeNewItems", cache.includeNewItems);
    if (options.contains(QStringLiteral("columns"))) next.columns = options.value(QStringLiteral("columns")).toInt();
    if (options.contains(QStringLiteral("itemHeight"))) next.itemHeight = options.value(QStringLiteral("itemHeight")).toDouble();
    if (options.contains(QStringLiteral("startItem"))) next.startItem = options.value(QStringLiteral("startItem")).toInt();
    if (next.columns < 1 || next.columns > 20000 || !std::isfinite(next.itemHeight) || next.itemHeight <= 0 || next.itemHeight > 100000 || next.startItem < 0)
        return tr("Enter valid column, button height and scrolling values.");
    if (options.contains(QStringLiteral("level"))) {
        const auto level = options.value(QStringLiteral("level")).toInt(); if (level < 0 || level > 3) return tr("Choose Years, Quarters, Months or Days."); next.level = TimelineLevel(level);
    }
    if (options.contains(QStringLiteral("scrollPosition"))) {
        next.scrollPosition = QDate::fromString(options.value(QStringLiteral("scrollPosition")).toString(), Qt::ISODate);
        if (!next.scrollPosition.isValid()) return tr("Enter a valid timeline scroll date.");
    }
    if (options.contains(QStringLiteral("crossFilter"))) {
        const auto mode = options.value(QStringLiteral("crossFilter")).toInt(); if (mode < 0 || mode > 2) return tr("Choose a valid cross-filter display mode."); cache.crossFilter = SelectorCrossFilter(mode);
    }
    const auto &sheet = book.sheetAt(next.sheet); const auto filtered = sheet.filteredOutRows();
    auto frame = drawingFrame(next, sheet, {}, filtered);
    const auto real = [&](const char *key, qreal &value) { const auto name = QString::fromLatin1(key); if (options.contains(name)) value = options.value(name).toDouble(); };
    qreal x = frame.x(), y = frame.y(), width = frame.width(), height = frame.height(); real("x", x); real("y", y); real("width", width); real("height", height);
    const auto replacement = QRectF(x, y, width, height);
    if (options.contains(QStringLiteral("placement"))) {
        const auto mode = options.value(QStringLiteral("placement")).toInt(); if (mode < 0 || mode > 2) return tr("Choose a valid placement mode."); next.placement = DrawingAnchor::Placement(mode);
    }
    if (replacement != frame || next.placement != shown->placement) {
        if (shown->lockedPosition && next.lockedPosition) return tr("Turn off Locked Position before moving or resizing this selector.");
        if (!setDrawingFrame(next, sheet, replacement, filtered)) return tr("The selector must fit within the worksheet.");
    }
    const QList<SelectorChange> changes{{cache, {}, {}, true}};
    if (cache != *source) if (const auto problem = changesProblem(changes); !problem.isEmpty()) return problem;
    return run(tr("Selector settings"), [next, cache, original = *source](Workbook &target, QString *error) {
        if (cache != original && !applySelectorChanges(target, {{cache, {}, {}, true}}, error)) return false;
        for (auto &view : target.selectorViews) if (view.id == next.id) { view = next; return true; }
        return false;
    });
}
QVariantList CalcSelectors::connections() const
{
    QVariantList out; const auto *shown = view(); if (!shown) return out;
    const auto &book = *m_host->spreadsheetDocument()->workbook(); const auto *cache = selectorCacheOf(book, shown->cache);
    const auto *source = cache ? pivotCacheOf(book, cache->cacheId) : nullptr;
    if (!cache || !source || !cache->tableName.isEmpty()) return out;
    for (qint32 s = 0; s < book.sheetCount(); ++s) for (const auto &pivot : book.sheetAt(s).pivots()) {
        const auto *other = pivotCacheOf(book, pivot.cacheId);
        if (!pivot.modelled || !other || !other->modelled || other->timelineData) continue;
        if (cache->kind == SelectorKind::Slicer ? other->id != source->id : other->source != source->source) continue;
        bool field = false; for (const auto &candidate : other->fields) field |= candidate.name.compare(cache->fieldName, Qt::CaseInsensitive) == 0;
        if (!field) continue;
        out.append(QVariantMap{{QStringLiteral("id"), pivot.id.toString()}, {QStringLiteral("name"), tr("%1 — %2").arg(book.sheetName(s), pivot.name)}, {QStringLiteral("checked"), cache->pivotIds.contains(pivot.id)}});
    }
    return out;
}
QString CalcSelectors::applyConnections(const QStringList &reports)
{
    const auto *shown = view(); if (!shown) return tr("Select a slicer or timeline first.");
    const auto &book = *m_host->spreadsheetDocument()->workbook(); const auto *source = selectorCacheOf(book, shown->cache);
    if (!source || !source->tableName.isEmpty()) return tr("Table slicers do not have PivotTable connections.");
    auto cache = *source; cache.pivotIds.clear();
    for (const auto &text : reports) { const QUuid id(text); if (id.isNull() || !pivotById(book, id).isValid()) return tr("A chosen report is no longer available."); if (!cache.pivotIds.contains(id)) cache.pivotIds.append(id); }
    // Disconnecting also changes the former report's source constraint.
    for (const auto &id : source->pivotIds) if (!cache.pivotIds.contains(id)) {
        const auto ref = pivotById(book, id); if (ref.isValid()) {
            const auto &sheet = book.sheetAt(ref.sheet);
            if (sheet.protection().isProtected() && sheet.protection().pivotTables) return tr("Unprotect “%1” before disconnecting its report.").arg(sheet.name());
        }
    }
    return applyCache(cache, tr("Selector report connections"));
}
void CalcSelectors::setFrame(const QUuid &id, const QRectF &frame)
{
    if (m_host->grid()) m_host->grid()->selectSelector(id);
    const auto error = applySettings({{QStringLiteral("x"), frame.x()}, {QStringLiteral("y"), frame.y()}, {QStringLiteral("width"), frame.width()}, {QStringLiteral("height"), frame.height()}});
    if (!error.isEmpty()) emit m_host->spreadsheetDocument()->editRefused(error);
}
}
