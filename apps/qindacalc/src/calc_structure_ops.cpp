// SPDX-License-Identifier: GPL-3.0-or-later
// SpreadsheetDocument's structural edits: rows and columns, sorting,
// merging, geometry, fill, and the sheet list. Split out of
// spreadsheet_document.cpp to keep both files inside the line budget.
//
// Every entry point here follows the same shape as the rest of the
// document: snapshot the workbook, mutate through calc_engine, push ONE
// undo command, mark dirty, notify. The engine side (structure.h) is what
// keeps formulas, named ranges, merges, geometry and charts pointing at the
// right data after cells move; this file owns only the undo and signalling.

#include "spreadsheet_document.h"

#include "calc_undo.h"
#include "chart_copy.h"
#include "selector_author.h"
#include "calc_edit_plan.h"
#include "calc_format_plan.h"

#include "parser.h"
#include "sheet.h"
#include "sort_range.h"
#include "structure.h"
#include "table_edit.h"
#include "line_edits.h"
#include "cell_protection.h"

namespace QindaOffice::Apps::QindaCalc {

using CalcEng::CellAddr;
using CalcEng::CellRange;
using CalcEng::StructureEdit;
using CalcEng::StructureOp;

bool SpreadsheetDocument::editLines(const QList<CellRange> &areas, bool rows, bool insert, QList<CellRange> *selectionAfter)
{
    QList<qint32> sheets = groupedSheets();
    if (sheets.isEmpty()) sheets.append(m_activeSheet);
    QList<CalcEng::LineEditPlan> plans;
    // AGENT-GUARD: validate ALL grouped sheets before taking Undo or changing
    // any sheet; a later refusal must not leave an earlier sheet changed.
    for (const auto index : sheets) {
        QString error;
        auto plan = CalcEng::planLineEdits(m_workbook, index, areas, rows, insert, false, &error);
        if (!plan) { emit editRefused(error); return false; }
        const auto &p = m_workbook.sheetAt(index).protection();
        if (p.isProtected() && (insert ? (rows ? p.insertRows : p.insertColumns) : (rows ? p.deleteRows : p.deleteColumns))) {
            emit editRefused(tr("Worksheet protection does not allow this Insert/Delete operation."));
            return false;
        }
        if (!insert && p.enabled) for (const auto &area : plan->areas) {
            if (CalcEng::lockedCellInRange(m_workbook, index, area)) {
                emit editRefused(tr("Every cell in a row or column must be unlocked before it can be deleted on a protected sheet."));
                return false;
            }
        }
        plans.append(*plan);
    }
    const WorkbookSnapshot before = takeSnapshot(m_workbook, m_activeSheet);
    m_workbook.beginBulkLoad();
    for (const auto &plan : plans) {
        CalcEng::applyLineEdits(m_workbook, plan);
        if (selectionAfter && plan.sheet == m_activeSheet) *selectionAfter = plan.selectionAfter;
    }
    m_workbook.endBulkLoad();
    pushUndo(before, rows ? (insert ? tr("Insert rows") : tr("Delete rows")) : (insert ? tr("Insert columns") : tr("Delete columns")));
    setDirty(true);
    emit contentChanged();
    return true;
}

void SpreadsheetDocument::insertRows(qint32 at, qint32 count)
{
    if (at >= 0 && count > 0 && qint64(at) + count <= CalcEng::Sheet::kMaxRows)
        editLines({{{at, 0}, {at + count - 1, 0}}}, true, true);
}
void SpreadsheetDocument::removeRows(qint32 at, qint32 count)
{
    if (at >= 0 && count > 0 && qint64(at) + count <= CalcEng::Sheet::kMaxRows)
        editLines({{{at, 0}, {at + count - 1, 0}}}, true, false);
}
void SpreadsheetDocument::insertColumns(qint32 at, qint32 count)
{
    if (at >= 0 && count > 0 && qint64(at) + count <= CalcEng::Sheet::kMaxCols)
        editLines({{{0, at}, {0, at + count - 1}}}, false, true);
}
void SpreadsheetDocument::removeColumns(qint32 at, qint32 count)
{
    if (at >= 0 && count > 0 && qint64(at) + count <= CalcEng::Sheet::kMaxCols)
        editLines({{{0, at}, {0, at + count - 1}}}, false, false);
}

void SpreadsheetDocument::sortRange(const CellRange &range, qint32 keyColumn, bool ascending,
                                    bool headerRow)
{
    if (refuseOnProtectedSheet(m_workbook.sheetAt(m_activeSheet).protection().sort, tr("sort")) || refuseCellEdit(range)) {
        return;
    }
    if (!range.isValid()) {
        return;
    }
    // M108 (D-125): a one-level Sort, with Excel's refusals (merged cells of
    // different sizes, array formulas) said to the user.
    CalcEng::SortRequest request;
    request.range = range;
    request.hasHeader = headerRow;
    CalcEng::SortLevel level;
    level.key = keyColumn;
    level.descending = !ascending;
    request.levels.append(level);
    editWorkbook(tr("Sort"), [&request, this](CalcEng::Workbook &book, qint32 *) {
        return CalcEng::sortWorkbookRange(book, m_activeSheet, request).error;
    });
}

void SpreadsheetDocument::mergeCells(const CellRange &range)
{
    mergeAreas({range}, true);
}

void SpreadsheetDocument::mergeAreas(const QList<CellRange> &areas, bool merge)
{
    CellFormatEdit edit;
    edit.merge = merge;
    editCellFormats(areas, CalcEng::LineKind::Cells, edit, merge ? tr("Merge cells") : tr("Unmerge cells"));
}

void SpreadsheetDocument::unmergeCells(const CellAddr &anchor)
{
    mergeAreas({{anchor, anchor}}, false);
}

void SpreadsheetDocument::setColumnWidths(const QList<qint32> &columns, qreal px)
{
    if (columns.isEmpty() || !qIsFinite(px) || px <= 0) return;
    for (const auto col : columns) if (col < 0 || col >= CalcEng::Sheet::kMaxCols) return;
    WorkbookEditPlan plan;
    for (const auto index : editingSheets()) {
        plan.checks.append([index](const CalcEng::Workbook &book) { return protectedActionRefusal(book, index, book.sheetAt(index).protection().formatColumns, QObject::tr("change column widths")); });
        plan.writes.append([index, columns, px](CalcEng::Workbook &book) {
            for (const auto col : columns) book.sheetAt(index).setColumnWidth(col, px);
            return true;
        });
    }
    commitEditPlan(plan, tr("Column width"));
}

bool SpreadsheetDocument::setDefaultColumnWidth(qreal px, QString *error)
{
    WorkbookEditPlan plan;
    for (const auto index : editingSheets()) {
        plan.checks.append([index, px](const CalcEng::Workbook &book) {
            if (!qIsFinite(px) || px <= 0) return QObject::tr("Type a valid default column width.");
            if (book.sheetAt(index).isChartSheet()) return QObject::tr("A chart sheet has no columns to resize.");
            return protectedActionRefusal(book, index, book.sheetAt(index).protection().formatColumns,
                                           QObject::tr("change the default column width"));
        });
        plan.writes.append([index, px](CalcEng::Workbook &book) {
            auto &sheet = book.sheetAt(index);
            if (sheet.defaultColumnWidth() == px) return false;
            sheet.setDefaultColumnWidth(px);
            return true;
        });
    }
    return commitEditPlan(plan, tr("Default width"), error);
}

void SpreadsheetDocument::setRowHeights(const QList<qint32> &rows, qreal px)
{
    if (rows.isEmpty() || !qIsFinite(px) || px <= 0) return;
    for (const auto row : rows) if (row < 0 || row >= CalcEng::Sheet::kMaxRows) return;
    WorkbookEditPlan plan;
    for (const auto index : editingSheets()) {
        plan.checks.append([index](const CalcEng::Workbook &book) { return protectedActionRefusal(book, index, book.sheetAt(index).protection().formatRows, QObject::tr("change row heights")); });
        plan.writes.append([index, rows, px](CalcEng::Workbook &book) {
            for (const auto row : rows) book.sheetAt(index).setRowHeight(row, px);
            return true;
        });
    }
    commitEditPlan(plan, tr("Row height"));
}

void SpreadsheetDocument::fillRange(const CellRange &range, bool down)
{
    // M106 (D-123): Ctrl+D and Ctrl+R are the Fill menu's Down and Right
    // (calc_fill_ops.cpp) — a copy of the first row (column) over the selection,
    // or of the cell above (to the left) into a single cell.
    static_cast<void>(fillDirection(range, down ? FillDirection::Down : FillDirection::Right));
}

void SpreadsheetDocument::removeSheet(qint32 index)
{
    if (refuseStructureChange()) {
        return;
    }
    const WorkbookSnapshot before = takeSnapshot(m_workbook, m_activeSheet);
    if (!CalcEng::removeSheet(m_workbook, index)) {
        return;
    }
    m_activeSheet = qBound(qint32(0), m_activeSheet >= index ? m_activeSheet - 1 : m_activeSheet,
                           m_workbook.sheetCount() - 1);
    pushUndo(before, tr("Delete sheet"));
    setDirty(true);
    emit contentChanged();
    emit structureChanged();
}

void SpreadsheetDocument::renameSheet(qint32 index, const QString &name)
{
    if (refuseStructureChange()) {
        return;
    }
    const WorkbookSnapshot before = takeSnapshot(m_workbook, m_activeSheet);
    if (!CalcEng::renameSheet(m_workbook, index, name)) {
        return;
    }
    pushUndo(before, tr("Rename sheet"));
    setDirty(true);
    emit contentChanged();
    emit structureChanged();
}

void SpreadsheetDocument::moveSheet(qint32 from, qint32 to)
{
    if (refuseStructureChange()) {
        return;
    }
    const WorkbookSnapshot before = takeSnapshot(m_workbook, m_activeSheet);
    if (!CalcEng::moveSheet(m_workbook, from, to)) {
        return;
    }
    m_activeSheet = to;
    pushUndo(before, tr("Move sheet"));
    setDirty(true);
    emit contentChanged();
    emit structureChanged();
}

void SpreadsheetDocument::duplicateSheet(qint32 index, const QString &name)
{
    if (refuseStructureChange()) {
        return;
    }
    if (index < 0 || index >= m_workbook.sheetCount() || name.isEmpty()
        || m_workbook.sheetIndex(name) >= 0) {
        return;
    }
    if (m_workbook.sheetAt(index).isChartSheet()) {
        // Its chart lives in the parts carried from the file it came from;
        // a copy would have nothing to save (M69).
        emit editRefused(tr("A chart sheet cannot be duplicated in QindaCalc."));
        return;
    }
    if (!m_workbook.sheetAt(index).protectedRangesInitialized()) {
        emit editRefused(tr("This sheet's edit-range definitions have not been recovered and cannot be copied yet."));
        return;
    }
    const auto &threads = m_workbook.sheetAt(index).threadedComments();
    if (!threads.managed && !threads.sourcePart.isEmpty()) {
        // Fresh identities cannot be assigned to an unmodelled graph. Refuse
        // before creating a copy that would silently omit the conversation.
        emit editRefused(tr("This sheet contains read-only comment metadata and cannot be duplicated."));
        return;
    }
    for (const auto &view : m_workbook.selectorViews) if (view.sheet == index) {
        const auto *cache = CalcEng::selectorCacheOf(m_workbook, view.cache);
        if (!cache || !cache->modelled) {
            emit editRefused(tr("This sheet contains a selector whose source cannot be copied."));
            return;
        }
    }
    const WorkbookSnapshot before = takeSnapshot(m_workbook, m_activeSheet);
    const CalcEng::Sheet &source = m_workbook.sheetAt(index);
    if (!CalcEng::insertSheetAt(m_workbook, index + 1, name)) return;
    CalcEng::Sheet &copy = m_workbook.sheetAt(index + 1);
    copy.replaceContents(source.cells(), source.styleIds(), source.columnWidths(),
                         source.rowHeights(), source.merges());
    // Its tables come along under names of their own (Excel's Table1 copy
    // is Table2), so the copied [@Col] references find their table (M69).
    QList<CalcEng::TableSpec> tables;
    QHash<QString, QString> copiedTables;
    for (CalcEng::TableSpec table : m_workbook.sheetAt(index).tables()) {
        const QString oldName = table.name;
        table.name = CalcEng::nextTableName(m_workbook);
        copiedTables.insert(oldName, table.name);
        table.sourcePart.clear();
        tables.append(table);
        copy.setTables(tables);
    }
    copy.setCondFormats(source.condFormats());
    copy.setValidations(source.validations());
    copy.setAutoFilter(source.autoFilter());
    copy.setComments(source.comments());
    copy.setThreadedComments(CalcEng::duplicateCommentThreads(source.threadedComments()));
    // Its PivotTables come along on the same caches under names of their own
    // (Excel's Move or Copy); a read-only one stays with its sheet (M74).
    QHash<QString, QString> copiedPivotNames;
    QHash<QUuid, QUuid> copiedPivots;
    for (CalcEng::PivotTable pivot : source.pivots()) {
        if (pivot.modelled) {
            const QString oldName = pivot.name;
            const QUuid oldId = pivot.id;
            pivot.id = QUuid::createUuid();
            copiedPivots.insert(oldId, pivot.id);
            pivot.name = CalcEng::nextPivotName(m_workbook);
            copiedPivotNames.insert(oldName, pivot.name);
            pivot.sourcePart.clear();
            pivot.readFingerprint.clear();
            pivot.extensions.clear(); // copied pivots receive fresh extension identities
            pivot.customFormats = false; // Excel's formats stay with the source pivot
            copy.mutablePivots().append(pivot);
        }
    }
    // A copy keeps its links, outline and protection (Excel's Move or Copy)
    // but is no source sheet: nothing is carried for it (M66, D-075).
    copy.setHyperlinks(source.hyperlinks());
    copy.setOutline(source.outline());
    copy.setProtection(source.protection());
    copy.setProtectedRanges(source.protectedRanges());
    // M78 (D-087): its Page Setup, print area and titles, scenarios, data
    // tables and the rules kept as written come along too.
    copy.setPageSetup(source.pageSetup());
    copy.setPrintArea(source.printArea());
    copy.setPrintTitles(source.printTitleRows(), source.printTitleCols());
    copy.setScenarios(source.scenarios());
    copy.setDataTables(source.dataTables());
    copy.setKeptRules(source.keptRules());
    // M82 (D-091): and its part of each Custom View, as Excel copies it.
    copy.setCustomViews(source.customViews());
    // M107 (D-124): the default formats of whole rows and columns, the default width and the tab's colour.
    copy.setRowStyleIds(source.rowStyleIds());
    copy.setColumnStyleIds(source.columnStyleIds());
    copy.setDefaultColumnWidth(source.defaultColumnWidth());
    copy.setTabColor(source.tabColor());
    copy.setDisplay(source.display());
    copy.setBackground(source.background());
    const auto images = m_workbook.images;
    for (auto image : images) if (image.sheet == index) {
        image.id = QUuid::createUuid(); image.sheet = index + 1; m_workbook.images.append(image);
    }
    const auto shapes = m_workbook.shapes;
    for (auto shape : shapes) if (shape.sheet == index) {
        shape.id = QUuid::createUuid(); shape.sheet = index + 1; m_workbook.shapes.append(shape);
    }
    static_cast<void>(CalcEng::copySheetCharts(m_workbook, index, index + 1, copiedPivotNames));
    QString selectorError;
    if (!CalcEng::copySheetSelectors(m_workbook, index, index + 1, copiedPivots, copiedTables, &selectorError)) {
        restoreSnapshot(&m_workbook, before);
        emit editRefused(selectorError);
        return;
    }
    // The copied formulas' unqualified references now mean the NEW sheet,
    // which is what a duplicate should do; the index still has to be rebuilt
    // because a sheet was inserted in the middle of the list.
    m_workbook.reindexAll();
    m_activeSheet = index + 1;
    pushUndo(before, tr("Duplicate sheet"));
    setDirty(true);
    emit contentChanged();
    emit structureChanged();
}

} // namespace QindaOffice::Apps::QindaCalc
