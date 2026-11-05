// SPDX-License-Identifier: GPL-3.0-or-later
#include "selector.h"
#include "pivot_dates.h"
#include "filter_eval.h"
#include "functions/functions.h"
#include "pivot_compute.h"
#include "pivot_edit.h"
#include "workbook.h"
#include <QLocale>
#include <QObject>
#include <algorithm>
#include <cmath>

namespace QindaOffice::Calc {
namespace {
QString key(const Value &value)
{
    if (const auto *text = std::get_if<QString>(&value)) return QStringLiteral("s:") + text->toCaseFolded();
    if (const auto *number = std::get_if<double>(&value)) return QStringLiteral("n:") + QString::number(*number == 0 ? 0 : *number, 'g', 17);
    return QString::number(value.index()) + QLatin1Char(':') + toText(value);
}
qint32 fieldNamed(const PivotCache &cache, const QString &name)
{
    for (qsizetype f = 0; f < cache.fields.size(); ++f)
        if (cache.fields.at(f).name.compare(name, Qt::CaseInsensitive) == 0) return qint32(f);
    return -1;
}
struct SelectionMatcher {
    const SelectorCache &cache;
    QSet<QString> chosen;
    explicit SelectionMatcher(const SelectorCache &source) : cache(source)
    {
        for (const auto &value : cache.selected) chosen.insert(key(value));
    }
    bool accepts(const Value &value) const
    {
        if (cache.kind == SelectorKind::Timeline) {
            if (cache.timelineFilter) return pivotDateAccepts(*cache.timelineFilter, value);
            if (!cache.dateSelection) return cache.all || chosen.contains(key(value));
            const auto *number = std::get_if<double>(&value);
            if (!number || !std::isfinite(*number)) return false;
            const auto date = dateFromSerial(std::floor(*number));
            return date >= cache.dateSelection->first && date <= cache.dateSelection->last;
        }
        return cache.all || chosen.contains(key(value));
    }
};
int typeRank(const Value &value)
{
    if (isNumber(value)) return 0;
    if (std::holds_alternative<QString>(value)) return 1;
    if (std::holds_alternative<bool>(value)) return 2;
    if (isErr(value)) return 3;
    return 4;
}
void sortItems(QList<SelectorItem> &items, const SelectorCache &cache)
{
    // Custom list sort includes the built-in month/day lists in the current
    // locale. A list is used only when all text items belong to the same list.
    QList<QStringList> custom;
    const QLocale locale;
    for (const auto format : {QLocale::LongFormat, QLocale::ShortFormat}) {
        QStringList months;
        QStringList days;
        for (int month = 1; month <= 12; ++month) months.append(locale.standaloneMonthName(month, format).toCaseFolded());
        for (int offset = 0; offset < 7; ++offset) {
            const int day = (int(locale.firstDayOfWeek()) - 1 + offset) % 7 + 1;
            days.append(locale.standaloneDayName(day, format).toCaseFolded());
        }
        custom.append(months);
        custom.append(days);
    }
    QStringList order;
    if (cache.customListSort) for (const auto &list : custom) {
        bool all = !items.isEmpty();
        for (const auto &item : items) all = all && list.contains(item.caption.toCaseFolded());
        if (all) { order = list; break; }
    }
    std::stable_sort(items.begin(), items.end(), [&](const auto &a, const auto &b) {
        if (cache.crossFilter == SelectorCrossFilter::ShowDataFirst && a.hasData != b.hasData) return a.hasData;
        int compared = 0;
        const int ak = typeRank(a.value), bk = typeRank(b.value);
        if (ak != bk) compared = ak < bk ? -1 : 1;
        else if (!order.isEmpty()) compared = order.indexOf(a.caption.toCaseFolded()) - order.indexOf(b.caption.toCaseFolded());
        else if (ak == 0) {
            const auto av = std::get<double>(a.value), bv = std::get<double>(b.value);
            compared = av < bv ? -1 : av > bv ? 1 : 0;
        } else if (ak == 2) compared = int(std::get<bool>(a.value)) - int(std::get<bool>(b.value));
        else compared = QString::compare(a.caption, b.caption, Qt::CaseInsensitive);
        return cache.descending ? compared > 0 : compared < 0;
    });
    if (cache.hideItemsWithNoData) items.removeIf([](const auto &item) { return !item.hasData; });
}
QList<SelectorItem> tableItems(const Workbook &book, const SelectorCache &cache, QString *error)
{
    for (qint32 s = 0; s < book.sheetCount(); ++s) {
        const auto &sheet = book.sheetAt(s);
        for (qsizetype t = 0; t < sheet.tables().size(); ++t) {
            const auto &table = sheet.tables().at(t);
            if (table.name.compare(cache.tableName, Qt::CaseInsensitive) != 0) continue;
            qint32 column = -1;
            for (qsizetype c = 0; c < table.columnNames.size(); ++c)
                if (table.columnNames.at(c).compare(cache.fieldName, Qt::CaseInsensitive) == 0) column = table.range.topLeft.col + qint32(c);
            if (column < 0) break;
            auto range = table.range;
            if (table.totalsRow) --range.bottomRight.row;
            if (!table.headerRow) --range.topLeft.row; // evaluator's first row is header+1
            const FilterView view{true, t, range};
            const auto criteria = effectiveCriteria(table.filter, range);
            const FilterEvaluator evaluator(book, s, view, QDate::currentDate());
            const auto alive = evaluator.run(criteria, column);
            const auto selected = evaluator.run({{column, criteria.value(column)}});
            QList<SelectorItem> items;
            QHash<QString, qsizetype> seen;
            for (qint32 r = view.firstBodyRow(); r <= view.lastBodyRow(); ++r) {
                // Table AutoFilter's identity is the displayed text, including
                // blanks. Its native values filter cannot distinguish types
                // that render to the same caption.
                const auto text = evaluator.text(r, column);
                const auto identity = text.toCaseFolded();
                auto at = seen.value(identity, -1);
                if (at < 0) {
                    at = items.size();
                    seen.insert(identity, at);
                    items.append({text, text.isEmpty() ? QObject::tr("(blank)") : text, false, false});
                }
                items[at].selected = items.at(at).selected || selected.value(r - view.firstBodyRow(), false);
                items[at].hasData = items.at(at).hasData || alive.value(r - view.firstBodyRow(), false);
            }
            return items;
        }
    }
    if (error) *error = QObject::tr("The slicer's source table or column is no longer available.");
    return {};
}
QList<SelectorItem> pivotItems(const Workbook &book, const SelectorCache &selector, QString *error)
{
    const auto *cache = pivotCacheOf(book, selector.kind == SelectorKind::Timeline && selector.timelineCacheId >= 0
        ? selector.timelineCacheId : selector.cacheId);
    const qint32 field = cache ? fieldNamed(*cache, selector.fieldName) : -1;
    if (!cache || !cache->modelled || field < 0) {
        if (error) *error = QObject::tr("The selector's source PivotTable cache or field is no longer available.");
        return {};
    }
    const SelectionMatcher chosen(selector);
    const bool timeline = selector.kind == SelectorKind::Timeline;
    const auto values = timeline ? cache->fields.at(field).items : pivotDisplayItems(*cache, field);
    const auto records = timeline ? cache->fields.at(field).records : pivotRecordItems(*cache, field);
    QSet<QString> withData;
    bool connected = false;
    for (qint32 s = 0; s < book.sheetCount(); ++s) {
        for (const auto &original : book.sheetAt(s).pivots()) {
            if (!selector.pivotIds.contains(original.id)) continue;
            const auto *reportCache = pivotCacheOf(book, original.cacheId);
            const qint32 reportField = reportCache ? fieldNamed(*reportCache, selector.fieldName) : -1;
            if (!reportCache || !original.modelled || reportField < 0 || reportField >= original.fields.size()) continue;
            connected = true;
            auto report = original;
            auto &settings = report.fields[reportField];
            settings.hidden.clear();
            settings.filters.clear();
            settings.pageItem = -1;
            settings.multipleSelection = false;
            report.sourceFilters.removeIf([&](const auto &filter) { return filter.selector == selector.id; });
            const auto result = computePivot(*reportCache, report);
            if (!result.calculationProblem.isEmpty()) {
                if (error) *error = result.calculationProblem;
                return {};
            }
            const auto reportValues = timeline ? reportCache->fields.at(reportField).items : pivotDisplayItems(*reportCache, reportField);
            const auto reportRecords = timeline ? reportCache->fields.at(reportField).records : pivotRecordItems(*reportCache, reportField);
            for (qint32 r = 0; r < reportCache->recordCount; ++r) {
                const qint32 item = reportRecords.value(r, -1);
                if (result.included.value(r, false) && item >= 0 && item < reportValues.size()) withData.insert(key(reportValues.at(item)));
            }
            if (!timeline && !reportCache->fields.at(reportField).calculated.isEmpty()) {
                for (const auto *axis : {&result.rows, &result.cols}) {
                    const qsizetype level = axis->fields.indexOf(reportField);
                    if (level < 0) continue;
                    for (const auto &node : axis->nodes)
                        if (node.level == level && reportCache->fields.at(reportField).calculated.contains(node.item)
                            && node.item >= 0 && node.item < reportValues.size()) withData.insert(key(reportValues.at(node.item)));
                }
            }
        }
    }
    if (!connected) for (const auto item : records)
        if (item >= 0 && item < values.size()) withData.insert(key(values.at(item)));
    QSet<qint32> used(records.cbegin(), records.cend());
    QList<SelectorItem> items;
    for (qsizetype i = 0; i < values.size(); ++i) {
        if (!selector.showMissing && !used.contains(qint32(i))) continue;
        const auto &value = values.at(i);
        const auto caption = timeline ? formatWithCode(value, cache->fields.at(field).numberFormat).text
                                      : pivotItemCaption(*cache, field, qint32(i));
        items.append({value, caption, chosen.accepts(value), withData.contains(key(value))});
    }
    return items;
}
}
QList<SelectorItem> selectorItems(const Workbook &book, const SelectorCache &cache, QString *error)
{
    if (error) error->clear();
    if (!cache.modelled) {
        if (error) *error = cache.unsupportedReason;
        return {};
    }
    auto items = cache.tableName.isEmpty() ? pivotItems(book, cache, error) : tableItems(book, cache, error);
    sortItems(items, cache);
    return items;
}
std::optional<TimelineRange> selectorDateBounds(const Workbook &book, const SelectorCache &cache, QString *error)
{
    if (error) error->clear();
    // Bounds depend on the source records, not connected report selections.
    // Avoid a second cross-filter/aggregation pass for every timeline repaint.
    const auto *source = pivotCacheOf(book, cache.timelineCacheId >= 0 ? cache.timelineCacheId : cache.cacheId);
    const auto field = source ? fieldNamed(*source, cache.fieldName) : -1;
    if (!cache.modelled || !source || !source->modelled || field < 0) {
        if (error) *error = QObject::tr("The timeline source field is unavailable.");
        return {};
    }
    const auto &raw = source->fields.at(field);
    const QSet<qint32> used(raw.records.cbegin(), raw.records.cend());
    TimelineRange bounds;
    for (const auto index : used) {
        if (index < 0 || index >= raw.items.size()) continue;
        const auto &value = raw.items.at(index);
        if (isBlank(value) || (std::holds_alternative<QString>(value) && std::get<QString>(value).isEmpty())) continue;
        const auto *number = std::get_if<double>(&value);
        const auto date = number && std::isfinite(*number) ? dateFromSerial(std::floor(*number)) : QDate{};
        if (!date.isValid() || date.year() < 1900 || date.year() > 9999) {
            if (error) *error = QObject::tr("A timeline needs a field containing only dates.");
            return {};
        }
        if (!bounds.first.isValid() || date < bounds.first) bounds.first = date;
        if (!bounds.last.isValid() || date > bounds.last) bounds.last = date;
    }
    return bounds.first.isValid() ? std::optional(bounds) : std::nullopt;
}
} // namespace QindaOffice::Calc
