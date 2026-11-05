// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "cell.h"
#include "comment_threads.h"
#include "data_table.h"
#include "error_rules.h"
#include "hyperlink.h"
#include "outline.h"
#include "pivot.h"
#include "protection.h"
#include "protected_range.h"
#include "scenario.h"
#include "sheet_rules.h"
#include "sheet_source.h"
#include "sheet_view.h"
#include "sheet_background.h"
#include "sparkline.h"

#include <QSet>

#include <functional>

namespace QindaOffice::Calc {

// One sparse worksheet (plan section 7.2). Geometry bounds follow the Excel
// grid (1048576 rows x 16384 columns); the hash keeps empty space free.
class Sheet {
public:
    static constexpr qint32 kMaxRows = 1048576;
    static constexpr qint32 kMaxCols = 16384;

    explicit Sheet(QString name = {});

    [[nodiscard]] const QString &name() const { return m_name; }
    // AGENT-CONTRACT (calc_engine / calc_vba / native recovery, D-138):
    // identity survives snapshots, not duplication. Never written to OOXML.
    [[nodiscard]] const QUuid &identity() const { return m_identity; }
    void restoreIdentity(const QUuid &id) { if (!id.isNull()) m_identity = id; }
    void setName(const QString &name) { m_name = name; }

    [[nodiscard]] const QHash<quint64, Cell> &cells() const { return m_cells; }
    // Borrowed until the cell map changes. Does not detach shared snapshot
    // data: mutate through ensureCell(), not through a borrowed cellAt pointer.
    [[nodiscard]] Cell *cellAt(const CellAddr &addr);
    [[nodiscard]] const Cell *cellAt(const CellAddr &addr) const;
    // Stores the cell; returns a pointer valid until the next mutation.
    Cell &ensureCell(const CellAddr &addr);
    bool clearCell(const CellAddr &addr);

    [[nodiscard]] qreal columnWidth(qint32 col) const;  // px, 96 dpi
    [[nodiscard]] qreal rowHeight(qint32 row) const;    // px, 96 dpi
    void setColumnWidth(qint32 col, qreal px);
    void setRowHeight(qint32 row, qreal px);
    // Explicitly-sized geometry only (for round-tripping to files).
    [[nodiscard]] QList<qint32> sizedColumns() const { return m_colWidths.keys(); }
    [[nodiscard]] QList<qint32> sizedRows() const { return m_rowHeights.keys(); }

    [[nodiscard]] const QList<CellRange> &merges() const { return m_merges; }
    void addMerge(const CellRange &range) { m_merges.append(range); }
    void clearMerges() { m_merges.clear(); }
    // Drops the merge whose top-left is `anchor`; returns false when there
    // is none (Format > Unmerge on a cell that is not merged).
    bool removeMergeAt(const CellAddr &anchor);
    // The merge covering `addr`, or nullptr. Painting and hit-testing both
    // go through this so a merged block reads and clicks as one cell.
    [[nodiscard]] const CellRange *mergeCovering(const CellAddr &addr) const;

    // Explicit geometry, for the structural-edit rewrite (structure.cpp).
    [[nodiscard]] const QHash<qint32, qreal> &columnWidths() const { return m_colWidths; }
    [[nodiscard]] const QHash<qint32, qreal> &rowHeights() const { return m_rowHeights; }
    // Replaces the sparse maps wholesale during structure edits/import/copy.
    // AGENT-GUARD: rebuild every map together; a partial rewrite would leave
    // styles pointing at the wrong cells.
    void replaceContents(QHash<quint64, Cell> cells, QHash<quint64, qint32> styleIds,
                         QHash<qint32, qreal> colWidths, QHash<qint32, qreal> rowHeights,
                         QList<CellRange> merges);

    // --- Rules (sheet_rules.h). Not cell content: they address cells by
    // range, so structure.cpp moves them with the rows and columns they
    // cover, and calc_undo snapshots them like everything else.
    [[nodiscard]] const QList<CondFormatRule> &condFormats() const { return m_condFormats; }
    void setCondFormats(QList<CondFormatRule> rules) { m_condFormats = std::move(rules); }
    // The merged formatting of every rule matching `addr` with `value`, in
    // precedence order (first-wins per field, stopIfTrue ends the walk).
    // Classic ops only — Expression/DataBar rules are skipped here; the app
    // evaluates them through Workbook::condFormatFor.
    [[nodiscard]] CondFormat condFormatFor(const CellAddr &addr, const Value &value) const;

    [[nodiscard]] const QList<ValidationRule> &validations() const { return m_validations; }
    void setValidations(QList<ValidationRule> rules) { m_validations = std::move(rules); }
    // The first rule covering `addr`, or nullptr. One cell obeys one rule:
    // stacking contradictory rules is a trap with no good resolution.
    [[nodiscard]] const ValidationRule *validationAt(const CellAddr &addr) const;

    [[nodiscard]] const AutoFilter &autoFilter() const { return m_filter; }
    void setAutoFilter(AutoFilter filter) { m_filter = std::move(filter); }
    // Rows the active filter hides. Empty when no filter is active, so the
    // view can treat "no filter" and "filter matching everything" alike.
    [[nodiscard]] QSet<qint32> filteredOutRows() const;
    // The distinct display values in `column` of the filter's body, sorted,
    // for the filter dropdown. `display` renders one cell the way the grid
    // does (the caller owns number formatting).
    [[nodiscard]] QStringList filterValuesFor(
        qint32 column, const std::function<QString(const CellAddr &)> &display) const;

    [[nodiscard]] const QHash<quint64, CellComment> &comments() const { return m_comments; }
    void setComments(QHash<quint64, CellComment> comments) { m_comments = std::move(comments); }
    [[nodiscard]] const CellComment *commentAt(const CellAddr &addr) const;
    void setCommentAt(const CellAddr &addr, const CellComment &comment);
    bool clearCommentAt(const CellAddr &addr);

    [[nodiscard]] const CommentThreads &threadedComments() const { return m_threads; }
    void setThreadedComments(CommentThreads state) { m_threads = std::move(state); }

    // Structured tables (sheet_rules.h): range-addressed like every other
    // rule, moved by structure.cpp and carried by undo/recovery.
    [[nodiscard]] const QList<TableSpec> &tables() const { return m_tables; }
    void setTables(QList<TableSpec> tables) { m_tables = std::move(tables); }
    // The table covering `addr`, or nullptr (banding paints through this).
    [[nodiscard]] const TableSpec *tableCovering(const CellAddr &addr) const;

    // --- View & print state (M37): document state, not view state — it
    // round-trips to xlsx and rides undo/recovery like everything else.
    [[nodiscard]] qint32 freezeRows() const { return m_freezeRows; }
    [[nodiscard]] qint32 freezeCols() const { return m_freezeCols; }
    void setFreeze(qint32 rows, qint32 cols)
    {
        m_freezeRows = qMax(qint32(0), rows);
        m_freezeCols = qMax(qint32(0), cols);
    }
    [[nodiscard]] bool isHidden() const { return m_hidden; }
    void setHidden(bool hidden) { m_hidden = hidden; }
    // M106 (D-123): the sheet's tab is selected — with another, a group (Excel's
    // [Group]): what is typed, formatted or cleared on one is done on all. View
    // state like freezing: it round-trips as <sheetView tabSelected> and rides
    // undo and recovery. A single selected tab is no group.
    [[nodiscard]] bool isTabSelected() const { return m_tabSelected; }
    void setTabSelected(bool selected) { m_tabSelected = selected; }
    // M99 (D-115): the colour of the sheet's tab (<sheetPr><tabColor>), with
    // the theme slot and tint a file named; none: Excel's plain tab.
    [[nodiscard]] const std::optional<StyleColor> &tabColor() const { return m_tabColor; }
    void setTabColor(std::optional<StyleColor> color) { m_tabColor = std::move(color); }
    // The cursor the sheet restores when activated (persisted per sheet).
    // M113 (D-130): worksheet display state, independent of printed gridlines/headings.
    struct Display {
        bool gridLines = true;
        bool headings = true;
        bool zeros = true;
        SheetViewMode mode = SheetViewMode::Normal;
        int zoom = 100;
        int normalZoom = 100;
        int pageBreakZoom = 100;
        int pageLayoutZoom = 100;
        bool ruler = true;
        bool whiteSpace = true;
        bool operator==(const Display &) const = default;
    };
    [[nodiscard]] const Display &display() const { return m_display; }
    void setDisplay(const Display &display) { m_display = display; }
    [[nodiscard]] const SheetBackground &background() const { return m_background; }
    void setBackground(SheetBackground background) { m_background = std::move(background); }
    [[nodiscard]] CellAddr cursor() const { return m_cursor; }
    void setCursor(const CellAddr &addr) { m_cursor = addr; }
    [[nodiscard]] const std::optional<CellRange> &printArea() const { return m_printArea; }
    // AGENT-GUARD (M78, D-087): setting (or clearing) the print area
    // replaces EVERY area, as Excel's Set Print Area does — the further
    // areas of a multi-area print area (PageSetup::morePrintAreas) go too.
    // Whoever restores both (undo, the reader) sets the page setup after.
    void setPrintArea(std::optional<CellRange> area)
    {
        m_printArea = area;
        m_pageSetup.morePrintAreas.clear();
    }
    // Rows/columns repeated on every printed page (Excel's Print_Titles).
    [[nodiscard]] const std::optional<CellRange> &printTitleRows() const { return m_printTitleRows; }
    [[nodiscard]] const std::optional<CellRange> &printTitleCols() const { return m_printTitleCols; }
    void setPrintTitles(std::optional<CellRange> rows, std::optional<CellRange> cols)
    {
        m_printTitleRows = rows;
        m_printTitleCols = cols;
    }
    // Page Layout (M37; since M78, D-087, all of Excel's Page Setup): the
    // file's <pageSetup>, <pageMargins>, <printOptions>, <headerFooter>,
    // <rowBreaks>/<colBreaks> and sheetPr's fitToPage. page_layout.h cuts
    // the pages from it; the header and footer codes are header_footer.h's.
    struct PageSetup {
        int orientation = 0; // 0 portrait, 1 landscape
        // AGENT-NOTE (M78, D-087): 1 × 1 is the file's default (and Excel's
        // dialog's); the counts only matter under fitToPage. Before M78 the
        // defaults were 0 and a non-zero count meant "fit".
        int fitToWidth = 1;  // Fit to: pages wide (0 = automatic)
        int fitToHeight = 1; // pages tall (0 = automatic)
        // ---- M78 (D-087) ----
        // Scaling: "Fit to" (fitToWidth × fitToHeight) when set, else
        // "Adjust to" `scale` percent (10–400).
        bool fitToPage = false;
        int scale = 100;
        int paperSize = 0;       // Excel's paperSize code (page_layout.h); 0: not stated (Letter)
        int firstPageNumber = 1; // used when useFirstPageNumber ("First page number": Auto otherwise)
        bool useFirstPageNumber = false;
        bool overThenDown = false; // page order: over, then down (default: down, then over)
        bool blackAndWhite = false;
        bool draft = false;
        int cellComments = 0;    // 0 none, 1 at end of sheet, 2 as displayed
        int errors = 0;          // cell errors as: 0 displayed, 1 <blank>, 2 --, 3 #N/A
        // Margins in inches (Excel's unit), Normal by default.
        double marginLeft = 0.7;
        double marginRight = 0.7;
        double marginTop = 0.75;
        double marginBottom = 0.75;
        double marginHeader = 0.3;
        double marginFooter = 0.3;
        bool centerHorizontally = false;
        bool centerVertically = false;
        bool gridLines = false;  // Sheet Options ▸ Gridlines ▸ Print
        bool headings = false;   // Sheet Options ▸ Headings ▸ Print
        // Headers and footers as Excel's codes (&L&C&R, &P, &N, &D, …).
        QString oddHeader;
        QString oddFooter;
        QString evenHeader;
        QString evenFooter;
        QString firstHeader;
        QString firstFooter;
        bool differentOddEven = false;
        bool differentFirst = false;
        bool scaleWithDoc = true;
        bool alignWithMargins = true;
        // Manual page breaks: the 0-based rows (columns) a new page starts
        // at — the file's brk id. Ascending, no duplicates.
        QList<qint32> rowBreaks;
        QList<qint32> colBreaks;
        // The areas after the first of a multi-area print area (Excel's
        // _xlnm.Print_Area "A1:D20,F1:H20"); each prints on pages of its
        // own. The first area is Sheet::printArea.
        QList<CellRange> morePrintAreas;
        bool operator==(const PageSetup &) const = default;
    };
    [[nodiscard]] const PageSetup &pageSetup() const { return m_pageSetup; }
    void setPageSetup(const PageSetup &setup) { m_pageSetup = setup; }

    // ---- M82 (D-091): Excel's Custom Views, this sheet's part ----
    // One per view (custom_view.h; Workbook::customViews names them): what
    // Show View puts back on this sheet — the window's zoom, split, top-left
    // cell and selection (the app applies those), the frozen panes, and, as
    // the view was added with them, the hidden rows and columns with the
    // filter settings and the print settings. Read and written as the
    // worksheet's <customSheetView> and the view's Z_<GUID>_.wvu.* names.
    struct CustomView {
        QString guid;            // the view's, "{…}" upper case
        int scale = 100;         // zoom percent
        double splitX = 0;       // a split's bars, in twips (1/20 pt) as Excel keeps them
        double splitY = 0;
        CellAddr topLeft{0, 0};
        CellAddr splitTopLeft{0, 0}; // the far (bottom-right) pane's first cell, split or frozen
        CellAddr activeCell{0, 0};
        qint32 freezeRows = 0;
        qint32 freezeCols = 0;
        bool sheetHidden = false;      // state="hidden"
        // The hidden rows and columns (ascending) and the filter settings —
        // what the view holds when its CustomViewSpec includes them.
        QList<qint32> hiddenRows;
        QList<qint32> hiddenColumns;
        bool filter = false;
        AutoFilter autoFilter;
        bool printSettings = false;    // the view holds print settings
        PageSetup pageSetup;
        std::optional<CellRange> printArea;
        std::optional<CellRange> printTitleRows;
        std::optional<CellRange> printTitleCols;
        // <customSheetView>'s other attributes as read (showGridLines="0", …).
        QList<std::pair<QString, QString>> attributes;
        bool operator==(const CustomView &) const = default;
    };
    [[nodiscard]] const QList<CustomView> &customViews() const { return m_customViews; }
    void setCustomViews(QList<CustomView> views) { m_customViews = std::move(views); }

    // ---- M78 (D-087): what-if analysis and the rules kept as written ----
    // The sheet's scenarios (scenario.h) and data tables (data_table.h):
    // moved by structural edits (structure_whatif.cpp), carried by undo and
    // recovery.
    [[nodiscard]] const ScenarioSet &scenarios() const { return m_scenarios; }
    void setScenarios(ScenarioSet scenarios) { m_scenarios = std::move(scenarios); }
    [[nodiscard]] const QList<DataTableSpec> &dataTables() const { return m_dataTables; }
    void setDataTables(QList<DataTableSpec> tables) { m_dataTables = std::move(tables); }
    // Conditional formats and validations QindaCalc does not model, kept
    // as the file wrote them (sheet_rules.h, KeptRule).
    [[nodiscard]] const QList<KeptRule> &keptRules() const { return m_keptRules; }
    void setKeptRules(QList<KeptRule> rules) { m_keptRules = std::move(rules); }
    // M90 (D-098): the sheet's sparkline groups (sparkline.h) — moved by
    // structural edits, carried by undo and recovery, x14:sparklineGroups.
    [[nodiscard]] const QList<SparklineGroup> &sparklineGroups() const { return m_sparklines; }
    void setSparklineGroups(QList<SparklineGroup> groups) { m_sparklines = std::move(groups); }

    // --- M66 (D-075): hyperlinks, outlines and hidden lines, protection,
    // and the sheet's tie to its source package. Range-addressed state
    // like the rules above: structure.cpp moves it, undo and recovery
    // carry it.
    [[nodiscard]] const QList<Hyperlink> &hyperlinks() const { return m_hyperlinks; }
    void setHyperlinks(QList<Hyperlink> links) { m_hyperlinks = std::move(links); }
    // The link covering `addr` (the last one added wins an overlap, as in
    // Excel), or nullptr.
    [[nodiscard]] const Hyperlink *hyperlinkAt(const CellAddr &addr) const;
    [[nodiscard]] const SheetOutline &outline() const { return m_outline; }
    void setOutline(SheetOutline outline) { m_outline = std::move(outline); }
    [[nodiscard]] bool isRowHidden(qint32 row) const { return m_outline.isHidden(OutlineAxis::Rows, row); }
    [[nodiscard]] bool isColumnHidden(qint32 col) const { return m_outline.isHidden(OutlineAxis::Columns, col); }
    [[nodiscard]] const SheetProtection &protection() const { return m_protection; }
    void setProtection(SheetProtection protection) { m_protection = std::move(protection); }
    [[nodiscard]] const QList<ProtectedRange> &protectedRanges() const { return m_protectedRanges; }
    void setProtectedRanges(QList<ProtectedRange> ranges) { m_protectedRanges = std::move(ranges); m_protectedRangesInitialized = true; }
    [[nodiscard]] bool protectedRangesInitialized() const { return m_protectedRangesInitialized; }
    void setProtectedRangesInitialized(bool initialized) { m_protectedRangesInitialized = initialized; }
    [[nodiscard]] const SheetSource &source() const { return m_source; }
    void setSource(SheetSource source) { m_source = std::move(source); }
    // Records a structural edit for the carry stage (sheet_source.h); a
    // sheet that did not come from a package has nothing to map.
    void recordStructureStep(const SourceStep &step)
    {
        if (!m_source.part.isEmpty()) {
            m_source.steps.append(step);
        }
    }
    // M69 (D-078): a chart sheet — a sheet that is one chart (Excel's
    // chartsheet part). It has no cells; its chart is the workbook chart
    // whose `sheet` is this sheet, and calc_io carries its parts verbatim.
    [[nodiscard]] bool isChartSheet() const { return m_chartSheet; }
    void setChartSheet(bool chartSheet) { m_chartSheet = chartSheet; }
    // M74 (D-083): the PivotTables that live on the sheet (their output
    // is in its cells; their caches are Workbook::pivotCaches). Moved by
    // structural edits (pivot_structure.cpp), carried by undo and recovery.
    [[nodiscard]] const QList<PivotTable> &pivots() const { return m_pivots; }
    void setPivots(QList<PivotTable> pivots) { m_pivots = std::move(pivots); }
    [[nodiscard]] QList<PivotTable> &mutablePivots() { return m_pivots; }
    // ---- M104 (D-121): the Formulas tab's per-sheet state ----
    // Formulas ▸ Show Formulas (Ctrl+`): the sheet's cells show their
    // formulas, not their values (<sheetView showFormulas>).
    [[nodiscard]] bool showFormulas() const { return m_showFormulas; }
    void setShowFormulas(bool on) { m_showFormulas = on; }
    // Error Checking ▸ Ignore Error: <ignoredErrors>, the cells and rules the
    // sheet's green indicators skip. Range-addressed: structural edits move
    // them, undo and recovery carry them.
    [[nodiscard]] const QList<IgnoredError> &ignoredErrors() const { return m_ignoredErrors; }
    void setIgnoredErrors(QList<IgnoredError> errors) { m_ignoredErrors = std::move(errors); }
    [[nodiscard]] bool isErrorIgnored(const CellAddr &addr, ErrorRule rule) const
    {
        for (const IgnoredError &entry : m_ignoredErrors) {
            if (entry.covers(addr, rule)) {
                return true;
            }
        }
        return false;
    }
    // The Watch Window's cells on this sheet (<cellWatches>), in the order
    // they were added.
    [[nodiscard]] const QList<CellAddr> &watches() const { return m_watches; }
    void setWatches(QList<CellAddr> watches) { m_watches = std::move(watches); }

    // Drops a cell's CONTENT, keeping its style (the spill engine removes
    // spilled values from cells the user may have formatted).
    bool dropCellContent(const CellAddr &addr) { return m_cells.remove(addr.key()) > 0; }

    // The format a cell shows. M107 (D-124): the cell's own, when it has an
    // entry (an explicit id 0 is "the default format", whatever its row or
    // column says); else its row's default format, then its column's (Excel's
    // order: a row's wins over a column's); else 0. Everything that reads a
    // cell's look — the grid, the printer, the clipboard, the file — reads it
    // here, so a whole row or column formatted once shows in every cell of it.
    [[nodiscard]] qint32 styleIdAt(const CellAddr &addr) const;
    void setStyleIdAt(const CellAddr &addr, qint32 id);
    // Whether the cell has a format of its own (an entry in styleIds()).
    [[nodiscard]] bool hasOwnStyle(const CellAddr &addr) const { return m_styleIds.contains(addr.key()); }
    // ---- M107 (D-124): the default formats of whole rows and columns ----
    // `<row s customFormat="1">` and `<col style>`: a cell nobody formatted
    // alone takes the format of its row or column, new cells typed there
    // take it, and a save writes it back. -1: none. Moved by structural
    // edits (structure_styles.cpp), carried by undo and recovery.
    [[nodiscard]] qint32 rowStyleId(qint32 row) const { return m_rowStyleIds.value(row, -1); }
    [[nodiscard]] qint32 columnStyleId(qint32 col) const { return m_colStyleIds.value(col, -1); }
    void setRowStyleId(qint32 row, qint32 id);
    void setColumnStyleId(qint32 col, qint32 id);
    [[nodiscard]] const QHash<qint32, qint32> &rowStyleIds() const { return m_rowStyleIds; }
    [[nodiscard]] const QHash<qint32, qint32> &columnStyleIds() const { return m_colStyleIds; }
    void setRowStyleIds(QHash<qint32, qint32> ids) { m_rowStyleIds = std::move(ids); }
    void setColumnStyleIds(QHash<qint32, qint32> ids) { m_colStyleIds = std::move(ids); }
    [[nodiscard]] bool hasDefaultFormats() const { return !m_rowStyleIds.isEmpty() || !m_colStyleIds.isEmpty(); }
    // M107: the width of a column nobody sized (Format ▸ Default Width,
    // <sheetFormatPr defaultColWidth>), in px; 0: the application's.
    [[nodiscard]] qreal defaultColumnWidth() const { return m_defaultColWidth; }
    // Effective default, without sampling a possibly explicitly-sized column.
    [[nodiscard]] qreal standardColumnWidth() const;
    void setDefaultColumnWidth(qreal px) { m_defaultColWidth = px; }
    // The full sparse style map (undo snapshots must cover styles set on
    // EMPTY cells — cells() only holds cells with content or formulas).
    [[nodiscard]] const QHash<quint64, qint32> &styleIds() const { return m_styleIds; }

private:
    QUuid m_identity = QUuid::createUuid();
    QString m_name;
    QHash<quint64, Cell> m_cells;
    QHash<qint32, qreal> m_colWidths;
    QHash<qint32, qreal> m_rowHeights;
    QHash<quint64, qint32> m_styleIds;
    QHash<qint32, qint32> m_rowStyleIds; // M107: row → the format of its cells nobody formatted
    QHash<qint32, qint32> m_colStyleIds; // M107: column → the same
    qreal m_defaultColWidth = 0;         // M107: px; 0 = the application's default
    QList<CellRange> m_merges;
    QList<CondFormatRule> m_condFormats;
    QList<ValidationRule> m_validations;
    AutoFilter m_filter;
    QHash<quint64, CellComment> m_comments;
    CommentThreads m_threads;
    QList<TableSpec> m_tables;
    qint32 m_freezeRows = 0;
    qint32 m_freezeCols = 0;
    bool m_hidden = false;
    bool m_tabSelected = false; // M106
    std::optional<StyleColor> m_tabColor; // M99
    CellAddr m_cursor{0, 0};
    Display m_display;
    SheetBackground m_background;
    std::optional<CellRange> m_printArea;
    std::optional<CellRange> m_printTitleRows;
    std::optional<CellRange> m_printTitleCols;
    PageSetup m_pageSetup;
    QList<Hyperlink> m_hyperlinks;
    SheetOutline m_outline;
    SheetProtection m_protection;
    QList<ProtectedRange> m_protectedRanges;
    bool m_protectedRangesInitialized = true; // false only for pre-M111 recovery records
    SheetSource m_source;
    bool m_chartSheet = false;
    QList<PivotTable> m_pivots;
    ScenarioSet m_scenarios;           // M78
    QList<DataTableSpec> m_dataTables; // M78
    QList<KeptRule> m_keptRules;       // M78
    QList<CustomView> m_customViews;   // M82
    QList<SparklineGroup> m_sparklines; // M90
    bool m_showFormulas = false;           // M104
    QList<IgnoredError> m_ignoredErrors;   // M104
    QList<CellAddr> m_watches;             // M104
};

} // namespace QindaOffice::Calc
