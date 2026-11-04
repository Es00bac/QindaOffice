// SPDX-License-Identifier: GPL-3.0-or-later
// CalcHost's Data ▸ Advanced Filter (M108, D-125): the dialog's state (the
// list around the cursor, a criteria range and a place to copy to, typed as
// references) and its answer applied as one undo step. The filtering is
// calc_engine's (advanced_filter.h).

#include "calc_host.h"

#include "calc_data_support.h"
#include "standard_actions.h"

#include "advanced_filter.h"
#include "data_tools.h"
#include "filter_apply.h"
#include "sheet.h"
#include "sort_range.h"

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;
using namespace DataSupport;
using Quick::ActionEntry;
namespace ActionId = Quick::ActionId;

void CalcHost::createAdvancedFilterActions()
{
    connect(actions()->add(QString::fromLatin1(ActionId::kCalcAdvancedFilter), tr("Ad&vanced…"), {}, QStringLiteral("sliders-horizontal")),
            &ActionEntry::triggered, this, [this] {
                if (!m_syncing) {
                    emit advancedFilterRequested();
                }
            });
}

QVariantMap CalcHost::advancedFilterState() const
{
    const Workbook &book = *m_document->workbook();
    CellRange list = selection();
    if (list.cellCount() <= 1) {
        list = sortRangeAround(book, m_document->activeSheet(), cursor());
    }
    return {{QStringLiteral("list"), rangeText(list)},
            {QStringLiteral("criteria"), QString()},
            {QStringLiteral("copyTo"), QString()},
            {QStringLiteral("copy"), false},
            {QStringLiteral("unique"), false}};
}

QString CalcHost::applyAdvancedFilter(const QVariantMap &options)
{
    QString sheetName;
    const std::optional<CellRange> list = parseRange(options.value(QStringLiteral("list")).toString(), &sheetName);
    if (!list.has_value() || (!sheetName.isEmpty() && sheetName.compare(sheet().name(), Qt::CaseInsensitive) != 0)) {
        return tr("The list range is not valid. Give a range on this sheet, such as $A$1:$D$20.");
    }
    AdvancedFilterRequest request;
    request.list = *list;
    request.uniqueOnly = options.value(QStringLiteral("unique")).toBool();
    request.copy = options.value(QStringLiteral("copy")).toBool();
    const QString criteriaText = options.value(QStringLiteral("criteria")).toString().trimmed();
    if (!criteriaText.isEmpty()) {
        const std::optional<CellRange> criteria = parseRange(criteriaText, &sheetName);
        if (!criteria.has_value() || (!sheetName.isEmpty() && sheetName.compare(sheet().name(), Qt::CaseInsensitive) != 0)) {
            return tr("The criteria range is not valid.");
        }
        request.criteria = *criteria;
    }
    if (request.copy) {
        const std::optional<CellRange> copyTo = parseRange(options.value(QStringLiteral("copyTo")).toString(), &sheetName);
        if (!copyTo.has_value() || (!sheetName.isEmpty() && sheetName.compare(sheet().name(), Qt::CaseInsensitive) != 0)) {
            return tr("Excel can copy filtered data only to this sheet. Give the first cell to copy to.");
        }
        request.copyTo = *copyTo;
    }
    if (m_document->refuseOnProtectedSheet(sheet().protection().autoFilter, tr("filter"))
        || (request.copy && m_document->refuseCellEdit(request.copyTo))) {
        return {};
    }
    QString error;
    AdvancedFilterResult result;
    m_document->editWorkbook(
        tr("Advanced Filter"),
        [&request, &result, this](Workbook &book, qint32 *) {
            result = advancedFilter(book, m_document->activeSheet(), request);
            if (result.error.isEmpty()) {
                book.recalcAll(); // SUBTOTAL and AGGREGATE read visibility
            }
            return result.error;
        },
        false, &error);
    refreshGrid();
    if (error.isEmpty()) {
        showStatusMessage(tr("%1 of %2 records found").arg(result.matched).arg(request.list.bottomRight.row - request.list.topLeft.row), 8000);
        updateSelectionStatus();
    }
    return error;
}

} // namespace QindaOffice::Apps::QindaCalc
