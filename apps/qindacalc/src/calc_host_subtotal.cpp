// SPDX-License-Identifier: GPL-3.0-or-later
// CalcHost's Data ▸ Subtotal, Auto Outline, Clear Outline and Outline
// Settings (M108, D-125): the Subtotal dialog's state and answer, one undo
// step each. The work is calc_engine's (subtotal.h).

#include "calc_host.h"

#include "calc_data_support.h"
#include "standard_actions.h"

#include "data_tools.h"
#include "filter_apply.h"
#include "sheet.h"
#include "sort_range.h"
#include "subtotal.h"

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;
using namespace DataSupport;
using Quick::ActionEntry;
namespace ActionId = Quick::ActionId;

void CalcHost::createSubtotalActions()
{
    Quick::ActionModel *model = actions();
    connect(model->add(QString::fromLatin1(ActionId::kCalcSubtotal), tr("Su&btotal…"), {}, QStringLiteral("sigma")),
            &ActionEntry::triggered, this, [this] {
                if (!m_syncing) {
                    emit subtotalRequested();
                }
            });
    connect(model->add(QString::fromLatin1(ActionId::kCalcAutoOutline), tr("&Auto Outline"), {}, QStringLiteral("list-tree")),
            &ActionEntry::triggered, this, [this] {
                if (m_syncing || m_document->refuseOnProtectedSheet(sheet().protection().formatRows, tr("outline"))) {
                    return;
                }
                const std::optional<CellRange> area = selection().cellCount() > 1 ? std::optional<CellRange>(selection()) : std::nullopt;
                int made = 0;
                m_document->editWorkbook(tr("Auto Outline"), [&made, area, this](Workbook &book, qint32 *) {
                    made = autoOutline(book, m_document->activeSheet(), area);
                    return QString();
                });
                refreshGrid();
                showStatusMessage(made > 0 ? tr("Auto Outline made %n group(s).", nullptr, made)
                                           : tr("Auto Outline found no formulas that summarize rows or columns."),
                                  7000);
            });
    connect(model->add(QString::fromLatin1(ActionId::kCalcClearOutline), tr("C&lear Outline"), {}, QStringLiteral("list-minus")),
            &ActionEntry::triggered, this, [this] {
                if (m_syncing || m_document->refuseOnProtectedSheet(sheet().protection().formatRows, tr("outline"))) {
                    return;
                }
                const std::optional<CellRange> area = selection().cellCount() > 1 ? std::optional<CellRange>(selection()) : std::nullopt;
                m_document->editWorkbook(tr("Clear Outline"), [area, this](Workbook &book, qint32 *) {
                    clearOutline(book.sheetAt(m_document->activeSheet()), area);
                    book.recalcAll();
                    return QString();
                });
                refreshGrid();
            });
    connect(model->add(QString::fromLatin1(ActionId::kCalcOutlineSettings), tr("Outline &Settings…"), {}, QStringLiteral("settings-2")),
            &ActionEntry::triggered, this, [this] {
                if (!m_syncing) {
                    emit outlineSettingsRequested();
                }
            });
}

QVariantMap CalcHost::subtotalState() const
{
    const Workbook &book = *m_document->workbook();
    const qint32 sheetIndex = m_document->activeSheet();
    CellRange list = selection();
    if (list.cellCount() <= 1) {
        list = sortRangeAround(book, sheetIndex, cursor());
    }
    QVariantList columns;
    QVariantList numeric;
    qint32 lastNumeric = list.bottomRight.col;
    for (qint32 c = list.topLeft.col; c <= list.bottomRight.col; ++c) {
        const QString title = toText(book.cellValue(sheetIndex, list.topLeft.row, c));
        columns.append(QVariantMap{{QStringLiteral("index"), c}, {QStringLiteral("name"), title.isEmpty() ? tr("Column %1").arg(colName(c)) : title}});
        if (list.bottomRight.row > list.topLeft.row && isNumber(book.cellValue(sheetIndex, list.topLeft.row + 1, c))) {
            numeric.append(c);
            lastNumeric = c;
        }
    }
    QStringList functions;
    for (const char *name : {"Sum", "Count", "Average", "Max", "Min", "Product", "Count Numbers", "StdDev", "StdDevp", "Var", "Varp"}) {
        functions.append(tr(name));
    }
    return {{QStringLiteral("list"), rangeText(list)},
            {QStringLiteral("columns"), columns},
            {QStringLiteral("functions"), functions},
            {QStringLiteral("groupColumn"), list.topLeft.col},
            {QStringLiteral("numeric"), numeric},
            {QStringLiteral("suggested"), lastNumeric},
            {QStringLiteral("hasSubtotals"), [&] {
                 for (qint32 r = list.topLeft.row + 1; r <= list.bottomRight.row; ++r) {
                     for (qint32 c = list.topLeft.col; c <= list.bottomRight.col; ++c) {
                         const Cell *cell = sheet().cellAt({r, c});
                         if (cell != nullptr && cell->formula.startsWith(QLatin1String("SUBTOTAL("))) {
                             return true;
                         }
                     }
                 }
                 return false;
             }()}};
}

QString CalcHost::applySubtotal(const QVariantMap &options)
{
    QString sheetName;
    const std::optional<CellRange> list = parseRange(options.value(QStringLiteral("list")).toString(), &sheetName);
    if (!list.has_value() || (!sheetName.isEmpty() && sheetName.compare(sheet().name(), Qt::CaseInsensitive) != 0)) {
        return tr("The list range is not valid.");
    }
    SubtotalRequest request;
    request.list = *list;
    request.groupColumn = qint32(options.value(QStringLiteral("groupColumn")).toInt());
    request.function = SubtotalFunction(qBound(0, options.value(QStringLiteral("function")).toInt(), kSubtotalFunctionCount - 1));
    for (const QVariant &column : options.value(QStringLiteral("columns")).toList()) {
        request.columns.append(qint32(column.toInt()));
    }
    request.replace = options.value(QStringLiteral("replace"), true).toBool();
    request.pageBreaks = options.value(QStringLiteral("pageBreaks")).toBool();
    request.summaryBelow = options.value(QStringLiteral("summaryBelow"), true).toBool();
    if (m_document->refuseCellEdit(request.list) || m_document->refuseOnProtectedSheet(sheet().protection().insertRows, tr("insert rows"))) {
        return {};
    }
    QString error;
    m_document->editWorkbook(
        tr("Subtotal"),
        [&request, this](Workbook &book, qint32 *) { return subtotal(book, m_document->activeSheet(), request).error; }, false, &error);
    refreshGrid();
    return error;
}

QString CalcHost::removeAllSubtotals()
{
    const QVariantMap state = subtotalState();
    const std::optional<CellRange> list = parseRange(state.value(QStringLiteral("list")).toString());
    if (!list.has_value() || m_document->refuseCellEdit(*list)) {
        return {};
    }
    QString error;
    const CellRange range = *list;
    m_document->editWorkbook(
        tr("Remove All Subtotals"),
        [&range, this](Workbook &book, qint32 *) {
            static_cast<void>(removeSubtotals(book, m_document->activeSheet(), range));
            book.recalcAll();
            return QString();
        },
        false, &error);
    refreshGrid();
    return error;
}

QVariantMap CalcHost::outlineSettingsState() const
{
    return {{QStringLiteral("summaryBelow"), sheet().outline().summaryBelow}, {QStringLiteral("summaryRight"), sheet().outline().summaryRight}};
}

void CalcHost::applyOutlineSettings(const QVariantMap &settings)
{
    const bool below = settings.value(QStringLiteral("summaryBelow"), true).toBool();
    const bool right = settings.value(QStringLiteral("summaryRight"), true).toBool();
    if (below == sheet().outline().summaryBelow && right == sheet().outline().summaryRight) {
        return;
    }
    m_document->editWorkbook(tr("Outline Settings"), [below, right, this](Workbook &book, qint32 *) {
        SheetOutline outline = book.sheetAt(m_document->activeSheet()).outline();
        outline.summaryBelow = below;
        outline.summaryRight = right;
        book.sheetAt(m_document->activeSheet()).setOutline(outline);
        return QString();
    });
    refreshGrid();
}

} // namespace QindaOffice::Apps::QindaCalc
