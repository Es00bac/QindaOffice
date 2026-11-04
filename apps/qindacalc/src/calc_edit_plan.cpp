// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_edit_plan.h"
#include "calc_edit_access.h"
#include "calc_undo.h"
#include "range_math.h"
#include "spreadsheet_document.h"
#include <QCoreApplication>
#include <algorithm>
namespace QindaOffice::Apps::QindaCalc
{
using namespace QindaOffice::Calc;
namespace
{
QString message(const char *text) { return QCoreApplication::translate("SpreadsheetDocument", text); }
} // namespace
QString protectedActionRefusal(const Workbook &book, qint32 index, bool locked, const QString &action)
{
    const auto &sheet = book.sheetAt(index);
    return locked && sheet.protection().isProtected()
               ? message(
                     "“%1” is protected: you cannot %2 there. Unprotect the sheet (Review ▸ Unprotect Sheet) first.")
                     .arg(sheet.name(), action)
               : QString();
}
QString cellWriteRefusal(const Workbook &book, qint32 index, const CellRange &area, const QList<CellRange> &clearing)
{
    if (index < 0 || index >= book.sheetCount() || !area.isValid() || area.bottomRight.row >= Sheet::kMaxRows ||
        area.bottomRight.col >= Sheet::kMaxCols)
        return message("The edit is outside the worksheet.");
    const auto &sheet = book.sheetAt(index);
    const auto cleared = [&clearing](const CellRange &block) {
        return std::any_of(clearing.cbegin(), clearing.cend(),
                           [&block](const auto &part) { return rangeContains(part, block); });
    };
    if (sheet.isChartSheet())
        return message("“%1” is a chart sheet: it holds a chart and no cells.").arg(sheet.name());
    for (const auto &pivot : sheet.pivots())
        if (rangesOverlap(pivot.extent, area) && !cleared(pivot.extent))
            return message(
                "You can't change this part of a PivotTable. Change its source data or use the PivotTable tools.");
    for (const auto &table : sheet.dataTables())
        if (rangesOverlap(table.ref, area) && !rangeContains(area, table.ref) && !cleared(table.ref))
            return message("Cannot change part of a data table.");
    for (const auto &cell : sheet.cells())
        if (cell.isArrayAnchor() && cell.arrayRange.cellCount() > 1 && rangesOverlap(cell.arrayRange, area) &&
            !rangeContains(area, cell.arrayRange) && !cleared(cell.arrayRange))
            return message("You can't change part of an array. Select the whole array formula to change or delete it, "
                           "or edit it and press Ctrl+Shift+Enter.");
    return {};
}
QString formatExpansionRefusal(const Workbook &book, qint32 index, const QList<CellRange> &areas)
{
    const CellRange whole{{0, 0}, {Sheet::kMaxRows - 1, Sheet::kMaxCols - 1}};
    if (areas.contains(whole))
        return {};
    qint64 rows = book.sheetAt(index).rowStyleIds().size(), columns = book.sheetAt(index).columnStyleIds().size();
    for (const auto &area : areas) {
        if (area.topLeft.col == 0 && area.bottomRight.col == Sheet::kMaxCols - 1)
            rows += area.bottomRight.row - area.topLeft.row + 1;
        if (area.topLeft.row == 0 && area.bottomRight.row == Sheet::kMaxRows - 1)
            columns += area.bottomRight.col - area.topLeft.col + 1;
    }
    rows = qMin<qint64>(rows, Sheet::kMaxRows);
    columns = qMin<qint64>(columns, Sheet::kMaxCols);
    qint64 expansion = 0;
    for (const auto &area : areas) {
        expansion += area.topLeft.col == 0 && area.bottomRight.col == Sheet::kMaxCols - 1
                         ? qint64(area.bottomRight.row - area.topLeft.row + 1) * columns
                     : area.topLeft.row == 0 && area.bottomRight.row == Sheet::kMaxRows - 1
                         ? qint64(area.bottomRight.col - area.topLeft.col + 1) * rows
                         : area.cellCount();
        if (expansion > 4'000'000)
            return message("This formatting edit would create too many explicit cell formats.");
    }
    return {};
}
QList<qint32> SpreadsheetDocument::editingSheets() const
{
    auto sheets = groupedSheets();
    if (sheets.size() < 2 || !sheets.contains(m_activeSheet))
        return {m_activeSheet};
    sheets.removeAll(m_activeSheet);
    sheets.prepend(m_activeSheet);
    return sheets;
}
bool SpreadsheetDocument::commitEditPlan(const WorkbookEditPlan &plan, const QString &text, QString *error)
{
    if (error) error->clear();
    const auto active = m_activeSheet;
    const auto group = groupedSheets();
    const auto version = m_editAccess->revision();
    const auto revision = m_workbook.rangeRevision();
    QList<QUuid> identities;
    for (qint32 s = 0; s < m_workbook.sheetCount(); ++s)
        identities.append(m_workbook.sheetAt(s).identity());
    const auto stable = [&] {
        if (active != m_activeSheet || group != groupedSheets() || version != m_editAccess->revision() ||
            revision != m_workbook.rangeRevision() || identities.size() != m_workbook.sheetCount())
            return false;
        for (qint32 s = 0; s < identities.size(); ++s)
            if (identities.at(s) != m_workbook.sheetAt(s).identity())
                return false;
        return true;
    };
    const auto fail = [this, error](const QString &why) {
        if (error) *error = why;
        emit editRefused(why);
        return false;
    };
    const auto check = [&] {
        for (const auto &guard : plan.checks) {
            const auto why = guard(m_workbook);
            if (!why.isEmpty())
                return fail(why);
        }
        return true;
    };
    if (!check())
        return false;
    for (const auto &access : plan.access) {
        const auto why = m_editAccess->authorize(access.sheet, access.area);
        if (!why.isEmpty())
            return fail(why);
        if (!stable())
            return fail(tr("The workbook or sheet selection changed while authorizing the edit. Try again."));
    }
    // A later prompt can revoke an earlier grant or change the group. Do not
    // roll back an intervening user edit: the pending plan has made no writes.
    if (!stable())
        return fail(tr("The workbook or sheet selection changed while authorizing the edit. Try again."));
    if (!check())
        return false;
    for (const auto &access : plan.access)
        if (!m_editAccess->canEdit(access.sheet, access.area))
            return fail(tr("Permission to edit an earlier range changed. Try the edit again."));
    if (plan.validate && !plan.validate())
        return false;
    if (!stable())
        return fail(tr("The workbook changed while validating the edit. Try again."));
    if (plan.writes.isEmpty())
        return true;
    const auto before = takeSnapshot(m_workbook, m_activeSheet);
    bool changed = false;
    if (plan.reindex) m_workbook.beginBulkLoad();
    else m_workbook.beginBatch();
    for (const auto &write : plan.writes)
        changed = write(m_workbook) || changed;
    if (plan.reindex) m_workbook.endBulkLoad();
    else m_workbook.endBatch();
    if (changed) {
        pushUndo(before, text);
        setDirty(true);
        // pushUndo emits the committed snapshot notification (including the
        // initial push); a second signal would duplicate recovery/access work.
    }
    return true;
}
} // namespace QindaOffice::Apps::QindaCalc
