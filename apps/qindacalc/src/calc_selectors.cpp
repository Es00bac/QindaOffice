// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_selectors.h"
#include "calc_host.h"
#include "spreadsheet_document.h"
#include "spreadsheet_item.h"
#include "selector_paint.h"
#include "selector_sync.h"
#include "pivot_source_filters.h"
#include "filter_apply.h"
#include "filter_dates.h"
#include "drawing_geometry.h"
#include "standard_actions.h"
#include <QQuickWindow>
namespace QindaOffice::Apps::QindaCalc {
using namespace Calc;
CalcSelectors::CalcSelectors(CalcHost *host) : QObject(host), m_host(host)
{
    connect(host->spreadsheetDocument(), &SpreadsheetDocument::contentChanged, this, [this] {
        m_selectionAnchor = -1; m_anchorView = {};
    });
}
QUuid CalcSelectors::current() const
{
    const auto *grid = m_host->grid();
    const auto id = grid ? grid->selectedSelector() : QUuid{};
    const auto *found = selectorViewOf(*m_host->spreadsheetDocument()->workbook(), id);
    return found && found->sheet == m_host->spreadsheetDocument()->activeSheet() ? id : QUuid{};
}
const SelectorView *CalcSelectors::view() const { return selectorViewOf(*m_host->spreadsheetDocument()->workbook(), current()); }
QString CalcSelectors::viewProblem(const SelectorView &view, bool geometry) const
{
    const auto &book = *m_host->spreadsheetDocument()->workbook();
    if (view.sheet < 0 || view.sheet >= book.sheetCount()) return tr("The selector worksheet is unavailable.");
    const auto &sheet = book.sheetAt(view.sheet);
    if (view.locked && sheet.protection().isProtected() && sheet.protection().objects)
        return tr("This selector is locked on a protected worksheet.");
    if (geometry && view.lockedPosition) return tr("This selector's position is locked. Turn off Locked Position in its settings first.");
    return {};
}
QString CalcSelectors::changesProblem(const QList<SelectorChange> &requested) const
{
    const auto &book = *m_host->spreadsheetDocument()->workbook();
    QList<SelectorChange> changes; QString problem;
    if (!expandSelectorChanges(book, requested, &changes, &problem)) return problem;
    for (const auto &change : changes) {
        for (const auto &id : change.cache.pivotIds) {
            const auto ref = pivotById(book, id);
            if (!ref.isValid()) return tr("A connected PivotTable is no longer available.");
            const auto &sheet = book.sheetAt(ref.sheet);
            if (sheet.protection().isProtected() && sheet.protection().pivotTables)
                return tr("“%1” is protected. Allow PivotTable reports before filtering connected reports.").arg(sheet.name());
        }
        if (!change.cache.tableName.isEmpty() && !change.preserveTableFilter) {
            qint32 index = -1;
            if (!book.tableNamed(change.cache.tableName, &index)) return tr("The selector's table is no longer available.");
            const auto &sheet = book.sheetAt(index);
            if (sheet.protection().isProtected() && sheet.protection().autoFilter)
                return tr("“%1” is protected. Allow AutoFilter before changing its slicer.").arg(sheet.name());
        }
    }
    return {};
}
QString CalcSelectors::run(const QString &label, const std::function<bool(Workbook &, QString *)> &operation)
{
    QString error;
    m_host->spreadsheetDocument()->editWorkbook([&](Workbook &book) {
        const auto caches = book.selectorCaches;
        const auto views = book.selectorViews;
        QList<QList<TableSpec>> tables;
        for (qint32 s = 0; s < book.sheetCount(); ++s) tables.append(book.sheetAt(s).tables());
        if (!operation(book, &error)) return false; // engine command validates before committing
        if (caches != book.selectorCaches || views != book.selectorViews) return true;
        for (qint32 s = 0; s < book.sheetCount(); ++s) if (tables.value(s) != book.sheetAt(s).tables()) return true;
        return false;
    }, label);
    if (error.isEmpty()) { m_host->refreshGrid(); emit changed(); }
    return error;
}
QString CalcSelectors::applyCache(const SelectorCache &cache, const QString &label)
{
    const auto *shown = view();
    if (!shown) return tr("Select a slicer or timeline first.");
    if (const auto problem = viewProblem(*shown); !problem.isEmpty()) return problem;
    const QList<SelectorChange> changes{{cache, {}, {}}};
    if (const auto problem = changesProblem(changes); !problem.isEmpty()) return problem;
    return run(label, [changes](Workbook &book, QString *error) { return applySelectorChanges(book, changes, error); });
}
QVariantMap CalcSelectors::insertState(bool timeline) const
{
    const auto &book = *m_host->spreadsheetDocument()->workbook();
    const auto sheetIndex = m_host->spreadsheetDocument()->activeSheet();
    QVariantMap out{{QStringLiteral("timeline"), timeline}, {QStringLiteral("problem"), QString()}};
    if (sheetIndex < 0 || sheetIndex >= book.sheetCount() || book.sheetAt(sheetIndex).isChartSheet()) {
        out.insert(QStringLiteral("problem"), tr("Insert slicers and timelines on a worksheet.")); return out;
    }
    auto pivotRef = m_host->currentPivot();
    const TableSpec *table = nullptr;
    if (const auto *shown = view()) if (const auto *cache = selectorCacheOf(book, shown->cache)) {
        if (!cache->tableName.isEmpty() && !timeline) table = book.tableNamed(cache->tableName, nullptr);
        else if (!cache->pivotIds.isEmpty()) pivotRef = pivotById(book, cache->pivotIds.first());
    }
    if (!pivotRef.isValid() && !table && !timeline) for (const auto &candidate : book.sheetAt(sheetIndex).tables())
        if (candidate.range.contains(m_host->cursor())) table = &candidate;
    QVariantList fields;
    if (const auto *pivot = pivotOf(book, pivotRef); pivot && pivot->modelled && !table) {
        const auto *source = pivotCacheOf(book, pivot->cacheId);
        if (source) for (const auto &field : source->fields) {
            if (!field.formula.isEmpty()) continue;
            if (timeline) {
                SelectorCache query; query.kind = SelectorKind::Timeline; query.cacheId = source->id; query.fieldName = field.name;
                if (!field.database || !isDateFormatCode(field.numberFormat) || !selectorDateBounds(book, query)) continue;
            }
            fields.append(QVariantMap{{QStringLiteral("name"), field.name}});
        }
        out.insert(QStringLiteral("pivot"), pivot->id.toString()); out.insert(QStringLiteral("source"), pivot->name);
    } else if (table) {
        for (const auto &name : table->columnNames) fields.append(QVariantMap{{QStringLiteral("name"), name}});
        out.insert(QStringLiteral("table"), table->name); out.insert(QStringLiteral("source"), table->name);
    }
    out.insert(QStringLiteral("fields"), fields);
    if (fields.isEmpty()) out.insert(QStringLiteral("problem"), timeline ? tr("Select a PivotTable with a source field containing dates.") : tr("Select a table or an editable PivotTable."));
    return out;
}
QString CalcSelectors::insert(const QVariantMap &source, const QStringList &fields)
{
    auto *document = m_host->spreadsheetDocument(); const auto &book = *document->workbook();
    const auto sheet = document->activeSheet();
    if (sheet < 0 || sheet >= book.sheetCount() || book.sheetAt(sheet).isChartSheet()) return tr("Insert selectors on a worksheet.");
    if (book.sheetAt(sheet).protection().isProtected() && book.sheetAt(sheet).protection().objects) return tr("Unprotect worksheet objects before inserting a selector.");
    if (fields.isEmpty()) return tr("Choose at least one field.");
    QList<SelectorRequest> requests;
    const auto pivot = pivotById(book, QUuid(source.value(QStringLiteral("pivot")).toString()));
    const auto table = source.value(QStringLiteral("table")).toString();
    const bool timeline = source.value(QStringLiteral("timeline")).toBool();
    for (const auto &field : fields) {
        SelectorRequest request; request.pivot = pivot; request.tableName = table; request.fieldName = field;
        request.kind = timeline ? SelectorKind::Timeline : SelectorKind::Slicer;
        request.placement.sheet = sheet; request.placement.anchorRow = m_host->cursor().row;
        request.placement.anchorCol = m_host->cursor().col;
        request.placement.offsetX = 24 + requests.size() * 24; request.placement.offsetY = requests.size() * 24;
        const auto *grid = m_host->grid();
        // Selecting the new object hides the PivotTable Fields pane without
        // changing its preference; size against the resulting document width.
        const qreal available = grid ? ((grid->window() ? grid->window()->width() : grid->width()) - grid->headerWidth()) / grid->renderZoom() - 48 : 500;
        request.placement.widthPx = qMax(120.0, qMin(timeline ? 500.0 : 240.0, available));
        requests.append(request);
    }
    if (const auto *report = pivotOf(book, pivot)) {
        SelectorCache permission; permission.pivotIds = {report->id};
        if (const auto problem = changesProblem({{permission, {}, {}, true}}); !problem.isEmpty()) return problem;
    }
    // Factory may reconnect an existing cache: check its complete report set.
    for (const auto &cache : book.selectorCaches) for (const auto &request : requests)
        if (cache.modelled && cache.fieldName.compare(request.fieldName, Qt::CaseInsensitive) == 0
            && (request.tableName.isEmpty() ? (pivotOf(book, pivot) && cache.cacheId == pivotOf(book, pivot)->cacheId) : cache.tableName.compare(table, Qt::CaseInsensitive) == 0)) {
            if (const auto problem = changesProblem({{cache, {}, {}, true}}); !problem.isEmpty()) return problem;
        }
    QList<QUuid> inserted;
    const auto error = run(timeline ? tr("Insert timeline") : tr("Insert slicer"), [&](Workbook &target, QString *problem) {
        inserted = createSelectors(target, requests, problem); return !inserted.isEmpty();
    });
    if (error.isEmpty() && !inserted.isEmpty() && m_host->grid()) m_host->grid()->selectSelector(inserted.last());
    return error;
}
QVariantList CalcSelectors::items() const
{
    QVariantList out; const auto *shown = view(); if (!shown) return out;
    const auto &book = *m_host->spreadsheetDocument()->workbook(); const auto *cache = selectorCacheOf(book, shown->cache); if (!cache) return out;
    for (const auto &item : selectorItems(book, *cache)) out.append(QVariantMap{{QStringLiteral("key"), pivotSourceItemKey(item.value)},
        {QStringLiteral("caption"), item.caption}, {QStringLiteral("selected"), item.selected}, {QStringLiteral("hasData"), item.hasData}});
    return out;
}
QString CalcSelectors::chooseItems(const QStringList &keys)
{
    const auto *shown = view(); if (!shown) return tr("Select a slicer first.");
    const auto &book = *m_host->spreadsheetDocument()->workbook(); const auto *source = selectorCacheOf(book, shown->cache);
    if (!source || source->kind != SelectorKind::Slicer) return tr("Select a slicer first.");
    auto cache = *source; cache.selected.clear();
    const QSet<QString> chosen(keys.cbegin(), keys.cend());
    auto query = cache; query.hideItemsWithNoData = false; query.showMissing = true;
    const auto all = selectorItems(book, query);
    for (const auto &item : all) if (chosen.contains(pivotSourceItemKey(item.value))) cache.selected.append(item.value);
    cache.all = cache.selected.size() == all.size();
    return applyCache(cache, tr("Filter slicer"));
}
QString CalcSelectors::setDates(const QString &first, const QString &last)
{
    const auto *shown = view(); if (!shown) return tr("Select a timeline first.");
    const auto *source = selectorCacheOf(*m_host->spreadsheetDocument()->workbook(), shown->cache);
    if (!source || source->kind != SelectorKind::Timeline) return tr("Select a timeline first.");
    const TimelineRange range{QDate::fromString(first, Qt::ISODate), QDate::fromString(last, Qt::ISODate)};
    if (!range.first.isValid() || !range.last.isValid() || range.first > range.last) return tr("Enter a valid start and end date.");
    auto cache = *source; cache.dateSelection = range; cache.timelineFilter.reset(); cache.selected.clear(); cache.all = false;
    return applyCache(cache, tr("Filter timeline"));
}
QString CalcSelectors::clear()
{
    const auto *shown = view(); if (!shown) return tr("Select a slicer or timeline first.");
    const auto *source = selectorCacheOf(*m_host->spreadsheetDocument()->workbook(), shown->cache); if (!source) return tr("The selector source is unavailable.");
    auto cache = *source; cache.all = true; cache.selected.clear(); cache.dateSelection.reset(); cache.timelineFilter.reset();
    return applyCache(cache, tr("Clear selector filter"));
}
QString CalcSelectors::remove()
{
    const auto *shown = view(); if (!shown) return {};
    if (const auto problem = viewProblem(*shown); !problem.isEmpty()) return problem;
    const auto id = shown->id;
    return run(tr("Delete selector"), [id](Workbook &book, QString *) { return removeSelectorView(book, id); });
}
}
