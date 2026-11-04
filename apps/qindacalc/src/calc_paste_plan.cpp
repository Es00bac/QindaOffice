// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_paste_plan.h"
#include <QObject>
namespace QindaOffice::Apps::QindaCalc
{
using namespace QindaOffice::Calc;
using namespace QindaOffice::CalcTransfer;
void appendPastePlan(WorkbookEditPlan &plan, qint32 index, const CellRange &target, const ClipBlock &clip,
                     const PasteOptions &options, const QString &documentId)
{
    auto prepared = std::make_shared<std::optional<PreparedPaste>>();
    const bool bounded = !clip.isEmpty() && clip.rows <= Sheet::kMaxRows && clip.cols <= Sheet::kMaxCols &&
                         target.isValid() && target.bottomRight.row < Sheet::kMaxRows &&
                         target.bottomRight.col < Sheet::kMaxCols;
    const auto area = bounded ? pasteArea(clip, target, options) : CellRange{};
    const bool cellAccess = options.what != PasteWhat::Formats && options.what != PasteWhat::ColumnWidths;
    if (cellAccess)
        plan.access.append({index, area});
    plan.checks.append([=](const Workbook &book) {
        QString error;
        *prepared = preparePaste(book, index, target, clip, options, documentId, false, &error);
        if (!*prepared)
            return error;
        const auto &p = book.sheetAt(index).protection();
        const auto parts = partsOf(options);
        if (parts.columnWidths)
            error = protectedActionRefusal(book, index, p.formatColumns, QObject::tr("paste column widths"));
        if (error.isEmpty() && options.what == PasteWhat::Formats)
            error = protectedActionRefusal(book, index, p.formatCells, QObject::tr("paste cell formats"));
        if (error.isEmpty() && options.what == PasteWhat::Validation)
            error = protectedActionRefusal(book, index, true, QObject::tr("change data validation"));
        if (error.isEmpty() && cellAccess)
            error = cellWriteRefusal(book, index, area);
        return error;
    });
    plan.writes.append([prepared](Workbook &book) {
        Q_ASSERT(prepared->has_value());
        applyPreparedPaste(book, **prepared);
        return true;
    });
}
} // namespace QindaOffice::Apps::QindaCalc
