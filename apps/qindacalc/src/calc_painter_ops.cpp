// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_edit_plan.h"
#include "spreadsheet_document.h"
namespace QindaOffice::Apps::QindaCalc
{
using namespace CalcEng;
using namespace QindaOffice::CalcTransfer;
bool SpreadsheetDocument::paintFormats(const FormatBrush &brush, const QList<CellRange> &areas, LineKind kind,
                                       QString *error)
{
    WorkbookEditPlan plan;
    const auto targets = editingSheets();
    // Check all action permissions before preparing any target's sparse maps.
    for (const auto index : targets)
        plan.checks.append(
            [index, kind, sourceKind = brush.kind](const Workbook &book)
            {
                const auto &p = book.sheetAt(index).protection();
                auto why = protectedActionRefusal(book, index, p.formatCells, QObject::tr("paint cell formatting"));
                if (why.isEmpty() && kind == sourceKind && kind == LineKind::Rows)
                    why = protectedActionRefusal(book, index, p.formatRows, QObject::tr("paint row heights"));
                if (why.isEmpty() && kind == sourceKind && kind == LineKind::Columns)
                    why = protectedActionRefusal(book, index, p.formatColumns, QObject::tr("paint column widths"));
                return why;
            });
    for (const auto index : targets)
    {
        auto prepared = std::make_shared<std::optional<PreparedFormatPaint>>();
        plan.checks.append(
            [index, brush, areas, kind, prepared](const Workbook &book)
            {
                QString why;
                *prepared = prepareFormatPaint(book, index, brush, areas, kind, &why);
                return why;
            });
        plan.writes.append(
            [prepared](Workbook &book)
            {
                Q_ASSERT(prepared->has_value());
                applyFormatPaint(book, **prepared);
                return true;
            });
    }
    return commitEditPlan(plan, tr("Format Painter"), error);
}
} // namespace QindaOffice::Apps::QindaCalc
