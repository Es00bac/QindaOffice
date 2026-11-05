// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "cell_paste.h"
#include "format_brush.h"

// The QindaCalc document: a calc_engine Workbook behind the suite's Core::
// Document interface (plan section 6.2). Loading/saving dispatches on the
// extension: .xlsx natively via calc_io, .csv/.tsv through the engine's
// RFC 4180 reader, and foreign formats (ods/xls...) through the headless
// LibreOffice bridge in a later pass (M3 documents the ods path).
//
// M12 editing depth: every structured mutation (cell input, clear, paste,
// style patch, sheet insert) snapshots the workbook before/after and
// pushes one QUndoStack command, so Ctrl+Z/Ctrl+Y behave like every other
// spreadsheet (see calc_undo.h for the snapshot design).

#include "calc_fill_ops.h"
#include "data_table.h"
#include "find.h"
#include "data_tools.h"
#include "document.h"
#include "pivot_edit.h"
#include "scenario.h"
#include "text_to_columns.h"
#include "sheet_rules.h"
#include "style_edit.h"
#include "structure_cells.h"
#include "workbook.h"

#include <QUndoStack>

#include <functional>
#include <memory>
#include <optional>

namespace QindaOffice::Calc {
class Workbook;
}
namespace QindaOffice::Chart {
class Doc;
}

namespace CalcEng = QindaOffice::Calc;
namespace QindaOffice::Apps::QindaCalc {

struct WorkbookSnapshot;
struct StylePatch;
struct BorderPlan;
struct CellFormatEdit;
using CalcTransfer::ClipBlock;
using CalcTransfer::PasteOptions;
using CalcTransfer::PasteOutcome;
class CalcEditAccess;

struct WorkbookEditPlan;

class SpreadsheetDocument final : public Core::Document {
    Q_OBJECT
public:
    SpreadsheetDocument();
    [[nodiscard]] CalcEditAccess *editAccess() const { return m_editAccess; }

    // AGENT-NOTE (M102, D-118): the workbook knows the file it belongs to
    // for CELL("filename") and INFO("directory"). The path is the document's
    // (Document::canonicalPath), copied in whenever the workbook is handed
    // out and whenever it is replaced (load, recovery, undo) or the path
    // changes (save): a swapped-in Workbook starts with none.
    [[nodiscard]] CalcEng::Workbook *workbook()
    {
        m_workbook.setDocumentPath(canonicalPath());
        return &m_workbook;
    }
    [[nodiscard]] const CalcEng::Workbook *workbook() const { return &m_workbook; }

    bool load(const QString &path, QString *error = nullptr) override;
    bool save(const QString &path, QString *error = nullptr) override;
    // Native formats (xlsx/csv/tsv) read on a worker thread: a real-world
    // workbook takes seconds to import and a frozen window reads as a dead
    // app. Foreign formats keep the GUI path — the LibreOffice bridge runs
    // a nested event loop that belongs to the GUI thread.
    [[nodiscard]] bool loadCanRunOnWorker(const QString &path) const override;
    bool loadStaged(const QString &path, QString *error) override;
    void adoptStagedLoad(const QString &path) override;
    [[nodiscard]] QStringList mimeTypes() const override;
    [[nodiscard]] QByteArray recoverySnapshot() const override;
    bool loadRecovery(const QByteArray &snapshot, QString *error = nullptr) override;
    // The snapshot is compressed JSON: the journal's binary bound.
    [[nodiscard]] qint64 recoveryPayloadLimit() const override;

    // UI-facing edits route through here so dirty/content signals stay
    // uniform for journaling and title updates.
    void applyInput(const CalcEng::CellAddr &addr, const QString &input);
    void clearCells(const CalcEng::CellRange &range);
    // Insert calculated results into a still-empty target as one transaction;
    // preflight is repeated after permission prompts, including formatting.
    bool applyInputsToEmptyRange(const QList<QPair<CalcEng::CellAddr, QString>> &edits,
        const CalcEng::CellRange &target, const QString &numberFormat, const QString &undoText, QString *error = nullptr);
    bool appendSparklinesToEmptyRange(const CalcEng::CellRange &target,
        const CalcEng::SparklineGroup &group, QString *error = nullptr);
    // Applies many cell inputs as ONE undo step, including Replace All.
    void applyInputs(const QList<QPair<CalcEng::CellAddr, QString>> &edits,
                     const QString &undoText);
    void pasteCells(const CalcEng::CellAddr &at, const QStringList &rows);
    // M107 (D-124): `kind` says whether the selection is whole rows or columns, which
    // format their default formats (style_edit.h).
    void restyleRange(const CalcEng::CellRange &range, const StylePatch &patch,
                      const QString &undoText, CalcEng::LineKind kind = CalcEng::LineKind::Cells);
    // All selected areas and grouped sheets, including a dialog's style,
    // borders and merge choice, preflighted together and committed once.
    bool editCellFormats(const QList<CalcEng::CellRange> &, CalcEng::LineKind, const CellFormatEdit &,
                         const QString &undoText, QString *error = nullptr);
    QString applyNamedStyleAreas(const QList<CalcEng::CellRange> &, CalcEng::LineKind, const QString &name);
    QString createNamedStyleAreas(const QList<CalcEng::CellRange> &, CalcEng::LineKind, const CalcEng::NamedStyle &);
    // M99 (D-115), calc_border_ops.cpp: a Borders command over `range` — the
    // edges the plan names set (or cleared) on the cells that bound them,
    // the same line mirrored on the neighbours across the selection's
    // outline, as Excel keeps a shared edge on both cells. One undo step.
    void applyBorders(const CalcEng::CellRange &range, const BorderPlan &plan, const QString &undoText);
    // Tab colour (nullopt: none), one Undo. A selected tab applies to the
    // whole group; an explicit unselected index applies only to that sheet.
    void setSheetTabColor(qint32 index, const std::optional<CalcEng::StyleColor> &color);
    // Paste with formats (the clipboard's rich form): the inputs as pasteCells
    // takes them, then each cell's format and runs, in one undo step. A null
    // format leaves the target's alone.
    void pasteCellsWithFormats(const CalcEng::CellAddr &at, const QStringList &rows,
                               const QList<QList<std::optional<CalcEng::CellStyle>>> &styles,
                               const QList<QList<CalcEng::RichTextPtr>> &runs);
    // The runs a cell carries (null: plain text or not text).
    [[nodiscard]] CalcEng::RichTextPtr richTextAt(const CalcEng::CellAddr &addr) const;
    void insertSheet(const QString &name);

    // Structural edits (calc_structure_ops.cpp). Each is ONE undo step and
    // goes through calc_engine's structure.h, so formulas, named ranges,
    // merges, geometry and charts all follow the move — a plain cell shuffle
    // here would leave every formula pointing at the wrong data.
    // Whole-selection/group preflight and one Undo; selectionAfter is optional.
    bool editLines(const QList<CalcEng::CellRange> &, bool rows, bool insert, QList<CalcEng::CellRange> *selectionAfter = nullptr);
    void insertRows(qint32 at, qint32 count);
    void removeRows(qint32 at, qint32 count);
    void insertColumns(qint32 at, qint32 count);
    void removeColumns(qint32 at, qint32 count);
    void sortRange(const CalcEng::CellRange &range, qint32 keyColumn, bool ascending,
                   bool headerRow);
    void mergeCells(const CalcEng::CellRange &range);
    void mergeAreas(const QList<CalcEng::CellRange> &, bool merge);
    void unmergeCells(const CalcEng::CellAddr &anchor);
    void setColumnWidths(const QList<qint32> &columns, qreal px);
    // Grouped defaults leave explicitly sized columns intact; one Undo step.
    bool setDefaultColumnWidth(qreal px, QString *error = nullptr);
    bool paintFormats(const QindaOffice::CalcTransfer::FormatBrush &, const QList<CalcEng::CellRange> &,
                      CalcEng::LineKind, QString *error = nullptr);
    void setRowHeights(const QList<qint32> &rows, qreal px);
    // Copies the range's first row (right) or first column (down) over the
    // rest of it, shifting relative references like a real fill does.
    void fillRange(const CalcEng::CellRange &range, bool down);
    // Sheet-list edits; renaming and moving keep formulas working.
    void removeSheet(qint32 index);
    void renameSheet(qint32 index, const QString &name);
    void moveSheet(qint32 from, qint32 to);
    void duplicateSheet(qint32 index, const QString &name);

    // Per-sheet rules (calc_rules_ops.cpp). Each is ONE undo step and lands
    // in the recovery payload like everything else.
    // M78 (D-087): `kept` replaces the rules kept as Excel wrote them in the
    // same step (Clear Rules from Entire Sheet).
    void setCondFormats(const QList<CalcEng::CondFormatRule> &rules,
                        const std::optional<QList<CalcEng::KeptRule>> &kept = std::nullopt);
    void setValidations(const QList<CalcEng::ValidationRule> &rules);
    void setAutoFilter(const CalcEng::AutoFilter &filter);
    void setComment(const CalcEng::CellAddr &addr, const CalcEng::CellComment &comment);
    // Freeze panes and sheet visibility (M37): document state (it
    // round-trips to xlsx), so the document owns it — one undo step each.
    void setFreeze(qint32 rows, qint32 cols);
    void setSheetHidden(qint32 index, bool hidden);
    // Chart insert is a document mutation like any other: snapshot, push,
    // dirty, notify. It used to append straight into Workbook::charts, so a
    // chart could not be undone and never reached the recovery journal.
    void addChart(const CalcEng::ChartSpec &spec);
    // ---- M105 (D-122): calc_chart_ops.cpp. One undo step each. ----
    // Changes chart `index` through `edit`, which works on a copy of the
    // chart's tree (Chart::Doc) and answers whether it applied; nothing
    // changes when it does not. A protected sheet's objects refuse.
    bool editChart(int index, const QString &undoText, const std::function<bool(QindaOffice::Chart::Doc &)> &edit);
    // Move and resize on the sheet (pixels at 100 %).
    bool setChartGeometry(int index, int row, int col, int offsetX, int offsetY, int widthPx, int heightPx);
    bool setChartFrame(int index, const QRectF &frame);
    bool setChartPlacement(int index, const QVariantMap &options);
    bool deleteChart(int index);
    // Move Chart: onto a new chart sheet called `name`, or — from a chart
    // sheet — back onto worksheet `targetSheet` as an object (the chart
    // sheet goes). The chart keeps its tree and its source part.
    bool moveChart(int index, bool toNewChartSheet, const QString &name, qint32 targetSheet = -1);
    // Whether `name` can name a new sheet: "" when it can, else why not.
    [[nodiscard]] QString sheetNameProblem(const QString &name) const;
    // Inserts a picture anchored at (row, col) as one undo step. `path` is
    // read here so the document owns the bytes; false when the file cannot
    // be read or holds no image this build can decode.
    Q_INVOKABLE bool addImageFromFile(const QString &path, int row, int col);
    // Picture ids survive Undo and sheet moves. Commands resolve them afresh;
    // no index or borrowed image pointer may cross a dialog or drag.
    int pictureIndex(const QUuid &id) const;
    bool updatePicture(const QUuid &id, const QVariantMap &changes, QString *error = nullptr);
    bool deletePicture(const QUuid &id, QString *error = nullptr);
    // Native DrawingML shapes/text boxes; one snapshot command per operation.
    QUuid insertShape(const QString &geometry, bool textBox, int row, int col, QString *error = nullptr);
    int shapeIndex(const QUuid &id) const;
    bool updateShape(const QUuid &id, const QVariantMap &changes, QString *error = nullptr);
    bool deleteShape(const QUuid &id, QString *error = nullptr);
    bool replaceShapePart(const CalcEng::ShapeSpec &before, std::shared_ptr<const QindaOffice::Drawing::Part>, QString *error = nullptr);
    // Defines (or redefines) a named range over `target`, undoably. An
    // unqualified target is pinned to the active sheet first: a name is an
    // absolute address, so it must not follow whichever sheet the formula
    // using it happens to live on.
    void defineName(const QString &name, const CalcEng::RangeRef &target);
    void setActiveSheet(qint32 index)
    {
        m_activeSheet = index;
        m_workbook.setActiveTab(index);
    }
    [[nodiscard]] qint32 activeSheet() const { return m_activeSheet; }

    // ---- M66 (D-075): calc_feature_ops.cpp. One undo step each. ----
    // A hyperlink over `range` (an existing one there is replaced). A link
    // made over an empty cell writes its display text into it, as Excel's
    // Insert ▸ Link does.
    void setHyperlink(const CalcEng::CellRange &range, const CalcEng::Hyperlink &link);
    void removeHyperlinks(const CalcEng::CellRange &range);
    // Data ▸ Group / Ungroup over [first, last] of an axis.
    void groupLines(CalcEng::OutlineAxis axis, qint32 first, qint32 last, bool group);
    // Show Detail / Hide Detail of the group at `index` (a detail line or
    // the group's summary line); false when there is no group there.
    bool setDetailShown(CalcEng::OutlineAxis axis, qint32 index, bool shown);
    // The same for one known group (the outline gutter's +/- buttons).
    void setGroupShown(CalcEng::OutlineAxis axis, const CalcEng::OutlineGroup &group, bool shown);
    // The outline's level buttons (1 shows only what no group holds).
    void showOutlineLevel(CalcEng::OutlineAxis axis, int level);
    // Format ▸ Hide / Unhide rows or columns.
    void setLinesHidden(CalcEng::OutlineAxis axis, qint32 first, qint32 last, bool hidden);
    // Review ▸ Protect Sheet: `options` says what stays allowed; an empty
    // password protects without one (Excel's hash otherwise, D-075).
    void protectSheet(const CalcEng::SheetProtection &options, const QString &password);
    // False, with editRefused, when the password does not match.
    bool unprotectSheet(const QString &password);
    // Review ▸ Protect Workbook: locks the sheet structure.
    void protectWorkbook(const QString &password);
    bool unprotectWorkbook(const QString &password);
    // The guards every edit path asks: true — and editRefused emitted —
    // when the active sheet's protection (or the workbook's structure
    // lock) forbids the change.
    // Content edits honor editable-range grants. Formatting/other commands
    // can request the physical Locked state without prompting for exceptions.
    bool refuseLockedCells(const CalcEng::CellRange &range, bool allowEditRanges = true);
    bool refuseOnProtectedSheet(bool actionLocked, const QString &action);
    bool refuseStructureChange();
    // ---- M69 (D-078): calc_table_ops.cpp. One undo step each. ----
    // The guard every cell-content edit asks first: a chart sheet has no
    // cells, part of a legacy array formula cannot change (Excel's rule),
    // and locked cells of a protected sheet refuse (refuseLockedCells).
    bool refuseCellEdit(const CalcEng::CellRange &range, bool allowEditRanges = true);
    // Inserting or deleting rows (columns) through a legacy array block is
    // refused, as in Excel.
    bool refuseArraySplit(bool rows, qint32 at, qint32 count, bool insert);
    // Ctrl+Shift+Enter: `input` ("=…", or "{=…}" as the formula bar shows
    // one) as a legacy array formula over `block`. Refused (editRefused)
    // over part of another array, merged cells or a table, or when the
    // formula does not parse.
    void applyArrayFormula(const CalcEng::CellRange &block, const QString &input);
    // Insert ▸ Table over `range`: false, with editRefused, when it cannot
    // be one (calc_engine's createTable says why).
    bool insertTable(const CalcEng::CellRange &range);
    // The Total Row of the table at `addr` on or off.
    bool setTotalsRow(const CalcEng::CellAddr &addr, bool on);
    // ---- M74 (D-083): PivotTables, calc_pivot_ops.cpp. One undo step each;
    // false (with editRefused saying why) when refused. Refresh All can refresh
    // independent permitted caches and return false for the refused caches. ----
    // Insert ▸ PivotTable: a pivot over `source`, on a new sheet before the
    // active one (at A3, Excel's place) or at `at` on `sheet`.
    CalcEng::PivotRef insertPivotTable(const CalcEng::PivotSource &source, bool newSheet, qint32 sheet,
                                       const CalcEng::CellAddr &at, qint32 recommendation = -1);
    bool showPivotReportPages(const CalcEng::PivotRef &ref, qint32 field);
    bool setPivotCalculatedItem(const CalcEng::PivotRef &ref, qint32 field, qint32 item,
                                 const QString &name, const QString &formula);
    bool removePivotCalculatedItem(const CalcEng::PivotRef &ref, qint32 field, qint32 item);
    bool setPivotItemCellFormulas(const CalcEng::PivotRef &ref,
                                   const QList<QPair<CalcEng::CellAddr, QString>> &edits);
    bool movePivotItemRule(const CalcEng::PivotRef &ref, qint32 from, qint32 to);
    bool listPivotFormulas(const CalcEng::PivotRef &ref);
    // Any change to a pivot's definition — the field list, Field and Value
    // Field Settings, layout, totals, style, sort and filters — laid out at
    // once. `replace` answers Excel's "There's already data … replace it?".
    using PivotChange = std::function<void(CalcEng::PivotTable &, const CalcEng::PivotCache &)>;
    bool changePivot(const CalcEng::PivotRef &ref, const PivotChange &change, const QString &undoText,
                     bool replace = false);
    bool refreshPivot(const CalcEng::PivotRef &ref);
    bool refreshAllPivots();
    bool clearPivot(const CalcEng::PivotRef &ref);
    bool movePivot(const CalcEng::PivotRef &ref, qint32 sheet, const CalcEng::CellAddr &at);
    bool changePivotSource(const CalcEng::PivotRef &ref, const CalcEng::PivotSource &source);
    bool groupPivot(const CalcEng::PivotRef &ref, qint32 field, const QList<CalcEng::PivotGroupBy> &parts,
                    double start, double end, double interval);
    bool groupPivotItems(const CalcEng::PivotRef &ref, qint32 field, const QList<qint32> &items);
    bool ungroupPivot(const CalcEng::PivotRef &ref, qint32 field);
    // Show Details: a new sheet before the active one listing, as a table,
    // the records behind the cell at `addr` of the pivot.
    bool showPivotDetails(const CalcEng::PivotRef &ref, const CalcEng::CellAddr &addr);
    // The guards: a write into a pivot's output, a structural edit through
    // one (Excel's refusals).
    bool refusePivotEdit(const CalcEng::CellRange &range);
    bool refusePivotSplit(bool rows, qint32 at, qint32 count, bool insert);
    // ---- M78 (D-087): calc_m78_ops.cpp. One undo step each; false (with
    // editRefused saying why) when nothing changed. ----
    // Page Setup, the print area and the print titles of `sheet`.
    void setPrintSettings(qint32 sheet, const CalcEng::Sheet::PageSetup &setup,
                          const std::optional<CalcEng::CellRange> &area,
                          const std::optional<CalcEng::CellRange> &titleRows,
                          const std::optional<CalcEng::CellRange> &titleCols, const QString &undoText);
    // The active sheet's scenarios, replaced wholesale (add, edit, delete).
    void setScenarios(const CalcEng::ScenarioSet &set, const QString &undoText);
    bool showScenario(qint32 index);
    // Scenario Summary: a new sheet before the active one (Excel's place)
    // with the report for `results`; its index, or -1.
    qint32 addScenarioSummary(const QList<CalcEng::CellRange> &results);
    // Data ▸ What-If Analysis ▸ Data Table over the active sheet.
    bool addDataTable(const CalcEng::DataTableSpec &spec);
    // Goal Seek runs on the live workbook (its status dialog shows the
    // result in the grid); OK makes it one undo step from `before`, Cancel
    // puts `before` back without one.
    [[nodiscard]] std::shared_ptr<WorkbookSnapshot> snapshotNow() const;
    // M90 (D-098): `sheetsChanged` when the step added a sheet (Solver's
    // Answer Report) — the windows rebuild their tabs.
    void commitSnapshotStep(const WorkbookSnapshot &before, const QString &undoText, bool sheetsChanged = false);
    void restoreWithoutUndo(const WorkbookSnapshot &before);
    // ---- M90 (D-098): calc_m90_ops.cpp. One undo step each. ----
    // The sheet's sparkline groups, replaced wholesale.
    void setSparklineGroups(qint32 sheet, const QList<CalcEng::SparklineGroup> &groups, const QString &undoText);
    // Table Design: rename the table at `addr` (every reference follows) or
    // resize it; false, with editRefused saying why (Excel's messages).
    bool setPivotCalculatedField(const CalcEng::PivotRef &ref, const QString &name, const QString &formula);
    bool renameTable(const CalcEng::CellAddr &addr, const QString &name);
    bool resizeTable(const CalcEng::CellAddr &addr, const CalcEng::CellRange &range);
    // Text to Columns: the converted cells (an empty input clears).
    bool applyTextColumns(const QList<CalcEng::TextColumnCell> &cells, const CalcEng::CellRange &block);
    // Remove Duplicates over `range` (calc_engine's data_tools.h).
    std::optional<CalcEng::RemoveDuplicatesResult> removeDuplicateRows(const CalcEng::CellRange &range,
                                                                       const QList<qint32> &columns, bool header);
    // A block of values at `at` (Consolidate's result).
    bool writeValues(const CalcEng::CellAddr &at, const QList<QList<CalcEng::Value>> &grid, const QString &undoText);
    // Takes back the last undo step when it is still `undoText` (a
    // validation Warning answered No).
    bool undoIfTop(const QString &undoText);
    // What the last opened file holds that a save cannot keep (calc_io's
    // open warnings), for the window to show once.
    [[nodiscard]] QStringList openWarnings() const { return m_openWarnings; }
    // ---- M103 (D-119): links to other workbooks, calc_link_ops.cpp. One
    // undo step each. `read` hands over the source workbook of link `index`
    // (the Edit Links dialog reads the file; a failure says why). ----
    using LinkSource = std::function<bool(qint32 index, CalcEng::Workbook *source, QString *error)>;
    // Update Values for the links in `indexes`: how many were refreshed;
    // each one that could not be read is marked "source not found" and its
    // reason added to `problems`.
    int updateExternalLinks(const QList<qint32> &indexes, const LinkSource &read, QStringList *problems);
    // Change Source: link `index` names `target` (a relationship Target) and
    // is updated from it; false when there is no such workbook link.
    bool changeExternalSource(qint32 index, const QString &target, const LinkSource &read, QString *problem);
    // Break Link: the formulas that use the link become their values.
    bool breakExternalLink(qint32 index);
    // ---- M108 (D-125): the Data-tab tools, calc_data_ops.cpp ----
    // One undo step around an engine edit of the workbook: `edit` changes the
    // workbook it is given (and recalculates what it needs) and answers an
    // error — "" when it is done. An error puts the workbook back as it was
    // and is reported through editRefused; false is returned. `activeSheet`
    // is the sheet the edit may move to (set when it adds a sheet).
    using WorkbookEdit = std::function<QString(CalcEng::Workbook &book, qint32 *activeSheet)>;
    // With `error` the refusal is handed back instead (a dialog shows it in place).
    bool editWorkbook(const QString &undoText, const WorkbookEdit &edit, bool sheetsChanged = false,
                      QString *error = nullptr);

    // ---- M104 (D-121): calc_formulas_ops.cpp ----
    // Runs `edit` on the workbook and makes it ONE undo step, `undoText` — a
    // defined name, the calculation options, Show Formulas, Ignore Error, a
    // watch. `edit` returns false when it changed nothing (a refusal): then
    // there is no step. Names edited this way recalculate what reads them.
    bool editWorkbook(const std::function<bool(CalcEng::Workbook &)> &edit, const QString &undoText);
    // Formulas ▸ Calculate Now (F9) and Calculate Sheet (Shift+F9): they
    // refresh values, not content — no undo step.
    void calculateNow();
    void calculateSheet(qint32 sheet);
    // ---- M106 (D-123): everyday editing, calc_paste_ops.cpp and friends. One
    // undo step each; a refusal says why through editRefused (Excel's words)
    // and leaves the sheet alone. ----
    // Paste Special (calc_paste.h): `clip` into `target`, the active sheet.
    PasteOutcome pasteClip(const ClipBlock &clip, const CalcEng::CellRange &target, const PasteOptions &options);
    // AutoFill, the Fill menu and Edit ▸ Fill ▸ Series (calc_fill_ops.h, calc_fill_ops.cpp):
    // `request.source` extended to `request.extended`; Fill Down / Right / Up / Left over a
    // selection (a single cell fills from its neighbour); a series over the selection;
    // Justify. The outcome carries a refusal's words (also sent as editRefused).
    FillOutcome autoFill(const FillRequest &request);
    FillOutcome fillDirection(const CalcEng::CellRange &range, FillDirection direction);
    FillOutcome fillSeries(const CalcEng::CellRange &selection, const CalcEng::SeriesSpec &spec, bool byRows);
    bool justifyCells(const CalcEng::CellRange &range);
    // Insert / Delete Cells with shifting, drag and drop and Insert Copied / Cut Cells
    // (calc_cells_ops.cpp, engine structure_cells.h): everything that addresses the cells
    // follows; what cannot follow is refused in Excel's words (editRefused) and nothing
    // changes. moveCells: Ctrl copies (a paste), Shift inserts (the target cells shift
    // aside); a plain move carries references along.
    bool insertCells(const CalcEng::CellRange &block, CalcEng::CellShiftKind kind);
    bool deleteCells(const CalcEng::CellRange &block, CalcEng::CellShiftKind kind);
    bool moveCells(const CalcEng::CellRange &from, const CalcEng::CellAddr &to, bool copy, bool insert,
                   std::optional<CalcEng::CellShiftKind> insertKind = std::nullopt,
                   const std::function<bool()> &confirmMove = {});
    // confirmMove runs after authorization and before mutation, on the GUI
    // thread; false aborts. Clipboard moves use it to recheck their capability.
    bool moveCellsFromSheet(qint32 sourceSheet, const CalcEng::CellRange &from, const CalcEng::CellAddr &to,
                            std::optional<CalcEng::CellShiftKind> insertKind = std::nullopt,
                            const std::function<bool()> &confirmMove = {});
    bool insertClipCells(const ClipBlock &clip, const CalcEng::CellAddr &at, CalcEng::CellShiftKind kind);
    // The Clear menu over every area of a selection (calc_clear_ops.cpp); Contents keeps the
    // formats (the Delete key), All also takes notes, links, formats and rules. One undo step.
    void clearAreas(const QList<CalcEng::CellRange> &areas, ClearWhat what);
    // Formatting commands over every area of a selection, one undo step.
    // `kind` is M107's: a whole row or column formats its default (restyleRange).
    void restyleAreas(const QList<CalcEng::CellRange> &areas, const StylePatch &patch, const QString &undoText,
                      CalcEng::LineKind kind = CalcEng::LineKind::Cells);
    void applyBordersAreas(const QList<CalcEng::CellRange> &areas, const BorderPlan &plan, const QString &undoText);
    // Replace All (calc_find_ops.cpp): the new input of each cell found, on any sheet of the
    // workbook, and optionally a format over the cells in `restyle` — ONE undo step. Returns how
    // many cells changed (0: nothing done, a locked cell refuses the lot).
    int applyReplacements(const QList<CalcEng::ReplaceEdit> &edits, const QList<CalcEng::FindHit> &restyle,
                          const StylePatch &patch, const QString &undoText);
    // ---- Sheet grouping (calc_group_ops.cpp): Ctrl+click / Shift+click sheet tabs select
    // several; what is typed, formatted, cleared or resized on one is done on all of them as
    // ONE undo step. The state is each Sheet's isTabSelected (a lone selected tab is no group).
    [[nodiscard]] QList<qint32> groupedSheets() const;
    [[nodiscard]] bool isGrouped() const { return groupedSheets().size() >= 2; }
    // `sheets` become the group (the active one is always in it; fewer than two: ungrouped).
    // View state: no undo step.
    void setSheetGroup(const QList<qint32> &sheets);
    // After a load: a lone selection is dropped, a group gains the active sheet.
    void normalizeSheetGroup();
    // Fill ▸ Across Worksheets: `range` of the active sheet copied to the same cells of the other
    // grouped sheets — what: 0 All, 1 Contents, 2 Formats.
    FillOutcome fillAcrossSheets(const CalcEng::CellRange &range, int what);

    // Undo seam: the command object restores a snapshot through here so
    // dirty/content/structure notifications stay uniform.
    void applySnapshot(const WorkbookSnapshot &snapshot);
    // The half of applySnapshot that is not the rebuild: used when the
    // workbook already holds the snapshot's state (see WorkbookUndoCommand).
    void noteSnapshotApplied(const WorkbookSnapshot &snapshot);

    [[nodiscard]] QUndoStack *undoStack() { return &m_undoStack; }

    // Text seams shared by the view (formula bar, painting), the
    // clipboard and the find bar. Active sheet unless noted.
    [[nodiscard]] QString inputTextAt(const CalcEng::CellAddr &addr) const;
    [[nodiscard]] QString displayTextAt(qint32 sheet, const CalcEng::CellAddr &addr) const;
    [[nodiscard]] QString displayTextAt(const CalcEng::CellAddr &addr) const
    {
        return displayTextAt(m_activeSheet, addr);
    }

signals:
    // A typed value a data-validation rule refused. The window surfaces it;
    // silently dropping the input would look like the app lost a keystroke.
    void inputRejected(const CalcEng::CellAddr &addr, const QString &reason);
    // M78 (D-087): a value a Warning or Information rule questions. It is
    // in the cell (one undo step, "Set cell"); the window asks, and taking
    // it back is undoIfTop.
    void inputQuestioned(const CalcEng::CellAddr &addr, const QString &title, const QString &message,
                         bool warning);
    // Sheet list/count changed (undo of sheet insert, sheet insert);
    // windows rebuild their tab bars on this.
    void structureChanged();
    // A save that completed but could not carry everything (CSV holds one
    // sheet). The window surfaces it; silence here would be data loss the
    // user never heard about.
    void saveWarning(const QString &message);
    // An edit protection forbids (a locked cell, a locked structure) or a
    // wrong password. The window says why; nothing changed.
    void editRefused(const QString &message);

private:
    void pushUndo(const WorkbookSnapshot &before, const QString &text);
    // A new sheet before the active one ("Sheet<N>"), active; its index.
    qint32 insertSheetBeforeActive();
    // The common tail of the pivot edits: an undo step, or a refusal.
    bool finishPivotEdit(const WorkbookSnapshot &before, bool done, const QString &undoText, const QString &error);
    // Cache-wide edits must authorize every dependent report, including reports
    // on sheets other than the active sheet. The query emits no reentrant signal.
    [[nodiscard]] QString pivotProtectionProblem(const CalcEng::PivotRef &ref, bool sharedCache) const;
    bool refusePivotOperation(const CalcEng::PivotRef &ref, bool sharedCache = false);
    bool finishPivotCacheEdit(const WorkbookSnapshot &before, bool done, const QString &text, const QString &error);
    bool tryPivotItemInput(const QList<QPair<CalcEng::CellAddr, QString>> &edits);
    // restyleRange's work without its undo step (a link's look joins the
    // link's step).
    void restyleCells(const CalcEng::CellRange &range, const StylePatch &patch,
                      CalcEng::LineKind kind = CalcEng::LineKind::Cells);
    // M78: the value typed input would give at `addr` (a formula's result).
    [[nodiscard]] CalcEng::Value inputValueAt(const CalcEng::CellAddr &addr, const QString &input) const;

    // D-145: prepare indexed writes, check all targets and authorize all ranges,
    // then commit one batch/Undo without changing the visible active sheet.
    [[nodiscard]] QList<qint32> editingSheets() const;
    bool commitEditPlan(const WorkbookEditPlan &, const QString &undoText, QString *error = nullptr);
    CalcEng::Workbook m_workbook;
    CalcEditAccess *m_editAccess;
    // Staging area for the worker-thread load (loadStaged writes it off the
    // GUI thread, adoptStagedLoad moves it in on the GUI thread; the host
    // never starts a second load while one is staged).
    CalcEng::Workbook m_staged;
    QStringList m_stagedWarnings;
    QStringList m_openWarnings;
    qint32 m_activeSheet = 0;
    QUndoStack m_undoStack;
};

// A partial update to the CellStyle of every cell in a range: each set
// field overrides, fg/bg accept a nested optional to also *clear* a color.
// Setting `bg` is a solid fill of that colour (patterns and gradients go);
// clearing it is "No Fill".
struct StylePatch {
    std::optional<bool> bold;
    std::optional<bool> italic;
    std::optional<CalcEng::Underline> underline; // `= true` is a single underline
    std::optional<bool> strikeout;
    std::optional<CalcEng::FontScript> script;
    std::optional<int> alignment;
    std::optional<int> vAlign;
    std::optional<QString> numberFormat;
    std::optional<QString> fontFamily;
    std::optional<qreal> fontSize;
    std::optional<std::optional<CalcEng::Rgb>> fg;
    std::optional<std::optional<CalcEng::Rgb>> bg;
    std::optional<bool> wrap;
    // M99 (D-115): Excel's indent (an absolute value, or a step added to what
    // each cell has — Increase / Decrease Indent), the angle in Excel's
    // encoding, shrink to fit.
    std::optional<int> indent;
    std::optional<int> indentStep;
    std::optional<int> rotation;
    std::optional<bool> shrinkToFit;
    // Cell protection (M66): in force once the sheet is protected.
    std::optional<bool> locked;
    std::optional<bool> hiddenFormula;
};

// A StylePatch laid over one format (the engine of restyleRange).
void applyStylePatch(CalcEng::CellStyle *style, const StylePatch &patch);

// What a Borders command does (applyBorders): each edge it names is set to
// a line — a style None clears it — and the ones it leaves out stay. The
// outside edges bound the selection; the inside ones run between its cells.
struct BorderPlan {
    std::optional<CalcEng::BorderEdge> left;
    std::optional<CalcEng::BorderEdge> right;
    std::optional<CalcEng::BorderEdge> top;
    std::optional<CalcEng::BorderEdge> bottom;
    std::optional<CalcEng::BorderEdge> insideVertical;
    std::optional<CalcEng::BorderEdge> insideHorizontal;
    std::optional<CalcEng::BorderEdge> diagonalUp;
    std::optional<CalcEng::BorderEdge> diagonalDown;
    bool clearAll = false; // No Border: every edge and diagonal of the selection, and the shared edges beyond
};

} // namespace QindaOffice::Apps::QindaCalc
