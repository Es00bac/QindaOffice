// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// The QindaCalc window's host (conversion plan §5.2): the workbook
// document, the sheet list, the formula bar and name box, the Insert /
// Format / Data / Sheet command sets, find and replace, the print
// paginator and the assistant. The QML window (qml/CalcWindow.qml)
// renders the grid through a SpreadsheetItem the host is handed at
// start-up (attachGrid). Every dialog is a request signal the window
// answers through an invokable; the host holds no widgets.
//
// Files: calc_host.cpp (document, sheets, grid, status, name box),
// calc_host_structure.cpp (rows/columns/merge/borders/sort/fill/AutoSum/
// freeze/sheets + the menus), calc_host_rules.cpp (conditional formatting,
// validation, autofilter, comments), calc_host_format.cpp (the cell format
// commands and the strip's combos), calc_host_text.cpp (find/replace,
// templates, print, charts), calc_host_ai.cpp (the assistant),
// calc_host_tables.cpp (Excel tables and the chart sheet view, M69).

#include "assistant_controller.h"
#include "calc_formulas.h"
#include "calc_charts.h"
#include "calc_pictures.h"
#include "calc_shapes.h"
#include "calc_selectors.h"
#include "calc_format_cells.h"
#include "calc_editing.h"
#include "calc_solver.h"
#include "calc_sparklines.h"
#include "calc_analysis.h"
#include "calc_links.h"
#include "calc_queries.h"
#include "calc_review.h"
#include "calc_view_tools.h"
#include "calc_workbook_tools.h"
#include "calc_templates.h"
#include "calc_quick_analysis.h"
#include "document_host.h"
#include "filter_apply.h"
#include "spreadsheet_document.h"
#include "spreadsheet_item.h"

#include <QPageLayout>
#include <QPointer>
#include <QUrl>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

#include <functional>
#include <memory>
#include <optional>

namespace QindaOffice::Ai {
class ModelCatalog;
}

namespace QindaOffice::Apps::QindaCalc {

class CalcSpelling;
class CalcMacros; // M114 (calc_macros.h): kept out of this header, which most of the app includes

class CalcHost : public Quick::DocumentHost {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Created by the application.")
    Q_MOC_INCLUDE("calc_macros.h")
    Q_MOC_INCLUDE("calc_spelling.h")
    Q_PROPERTY(QStringList sheetNames READ sheetNames NOTIFY sheetsChanged)
    Q_PROPERTY(int activeSheet READ activeSheet WRITE setActiveSheet NOTIFY sheetsChanged)
    Q_PROPERTY(QString cursorText READ cursorText NOTIFY cursorChanged)
    Q_PROPERTY(QString formulaText READ formulaText NOTIFY cursorChanged)
    Q_PROPERTY(QStringList fontFamilies READ fontFamilies CONSTANT)
    Q_PROPERTY(QStringList fontSizes READ fontSizes CONSTANT)
    Q_PROPERTY(QVariantList numberFormats READ numberFormats CONSTANT)
    Q_PROPERTY(QString cellFontFamily READ cellFontFamily NOTIFY cursorChanged)
    Q_PROPERTY(QString cellFontSize READ cellFontSize NOTIFY cursorChanged)
    Q_PROPERTY(int cellNumberFormatIndex READ cellNumberFormatIndex NOTIFY cursorChanged)
    Q_PROPERTY(bool chartsAvailable READ chartsAvailable CONSTANT)
    // [{index, title, kindId, anchorRow, anchorCol, widthPx, heightPx}] —
    // the floating charts; a chart sheet's chart is not among them (M69).
    Q_PROPERTY(QVariantList charts READ charts NOTIFY chartsChanged)
    // M69 (D-078): the active sheet is a chart sheet, and the workbook's
    // index of the chart it shows in the grid's place (-1 when none; M105).
    Q_PROPERTY(bool chartSheetActive READ chartSheetActive NOTIFY chartSheetChanged)
    Q_PROPERTY(int chartSheetIndex READ chartSheetIndex NOTIFY chartSheetChanged)
    // M105 (D-122): the chart commands and dialogs (calc_charts.h).
    Q_PROPERTY(QindaOffice::Apps::QindaCalc::CalcCharts *chartTools READ chartTools CONSTANT)
    Q_PROPERTY(QindaOffice::Apps::QindaCalc::CalcSelectors *selectorTools READ selectorTools CONSTANT)
    Q_PROPERTY(QindaOffice::Apps::QindaCalc::CalcPictures *pictureTools READ pictureTools CONSTANT)
    Q_PROPERTY(QindaOffice::Apps::QindaCalc::CalcShapes *shapeTools READ shapeTools CONSTANT)
    Q_PROPERTY(QindaOffice::Ai::AssistantController *assistant READ assistant CONSTANT)
    // M74 (D-083): the cursor is in a PivotTable QindaCalc can change, and
    // the PivotTable Fields pane's model (calc_host_pivot_pane.cpp).
    Q_PROPERTY(bool pivotActive READ pivotActive NOTIFY pivotChanged)
    Q_PROPERTY(QVariantMap pivotPane READ pivotPane NOTIFY pivotChanged)
    // M78 (D-087): the Page Layout tab's paper sizes (calcPaperSize_<code>
    // ids, Excel's order) and Scale to Fit's state {fitToPage, fitToWidth,
    // fitToHeight, scale} for the ribbon's slots.
    Q_PROPERTY(QStringList paperSizeIds READ paperSizeIds CONSTANT)
    Q_PROPERTY(QVariantMap scaling READ scaling NOTIFY pageLayoutChanged)
    // M90 (D-098): Data ▸ Solver (calc_solver.h), sparklines (calc_sparklines.h).
    Q_PROPERTY(QindaOffice::Apps::QindaCalc::CalcSolver *solver READ solver CONSTANT)
    Q_PROPERTY(QindaOffice::Apps::QindaCalc::CalcSparklines *sparklines READ sparklines CONSTANT)
    Q_PROPERTY(QindaOffice::Apps::QindaCalc::CalcFormatCells *formatCells READ formatCells CONSTANT) // M107 (D-124)
    // M106 (D-123): Paste Special, AutoFill, cells, Go To, Find, grouping (calc_editing.h).
    Q_PROPERTY(QindaOffice::Apps::QindaCalc::CalcEditing *editing READ editing CONSTANT)
    // M90: Table Design's Table Name for the table under the cursor ("" outside one).
    Q_PROPERTY(QString tableName READ tableName NOTIFY cursorChanged)
    // M99 (D-115): the colour of each tab, in the strip's order ("#rrggbb", "" for none).
    Q_PROPERTY(QStringList sheetTabColors READ sheetTabColors NOTIFY sheetsChanged)
    // M103 (D-119): Data ▸ Edit Links and the update notice bar (calc_links.h).
    Q_PROPERTY(QindaOffice::Apps::QindaCalc::CalcLinks *links READ links CONSTANT)
    // M104 (D-121): the Formulas tab's controller (calc_formulas.h).
    Q_PROPERTY(QindaOffice::Apps::QindaCalc::CalcFormulas *formulas READ formulas CONSTANT)
    // M114 (D-131): macros — the Developer tab, the editor, security (calc_macros.h).
    Q_PROPERTY(QindaOffice::Apps::QindaCalc::CalcMacros *macros READ macros CONSTANT)
    // M106 (D-123): which of the tabs, in the strip's order, are selected as a group.
    Q_PROPERTY(QVariantList sheetGroupFlags READ sheetGroupFlags NOTIFY sheetsChanged)
    // M108 (D-125): Forecast Sheet and the Analysis ToolPak (calc_analysis.h);
    // From Text/CSV, Refresh and Connections (calc_queries.h).
    Q_PROPERTY(QindaOffice::Apps::QindaCalc::CalcAnalysis *analysis READ analysis CONSTANT)
    Q_PROPERTY(QindaOffice::Apps::QindaCalc::CalcQueries *queries READ queries CONSTANT)
    Q_PROPERTY(QindaOffice::Apps::QindaCalc::CalcSpelling *spelling READ spelling CONSTANT)
    Q_PROPERTY(QindaOffice::Apps::QindaCalc::CalcReview *review READ review CONSTANT)
    Q_PROPERTY(QindaOffice::Apps::QindaCalc::CalcViewTools *viewTools READ viewTools CONSTANT)
    Q_PROPERTY(QindaOffice::Apps::QindaCalc::CalcWorkbookTools *workbookTools READ workbookTools CONSTANT)
    Q_PROPERTY(QindaOffice::Apps::QindaCalc::CalcTemplates *templates READ templates CONSTANT)
    Q_PROPERTY(QindaOffice::Apps::QindaCalc::CalcQuickAnalysis *quickAnalysis READ quickAnalysis CONSTANT)
    Q_PROPERTY(QStringList templateActionIds READ templateActionIds NOTIFY templatesChanged)
public:
    CalcHost();
    ~CalcHost() override;

    // GUI-thread save/export preparation: flush native editor drafts through
    // their normal transactions. False preserves refusal/cancellation.
    [[nodiscard]] bool prepareDocumentOutput();
    [[nodiscard]] SpreadsheetDocument *spreadsheetDocument() const { return m_document; }
    [[nodiscard]] SpreadsheetItem *grid() const { return m_grid; }

    // The QML grid item, once (CalcGrid.qml's Component.onCompleted).
    Q_INVOKABLE void attachGrid(SpreadsheetItem *grid);
    // M82: View ▸ New Window's grid (CalcViewWindows.qml) — view only, on
    // the same document, repainted with every change; and the sheets it
    // may show (the visible worksheets, by name).
    Q_INVOKABLE void attachViewGrid(SpreadsheetItem *grid);
    Q_INVOKABLE QStringList viewableSheets() const;

    // ---- sheets ----
    // The tab strip is VISIBLE sheets only (hidden sheets have no tab,
    // Excel's model); every public index here is the strip's view index,
    // mapped to the engine's sheet index inside the host.
    [[nodiscard]] QStringList sheetNames() const;
    [[nodiscard]] int activeSheet() const;
    void setActiveSheet(int index);
    Q_INVOKABLE void moveSheet(int from, int to);
    Q_INVOKABLE void renameSheet(int index, const QString &name);
    Q_INVOKABLE void deleteSheetConfirmed(int index);
    // The sheet-tab context menu acts on the tab under the pointer.
    Q_INVOKABLE void activateSheetForMenu(int index);
    // Hide/Unhide Sheet (engine index space, called from the sheet menu
    // after activateSheetForMenu pinned the target).
    void setSheetHidden(bool hidden);
    Q_INVOKABLE void unhideSheets(const QString &name);

    // ---- formula bar and name box ----
    [[nodiscard]] QString cursorText() const;
    [[nodiscard]] QString formulaText() const;
    Q_INVOKABLE void commitFormulaBar(const QString &text);
    Q_INVOKABLE void commitNameBox(const QString &text);
    // M89 (D-097, calc_host_completion.cpp): Formula AutoComplete for the
    // formula bar — {from, to, entries: [{label, detail, iconName, insert,
    // kind}]} for the name at text position `position` (formula_completion.h).
    Q_INVOKABLE QVariantMap formulaCompletions(const QString &text, int position) const;

    // ---- format strip (calc_host_format.cpp) ----
    [[nodiscard]] QStringList fontFamilies() const;
    [[nodiscard]] QStringList fontSizes() const;
    [[nodiscard]] QVariantList numberFormats() const;
    [[nodiscard]] QString cellFontFamily() const;
    [[nodiscard]] QString cellFontSize() const;
    [[nodiscard]] int cellNumberFormatIndex() const;
    Q_INVOKABLE void applyFontFamily(const QString &family);
    Q_INVOKABLE void applyFontSize(const QString &size);
    Q_INVOKABLE void applyNumberFormat(int index);
    Q_INVOKABLE void applyTextColor(const QColor &color);
    Q_INVOKABLE void applyFillColor(const QColor &color);
    // M99 (D-115): the colour dialogs' answers — the sheet's tab colour, and
    // the line colour the Borders commands draw with.
    Q_INVOKABLE void applyTabColor(const QColor &color);
    Q_INVOKABLE void applyBorderColor(const QColor &color);
    [[nodiscard]] QStringList sheetTabColors() const;
    [[nodiscard]] QVariantList sheetGroupFlags() const;

    // ---- structure dialog answers (calc_host_structure.cpp) ----
    Q_INVOKABLE void applyRowHeight(qreal px);
    Q_INVOKABLE void applyColumnWidth(qreal px);

    // ---- rule dialog answers (calc_host_rules.cpp) ----
    // Rules as maps: {range:"A1:B9", op:int, first, second, text,
    // background:"#rrggbb"|"", foreground, bold, italic}.
    Q_INVOKABLE QVariantList condFormatRules() const;
    Q_INVOKABLE void setCondFormatRules(const QVariantList &rules);
    Q_INVOKABLE QString selectionRangeText() const;
    // {kind:int(-1 = none), min, max, list:"a, b", message}
    Q_INVOKABLE QVariantMap validationAtCursor() const;
    Q_INVOKABLE void setValidationRule(const QVariantMap &rule);
    Q_INVOKABLE QString commentAtCursor() const;
    Q_INVOKABLE void setCommentText(const QString &text);
    Q_INVOKABLE void applyFilterValues(int column, const QStringList &kept);

    // ---- text (calc_host_text.cpp) ----
    // The picture picker's answer: anchored at the grid cursor, one undo
    // step. Takes the QML file URL, which is not a path until it is.
    Q_INVOKABLE void insertImageChosen(const QUrl &file);
    Q_INVOKABLE void loadTemplateResolved(const QString &path, const QString &choice);
    bool loadTemplatePath(const QString &path, QString *error) override;
    bool opensAsTemplate(const QString &path) const override;
    // ---- charts ----
    [[nodiscard]] bool chartsAvailable() const;
    [[nodiscard]] QVariantList charts() const;
    [[nodiscard]] CalcCharts *chartTools() const { return m_charts; }
    [[nodiscard]] CalcSelectors *selectorTools() const { return m_selectors; }
    CalcPictures *pictureTools() const { return m_pictures; }
    CalcShapes *shapeTools() const { return m_shapes; }
    // ---- tables and chart sheets (calc_host_tables.cpp, M69) ----
    [[nodiscard]] bool chartSheetActive() const;
    [[nodiscard]] int chartSheetIndex() const;

    [[nodiscard]] Ai::AssistantController *assistant() const { return m_assistant; }
    [[nodiscard]] CalcSolver *solver() const { return m_solver; }
    [[nodiscard]] CalcSparklines *sparklines() const { return m_sparklines; }
    [[nodiscard]] CalcLinks *links() const { return m_links; }
    [[nodiscard]] CalcFormulas *formulas() const { return m_formulas; }
    [[nodiscard]] CalcMacros *macros() const { return m_macros; }
    [[nodiscard]] CalcFormatCells *formatCells() const { return m_formatCells; }
    [[nodiscard]] CalcEditing *editing() const { return m_editing; }
    // M106 (D-123): the title says "[Group]" while sheets are grouped.
    [[nodiscard]] QString title() const override;
    [[nodiscard]] CalcAnalysis *analysis() const { return m_analysis; }
    [[nodiscard]] CalcQueries *queries() const { return m_queries; }
    [[nodiscard]] CalcSpelling *spelling() const { return m_spelling; }
    [[nodiscard]] CalcReview *review() const { return m_review; }
    [[nodiscard]] CalcViewTools *viewTools() const { return m_viewTools; }
    [[nodiscard]] CalcWorkbookTools *workbookTools() const { return m_workbookTools; }
    [[nodiscard]] CalcQuickAnalysis *quickAnalysis() const { return m_quickAnalysis; }
    [[nodiscard]] CalcTemplates *templates() const { return m_templates; }
    [[nodiscard]] QStringList templateActionIds() const { return m_templateActionIds; }
    // ---- M90: Table Design (calc_host_m90.cpp): "" or Excel's message ----
    [[nodiscard]] QString tableName() const;
    Q_INVOKABLE QVariantList pivotCalculatedFields() const;
    Q_INVOKABLE QString applyPivotCalculatedField(const QString &name, const QString &formula);
    Q_INVOKABLE QVariantList pivotItemFields() const;
    Q_INVOKABLE QVariantList pivotItemRules() const;
    Q_INVOKABLE QVariantMap pivotItemSelection() const;
    Q_INVOKABLE QString applyPivotCalculatedItem(int field, int item, const QString &name, const QString &formula);
    Q_INVOKABLE QString deletePivotCalculatedItem(int field, int item);
    Q_INVOKABLE QString applyPivotItemCellFormula(const QString &formula);
    Q_INVOKABLE QString movePivotItemFormula(int from, int to);
    Q_INVOKABLE QVariantList recommendedPivots(const QString &source) const;
    Q_INVOKABLE QVariantList pivotReportFields() const;
    Q_INVOKABLE bool showPivotReportPages(int field);
    Q_INVOKABLE QVariantList pivotChartKinds() const;
    Q_INVOKABLE QString insertPivotChart(const QString &kindId);
    Q_INVOKABLE QString renameTableTo(const QString &name);
    Q_INVOKABLE QString resizeTableTo(const QString &range);
    Q_INVOKABLE QString tableRangeText() const;

    // ---- links, outline, protection (calc_host_features.cpp, M66) ----
    // The Link dialog's state for the cursor: {address, location, display,
    // tooltip, hasLink, sheets: [visible sheet names]}.
    Q_INVOKABLE QVariantMap linkAtCursor() const;
    // {address, location, display, tooltip}: a link over the selection.
    Q_INVOKABLE void applyLink(const QVariantMap &link);
    // Follows the link at a cell — its hyperlink, or a HYPERLINK() formula's
    // — inside the workbook (the cursor moves there) or out of it (through
    // the URL opener). False when there is nothing to follow.
    Q_INVOKABLE bool openLinkAt(int row, int col);
    // {password, formatCells, …: true = allowed}: Review ▸ Protect Sheet.
    Q_INVOKABLE void protectSheetWith(const QVariantMap &options);
    Q_INVOKABLE bool unprotectSheetWith(const QString &password);
    Q_INVOKABLE void protectWorkbookWith(const QString &password);
    Q_INVOKABLE bool unprotectWorkbookWith(const QString &password);
    // The outline gutter: a level button, and the +/- button of the group
    // at `level` whose button sits on `line` (its summary line, or its
    // first line when it has none).
    Q_INVOKABLE void showOutlineLevel(bool rows, int level);
    Q_INVOKABLE void toggleOutlineGroup(bool rows, int line, int level);
    // ---- PivotTables (calc_host_pivot*.cpp, M74) ----
    [[nodiscard]] bool pivotActive() const;
    // {active, readOnly, note, name, fields: [{index, name, checked, kind}],
    //  filters / columns / rows / values: [{position, field, caption}]}.
    [[nodiscard]] QVariantMap pivotPane() const;
    // The pane: the checkbox, a field dragged onto an area, an entry dragged
    // within or between areas, an entry taken off. Areas: "filters",
    // "columns", "rows", "values".
    Q_INVOKABLE void pivotToggleField(int field, bool on);
    Q_INVOKABLE void pivotAddField(int field, const QString &area, int position);
    Q_INVOKABLE void pivotMoveField(const QString &fromArea, int fromPosition, const QString &toArea, int toPosition);
    Q_INVOKABLE void pivotRemoveField(const QString &area, int position);
    // Insert ▸ PivotTable, Change Data Source, Move PivotTable:
    // {source, location, newSheet} in, the same out.
    Q_INVOKABLE QVariantMap pivotCreateState() const;
    Q_INVOKABLE bool insertPivotTableFrom(const QVariantMap &choice);
    Q_INVOKABLE bool changePivotSourceTo(const QString &source);
    Q_INVOKABLE bool movePivotTo(const QString &location);
    // The dialogs' states and answers (calc_host_pivot_fields.cpp).
    Q_INVOKABLE QVariantMap pivotValueFieldState(int dataIndex) const;
    Q_INVOKABLE QStringList pivotBaseItems(int field) const;
    Q_INVOKABLE void applyValueFieldSettings(int dataIndex, const QVariantMap &settings);
    Q_INVOKABLE QVariantMap pivotFieldState(int field) const;
    Q_INVOKABLE void applyFieldSettings(int field, const QVariantMap &settings);
    Q_INVOKABLE QVariantMap pivotFilterState(int field) const;
    Q_INVOKABLE void applyPivotFilter(int field, const QVariantMap &filter);
    Q_INVOKABLE QVariantMap pivotGroupState(int field) const;
    Q_INVOKABLE void applyPivotGroup(int field, const QVariantMap &group);
    Q_INVOKABLE QVariantMap pivotOptionsState() const;
    Q_INVOKABLE void applyPivotOptions(const QVariantMap &options);
    // ---- M78 (D-087): Page Layout (calc_host_pagelayout.cpp) ----
    // Page Setup's state for the active sheet: {orientation, paperSize,
    // papers:[{code,name}], fitToPage, scale, fitToWidth, fitToHeight,
    // firstPageNumber ("" = Auto), margins {left,right,top,bottom,header,
    // footer} in inches, centerHorizontally, centerVertically, header /
    // footer parts {oddHeader:{left,center,right}, …}, differentOddEven,
    // differentFirst, scaleWithDoc, alignWithMargins, presets:[{code,label}],
    // printArea, titleRows ("$1:$2"), titleCols ("$A:$B"), gridLines,
    // headings, blackAndWhite, draft, overThenDown, cellComments, errors}.
    [[nodiscard]] QStringList paperSizeIds() const;
    [[nodiscard]] QVariantMap scaling() const;
    Q_INVOKABLE QVariantMap pageSetupState() const;
    // The dialog's answer: one undo step. Returns "" or what is wrong
    // (Excel's messages for a print area or titles it cannot read).
    Q_INVOKABLE QString applyPageSetup(const QVariantMap &state);
    // The ribbon's Scale to Fit slots: pages wide / tall (0 = Automatic)
    // and the scale percent (Adjust to).
    Q_INVOKABLE void setFitTo(int width, int height);
    Q_INVOKABLE void setScalePercent(int percent);
    // The Header & Footer preview text of a code for the dialog (fields
    // filled in for page 1).
    Q_INVOKABLE QString headerFooterPreview(const QString &left, const QString &center, const QString &right) const;
    // ---- M78: What-If Analysis (calc_host_whatif.cpp) ----
    // Goal Seek: {setCell, changingCell} prefilled from the cursor.
    Q_INVOKABLE QVariantMap goalSeekState() const;
    // Runs it and keeps the workbook as Goal Seek leaves it until
    // finishGoalSeek: {ok, error, found, setCell, target, current, iterations}.
    Q_INVOKABLE QVariantMap runGoalSeek(const QString &setCell, double target, const QString &changingCell);
    // Goal Seek Status: OK keeps the value (one undo step), Cancel restores.
    Q_INVOKABLE void finishGoalSeek(bool keep);
    // Scenario Manager: [{name, cells, comment, hidden, locked}] of the active sheet.
    Q_INVOKABLE QVariantList scenarioList() const;
    // {name, cells: "B1,B2", values: [..], comment, locked, hidden} of one
    // scenario (index -1: a new one over the selection, with its values).
    Q_INVOKABLE QVariantMap scenarioState(int index) const;
    // The current values of `cells` ("B1,B2" or "B1:B2").
    Q_INVOKABLE QStringList scenarioCellValues(const QString &cells) const;
    // Add (index -1) or edit: "" or Excel's message; one undo step.
    Q_INVOKABLE QString saveScenario(int index, const QVariantMap &scenario);
    Q_INVOKABLE void deleteScenario(int index);
    Q_INVOKABLE QString showScenarioAt(int index);
    // Summary: a new "Scenario Summary" sheet for `resultCells` ("B5,B6").
    Q_INVOKABLE QString scenarioSummaryFor(const QString &resultCells);
    // Data Table over the selection with the input cells ("" = none).
    Q_INVOKABLE QString createDataTable(const QString &rowInput, const QString &colInput);
    // ---- M78: Data Tools (calc_host_datatools.cpp) ----
    // Text to Columns: {lines (the selected column's texts, first 200),
    // destination, breaks (guessed fixed widths)}; the preview of options;
    // the answer ("" done, "confirm" = destination not empty and
    // `overwrite` false, else what is wrong).
    Q_INVOKABLE QVariantMap textToColumnsState() const;
    Q_INVOKABLE QVariantList textToColumnsPreview(const QVariantMap &options) const;
    Q_INVOKABLE QString applyTextToColumns(const QVariantMap &options, bool overwrite);
    // Remove Duplicates: {range, header, columns: [{index, name}]}; the answer
    // is Excel's message ("2 duplicate values found and removed; 5 unique values remain.").
    Q_INVOKABLE QVariantMap removeDuplicatesState(bool header) const;
    Q_INVOKABLE QString applyRemoveDuplicates(const QVariantList &columns, bool header);
    // Consolidate: {function, references: [], topRow, leftColumn, functions};
    // apply puts the block at the cursor ("" or what is wrong).
    Q_INVOKABLE QVariantMap consolidateState() const;
    Q_INVOKABLE QString applyConsolidate(const QVariantMap &options);
    // ---- M78: conditional formats (calc_host_condformat.cpp) ----
    // One rule as the New / Edit Formatting Rule dialog edits it (index -1:
    // a new rule over the selection); the answer: "" or what is wrong.
    Q_INVOKABLE QVariantMap condFormatRuleState(int index) const;
    Q_INVOKABLE QString saveCondFormatRule(int index, const QVariantMap &rule);
    // The rules Manage Rules lists that QindaCalc keeps as written.
    Q_INVOKABLE QVariantList keptRuleList() const;
    // The validation dialog's answer when the input is refused or
    // questioned (Warning: Yes keeps it; Information: OK keeps it).
    Q_INVOKABLE void answerQuestionedInput(bool keep);
    // ---- M82 (D-091): View ▸ Custom Views (calc_host_views.cpp) ----
    // The workbook's views [{name, guid}], in order; Add (the workbook and
    // this window as they are, as view `name` — one of that name is
    // replaced) and Show answer "" or what is wrong.
    Q_INVOKABLE QVariantList customViewList() const;
    Q_INVOKABLE QString addCustomView(const QString &name, bool printSettings, bool hiddenRowsCols);
    Q_INVOKABLE QString showCustomView(const QString &guid);
    Q_INVOKABLE void deleteCustomView(const QString &guid);
    // ---- M108 (D-125): the Data-tab tools. Each dialog's state, and its answer
    // applied as ONE undo step ("" or what is wrong). Sort and filter are
    // calc_host_sort.cpp / calc_host_filter.cpp, Advanced Filter and Subtotal
    // calc_host_advanced.cpp / calc_host_subtotal.cpp. ----
    Q_INVOKABLE QVariantMap sortDialogState() const;
    Q_INVOKABLE QVariantList sortColumns(const QVariantMap &state) const;
    Q_INVOKABLE QVariantMap sortKeyChoices(const QVariantMap &state, int key) const;
    Q_INVOKABLE QString applySort(const QVariantMap &state);
    // The AutoFilter dropdown of a header cell: its state, a choice applied
    // ({type: values | custom | between | top10 | dynamic | color | icon | clear}),
    // the Custom AutoFilter rows, sorting from the menu, Clear Filter From, Clear, Reapply.
    Q_INVOKABLE QVariantMap filterMenuState(int column) const;
    Q_INVOKABLE QString applyFilterChoice(int column, const QVariantMap &choice);
    Q_INVOKABLE QVariantMap customFilterState(int column) const;
    Q_INVOKABLE void sortFilterColumn(int column, const QVariantMap &how);
    Q_INVOKABLE void clearFilterColumn(int column);
    Q_INVOKABLE void clearAllFilters();
    Q_INVOKABLE void reapplyFilters();
    Q_INVOKABLE QVariantMap advancedFilterState() const;
    Q_INVOKABLE QString applyAdvancedFilter(const QVariantMap &options);
    Q_INVOKABLE QVariantMap subtotalState() const;
    Q_INVOKABLE QString applySubtotal(const QVariantMap &options);
    Q_INVOKABLE QString removeAllSubtotals();
    Q_INVOKABLE QVariantMap outlineSettingsState() const;
    Q_INVOKABLE void applyOutlineSettings(const QVariantMap &settings);
    // How a link leaves the app (default QDesktopServices::openUrl, which
    // goes through the desktop portal when sandboxed). Tests record here.
    void setUrlOpener(std::function<bool(const QUrl &)> opener) { m_openUrl = std::move(opener); }

signals:
    void sheetsChanged();
    void cursorChanged();
    void chartsChanged();
    void chartSheetChanged();
    // Dialogs the window answers (see the invokables above).
    void rowHeightRequested(qreal current);
    void columnWidthRequested(qreal current);
    void renameSheetRequested(int index, const QString &name);
    void deleteSheetRequested(int index, const QString &name);
    void unhideSheetRequested(const QStringList &hiddenNames);
    void condFormatRequested();
    void validationRequested();
    void commentRequested(const QString &cell, const QString &text);
    // The dropdown of the header cell clicked (the host remembers its row);
    // filterMenuState(column) has what it shows (M108, D-125).
    void filterMenuRequested(int column, qreal x, qreal y);
    void contextMenuRequested(qreal x, qreal y);
    void chartDialogRequested(const QString &initialRange);
    void flushEditorsRequested();
    void templatesChanged();
    void imageDialogRequested();
    void findRequested(bool replace);
    // M66: the Link dialog, and the protection dialogs (`needsPassword`
    // false: unprotect at once, nothing to ask).
    void linkDialogRequested();
    void protectSheetRequested();
    void protectWorkbookRequested();
    void unprotectRequested(bool workbook);
    void assistantToggleRequested(bool visible);
    // M74: the PivotTable dialogs ("create", "source", "move") and the pane.
    void pivotChanged();
    void pivotCreateRequested(const QString &mode);
    void pivotReportPagesRequested();
    void pivotChartRequested();
    void pivotValueFieldRequested(int dataIndex);
    void pivotFieldRequested(int field);
    void pivotFilterRequested(int field);
    void pivotGroupRequested(int field);
    void pivotOptionsRequested();
    void pivotFieldListToggleRequested(bool visible);
    // M78 (D-087): Page Setup ("page", "margins", "header", "sheet"), the
    // what-if and data-tool dialogs, a conditional-format rule (-1 new),
    // and a validation Warning / Information question after an input.
    void pageSetupRequested(const QString &tab);
    void goalSeekRequested();
    void scenarioManagerRequested();
    void dataTableRequested(const QString &selection);
    void textToColumnsRequested();
    void removeDuplicatesRequested();
    void consolidateRequested();
    void condFormatRuleRequested(int index);
    void inputQuestioned(const QString &title, const QString &message, bool warning);
    void pageLayoutChanged();
    void customViewsRequested(); // M82
    void tableRenameRequested();
    void pivotCalculatedRequested(); // M90: Table Design ▸ Rename / Resize Table
    void pivotCalculatedItemRequested();
    void pivotSolveOrderRequested();
    void tableResizeRequested();
    void viewWindowRequested();  // M82: View ▸ New Window
    void tabColorDialogRequested();    // M99: Tab Color ▸ More Colors…
    void sortDialogRequested();        // M108 (D-125): Data ▸ Sort
    void advancedFilterRequested();
    void subtotalRequested();
    void outlineSettingsRequested();
    void borderColorDialogRequested(); // M99: Line Color ▸ More Colors…

protected:
    [[nodiscard]] QString filterString() const override;
    [[nodiscard]] QString saveFilterString() const override;
    void applyPreferences() override;
    void documentReplaced() override;
    [[nodiscard]] bool preparePrintOutput() override { return prepareDocumentOutput(); }
    [[nodiscard]] Quick::PrintRenderCallback printRenderCallback() const override;
    // M78 (D-087): the sheet's paper and orientation (calc_print.cpp).
    [[nodiscard]] bool printPrefersLandscape() const override;
    [[nodiscard]] std::optional<QPageLayout> printPageLayout() const override;
    // M114 (D-131): Workbook_BeforeSave / BeforeClose, and Excel's question
    // before a workbook with macros is saved in a macro-free format
    // (calc_host_macros.cpp).
    [[nodiscard]] bool beforeSave(const QString &path, bool saveAs) override;
    [[nodiscard]] QString saveFormatQuestion(const QString &path) const override;
    [[nodiscard]] bool beforeClose() override;

private:
    // calc_host.cpp
    void wireEditCommands();
    void wireGrid();
    // View (tab-strip) index <-> engine sheet index. -1 when out of range.
    [[nodiscard]] qint32 engineSheetIndex(qint32 viewIndex) const;
    [[nodiscard]] qint32 viewSheetIndex(qint32 engineIndex) const;
    void updateSelectionStatus();
    void syncFromCursor();
    void goToRange(const CalcEng::RangeRef &ref);
    void commitInput(const CalcEng::CellAddr &addr, const QString &input);
    [[nodiscard]] CalcEng::CellRange selection() const;
    [[nodiscard]] CalcEng::CellAddr cursor() const;
    [[nodiscard]] const CalcEng::Sheet &sheet() const;
    void refreshGrid();
    // calc_host_structure.cpp
    void createStructureActions();
    void insertMenus();
    void syncStructureFromCursor();
    void sortSelection(bool ascending);
    void autoSum();
    void toggleFreeze(bool on);
    [[nodiscard]] CalcEng::CellRange blockAroundSelection() const;
    // calc_host_borders.cpp, calc_host_align.cpp (M99, D-115)
    void createBorderActions();
    void createAlignActions();
    void insertLookMenus();
    void syncLookFromCursor();
    void syncBordersFromState();
    void runBorders(const BorderPlan &plan, const QString &undoText);
    [[nodiscard]] CalcEng::BorderEdge borderLine(std::optional<CalcEng::BorderStyle> style = std::nullopt) const;
    [[nodiscard]] QList<Quick::MenuNode> bordersMenuNodes() const;
    // calc_host_rules.cpp
    void createRuleActions();
    void syncRulesFromCursor();
    void toggleFilter(bool on);
    // calc_host_format.cpp
    void createFormatActions();
    void syncFormatFromCursor();
    void applyPatch(const StylePatch &patch, const QString &undoText);
    // calc_host_text.cpp
    void createTextActions();
    void refreshTemplateActions();
    void loadTemplate(const QString &path);
    // calc_host_ai.cpp
    void createAssistant();
    // calc_host_features.cpp
    void createFeatureActions();
    void insertFeatureMenus();
    void syncFeaturesFromCursor();
    // calc_host_tables.cpp (M69)
    void createTableActions();
    void insertTableMenus();
    void syncTablesFromCursor();
    // True when `input` was an array formula ("{=…}") and has been entered.
    bool commitArrayInput(const CalcEng::CellAddr &addr, const QString &input);
    [[nodiscard]] CalcEng::OutlineAxis groupAxis() const;
    // calc_host_pivot*.cpp (M74)
    void createPivotActions();
    void insertPivotMenus();
    void syncPivotFromCursor();
    void wirePivotGrid();
    [[nodiscard]] CalcEng::PivotRef currentPivot() const;
    [[nodiscard]] qint32 pivotFieldAtCursor() const;
    void changeCurrentPivot(const SpreadsheetDocument::PivotChange &change, const QString &undoText);
    void sortPivot(bool ascending);
    QString runPivotItemCommand(const std::function<bool()> &operation);
    void groupAtCursor();
    [[nodiscard]] std::optional<CalcEng::PivotSource> pivotSourceFrom(const QString &text) const;
    [[nodiscard]] std::optional<QPair<qint32, CalcEng::CellAddr>> pivotPlaceFrom(const QString &text) const;
    // calc_host_pagelayout.cpp (M78)
    void createPageLayoutActions();
    void insertPageLayoutMenus();
    void syncPageLayoutFromCursor();
    void changePageSetup(const std::function<void(CalcEng::Sheet::PageSetup &)> &change, const QString &undoText);
    void refreshPageBreakView();
    // calc_host_whatif.cpp / calc_host_datatools.cpp / calc_host_condformat.cpp (M78)
    void createWhatIfActions();
    void createDataToolActions();
    void createCondFormatActions();
    void insertDataToolMenus();
    void syncDataToolsFromCursor();
    void flashFillAtCursor();
    void refreshInvalidCircles();
    void quickCondFormat(CalcEng::CondFormatRule rule, const QString &undoText);
    // calc_host_views.cpp (M82, D-091): View ▸ Split, New Window and
    // Custom Views.
    void createViewActions();
    void insertViewMenus();
    void syncViewsFromCursor();
    // A cell reference typed in a dialog ("B2", "$B$2", "Sheet1!B2") on the
    // active sheet; invalid when it is not one.
    [[nodiscard]] CalcEng::CellAddr cellFromText(const QString &text) const;
    [[nodiscard]] QList<CalcEng::CellAddr> cellsFromText(const QString &text) const;
    // calc_host_m90.cpp (M90, D-098): Solver, sparklines, table design,
    // calculated fields — their commands, menus and enabled state.
    friend class CalcSolver;
    friend class CalcSparklines;
    friend class CalcLinks;
    friend class CalcFormulas;
    friend class CalcMacros;
    // calc_host_charts.cpp (M105, D-122): the chart commands, the Chart menu,
    // the "chart" ribbon context and the grid's chart signals.
    friend class CalcCharts;
    friend class CalcSelectors;
    friend class CalcPictures;
    friend class CalcShapes;
    void createChartActions();
    void insertChartMenus();
    void syncChartsFromCursor();
    void wireChartGrid();
    friend class CalcFormatCells; friend class CalcCellStyles; friend class CalcTableStyles; friend class CalcFormatPainter; // M107
    friend class CalcEditing; // M106
    friend class CalcAnalysis;
    friend class CalcQueries;
    friend class CalcReview;
    friend class CalcViewTools;
    friend class CalcTemplates;
    void createM90Actions();
    void insertM90Menus();
    void syncM90FromCursor();
    // calc_host_m108.cpp (M108, D-125): the Data-tab tools' commands, menus
    // and enabled state; calc_host_sort.cpp / calc_host_filter.cpp.
    void createDataM108Actions();
    void insertDataM108Menus();
    void syncDataM108FromCursor();
    void createSortActions();
    void createFilterActions();
    void filterBySelectedCell(int kind);
    void createAdvancedFilterActions();
    void createSubtotalActions();
    void syncFilterActions();
    [[nodiscard]] std::optional<CalcEng::FilterView> filterViewForColumn(int column) const;
    [[nodiscard]] QString filterStatusText() const;

    SpreadsheetDocument *m_document = nullptr;
    bool m_preparingOutput = false;
    QPointer<SpreadsheetItem> m_grid;
    Ai::ModelCatalog *m_catalog = nullptr;
    Ai::AssistantController *m_assistant = nullptr;
    std::unique_ptr<Ai::DocumentContextProvider> m_aiContext;
    std::unique_ptr<Ai::EditApplier> m_aiApplier;
    std::unique_ptr<Ai::DocumentTools> m_aiTools; // D-058, calc_tools.h
    std::function<bool(const QUrl &)> m_openUrl;
    bool m_syncing = false;
    CalcEng::PivotRef m_lastPivot;          // the pivot the cursor was in (pivotChanged)
    CalcEng::PivotRef m_readOnlyPivotNoted; // the read-only pivot whose note was shown
    // M78 (D-087): the workbook before Goal Seek changed it (Cancel puts it
    // back, OK makes the change one undo step), and Circle Invalid Data on.
    std::shared_ptr<WorkbookSnapshot> m_goalSeekBefore;
    bool m_circlesOn = false;
    QString m_condPreset; // the rule kind a gallery command opens the rule dialog on
    CalcEng::BorderStyle m_borderStyle = CalcEng::BorderStyle::Thin; // M99: the line the Borders commands draw
    std::optional<CalcEng::StyleColor> m_borderColor;                // none: automatic
    CalcSolver *m_solver = nullptr;         // M90: Data ▸ Solver
    CalcSparklines *m_sparklines = nullptr; // M90: Insert ▸ Sparklines, the Sparkline tab
    CalcLinks *m_links = nullptr;           // M103: Data ▸ Edit Links, the update notice bar
    CalcFormulas *m_formulas = nullptr;     // M104: the Formulas tab
    CalcReview *m_review = nullptr;
    CalcViewTools *m_viewTools = nullptr;
    CalcWorkbookTools *m_workbookTools = nullptr;
    CalcQuickAnalysis *m_quickAnalysis = nullptr;
    CalcTemplates *m_templates = nullptr;
    QStringList m_templateActionIds;
    QHash<QString, QString> m_templateActionPaths;
    CalcSpelling *m_spelling = nullptr;
    CalcMacros *m_macros = nullptr;         // M114: macros and the Developer tab
    CalcPictures *m_pictures = nullptr;
    CalcShapes *m_shapes = nullptr;
    CalcSelectors *m_selectors = nullptr;
    CalcCharts *m_charts = nullptr;         // M105: Chart Design and Format, Insert ▸ Chart
    CalcFormatCells *m_formatCells = nullptr; // M107: Format Cells, Cell Styles, table styles, Format Painter
    CalcEditing *m_editing = nullptr;       // M106: everyday editing (calc_editing.h)
    CalcAnalysis *m_analysis = nullptr;     // M108: Forecast Sheet, Data Analysis
    CalcQueries *m_queries = nullptr;       // M108: From Text/CSV, Refresh, Connections
    int m_filterHeaderRow = -1;             // M108: the header row of the dropdown last opened
};

} // namespace QindaOffice::Apps::QindaCalc
