// SPDX-License-Identifier: GPL-3.0-or-later
// CalcHost's AutoFilter menus (M108, D-125): what a column's dropdown shows
// (its sort and filter choices, the checklist — a Year ▸ Month ▸ Day tree for
// dates — the colours and icons), the choices applied as one undo step each,
// Data ▸ Clear and Reapply, and the "N of M records found" the status line
// carries. The criteria and their evaluation are calc_engine's
// (filter_apply.h, filter_text.h).

#include "calc_host.h"

#include "calc_data_support.h"
#include "standard_actions.h"

#include "filter_apply.h"
#include "filter_dates.h"
#include "filter_text.h"
#include "data_tools.h"
#include "number_format.h"
#include "sheet.h"
#include "sort_range.h"

#include <QLocale>

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;
using namespace DataSupport;
using Quick::ActionEntry;
namespace ActionId = Quick::ActionId;

namespace {

// What a typed operand is stored as: a number (a date's serial too) as its
// digits, anything else as typed.
QString storedOperand(const QString &typed)
{
    const Value value = Workbook::inputValue(typed.trimmed());
    return isNumber(value) ? QString::number(std::get<double>(value), 'g', 15) : typed;
}

QString dayKey(const QDate &date)
{
    return QStringLiteral("d:%1-%2-%3").arg(date.year()).arg(date.month()).arg(date.day());
}

QVariantList leaves(const FilterColumnInfo &info, bool tree)
{
    QVariantList list;
    if (!tree) {
        for (const FilterItem &item : info.items) {
            list.append(QVariantMap{{QStringLiteral("key"), item.text},
                                    {QStringLiteral("label"), item.text},
                                    {QStringLiteral("depth"), 0},
                                    {QStringLiteral("leaf"), true},
                                    {QStringLiteral("count"), item.count},
                                    {QStringLiteral("checked"), item.checked}});
        }
        return list;
    }
    // Dates: the days of each month of each year, the tree's leaves.
    struct Day {
        qint32 count = 0;
        bool checked = true;
    };
    QMap<QDate, Day> days;
    for (const FilterItem &item : info.items) {
        Day &day = days[dateTimeFromSerial(std::get<double>(item.value)).date()];
        day.count += item.count;
        day.checked = day.checked && item.checked;
    }
    int year = 0;
    int month = 0;
    for (auto it = days.constBegin(); it != days.constEnd(); ++it) {
        const QDate date = it.key();
        if (date.year() != year) {
            year = date.year();
            month = 0;
            list.append(QVariantMap{{QStringLiteral("key"), QStringLiteral("y:%1").arg(year)},
                                    {QStringLiteral("label"), QString::number(year)},
                                    {QStringLiteral("depth"), 0},
                                    {QStringLiteral("leaf"), false}});
        }
        if (date.month() != month) {
            month = date.month();
            list.append(QVariantMap{{QStringLiteral("key"), QStringLiteral("m:%1-%2").arg(year).arg(month)},
                                    {QStringLiteral("label"), QLocale().monthName(month, QLocale::LongFormat)},
                                    {QStringLiteral("depth"), 1},
                                    {QStringLiteral("leaf"), false}});
        }
        list.append(QVariantMap{{QStringLiteral("key"), dayKey(date)},
                                {QStringLiteral("label"), QString::number(date.day())},
                                {QStringLiteral("depth"), 2},
                                {QStringLiteral("leaf"), true},
                                {QStringLiteral("count"), it.value().count},
                                {QStringLiteral("checked"), it.value().checked}});
    }
    return list;
}

QStringList colorTexts(const QList<Rgb> &colors)
{
    QStringList out;
    for (const Rgb &color : colors) {
        out.append(colorText(color));
    }
    return out;
}

} // namespace

void CalcHost::createFilterActions()
{
    Quick::ActionModel *model = actions();
    const char *ids[] = {ActionId::kCalcFilterSelectedValue, ActionId::kCalcFilterSelectedFill,
                         ActionId::kCalcFilterSelectedFont, ActionId::kCalcFilterSelectedIcon};
    const QString labels[] = {tr("Filter by Selected Cell's &Value"), tr("Filter by Selected Cell's &Color"),
                              tr("Filter by Selected Cell's &Font Color"), tr("Filter by Selected Cell's &Icon")};
    for (int kind = 0; kind < 4; ++kind) {
        connect(model->add(QString::fromLatin1(ids[kind]), labels[kind], {}, QStringLiteral("list-filter")),
                &ActionEntry::triggered, this, [this, kind] {
                    if (!m_syncing) {
                        filterBySelectedCell(kind);
                    }
                });
    }
    connect(model->add(QString::fromLatin1(ActionId::kCalcFilterClear), tr("&Clear"), {}, QStringLiteral("eraser")),
            &ActionEntry::triggered, this, [this] {
                if (!m_syncing) {
                    clearAllFilters();
                }
            });
    connect(model->add(QString::fromLatin1(ActionId::kCalcFilterReapply), tr("Reapp&ly"), {}, QStringLiteral("refresh-cw")),
            &ActionEntry::triggered, this, [this] {
                if (!m_syncing) {
                    reapplyFilters();
                }
            });
}

std::optional<FilterView> CalcHost::filterViewForColumn(int column) const
{
    const Sheet &s = sheet();
    if (m_filterHeaderRow >= 0) {
        if (const auto view = filterViewAtHeader(s, {m_filterHeaderRow, qint32(column)})) {
            return view;
        }
    }
    for (const FilterView &view : filterViews(s)) {
        if (column >= view.range.topLeft.col && column <= view.range.bottomRight.col) {
            return view;
        }
    }
    return std::nullopt;
}

QVariantMap CalcHost::filterMenuState(int column) const
{
    const std::optional<FilterView> view = filterViewForColumn(column);
    if (!view.has_value()) {
        return {};
    }
    const Workbook &book = *m_document->workbook();
    const FilterColumnInfo info = filterColumnInfo(book, m_document->activeSheet(), *view, qint32(column));
    const bool tree = info.dateColumn;
    QVariantList icons;
    for (const IconPaint &icon : info.icons) {
        icons.append(QVariantMap{{QStringLiteral("set"), icon.set}, {QStringLiteral("index"), icon.index}});
    }
    const QString kind = info.dateColumn ? QStringLiteral("date")
        : (info.hasNumbers || info.hasDates) && !info.hasText ? QStringLiteral("number")
                                                              : QStringLiteral("text");
    return {{QStringLiteral("column"), column},
            {QStringLiteral("title"), info.title.isEmpty() ? tr("Column %1").arg(colName(qint32(column))) : info.title},
            {QStringLiteral("kind"), kind},
            {QStringLiteral("tree"), tree},
            {QStringLiteral("filtered"), info.current.isActive()},
            {QStringLiteral("sorted"), info.sorted},
            {QStringLiteral("items"), leaves(info, tree)},
            {QStringLiteral("blanks"), info.blanks},
            {QStringLiteral("blankChecked"), info.blankChecked},
            {QStringLiteral("fillColors"), colorTexts(info.fillColors)},
            {QStringLiteral("noFill"), info.noFill},
            {QStringLiteral("fontColors"), colorTexts(info.fontColors)},
            {QStringLiteral("noFontColor"), info.noFontColor},
            {QStringLiteral("icons"), icons},
            {QStringLiteral("noIcon"), info.noIcon},
            {QStringLiteral("anyFilter"), hasCriteria(filterOf(sheet(), *view), view->range)}};
}

QVariantMap CalcHost::customFilterState(int column) const
{
    QVariantList rows;
    bool both = true;
    QStringList choices;
    for (int i = 0; i < kCustomChoiceCount; ++i) {
        choices.append(customChoiceText(CustomChoice(i)));
    }
    if (const auto view = filterViewForColumn(column)) {
        const AutoFilter filter = filterOf(sheet(), *view);
        const FilterColumn *current = filter.column(column);
        if (current != nullptr && current->kind == FilterColumn::Kind::Custom) {
            both = current->customAnd;
            for (const FilterCustom &custom : current->custom) {
                const CustomRow row = customRowOf(custom);
                rows.append(QVariantMap{{QStringLiteral("choice"), int(row.choice)}, {QStringLiteral("operand"), row.operand}});
            }
        } else if (current != nullptr && current->kind == FilterColumn::Kind::Top10) {
            return {{QStringLiteral("top"), current->top},
                    {QStringLiteral("percent"), current->percent},
                    {QStringLiteral("count"), current->count},
                    {QStringLiteral("rows"), QVariantList()},
                    {QStringLiteral("and"), true},
                    {QStringLiteral("choices"), choices}};
        }
    }
    while (rows.size() < 2) {
        rows.append(QVariantMap{{QStringLiteral("choice"), int(CustomChoice::Equals)}, {QStringLiteral("operand"), QString()}});
    }
    return {{QStringLiteral("rows"), rows}, {QStringLiteral("and"), both}, {QStringLiteral("choices"), choices},
            {QStringLiteral("top"), true}, {QStringLiteral("percent"), false}, {QStringLiteral("count"), 10.0}};
}

namespace {

// The checked leaves as a Values criterion over the column's items; "no
// filter" (an invalid optional) when everything is checked.
std::optional<FilterColumn> valuesFromChoice(const FilterColumnInfo &info, const QVariantMap &choice)
{
    const QStringList checked = choice.value(QStringLiteral("checked")).toStringList();
    const bool blank = choice.value(QStringLiteral("blank")).toBool();
    const QSet<QString> picked(checked.cbegin(), checked.cend());
    QStringList values;
    QList<FilterDateItem> dates;
    bool all = true;
    if (!info.dateColumn) {
        for (const FilterItem &item : info.items) {
            if (picked.contains(item.text)) {
                values.append(item.text);
            } else {
                all = false;
            }
        }
    } else {
        // Compress: a year with every day checked is one item, a month with
        // every day checked is one item, otherwise the days.
        QMap<int, QMap<int, QList<QDate>>> present; // year → month → days present
        for (const FilterItem &item : info.items) {
            const QDate day = dateTimeFromSerial(std::get<double>(item.value)).date();
            QList<QDate> &list = present[day.year()][day.month()];
            if (!list.contains(day)) {
                list.append(day);
            }
        }
        const auto isChecked = [&picked](const QDate &day) { return picked.contains(dayKey(day)); };
        for (auto year = present.constBegin(); year != present.constEnd(); ++year) {
            bool yearAll = true;
            for (auto month = year.value().constBegin(); month != year.value().constEnd(); ++month) {
                for (const QDate &day : month.value()) {
                    yearAll = yearAll && isChecked(day);
                }
            }
            if (yearAll) {
                dates.append(dateItemOf(serialFromDate(QDate(year.key(), 1, 1)), FilterDateItem::Grouping::Year));
                continue;
            }
            all = false;
            for (auto month = year.value().constBegin(); month != year.value().constEnd(); ++month) {
                bool monthAll = true;
                for (const QDate &day : month.value()) {
                    monthAll = monthAll && isChecked(day);
                }
                if (monthAll) {
                    dates.append(dateItemOf(serialFromDate(QDate(year.key(), month.key(), 1)), FilterDateItem::Grouping::Month));
                    continue;
                }
                for (const QDate &day : month.value()) {
                    if (isChecked(day)) {
                        dates.append(dateItemOf(serialFromDate(day), FilterDateItem::Grouping::Day));
                    }
                }
            }
        }
    }
    if (all && (blank || info.blanks == 0)) {
        return std::nullopt;
    }
    return valuesFilter(values, blank, dates);
}

} // namespace

QString CalcHost::applyFilterChoice(int column, const QVariantMap &choice)
{
    const std::optional<FilterView> view = filterViewForColumn(column);
    if (!view.has_value()) {
        return tr("Turn on AutoFilter first.");
    }
    const QString type = choice.value(QStringLiteral("type")).toString();
    std::optional<FilterColumn> criterion;
    if (type == QLatin1String("values")) {
        const FilterColumnInfo info = filterColumnInfo(*m_document->workbook(), m_document->activeSheet(), *view, qint32(column));
        criterion = valuesFromChoice(info, choice);
    } else if (type == QLatin1String("custom")) {
        const QVariantList rows = choice.value(QStringLiteral("rows")).toList();
        QList<FilterCustom> conditions;
        for (const QVariant &row : rows) {
            const QVariantMap map = row.toMap();
            const QString operand = map.value(QStringLiteral("operand")).toString();
            const CustomChoice what = CustomChoice(qBound(0, map.value(QStringLiteral("choice")).toInt(), kCustomChoiceCount - 1));
            if (operand.isEmpty()) {
                continue; // an empty row asks nothing
            }
            const bool text = what >= CustomChoice::BeginsWith;
            conditions.append(customFromChoice(what, text ? operand : storedOperand(operand)));
        }
        if (conditions.isEmpty()) {
            return tr("Enter a value for the filter.");
        }
        criterion = customFilter(conditions.at(0), conditions.size() > 1 ? std::optional<FilterCustom>(conditions.at(1)) : std::nullopt,
                                 choice.value(QStringLiteral("and"), true).toBool());
    } else if (type == QLatin1String("between")) {
        const QString low = choice.value(QStringLiteral("low")).toString();
        const QString high = choice.value(QStringLiteral("high")).toString();
        if (low.isEmpty() || high.isEmpty()) {
            return tr("Enter both values.");
        }
        criterion = betweenFilter(storedOperand(low), storedOperand(high));
    } else if (type == QLatin1String("top10")) {
        const double count = choice.value(QStringLiteral("count"), 10.0).toDouble();
        if (!(count >= 1)) {
            return tr("Enter a number of 1 or more.");
        }
        criterion = top10Filter(choice.value(QStringLiteral("top"), true).toBool(), choice.value(QStringLiteral("percent")).toBool(), count);
    } else if (type == QLatin1String("dynamic")) {
        criterion = dynamicFilter(choice.value(QStringLiteral("name")).toString());
    } else if (type == QLatin1String("color")) {
        criterion = colorFilter(choice.value(QStringLiteral("cellColor"), true).toBool(),
                                colorFromText(choice.value(QStringLiteral("color")).toString()));
    } else if (type == QLatin1String("icon")) {
        criterion = iconFilter(choice.value(QStringLiteral("set")).toString(), choice.value(QStringLiteral("index")).toInt());
    } // "clear": no criterion
    AutoFilter filter = filterOf(sheet(), *view);
    const qint32 colId = qint32(column) - view->range.topLeft.col;
    filter.allowed.remove(qint32(column));
    if (criterion.has_value()) {
        FilterColumn next = *criterion;
        if (const auto old = filter.columns.constFind(colId); old != filter.columns.constEnd()) {
            next.showButton = old->showButton;
        }
        filter.columns.insert(colId, next);
    } else {
        filter.columns.remove(colId);
    }
    const FilterView target = *view;
    m_document->editWorkbook(tr("Filter"), [&filter, target, this](Workbook &book, qint32 *) {
        const qint32 sheetIndex = m_document->activeSheet();
        setFilterOf(book.sheetAt(sheetIndex), target, filter);
        applyFilters(book, sheetIndex);
        book.recalcAll(); // SUBTOTAL and AGGREGATE read visibility
        return QString();
    });
    refreshGrid();
    updateSelectionStatus();
    return {};
}

void CalcHost::applyFilterValues(int column, const QStringList &kept)
{
    // The checklist of M12, kept for its callers: the display texts to keep
    // ("" for blanks); everything kept is no filter.
    QStringList checked = kept;
    checked.removeAll(QString());
    applyFilterChoice(column, {{QStringLiteral("type"), QStringLiteral("values")},
                               {QStringLiteral("checked"), checked},
                               {QStringLiteral("blank"), kept.contains(QString())}});
}

void CalcHost::clearFilterColumn(int column)
{
    applyFilterChoice(column, {{QStringLiteral("type"), QStringLiteral("clear")}});
}

void CalcHost::sortFilterColumn(int column, const QVariantMap &how)
{
    const std::optional<FilterView> view = filterViewForColumn(column);
    if (!view.has_value() || m_document->refuseOnProtectedSheet(sheet().protection().sort, tr("sort"))) {
        return;
    }
    SortRequest request;
    request.range = view->range;
    request.hasHeader = true;
    SortLevel level;
    level.key = qint32(column);
    const QString by = how.value(QStringLiteral("by"), QStringLiteral("value")).toString();
    level.descending = how.value(QStringLiteral("descending")).toBool();
    if (by == QLatin1String("cellColor") || by == QLatin1String("fontColor")) {
        level.by = by == QLatin1String("cellColor") ? SortCondition::By::CellColor : SortCondition::By::FontColor;
        level.color = colorFromText(how.value(QStringLiteral("color")).toString());
    } else if (by == QLatin1String("icon")) {
        level.by = SortCondition::By::Icon;
        level.iconSet = how.value(QStringLiteral("set")).toString();
        level.iconId = how.value(QStringLiteral("index")).toInt();
    }
    request.levels.append(level);
    if (m_document->refuseOnProtectedSheet(sheet().protection().sort, tr("sort")) || m_document->refuseCellEdit(request.range)) {
        return;
    }
    m_document->editWorkbook(tr("Sort"), [&request, this](Workbook &book, qint32 *) {
        return sortWorkbookRange(book, m_document->activeSheet(), request).error;
    });
    refreshGrid();
}

void CalcHost::clearAllFilters()
{
    const QList<FilterView> views = filterViews(sheet());
    if ((views.isEmpty() && sheet().filteredOutRows().isEmpty())
        || m_document->refuseOnProtectedSheet(sheet().protection().autoFilter, tr("filter"))) {
        return;
    }
    m_document->editWorkbook(tr("Clear filter"), [&views, this](Workbook &book, qint32 *) {
        Sheet &s = book.sheetAt(m_document->activeSheet());
        for (const FilterView &view : views) {
            AutoFilter filter = filterOf(s, view);
            filter.columns.clear();
            filter.allowed.clear();
            filter.sortState.reset();
            setFilterOf(s, view, filter);
            showFilteredRows(s, view);
        }
        showAllFilteredRows(s); // an Advanced Filter's rows too
        book.recalcAll();
        return QString();
    });
    refreshGrid();
    updateSelectionStatus();
}

void CalcHost::reapplyFilters()
{
    const QList<FilterView> views = filterViews(sheet());
    if (views.isEmpty() || m_document->refuseOnProtectedSheet(sheet().protection().autoFilter, tr("filter"))) {
        return;
    }
    m_document->editWorkbook(tr("Reapply"), [&views, this](Workbook &book, qint32 *) {
        const qint32 sheetIndex = m_document->activeSheet();
        // Filter first, then sort the rows that show — Excel's order.
        applyFilters(book, sheetIndex);
        for (const FilterView &view : views) {
            const AutoFilter filter = filterOf(book.sheetAt(sheetIndex), view);
            if (filter.sortState.has_value()) {
                const QString error = sortWorkbookRange(book, sheetIndex, sortRequestOf(*filter.sortState)).error;
                if (!error.isEmpty()) {
                    return error;
                }
            }
        }
        book.recalcAll();
        return QString();
    });
    refreshGrid();
    updateSelectionStatus();
}

QString CalcHost::filterStatusText() const
{
    const Sheet &s = sheet();
    std::optional<FilterView> pick = filterViewContaining(s, cursor());
    if (!pick.has_value() || !hasCriteria(filterOf(s, *pick), pick->range)) {
        pick.reset();
        for (const FilterView &view : filterViews(s)) {
            if (hasCriteria(filterOf(s, view), view.range)) {
                pick = view;
                break;
            }
        }
    }
    if (!pick.has_value()) {
        return {};
    }
    const FilterCount count = filterCount(s, *pick);
    return count.filtering ? tr("%1 of %2 records found   ").arg(count.found).arg(count.total) : QString();
}

void CalcHost::filterBySelectedCell(int kind)
{
    const auto &protection = sheet().protection();
    if (protection.enabled && protection.autoFilter) {
        showStatusMessage(tr("Unprotect the sheet before filtering."), 8000);
        return;
    }
    const auto at = cursor();
    const qint32 sheetIndex = m_document->activeSheet();
    const Workbook &book = *m_document->workbook();
    auto view = filterViewContaining(sheet(), at);
    if (!view.has_value()) {
        if (protection.enabled) {
            showStatusMessage(tr("Unprotect the sheet before creating a filter."), 8000);
            return;
        }
        // A table owns its filter. Never create an overlapping worksheet filter.
        for (const TableSpec &table : sheet().tables()) {
            if (table.range.contains(at)) {
                showStatusMessage(tr("Turn on the table's filter buttons first."), 8000);
                return;
            }
        }
        if (sheet().autoFilter().active) {
            showStatusMessage(tr("Select a cell inside the filtered range."), 8000);
            return;
        }
        view = FilterView{false, -1, currentRegion(sheet(), at)};
    }
    if (!view->hasBody() || at.row <= view->range.topLeft.row) {
        showStatusMessage(tr("Select a data cell below the column headings."), 8000);
        return;
    }
    FilterColumn criterion;
    if (kind == 0) {
        const Value value = book.cellValue(sheetIndex, at.row, at.col);
        if (isNumber(value) && book.style(sheet().styleIdAt(at)) != nullptr
            && isDateFormatCode(book.style(sheet().styleIdAt(at))->numberFormat)) {
            criterion = valuesFilter({}, false, {dateItemOf(std::get<double>(value), FilterDateItem::Grouping::Day)});
        } else {
            const QString text = CalcEng::cellDisplayText(book, sheetIndex, at);
            criterion = valuesFilter(text.isEmpty() ? QStringList{} : QStringList{text}, text.isEmpty());
        }
    } else if (kind == 1 || kind == 2) {
        criterion = colorFilter(kind == 1, kind == 1 ? cellFillColor(book, sheetIndex, at) : cellFontColor(book, sheetIndex, at));
    } else {
        const auto icon = cellIcon(book, sheetIndex, at);
        // ECMA-376 CT_IconFilter: absence of iconId means no icon. The model
        // uses -1; calc_io omits that attribute rather than emitting NoIcons.
        criterion = iconFilter(icon.has_value() ? icon->set : QStringLiteral("3Arrows"), icon.has_value() ? icon->index : -1);
    }
    AutoFilter filter = filterOf(sheet(), *view);
    filter.range = view->range;
    filter.active = true;
    const qint32 id = at.col - view->range.topLeft.col;
    if (const auto old = filter.columns.constFind(id); old != filter.columns.cend()) {
        criterion.showButton = old->showButton;
    }
    filter.allowed.remove(at.col);
    filter.columns.insert(id, criterion);
    const FilterView target = *view;
    m_document->editWorkbook(tr("Filter by Selected Cell"), [filter, target, sheetIndex](Workbook &updated, qint32 *) {
        if (target.table) {
            setFilterOf(updated.sheetAt(sheetIndex), target, filter);
        } else {
            updated.sheetAt(sheetIndex).setAutoFilter(filter);
        }
        applyFilters(updated, sheetIndex);
        updated.recalcAll();
        return QString();
    });
    refreshGrid();
    updateSelectionStatus();
}

void CalcHost::syncFilterActions()
{
    const bool any = !filterViews(sheet()).isEmpty();
    const auto view = filterViewContaining(sheet(), cursor());
    const bool data = !sheet().isChartSheet() && (!view.has_value() || cursor().row > view->range.topLeft.row);
    for (const char *id : {ActionId::kCalcFilterSelectedValue, ActionId::kCalcFilterSelectedFill,
                           ActionId::kCalcFilterSelectedFont, ActionId::kCalcFilterSelectedIcon}) {
        actions()->setEnabled(QString::fromLatin1(id), data);
    }
    actions()->setEnabled(QString::fromLatin1(ActionId::kCalcFilterClear), any || !sheet().filteredOutRows().isEmpty());
    actions()->setEnabled(QString::fromLatin1(ActionId::kCalcFilterReapply), any);
}

} // namespace QindaOffice::Apps::QindaCalc
