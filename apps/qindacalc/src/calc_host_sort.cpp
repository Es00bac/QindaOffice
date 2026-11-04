// SPDX-License-Identifier: GPL-3.0-or-later
// CalcHost's Data ▸ Sort (M108, D-125): the state the Sort dialog opens on,
// the choices each level's key offers, and the answer applied as one undo
// step. The sorting itself is calc_engine's (sort_range.h).

#include "calc_custom_lists.h"
#include "calc_host.h"

#include "calc_data_support.h"
#include "standard_actions.h"

#include "data_tools.h"
#include "filter_apply.h"
#include "sheet.h"
#include "sort_range.h"

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;
using namespace DataSupport;
using Quick::ActionEntry;
namespace ActionId = Quick::ActionId;

namespace {

QString byName(SortCondition::By by)
{
    switch (by) {
    case SortCondition::By::Value: return QStringLiteral("value");
    case SortCondition::By::CellColor: return QStringLiteral("cellColor");
    case SortCondition::By::FontColor: return QStringLiteral("fontColor");
    case SortCondition::By::Icon: return QStringLiteral("icon");
    }
    return QStringLiteral("value");
}

SortCondition::By byOf(const QString &name)
{
    if (name == QLatin1String("cellColor")) return SortCondition::By::CellColor;
    if (name == QLatin1String("fontColor")) return SortCondition::By::FontColor;
    if (name == QLatin1String("icon")) return SortCondition::By::Icon;
    return SortCondition::By::Value;
}

QVariantMap levelMap(const SortLevel &level)
{
    return {{QStringLiteral("key"), level.key},
            {QStringLiteral("by"), byName(level.by)},
            {QStringLiteral("descending"), level.descending},
            {QStringLiteral("customList"), level.customList},
            {QStringLiteral("color"), level.color ? colorText(*level.color) : QString()},
            {QStringLiteral("iconSet"), level.iconSet},
            {QStringLiteral("iconId"), level.iconId}};
}

SortLevel levelOf(const QVariantMap &map)
{
    SortLevel level;
    level.key = map.value(QStringLiteral("key")).toInt();
    level.by = byOf(map.value(QStringLiteral("by")).toString());
    level.descending = map.value(QStringLiteral("descending")).toBool();
    level.customList = map.value(QStringLiteral("customList")).toStringList();
    level.color = colorFromText(map.value(QStringLiteral("color")).toString());
    level.iconSet = map.value(QStringLiteral("iconSet")).toString();
    level.iconId = map.value(QStringLiteral("iconId")).toInt();
    return level;
}

// The dialog's range, header flag and options as a request without levels.
std::optional<SortRequest> headOf(const QVariantMap &state)
{
    SortRequest request;
    const std::optional<CellRange> range = parseRange(state.value(QStringLiteral("range")).toString());
    if (!range.has_value()) {
        return std::nullopt;
    }
    request.range = *range;
    request.hasHeader = state.value(QStringLiteral("hasHeader")).toBool();
    request.leftToRight = state.value(QStringLiteral("leftToRight")).toBool();
    request.caseSensitive = state.value(QStringLiteral("caseSensitive")).toBool();
    return request;
}

} // namespace

void CalcHost::createSortActions()
{
    Quick::ActionModel *model = actions();
    connect(model->add(QString::fromLatin1(ActionId::kCalcSortCustom), tr("Custom &Sort…"), {}, QStringLiteral("arrow-up-down")),
            &ActionEntry::triggered, this, [this] {
                if (!m_syncing) {
                    emit sortDialogRequested();
                }
            });
}

QVariantMap CalcHost::sortDialogState() const
{
    const Workbook &book = *m_document->workbook();
    const qint32 sheetIndex = m_document->activeSheet();
    const CellAddr at = cursor();
    CellRange range = selection();
    if (range.cellCount() <= 1) {
        range = sortRangeAround(book, sheetIndex, at);
    }
    const std::optional<FilterView> view = filterViewContaining(sheet(), at);
    SortRequest request;
    request.range = range;
    request.hasHeader = view.has_value() && view->range == range ? true : looksLikeHeaderRow(book, sheetIndex, range);
    // The last sort of this list, when it is still its sort (Excel reopens on it).
    if (view.has_value() && view->range == range) {
        const AutoFilter filter = filterOf(sheet(), *view);
        if (filter.sortState.has_value() && !filter.sortState->columnSort) {
            const SortRequest last = sortRequestOf(*filter.sortState);
            request.levels = last.levels;
            request.caseSensitive = last.caseSensitive;
        }
    }
    if (request.levels.isEmpty()) {
        SortLevel level;
        level.key = qBound(range.topLeft.col, at.col, range.bottomRight.col);
        request.levels.append(level);
    }
    QVariantList levels;
    for (const SortLevel &level : std::as_const(request.levels)) {
        levels.append(levelMap(level));
    }
    // The Order box's Custom List…: Excel's built-in lists, then the owner's
    // own (M106's store, the same lists AutoFill continues; D-123, D-125).
    QVariantList lists;
    for (const QStringList &list : CalcCustomLists::instance().lists().all()) {
        lists.append(list);
    }
    QVariantMap state{{QStringLiteral("range"), rangeText(range)},
                      {QStringLiteral("hasHeader"), request.hasHeader},
                      {QStringLiteral("leftToRight"), false},
                      {QStringLiteral("caseSensitive"), request.caseSensitive},
                      {QStringLiteral("levels"), levels},
                      {QStringLiteral("lists"), lists},
                      {QStringLiteral("maxLevels"), kMaxSortLevels}};
    state.insert(QStringLiteral("columns"), sortColumns(state));
    return state;
}

QVariantList CalcHost::sortColumns(const QVariantMap &state) const
{
    const std::optional<SortRequest> head = headOf(state);
    QVariantList columns;
    if (!head.has_value()) {
        return columns;
    }
    const Workbook &book = *m_document->workbook();
    const qint32 sheetIndex = m_document->activeSheet();
    const CellRange &range = head->range;
    if (!head->leftToRight) {
        for (qint32 c = range.topLeft.col; c <= range.bottomRight.col; ++c) {
            const QString title = head->hasHeader ? toText(book.cellValue(sheetIndex, range.topLeft.row, c)) : QString();
            columns.append(QVariantMap{{QStringLiteral("index"), c},
                                       {QStringLiteral("name"), title.isEmpty() ? tr("Column %1").arg(colName(c)) : title}});
        }
    } else {
        for (qint32 r = range.topLeft.row; r <= range.bottomRight.row; ++r) {
            const QString title = head->hasHeader ? toText(book.cellValue(sheetIndex, r, range.topLeft.col)) : QString();
            columns.append(QVariantMap{{QStringLiteral("index"), r},
                                       {QStringLiteral("name"), title.isEmpty() ? tr("Row %1").arg(r + 1) : title}});
        }
    }
    return columns;
}

QVariantMap CalcHost::sortKeyChoices(const QVariantMap &state, int key) const
{
    const std::optional<SortRequest> head = headOf(state);
    if (!head.has_value()) {
        return {};
    }
    const SortKeyInfo info = sortKeyInfo(*m_document->workbook(), m_document->activeSheet(), *head, qint32(key));
    const auto colors = [](const QList<Rgb> &list) {
        QStringList out;
        for (const Rgb &color : list) {
            out.append(colorText(color));
        }
        return out;
    };
    QVariantList icons;
    for (const IconPaint &icon : info.icons) {
        icons.append(QVariantMap{{QStringLiteral("set"), icon.set}, {QStringLiteral("index"), icon.index}});
    }
    return {{QStringLiteral("kind"), info.dates && !info.text && !info.numbers ? QStringLiteral("date")
                                    : info.numbers && !info.text                ? QStringLiteral("number")
                                    : info.dates && !info.text                  ? QStringLiteral("date")
                                                                                : QStringLiteral("text")},
            {QStringLiteral("fillColors"), colors(info.fillColors)},
            {QStringLiteral("noFill"), info.noFill},
            {QStringLiteral("fontColors"), colors(info.fontColors)},
            {QStringLiteral("noFontColor"), info.noFontColor},
            {QStringLiteral("icons"), icons},
            {QStringLiteral("noIcon"), info.noIcon}};
}

QString CalcHost::applySort(const QVariantMap &state)
{
    std::optional<SortRequest> head = headOf(state);
    if (!head.has_value()) {
        return tr("Select a range of cells to sort.");
    }
    for (const QVariant &level : state.value(QStringLiteral("levels")).toList()) {
        head->levels.append(levelOf(level.toMap()));
    }
    // The document's own refusals (a protected sheet, locked cells, a chart
    // sheet) are reported by the window; the data's are shown in the dialog.
    if (m_document->refuseOnProtectedSheet(sheet().protection().sort, tr("sort")) || m_document->refuseCellEdit(head->range, false)) {
        return {};
    }
    QString error;
    const SortRequest request = *head;
    m_document->editWorkbook(
        tr("Sort"),
        [&request, this](Workbook &book, qint32 *) { return sortWorkbookRange(book, m_document->activeSheet(), request).error; },
        false, &error);
    refreshGrid();
    return error;
}

} // namespace QindaOffice::Apps::QindaCalc
