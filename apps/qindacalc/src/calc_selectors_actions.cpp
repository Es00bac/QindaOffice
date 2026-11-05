// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_selectors.h"
#include "calc_host.h"
#include "spreadsheet_document.h"
#include "spreadsheet_item.h"
#include "selector_paint.h"
#include "pivot_source_filters.h"
#include "filter_dates.h"
#include "standard_actions.h"
namespace QindaOffice::Apps::QindaCalc {
using namespace Calc;
namespace ActionId = Quick::ActionId;
namespace { QString id(const char *value) { return QString::fromLatin1(value); } }
void CalcSelectors::createActions(Quick::ActionModel *model)
{
    const auto add = [&](const char *name, const QString &label, const char *icon, const std::function<void()> &run) {
        connect(model->add(id(name), label, {}, id(icon)), &Quick::ActionEntry::triggered, this, run);
    };
    const auto report = [this](const QString &error) { if (!error.isEmpty()) emit m_host->spreadsheetDocument()->editRefused(error); };
    add(ActionId::kCalcInsertSlicer, tr("Insert &Slicer…"), "list-filter", [this] { emit insertRequested(false); });
    add(ActionId::kCalcInsertTimeline, tr("Insert &Timeline…"), "calendar-range", [this] { emit insertRequested(true); });
    add(ActionId::kCalcSelectorSettings, tr("Selector &Settings…"), "settings-2", [this] { emit settingsRequested(); });
    add(ActionId::kCalcSelectorConnections, tr("Report &Connections…"), "link", [this] { emit connectionsRequested(); });
    add(ActionId::kCalcSelectorClear, tr("&Clear Selector Filter"), "filter-x", [this, report] { report(clear()); });
    add(ActionId::kCalcSelectorDelete, tr("&Delete Selector"), "trash-2", [this, report] { report(remove()); });
}
void CalcSelectors::insertMenus(Quick::MenuTree *tree)
{
    using Quick::MenuNode;
    tree->appendTo(QStringLiteral("calcInsertMenu"), MenuNode::action(id(ActionId::kCalcInsertSlicer)));
    tree->appendTo(QStringLiteral("calcInsertMenu"), MenuNode::action(id(ActionId::kCalcInsertTimeline)));
    tree->appendTo(QStringLiteral("calcDataMenu"), MenuNode::submenu(QStringLiteral("calcSelectorMenu"), tr("Slicer and Timeline"), {
        MenuNode::action(id(ActionId::kCalcSelectorSettings)), MenuNode::action(id(ActionId::kCalcSelectorConnections)),
        MenuNode::action(id(ActionId::kCalcSelectorClear)), MenuNode::action(id(ActionId::kCalcSelectorDelete))}));
}
bool CalcSelectors::sync(Quick::ActionModel *model)
{
    const auto *shown = view(); const auto &book = *m_host->spreadsheetDocument()->workbook();
    const auto *cache = shown ? selectorCacheOf(book, shown->cache) : nullptr;
    if (shown) {
        model->setEnabled(id(ActionId::kEditCopy), false);
        model->setEnabled(id(ActionId::kEditCut), false);
    }
    model->setEnabled(id(ActionId::kCalcInsertSlicer), insertState(false).value(QStringLiteral("problem")).toString().isEmpty());
    bool dates = false;
    auto ref = m_host->currentPivot();
    if (cache && !cache->pivotIds.isEmpty()) ref = pivotById(book, cache->pivotIds.first());
    if (const auto *pivot = pivotOf(book, ref); pivot && pivot->modelled)
        if (const auto *source = pivotCacheOf(book, pivot->cacheId))
            for (const auto &field : source->fields) dates |= field.database && field.formula.isEmpty() && isDateFormatCode(field.numberFormat);
    model->setEnabled(id(ActionId::kCalcInsertTimeline), dates && !book.sheetAt(m_host->spreadsheetDocument()->activeSheet()).isChartSheet());
    for (const auto *name : {ActionId::kCalcSelectorSettings, ActionId::kCalcSelectorClear, ActionId::kCalcSelectorDelete}) model->setEnabled(id(name), shown && cache && cache->modelled);
    model->setEnabled(id(ActionId::kCalcSelectorConnections), shown && cache && cache->modelled && cache->tableName.isEmpty());
    emit changed(); return shown != nullptr;
}
void CalcSelectors::wireGrid()
{
    auto *grid = m_host->grid(); if (!grid) return;
    connect(grid, &SpreadsheetItem::selectedSelectorChanged, this, [this] { m_selectionAnchor = -1; m_anchorView = {}; m_host->syncFromCursor(); });
    connect(grid, &SpreadsheetItem::selectorActionRequested, this, &CalcSelectors::activate);
    connect(grid, &SpreadsheetItem::selectorFrameRequested, this, &CalcSelectors::setFrame);
    connect(grid, &SpreadsheetItem::selectorSettingsRequested, this, [this](const QUuid &id) { m_host->grid()->selectSelector(id); emit settingsRequested(); });
    connect(grid, &SpreadsheetItem::selectorDeleteRequested, this, [this](const QUuid &id) {
        m_host->grid()->selectSelector(id); const auto error = remove(); if (!error.isEmpty()) emit m_host->spreadsheetDocument()->editRefused(error);
    });
}
void CalcSelectors::activate(const QUuid &viewId, const QVariantMap &action, int modifiers)
{
    if (m_host->grid()) m_host->grid()->selectSelector(viewId);
    const auto *shown = view(); if (!shown) return;
    const auto &book = *m_host->spreadsheetDocument()->workbook(); const auto *cache = selectorCacheOf(book, shown->cache); if (!cache) return;
    const auto kind = SelectorHitKind(action.value(QStringLiteral("kind")).toInt()); QString error;
    if (kind == SelectorHitKind::Clear) error = clear();
    else if (kind == SelectorHitKind::MultiSelect) error = applySettings({{QStringLiteral("multiSelect"), !shown->multiSelect}});
    else if (kind == SelectorHitKind::Level) error = applySettings({{QStringLiteral("level"), (int(shown->level) + 1) % 4}});
    else if (kind == SelectorHitKind::Previous || kind == SelectorHitKind::Next) {
        const auto layout = selectorPresentation(book, *shown); const int direction = kind == SelectorHitKind::Previous ? -1 : 1;
        if (cache->kind == SelectorKind::Slicer) error = applySettings({{QStringLiteral("startItem"), qBound(0, shown->startItem + direction * qMax(1, shown->columns), qMax(0, layout.totalItems - layout.pageItems))}});
        else if (const auto bounds = selectorDateBounds(book, *cache)) {
            auto first = shown->scrollPosition.isValid() ? shown->scrollPosition : bounds->first;
            switch (shown->level) {
            case TimelineLevel::Year: first = first.addYears(direction); break;
            case TimelineLevel::Quarter: first = first.addMonths(direction * 3); break;
            case TimelineLevel::Month: first = first.addMonths(direction); break;
            case TimelineLevel::Day: first = first.addDays(direction); break;
            }
            first = qBound(timelineBucketRange(bounds->first, shown->level).first, first, bounds->last);
            error = applySettings({{QStringLiteral("scrollPosition"), first.toString(Qt::ISODate)}});
        }
    } else if (cache->kind == SelectorKind::Timeline) {
        error = setDates(action.value(QStringLiteral("first")).toString(), action.value(QStringLiteral("last")).toString());
    } else {
        const auto displayed = selectorItems(book, *cache); const int index = action.value(QStringLiteral("index"), -1).toInt();
        if (index < 0 || index >= displayed.size()) return;
        if (action.contains(QStringLiteral("firstIndex"))) { m_selectionAnchor = action.value(QStringLiteral("firstIndex")).toInt(); m_anchorView = viewId; }
        const bool multiple = shown->multiSelect || (modifiers & int(Qt::ControlModifier));
        const bool range = (modifiers & int(Qt::ShiftModifier)) && m_anchorView == viewId && m_selectionAnchor >= 0;
        QStringList selected;
        if (multiple) for (const auto &item : displayed) if (item.selected) selected.append(pivotSourceItemKey(item.value));
        if (range) {
            for (int i = qMin(index, m_selectionAnchor); i <= qMin(qMax(index, m_selectionAnchor), int(displayed.size()) - 1); ++i) {
                const auto key = pivotSourceItemKey(displayed.at(i).value); if (!selected.contains(key)) selected.append(key);
            }
        } else {
            const auto key = pivotSourceItemKey(displayed.at(index).value);
            if (multiple && selected.contains(key)) selected.removeAll(key); else selected.append(key);
            m_selectionAnchor = index; m_anchorView = viewId;
        }
        const auto anchorKey = pivotSourceItemKey(displayed.at(qBound(0, m_selectionAnchor, int(displayed.size()) - 1)).value);
        const auto cacheId = cache->id;
        error = chooseItems(selected);
        // Filtering may reorder no-data items. Keep a Shift anchor by member
        // identity, and clear it when an unrelated document edit intervenes.
        if (error.isEmpty()) if (const auto *current = selectorCacheOf(book, cacheId)) {
            m_selectionAnchor = -1; m_anchorView = viewId;
            const auto updated = selectorItems(book, *current);
            for (qsizetype i = 0; i < updated.size(); ++i)
                if (pivotSourceItemKey(updated.at(i).value) == anchorKey) { m_selectionAnchor = qint32(i); break; }
        }
    }
    if (!error.isEmpty()) emit m_host->spreadsheetDocument()->editRefused(error);
}
}
