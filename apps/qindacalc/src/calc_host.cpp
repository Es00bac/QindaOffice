// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_host.h"
#include "calc_options.h"
#include "calc_spelling.h"
#include "calc_macros.h"

#include "calc_clipboard.h"
#include "calc_formulas.h"
#include "spreadsheet_item.h"
#include "standard_actions.h"

#include "defined_names.h"
#include "parser.h"
#include "preferences.h"
#include "sheet.h"

#include <QClipboard>
#include <QGuiApplication>
#include <QLocale>
#include <QMimeData>
#include <QRegularExpression>
#include <QUndoStack>

#include <algorithm>

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;
using Quick::ActionEntry;
namespace ActionId = Quick::ActionId;

namespace {

// A name the workbook can hold: identifier-shaped and not something the
// engine would read as a reference (or the name would shadow a real cell).
bool isDefinableName(const QString &text)
{
    static const QRegularExpression shape(QStringLiteral("^[A-Za-z_][A-Za-z0-9_.]*$"));
    if (!shape.match(text).hasMatch() || text.size() > 255) {
        return false;
    }
    const ParseResult parsed = parseFormula(text);
    return !(parsed.root && parsed.root->kind == Node::Kind::Ref);
}

} // namespace

CalcHost::CalcHost()
    : m_document(new SpreadsheetDocument)
{
    setDocument(m_document);
    createFormatActions();
    createStructureActions();
    createBorderActions();     // Borders, line style and colour (M99)
    createAlignActions();      // alignment, indent, orientation, tab colour (M99)
    createRuleActions();
    createTextActions();
    createFeatureActions(); // links, outline, protection (M66)
    createTableActions();   // tables, the chart sheet view (M69)
    createPivotActions();   // PivotTables (M74)
    createPageLayoutActions(); // Page Layout, Page Break Preview (M78)
    createWhatIfActions();     // Goal Seek, scenarios, data tables (M78)
    createDataToolActions();   // Text to Columns, Flash Fill, … (M78)
    createCondFormatActions(); // every conditional-format command (M78)
    createViewActions();       // Split, New Window, Custom Views (M82)
    createM90Actions();        // Solver, sparklines, table design (M90)
    createDataM108Actions();   // Sort, filter menus, Subtotal, Forecast, ToolPak, text queries (M108)
    m_links = new CalcLinks(this); // Edit Links (M103, D-119)
    m_links->createActions(actions());
    m_formulas = new CalcFormulas(this); // the Formulas tab (M104, D-121)
    m_formulas->createActions(actions());
    m_macros = new CalcMacros(this); // M114: the Developer tab (calc_macros.h)
    m_macros->createActions(actions());
    connect(this, &DocumentHost::saveFinished, m_macros, [this](bool ok) {
        if (ok) m_macros->saved();
    });
    createChartActions();      // Chart Design and Format (M105)
    m_selectors = new CalcSelectors(this); m_selectors->createActions(actions());
    m_pictures = new CalcPictures(this); m_pictures->createActions();
    m_shapes = new CalcShapes(this); m_shapes->createActions();
    m_formatCells = new CalcFormatCells(this);
    m_formatCells->createAll(actions()); // Format Cells, styles, Format Painter, the Format menu (M107)
    m_editing = new CalcEditing(this); // Paste Special, AutoFill, cells, Go To, Find, grouping (M106)
    m_editing->createActions(actions());
    m_viewTools = new CalcViewTools(this);
    m_viewTools->createActions();
    m_workbookTools = new CalcWorkbookTools(this);
    m_workbookTools->createActions();
    m_templates = new CalcTemplates(this);
    m_templates->createActions();
    m_quickAnalysis = new CalcQuickAnalysis(this);
    m_quickAnalysis->createActions();
    m_review = new CalcReview(this);
    m_review->createActions(actions());
    m_spelling = new CalcSpelling(this);
    m_spelling->createActions(actions());
    createAssistant();
    insertMenus();
    insertLookMenus();         // M99
    insertFeatureMenus();
    m_review->insertMenus(menuTree());
    m_spelling->insertMenus(menuTree());
    insertTableMenus();
    insertPivotMenus();
    insertPageLayoutMenus();
    insertDataToolMenus();
    insertViewMenus();
    m_viewTools->insertMenus();
    m_workbookTools->insertMenus();
    m_templates->insertMenus();
    insertM90Menus();
    insertDataM108Menus();
    m_links->insertMenus(menuTree());
    m_formulas->insertMenus(menuTree());
    m_macros->insertMenus(menuTree());
    insertChartMenus();
    m_quickAnalysis->insertMenus();
    m_selectors->insertMenus(menuTree());
    m_pictures->insertMenus();
    m_shapes->insertMenus();
    m_formatCells->insertAllMenus(menuTree()); // M107
    m_editing->insertMenus(menuTree());
    wireEditCommands();
    // Undo of a sheet insert/delete (or a load) changes the sheet list.
    connect(m_document, &SpreadsheetDocument::structureChanged, this, [this] {
        emit titleChanged(); // [Group] (M106)
        emit sheetsChanged();
        refreshGrid();
        emit chartsChanged();
        syncFromCursor();
    });
    // Data edits change what charts show: their CONTENTS re-render, the
    // windows stay where the user put them (chartsChanged is a refresh).
    connect(m_document, &SpreadsheetDocument::contentChanged, this, [this] {
        emit chartsChanged();
        if (m_macros) m_macros->contentChanged(); // M114: undone code, Worksheet_Calculate
    });
    // A lossy-but-successful save (CSV keeps one sheet) has to be visible.
    connect(m_document, &SpreadsheetDocument::saveWarning, this,
            [this](const QString &text) { showStatusMessage(text, 12000); });
    // Protection said no (M66): say why, and show what is really there.
    connect(m_document, &SpreadsheetDocument::editRefused, this, [this](const QString &text) {
        showStatusMessage(text, 10000);
        refreshGrid();
    });
    // A value a Warning or Information rule questions (M78): the window asks.
    connect(m_document, &SpreadsheetDocument::inputQuestioned, this,
            [this](const CellAddr &, const QString &title, const QString &message, bool warning) {
                refreshGrid();
                emit inputQuestioned(title, message, warning);
            });
    // A value a validation rule refused must SAY so.
    connect(m_document, &SpreadsheetDocument::inputRejected, this,
            [this](const CellAddr &addr, const QString &reason) {
                showStatusMessage(tr("%1 only accepts %2").arg(addrText(addr), reason), 8000);
                refreshGrid();
            });
    finalizeHost();
    updateSelectionStatus();
}

CalcHost::~CalcHost()
{
    // AGENT-GUARD: macros go first, while the document they detach their
    // functions from still exists (as a QObject child they would be
    // deleted after this class's members).
    delete m_macros;
    m_macros = nullptr;
}

const Sheet &CalcHost::sheet() const
{
    return m_document->workbook()->sheetAt(m_document->activeSheet());
}

CellRange CalcHost::selection() const
{
    if (m_grid != nullptr) {
        return m_grid->selectionRange();
    }
    return {{0, 0}, {0, 0}};
}

CellAddr CalcHost::cursor() const
{
    return m_grid != nullptr ? m_grid->cursorCell() : CellAddr{0, 0};
}

void CalcHost::refreshGrid()
{
    if (m_grid != nullptr) {
        m_viewTools->syncWindowView();
        m_grid->refreshAll();
    }
}

void CalcHost::attachGrid(SpreadsheetItem *grid)
{
    m_grid = grid;
    if (grid == nullptr) {
        return;
    }
    grid->setDocument(m_document);
    wireGrid();
    m_formatCells->attachGrid(grid); // M107: the Format Painter paints where a selection ends
    m_editing->attachGrid(grid); // M106: the fill handle, drag-and-drop
    applyPreferences();
    syncFromCursor();
    updateSelectionStatus();
}

void CalcHost::wireGrid()
{
    connect(m_grid, &SpreadsheetItem::cursorChanged, this, [this] {
        syncFromCursor();
        emit cursorChanged();
    });
    connect(m_grid, &SpreadsheetItem::selectionChanged, this, [this](const CellRange &range) {
        updateSelectionStatus();
        if (m_quickAnalysis) { m_quickAnalysis->clearPreview(); m_quickAnalysis->sync(); emit m_quickAnalysis->dismissed(); }
        if (m_macros) m_macros->selectionMoved(m_document->activeSheet(), range); // M114: Worksheet_SelectionChange
    });
    connect(m_grid, &SpreadsheetItem::editCommitted, this, &CalcHost::commitInput);
    connect(m_grid, &SpreadsheetItem::backgroundDecodeFailed, this, [this](const QString &message) { showStatusMessage(message, 8000); });
    connect(m_grid, &SpreadsheetItem::clearRequested, this, [this](const CellRange &) {
        if (m_selectors && !m_selectors->current().isNull()) {
            const auto error = m_selectors->remove(); if (!error.isEmpty()) showStatusMessage(error, 8000); return;
        }
        // The Delete key clears the contents of every selected area and keeps the formats (M106).
        const QList<CellRange> areas = m_editing->areas();
        m_document->clearAreas(areas, ClearWhat::Contents);
        refreshGrid();
        // M114: Worksheet_Change for what was cleared — once per area, as the
        // object model has no multi-area Range (Excel passes them as one Target).
        for (const CellRange &area : areas) {
            if (m_macros) m_macros->cellsEdited(m_document->activeSheet(), area);
        }
    });
    connect(m_grid, &SpreadsheetItem::columnWidthChanged, this, [this](int col, qreal px) {
        m_document->setColumnWidths({qint32(col)}, px);
        refreshGrid();
    });
    connect(m_grid, &SpreadsheetItem::rowHeightChanged, this, [this](int row, qreal px) {
        m_document->setRowHeights({qint32(row)}, px);
        refreshGrid();
    });
    connect(m_grid, &SpreadsheetItem::contextMenuRequested, this, &CalcHost::contextMenuRequested);
    connect(m_grid, &SpreadsheetItem::filterButtonClicked, this, [this](int row, int column, qreal x, qreal y) {
        // M108 (D-125): the dropdown's state is built when it opens (calc_host_filter.cpp).
        m_filterHeaderRow = row;
        emit filterMenuRequested(column, x, y);
    });
    connect(m_grid, &SpreadsheetItem::zoomChanged, this, [this] { m_viewTools->gridZoomChanged(); updateSelectionStatus(); });
    connect(m_grid, &SpreadsheetItem::pageHeaderFooterRequested, this, [this] { emit pageSetupRequested(QStringLiteral("header")); });
    // M82: a split bar dragged away (or a sheet with its own split shown).
    connect(m_grid, &SpreadsheetItem::splitChanged, this, [this] { syncViewsFromCursor(); });
    // M66 (D-075): Ctrl+click follows a link; the outline gutter's buttons.
    connect(m_grid, &SpreadsheetItem::linkActivated, this, [this](int row, int col) {
        static_cast<void>(openLinkAt(row, col));
    });
    connect(m_grid, &SpreadsheetItem::outlineLevelClicked, this, &CalcHost::showOutlineLevel);
    wirePivotGrid(); // M74: a double click on a PivotTable value drills down
    m_formulas->gridAttached(m_grid); // M104: arrows, error indicators, range picking
    m_pictures->wireGrid();
    m_shapes->wireGrid();
    wireChartGrid(); // M105: a chart selected, moved, resized, deleted on the sheet
    m_selectors->wireGrid();
    connect(m_grid, &SpreadsheetItem::outlineToggled, this, &CalcHost::toggleOutlineGroup);
}

void CalcHost::syncFromCursor()
{
    if (m_grid == nullptr) {
        return;
    }
    syncFormatFromCursor();
    syncStructureFromCursor();
    syncRulesFromCursor();
    syncFeaturesFromCursor();
    syncTablesFromCursor();
    syncPivotFromCursor();
    syncPageLayoutFromCursor(); // M78
    syncDataToolsFromCursor();  // M78
    syncViewsFromCursor();      // M82
    m_viewTools->sync();        // M113
    m_workbookTools->sync();
    syncM90FromCursor();        // M90
    syncDataM108FromCursor();   // M108
    m_links->sync(actions());   // M103: Edit Links needs a link
    m_syncing = true;
    m_formulas->sync(actions()); // M104
    m_syncing = false;
    syncChartsFromCursor();     // M105
    m_formatCells->sync(actions()); // M107
    m_editing->sync(actions()); // M106
    m_review->sync(actions()); // M111
    m_pictures->sync();
    m_shapes->sync();
    const bool selector = m_selectors->sync(actions());
    auto contexts = ribbonContexts(); contexts.removeAll(QStringLiteral("selector"));
    if (selector) contexts.append(QStringLiteral("selector"));
    setRibbonContexts(contexts);
    m_quickAnalysis->sync();
}

void CalcHost::commitInput(const CellAddr &addr, const QString &typed)
{
    const QString input = CalcOptions::instance().correctedInput(typed);
    const qsizetype links = m_document->workbook()->externalLinks.size();
    if (!commitArrayInput(addr, input)) { // "{=…}" (M69, calc_host_tables.cpp)
        m_document->applyInput(addr, input);
    }
    refreshGrid();
    // A typed reference to another workbook makes a link; its file is read
    // only when the user asks (M103, D-119).
    if (m_document->workbook()->externalLinks.size() > links) {
        showStatusMessage(tr("Linked to another workbook. Use Data ▸ Edit Links ▸ Update Values to read its values."), 10000);
    }
    if (m_macros) m_macros->cellsEdited(m_document->activeSheet(), {addr, addr}); // M114: Worksheet_Change
}

void CalcHost::documentReplaced()
{
    m_viewTools->syncWindowView(true);
    m_formulas->resetSession(); // M104
    if (m_document->activeSheet() >= m_document->workbook()->sheetCount()) {
        m_document->setActiveSheet(0);
    }
    emit sheetsChanged();
    refreshGrid();
    emit chartsChanged();
    if (m_grid != nullptr) {
        m_grid->setCursorCell(sheet().cursor());
    }
    syncFromCursor();
    updateSelectionStatus();
    // What the file holds that a save cannot keep, said once (D-069, D-075).
    const QStringList warnings = m_document->openWarnings();
    if (!warnings.isEmpty()) {
        showStatusMessage(warnings.join(QLatin1Char(' ')), 15000);
    }
    m_links->documentOpened(); // links to other workbooks: ask before reading any (M103)
    if (m_macros) m_macros->documentReplaced(); // M114: consent is withdrawn for a new document
    m_queries->documentOpened(); // text queries that refresh by themselves: ask before reading any (M108)
}

// ---- sheets --------------------------------------------------------------------

qint32 CalcHost::engineSheetIndex(qint32 viewIndex) const
{
    const Workbook *wb = m_document->workbook();
    for (qint32 i = 0; i < wb->sheetCount(); ++i) {
        if (wb->sheetAt(i).isHidden()) {
            continue;
        }
        if (viewIndex-- == 0) {
            return i;
        }
    }
    return -1;
}

qint32 CalcHost::viewSheetIndex(qint32 engineIndex) const
{
    const Workbook *wb = m_document->workbook();
    qint32 view = 0;
    for (qint32 i = 0; i < wb->sheetCount(); ++i) {
        if (wb->sheetAt(i).isHidden()) {
            continue;
        }
        if (i == engineIndex) {
            return view;
        }
        ++view;
    }
    return -1;
}

QStringList CalcHost::sheetNames() const
{
    QStringList names;
    const Workbook *wb = m_document->workbook();
    for (qint32 i = 0; i < wb->sheetCount(); ++i) {
        if (!wb->sheetAt(i).isHidden()) {
            names.append(wb->sheetName(i));
        }
    }
    return names;
}

int CalcHost::activeSheet() const
{
    return int(viewSheetIndex(m_document->activeSheet()));
}

void CalcHost::setActiveSheet(int index)
{
    const qint32 engineIndex = engineSheetIndex(qint32(index));
    if (engineIndex < 0 || engineIndex == m_document->activeSheet()) {
        return;
    }
    // A sheet outside the group ends it (Excel's); one of the group keeps it (M106).
    if (m_document->isGrouped() && !m_document->groupedSheets().contains(engineIndex)) {
        m_document->setSheetGroup({});
    }
    if (m_grid != nullptr) {
        m_grid->cancelEditor();
        // The cursor travels with its sheet (Excel restores it per tab).
        m_document->workbook()->sheetAt(m_document->activeSheet())
            .setCursor({m_grid->cursorRow(), m_grid->cursorCol()});
    }
    m_document->setActiveSheet(engineIndex);
    if (m_grid != nullptr) {
        const CalcEng::CellAddr saved = m_document->workbook()->sheetAt(engineIndex).cursor();
        if (saved.isValid()) {
            m_grid->setCursorCell(saved);
        }
    }
    refreshGrid();
    emit sheetsChanged();
    syncFromCursor();
    updateSelectionStatus();
    emit cursorChanged();
}

void CalcHost::activateSheetForMenu(int index)
{
    // Act on the tab that was clicked, not on whichever sheet happened to
    // be active: right-clicking a tab and getting a menu for a different
    // sheet is how data gets deleted by accident.
    setActiveSheet(index);
}

void CalcHost::moveSheet(int from, int to)
{
    const qint32 engineFrom = engineSheetIndex(qint32(from));
    const qint32 engineTo = engineSheetIndex(qint32(to));
    if (engineFrom >= 0 && engineTo >= 0) {
        m_document->moveSheet(engineFrom, engineTo);
    }
}

void CalcHost::renameSheet(int index, const QString &rawName)
{
    const QString name = rawName.trimmed();
    const Workbook *wb = m_document->workbook();
    const qint32 engineIndex = engineSheetIndex(qint32(index));
    if (engineIndex < 0 || name.isEmpty()) {
        return;
    }
    // Excel's rule for a sheet name. A ':' would also read as the span of a
    // 3-D reference in every formula that names the sheet (M103, D-119).
    static const QString kForbidden = QStringLiteral(":\\/?*[]");
    if (std::any_of(name.begin(), name.end(), [](QChar c) { return kForbidden.contains(c); })
        || name.startsWith(QLatin1Char('\'')) || name.endsWith(QLatin1Char('\'')) || name.size() > 31) {
        showStatusMessage(tr("A sheet name has at most 31 characters, cannot start or end with an apostrophe and cannot contain : \\ / ? * [ ]"), 10000);
        return;
    }
    if (wb->sheetIndex(name) >= 0 && wb->sheetIndex(name) != engineIndex) {
        showStatusMessage(tr("A sheet called “%1” already exists.").arg(name), 8000);
        return;
    }
    m_document->renameSheet(engineIndex, name);
}

void CalcHost::deleteSheetConfirmed(int index)
{
    const qint32 engineIndex = engineSheetIndex(qint32(index));
    if (engineIndex < 0 || m_document->workbook()->sheetCount() <= 1) {
        return;
    }
    m_document->removeSheet(engineIndex);
}

void CalcHost::setSheetHidden(bool hidden)
{
    m_document->setSheetHidden(m_document->activeSheet(), hidden);
}

void CalcHost::unhideSheets(const QString &name)
{
    const qint32 index = m_document->workbook()->sheetIndex(name);
    if (index >= 0) {
        m_document->setSheetHidden(index, false);
    }
}

// ---- formula bar and name box ----------------------------------------------------

QString CalcHost::cursorText() const
{
    // Several areas selected: the name box lists them all, as Excel's accepts them back (M106).
    return m_grid != nullptr && m_grid->isMultiSelection() ? m_grid->areasText() : addrText(cursor());
}

QString CalcHost::formulaText() const
{
    return m_document->inputTextAt(cursor());
}

void CalcHost::commitFormulaBar(const QString &text)
{
    if (m_grid != nullptr) {
        m_grid->commitFormulaBar(text);
    } else {
        commitInput(cursor(), text);
    }
}

void CalcHost::goToRange(const RangeRef &ref)
{
    if (!ref.sheet.isEmpty()) {
        const qint32 index = m_document->workbook()->sheetIndex(ref.sheet);
        if (index >= 0 && index != m_document->activeSheet()) {
            setActiveSheet(int(index));
        }
    }
    if (m_grid == nullptr) {
        return;
    }
    m_grid->setCursorCell(ref.range.topLeft);
    if (ref.range.topLeft != ref.range.bottomRight) {
        m_grid->setCursorCell(ref.range.bottomRight, true);
    }
}

void CalcHost::commitNameBox(const QString &rawText)
{
    const QString text = rawText.trimmed();
    if (text.isEmpty()) {
        return;
    }
    // Name-box semantics: a reference or an existing name navigates;
    // anything else that is a legal name defines one over the selection.
    // A reference across sheets or into another workbook (M103) has no
    // one place to go to.
    const QString several = tr("A reference to several sheets or to another workbook can't be selected.");
    const ParseResult parsed = parseFormula(text);
    if (parsed.root && parsed.root->kind == Node::Kind::Ref) {
        if (parsed.root->ref.isSpan() || parsed.root->ref.isExternal()) {
            showStatusMessage(several, 8000);
            return;
        }
        goToRange(parsed.root->ref);
        return;
    }
    // Several areas typed ("A1:B2,D4"): the name box selects them all (M106).
    if (text.contains(QLatin1Char(',')) && m_editing->goTo(text).isEmpty()) {
        return;
    }
    const auto existing = m_document->workbook()->namedRange(text.toUpper());
    if (existing.has_value()) {
        if (existing->isSpan() || existing->isExternal()) {
            showStatusMessage(tr("%1 = %2").arg(text.toUpper(), rangeRefText(*existing)));
            return;
        }
        goToRange(*existing);
        showStatusMessage(tr("%1 = %2").arg(text.toUpper(), rangeRefText(*existing)));
        return;
    }
    // A name scoped to this sheet, a constant, formula or LAMBDA name: where it points, if it points anywhere (M104).
    if (const auto target = nameRangeTarget(*m_document->workbook(), text, m_document->activeSheet(), cursor())) {
        goToRange(*target);
        showStatusMessage(tr("%1 = %2").arg(text, rangeRefText(*target)));
        return;
    }
    if (!isDefinableName(text)) {
        showStatusMessage(tr("“%1” is not a cell reference or a usable name.").arg(text), 8000);
        return;
    }
    if (const QString problem = nameProblem(*m_document->workbook(), text, -1); !problem.isEmpty()) {
        showStatusMessage(problem, 8000);
        return;
    }
    RangeRef target;
    target.range = selection();
    m_document->defineName(text, target);
    showStatusMessage(tr("Named %1 as “%2”").arg(rangeRefText(target), text.toUpper()));
}

// ---- status ---------------------------------------------------------------------

void CalcHost::updateSelectionStatus()
{
    const CellRange range = selection();
    QString summary = addrText(cursor());
    if (range.cellCount() > 1) {
        summary = QStringLiteral("%1:%2").arg(addrText(range.topLeft), addrText(range.bottomRight));
    }
    // Several areas (Ctrl+click, M106): all of them are listed and counted.
    const QList<CellRange> areas = m_editing->areas();
    if (areas.size() > 1) summary = m_grid->areasText();
    if (m_viewTools != nullptr) summary += m_viewTools->statisticsText();
    const qreal zoom = m_grid != nullptr ? m_grid->zoom() : 1.0;
    summary += tr("   Zoom: %1%").arg(qRound(zoom * 100));
    // M104 (D-121): "Calculate" while a manual workbook has stale cells, and the circular references.
    if (const QString formulas = m_formulas != nullptr ? m_formulas->statusText() : QString(); !formulas.isEmpty()) {
        summary += QStringLiteral("   ") + formulas;
    }
    setStatusInfo(filterStatusText() + summary); // "N of M records found" while filtering (M108)
}

void CalcHost::applyPreferences()
{
    const Quick::Preferences &prefs = Quick::Preferences::instance();
    if (m_grid == nullptr) {
        return;
    }
    QFont cellFont = m_grid->configuredCellFont();
    if (!prefs.documentFontFamily().isEmpty()) {
        cellFont.setFamily(prefs.documentFontFamily());
    }
    if (prefs.documentFontSize() > 0) {
        cellFont.setPointSizeF(prefs.documentFontSize());
    }
    m_grid->setCellFont(cellFont);
    m_viewTools->syncWindowView();
    refreshGrid();
    updateSelectionStatus();
}

QString CalcHost::filterString() const
{
    // Mirrors SpreadsheetDocument::mimeTypes() and the .desktop MimeType
    // list: ods/xls open through the LibreOffice bridge.
    return tr("Spreadsheets (*.xlsx *.xltx *.xlsm *.xltm *.ods *.xls);;CSV (*.csv *.tsv);;All files (*)");
}

QString CalcHost::saveFilterString() const
{
    // xlsx first: the native format, so Save As defaults to a round-trip
    // that keeps formulas, styles, names and charts.
    const QString normal = tr("Excel Workbook (*.xlsx)"), macros = tr("Excel Macro-Enabled Workbook (*.xlsm)");
    const QString first = m_document->workbook()->vba.present() ? macros + QStringLiteral(";;") + normal : normal + QStringLiteral(";;") + macros;
    return first + QStringLiteral(";;") + tr("Excel Template (*.xltx);;Excel Macro-Enabled Template (*.xltm);;OpenDocument Spreadsheet (*.ods);;CSV (*.csv)");
}

} // namespace QindaOffice::Apps::QindaCalc
