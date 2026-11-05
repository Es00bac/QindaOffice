// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_undo.h"
#include "xlsx_theme.h"
#include "xlsx_background.h"

#include "eval.h"
#include "pivot_edit.h"
#include "spreadsheet_document.h"

namespace QindaOffice::Apps::QindaCalc {

WorkbookSnapshot takeSnapshot(const CalcEng::Workbook &workbook, qint32 activeSheet)
{
    WorkbookSnapshot snap;
    snap.rangeRevision = workbook.rangeRevision();
    snap.activeSheet = activeSheet;
    for (qint32 s = 0; s < workbook.sheetCount(); ++s) {
        const CalcEng::Sheet &sheet = workbook.sheetAt(s);
        SheetSnapshot ss;
        ss.identity = sheet.identity();
        ss.name = sheet.name();
        ss.cells = sheet.cells();
        for (const qint32 col : sheet.sizedColumns()) {
            ss.colWidths.insert(col, sheet.columnWidth(col));
        }
        for (const qint32 row : sheet.sizedRows()) {
            ss.rowHeights.insert(row, sheet.rowHeight(row));
        }
        // AGENT-GUARD: snapshot the sheet's FULL style map, not per-cell
        // reads over cells() — restyleRange styles EMPTY cells too, and the
        // per-cell iteration silently dropped them (undo/redo lost formatting
        // on blank cells).
        ss.styleIds = sheet.styleIds();
        ss.rowStyleIds = sheet.rowStyleIds(); // M107 (D-124)
        ss.colStyleIds = sheet.columnStyleIds();
        ss.defaultColWidth = sheet.defaultColumnWidth();
        ss.merges = sheet.merges();
        ss.condFormats = sheet.condFormats();
        ss.validations = sheet.validations();
        ss.filter = sheet.autoFilter();
        ss.comments = sheet.comments();
        ss.threads = sheet.threadedComments();
        ss.tables = sheet.tables();
        ss.freezeRows = sheet.freezeRows();
        ss.freezeCols = sheet.freezeCols();
        ss.hidden = sheet.isHidden();
        ss.tabSelected = sheet.isTabSelected();
        ss.tabColor = sheet.tabColor();
        ss.cursor = sheet.cursor();
        ss.display = sheet.display();
        ss.background = sheet.background();
        ss.printArea = sheet.printArea();
        ss.printTitleRows = sheet.printTitleRows();
        ss.printTitleCols = sheet.printTitleCols();
        ss.pageSetup = sheet.pageSetup();
        ss.hyperlinks = sheet.hyperlinks();
        ss.outline = sheet.outline();
        ss.protection = sheet.protection();
        ss.protectedRanges = sheet.protectedRanges();
        ss.protectedRangesInitialized = sheet.protectedRangesInitialized();
        ss.source = sheet.source();
        ss.chartSheet = sheet.isChartSheet();
        ss.pivots = sheet.pivots();
        ss.scenarios = sheet.scenarios();
        ss.dataTables = sheet.dataTables();
        ss.keptRules = sheet.keptRules();
        ss.customViews = sheet.customViews();
        ss.sparklines = sheet.sparklineGroups();
        ss.showFormulas = sheet.showFormulas();    // M104 (D-121)
        ss.ignoredErrors = sheet.ignoredErrors();
        ss.watches = sheet.watches();
        snap.sheets.append(ss);
    }
    // The style table is indexed by position; copy through the public
    // accessor. Id 0 is the ctor-seeded reserved default: it must NOT be
    // snapshotted, or every restore would re-append it after the fresh
    // book's own seed and shift every real style id by one (cell style
    // ids would point at the wrong entries).
    for (qint32 id = 1; id < workbook.styleCount(); ++id) {
        const CalcEng::CellStyle *style = workbook.style(id);
        if (style != nullptr) {
            snap.styles.append(*style);
        }
    }
    snap.names = workbook.namedRanges();
    snap.definedNames = workbook.definedNames();
    snap.source = workbook.source;
    snap.charts = workbook.charts;
    snap.images = workbook.images;
    snap.shapes = workbook.shapes;
    snap.protection = workbook.protection;
    snap.pivotCaches = workbook.pivotCaches;
    snap.selectorCaches = workbook.selectorCaches;
    snap.selectorViews = workbook.selectorViews;
    snap.customViews = workbook.customViews;
    snap.externalLinks = workbook.externalLinks; // M103
    snap.calc = workbook.calcSettings();
    snap.vba = workbook.vba; // M114 (D-131)
    snap.formats = workbook.formats;
    snap.textQueries = workbook.textQueries;     // M108
    return snap;
}

static void restoreSnapshotData(CalcEng::Workbook *workbook, const WorkbookSnapshot &snapshot, bool planning)
{
    CalcEng::Workbook fresh;
    fresh.restoreRangeRevision(snapshot.rangeRevision);
    // M114 (D-131): the enabled macros' functions are runtime state, not
    // document state — the restored book keeps answering UDF calls.
    if (planning) fresh.beginBulkLoad();
    else fresh.setUserFunctions(workbook->userFunctions());
    for (const SheetSnapshot &ss : snapshot.sheets) {
        CalcEng::Sheet &sheet = fresh.addSheet(ss.name);
        sheet.restoreIdentity(ss.identity);
        for (auto it = ss.cells.constBegin(); it != ss.cells.constEnd(); ++it) {
            const quint64 key = it.key();
            const CalcEng::CellAddr addr{qint32(key & 0xffffffffu), qint32(key >> 32)};
            sheet.ensureCell(addr) = it.value();
        }
        for (auto it = ss.colWidths.constBegin(); it != ss.colWidths.constEnd(); ++it) {
            sheet.setColumnWidth(it.key(), it.value());
        }
        for (auto it = ss.rowHeights.constBegin(); it != ss.rowHeights.constEnd(); ++it) {
            sheet.setRowHeight(it.key(), it.value());
        }
        for (auto it = ss.styleIds.constBegin(); it != ss.styleIds.constEnd(); ++it) {
            const quint64 key = it.key();
            sheet.setStyleIdAt({qint32(key & 0xffffffffu), qint32(key >> 32)}, it.value());
        }
        sheet.setRowStyleIds(ss.rowStyleIds); // M107 (D-124)
        sheet.setColumnStyleIds(ss.colStyleIds);
        sheet.setDefaultColumnWidth(ss.defaultColWidth);
        for (const CalcEng::CellRange &merge : ss.merges) {
            sheet.addMerge(merge);
        }
        sheet.setCondFormats(ss.condFormats);
        sheet.setValidations(ss.validations);
        sheet.setAutoFilter(ss.filter);
        sheet.setComments(ss.comments);
        sheet.setThreadedComments(ss.threads);
        sheet.setTables(ss.tables);
        sheet.setFreeze(ss.freezeRows, ss.freezeCols);
        sheet.setHidden(ss.hidden);
        sheet.setTabSelected(ss.tabSelected);
        sheet.setTabColor(ss.tabColor);
        sheet.setCursor(ss.cursor);
        sheet.setDisplay(ss.display);
        sheet.setBackground(ss.background);
        sheet.setPrintArea(ss.printArea);
        sheet.setPrintTitles(ss.printTitleRows, ss.printTitleCols);
        sheet.setPageSetup(ss.pageSetup);
        sheet.setHyperlinks(ss.hyperlinks);
        sheet.setOutline(ss.outline);
        sheet.setProtection(ss.protection);
        sheet.setProtectedRanges(ss.protectedRanges);
        sheet.setProtectedRangesInitialized(ss.protectedRangesInitialized);
        sheet.setSource(ss.source);
        sheet.setChartSheet(ss.chartSheet);
        sheet.setPivots(ss.pivots);
        sheet.setScenarios(ss.scenarios);
        sheet.setDataTables(ss.dataTables);
        sheet.setKeptRules(ss.keptRules);
        sheet.setCustomViews(ss.customViews);
        sheet.setSparklineGroups(ss.sparklines);
        sheet.setShowFormulas(ss.showFormulas);
        sheet.setIgnoredErrors(ss.ignoredErrors);
        sheet.setWatches(ss.watches);
    }
    fresh.replaceStyles(snapshot.styles); // the exact table the style ids index
    // Named ranges: defineName resolves through the host; the fresh book
    // already holds its sheets, so definitions land correctly.
    for (auto it = snapshot.names.constBegin(); it != snapshot.names.constEnd(); ++it) {
        fresh.defineName(it.key(), it.value());
    }
    // AGENT-GUARD: names before the dependency index below — a formula
    // using a formula name depends on what the name's body references.
    fresh.setDefinedNames(snapshot.definedNames);
    fresh.source = snapshot.source;
    CalcEng::IO::rehydrateThemeMetadata(fresh);
    CalcEng::IO::rehydrateSheetBackgrounds(fresh);
    fresh.charts = snapshot.charts;
    fresh.images = snapshot.images;
    fresh.shapes = snapshot.shapes;
    fresh.protection = snapshot.protection;
    fresh.pivotCaches = snapshot.pivotCaches;
    fresh.selectorCaches = snapshot.selectorCaches;
    fresh.selectorViews = snapshot.selectorViews;
    fresh.customViews = snapshot.customViews;
    fresh.externalLinks = snapshot.externalLinks; // before the recalculation below reads their caches (M103)
    // The settings before the recalculation below: iteration decides what a cycle becomes (M104).
    fresh.setCalcSettings(snapshot.calc);
    fresh.vba = snapshot.vba; // M114 (D-131)
    fresh.formats = snapshot.formats;
    fresh.textQueries = snapshot.textQueries;     // M108

    if (planning) {
        *workbook = std::move(fresh);
        return;
    }

    // Re-register the dependency index from the restored ASTs and recalc
    // everything once (restores volatile and cycle-detected state).
    fresh.dependencies().clear();
    for (qint32 s = 0; s < fresh.sheetCount(); ++s) {
        CalcEng::Sheet &sheet = fresh.sheetAt(s);
        for (auto it = sheet.cells().begin(); it != sheet.cells().end(); ++it) {
            const quint64 key = it.key();
            const CalcEng::CellAddr addr{qint32(key & 0xffffffffu), qint32(key >> 32)};
            if (it.value().ast == nullptr) {
                continue;
            }
            const CalcEng::CellKey cellKey(s, addr.row, addr.col);
            CalcEng::EvalContext ctx{&fresh, s, addr};
            fresh.dependencies().updateCell(cellKey,
                                            CalcEng::collectTargets(it.value().ast, ctx));
            if (it.value().isVolatile) {
                fresh.dependencies().addVolatile(cellKey);
            }
        }
    }
    // recalcAll marks the formula cells; the value cells it used to be
    // handed alongside them could never change, but they made the dirty set
    // ten times bigger and the sort that orders it far more than that.
    fresh.recalcAll();
    // A pivot restored from the recovery payload has no layout yet (M74).
    for (qint32 s = 0; s < fresh.sheetCount(); ++s) {
        for (qsizetype i = 0; i < fresh.sheetAt(s).pivots().size(); ++i) {
            if (!fresh.sheetAt(s).pivots().at(i).render) {
                CalcEng::rebuildPivotRender(fresh, {s, qint32(i)});
            }
        }
    }
    *workbook = std::move(fresh);
}

void restoreSnapshot(CalcEng::Workbook *workbook, const WorkbookSnapshot &snapshot)
{
    restoreSnapshotData(workbook, snapshot, false);
}
void restoreSnapshotForPlanning(CalcEng::Workbook *workbook, const WorkbookSnapshot &snapshot)
{
    restoreSnapshotData(workbook, snapshot, true);
}

WorkbookUndoCommand::WorkbookUndoCommand(SpreadsheetDocument *document,
                                         const WorkbookSnapshot &before,
                                         const WorkbookSnapshot &after, const QString &text,
                                         QUndoCommand *parent)
    : QUndoCommand(text, parent)
    , m_document(document)
    , m_before(before)
    , m_after(after)
{
}

void WorkbookUndoCommand::apply(const WorkbookSnapshot &snapshot)
{
    m_document->applySnapshot(snapshot);
}

void WorkbookUndoCommand::undo()
{
    apply(m_before);
}

void WorkbookUndoCommand::redo()
{
    // QUndoStack::push() calls redo() the moment the command is pushed, but
    // this command was built FROM the workbook's current state: "after" is a
    // snapshot of what is already there. Restoring it would rebuild every
    // sheet and recalculate every formula to reach the state it started in —
    // seconds of work per edit on a hundred-thousand-cell workbook. The
    // notification still goes out, so the views refresh either way.
    if (!m_pushed) {
        m_pushed = true;
        m_document->noteSnapshotApplied(m_after);
        return;
    }
    apply(m_after);
}

} // namespace QindaOffice::Apps::QindaCalc
