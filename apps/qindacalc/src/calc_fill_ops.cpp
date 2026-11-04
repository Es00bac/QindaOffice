// SPDX-License-Identifier: GPL-3.0-or-later
// Prepare every grouped fill before authorization and one committed batch.
#include "spreadsheet_document.h"
#include "calc_fill_prepare.h"
#include "calc_paste_plan.h"
#include "calc_clip_block.h"
namespace QindaOffice::Apps::QindaCalc {
using namespace CalcEng;
namespace {
void appendFill(WorkbookEditPlan &plan, qint32 index, const PreparedFill &fill, const QString &documentId)
{
    for (const auto &paste : fill.pastes) appendPastePlan(plan,index,paste.target,paste.clip,paste.options,documentId);
    for (const auto &area : fill.contentChecks)
        plan.checks.append([index,area](const Workbook &book) { return cellWriteRefusal(book,index,area); });
    for (const auto &line : fill.values) {
        if (line.values.isEmpty()) continue;
        plan.access.append({index,line.range()});
        plan.writes.append([index,line](Workbook &book) {
            for (qsizetype i=0;i<line.values.size();++i) {
                const CellAddr at{line.origin.row+line.rowStep*qint32(i),line.origin.col+line.columnStep*qint32(i)};
                book.setCellValue(index,at,line.values.at(i));
                if (line.style) book.sheetAt(index).setStyleIdAt(at,*line.style);
            }
            return true;
        });
    }
}
}
FillOutcome SpreadsheetDocument::autoFill(const FillRequest &request)
{
    WorkbookEditPlan plan; FillOutcome outcome;
    for (const auto index : editingSheets()) {
        const auto prepared = prepareAutoFill(m_workbook,index,request,clipDocumentId(this),&outcome.refusal);
        if (!prepared) { outcome.ok=false; emit editRefused(outcome.refusal); return outcome; }
        if (index==m_activeSheet) outcome = prepared->outcome;
        appendFill(plan,index,*prepared,clipDocumentId(this));
    }
    outcome.ok = commitEditPlan(plan,tr("Fill"),&outcome.refusal);
    return outcome;
}
FillOutcome SpreadsheetDocument::fillDirection(const CellRange &range, FillDirection direction)
{
    FillOutcome out;
    if (!range.isValid()) {
        return out;
    }
    const qint32 rows = range.bottomRight.row - range.topLeft.row + 1;
    const qint32 cols = range.bottomRight.col - range.topLeft.col + 1;
    FillRequest request;
    request.kind = FillKind::Copy;
    request.extended = range;
    switch (direction) {
    case FillDirection::Down:
        if (rows == 1 && range.topLeft.row == 0) {
            out.refusal = tr("There is no cell above to fill from.");
            return out;
        }
        request.source = rows == 1 ? CellRange{{range.topLeft.row - 1, range.topLeft.col}, {range.topLeft.row - 1, range.bottomRight.col}}
                                   : CellRange{range.topLeft, {range.topLeft.row, range.bottomRight.col}};
        request.extended.topLeft = request.source.topLeft;
        break;
    case FillDirection::Up:
        if (rows == 1 && range.bottomRight.row + 1 >= Sheet::kMaxRows) {
            return out;
        }
        request.source = rows == 1 ? CellRange{{range.bottomRight.row + 1, range.topLeft.col}, {range.bottomRight.row + 1, range.bottomRight.col}}
                                   : CellRange{{range.bottomRight.row, range.topLeft.col}, range.bottomRight};
        request.extended.bottomRight = request.source.bottomRight;
        break;
    case FillDirection::Right:
        if (cols == 1 && range.topLeft.col == 0) {
            out.refusal = tr("There is no cell to the left to fill from.");
            return out;
        }
        request.source = cols == 1 ? CellRange{{range.topLeft.row, range.topLeft.col - 1}, {range.bottomRight.row, range.topLeft.col - 1}}
                                   : CellRange{range.topLeft, {range.bottomRight.row, range.topLeft.col}};
        request.extended.topLeft = request.source.topLeft;
        break;
    case FillDirection::Left:
        if (cols == 1 && range.bottomRight.col + 1 >= Sheet::kMaxCols) {
            return out;
        }
        request.source = cols == 1 ? CellRange{{range.topLeft.row, range.bottomRight.col + 1}, {range.bottomRight.row, range.bottomRight.col + 1}}
                                   : CellRange{{range.topLeft.row, range.bottomRight.col}, range.bottomRight};
        request.extended.bottomRight = request.source.bottomRight;
        break;
    }
    return autoFill(request);
}

FillOutcome SpreadsheetDocument::fillSeries(const CellRange &selection, const SeriesSpec &spec, bool byRows)
{
    WorkbookEditPlan plan; FillOutcome outcome;
    for (const auto index : editingSheets()) {
        const auto prepared = prepareSeriesFill(m_workbook,index,selection,spec,byRows,&outcome.refusal);
        if (!prepared) { outcome.ok=false; emit editRefused(outcome.refusal); return outcome; }
        if (index==m_activeSheet) outcome = prepared->outcome;
        appendFill(plan,index,*prepared,clipDocumentId(this));
    }
    outcome.ok = commitEditPlan(plan,tr("Fill series"),&outcome.refusal);
    return outcome;
}
bool SpreadsheetDocument::justifyCells(const CellRange &range)
{
    WorkbookEditPlan plan;
    for (const auto index : editingSheets()) {
        QString error; const auto prepared = prepareJustify(m_workbook,index,range,&error);
        if (!prepared) { emit editRefused(error); return false; }
        appendFill(plan,index,*prepared,clipDocumentId(this));
    }
    return commitEditPlan(plan,tr("Justify"));
}
} // namespace QindaOffice::Apps::QindaCalc
