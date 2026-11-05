// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Calc editing depth (M12): whole-workbook snapshots behind a QUndoStack.
// A spreadsheet edit is a structured operation (parse, dependency
// re-index, recalc, charts), so cell-level inverse commands would
// duplicate the engine; snapshot/replace is the simple correct inverse.
// Sheets in practice are sparse hashes of a few hundred edited cells, so
// a deep copy per edit is cheap (AGENT-NOTE: revisit if profiling ever
// shows snapshot cost — the seam is takeSnapshot/restoreSnapshot only).

#include "workbook.h"

#include <QUndoCommand>

namespace CalcEng = QindaOffice::Calc;
namespace QindaOffice::Apps::QindaCalc {

class SpreadsheetDocument;

struct SheetSnapshot {
    QUuid identity = QUuid::createUuid();
    QString name;
    QHash<quint64, CalcEng::Cell> cells;
    QHash<qint32, qreal> colWidths;
    QHash<qint32, qreal> rowHeights;
    QHash<quint64, qint32> styleIds;
    // M107 (D-124): the default formats of whole rows and columns, and the
    // sheet's default column width (px; 0 = the application's).
    QHash<qint32, qint32> rowStyleIds;
    QHash<qint32, qint32> colStyleIds;
    qreal defaultColWidth = 0;
    QList<CalcEng::CellRange> merges;
    // AGENT-GUARD: the sheet's RULES are part of its state. Leaving them out
    // of the snapshot means Ctrl+Z after adding a conditional format does
    // nothing, and the crash-recovery payload (which is this snapshot in
    // JSON) silently drops every rule the document had.
    QList<CalcEng::CondFormatRule> condFormats;
    QList<CalcEng::ValidationRule> validations;
    CalcEng::AutoFilter filter;
    QHash<quint64, CalcEng::CellComment> comments;
    CalcEng::CommentThreads threads;
    QList<CalcEng::TableSpec> tables;
    // View & print state is document state (M37): it round-trips to xlsx.
    qint32 freezeRows = 0;
    qint32 freezeCols = 0;
    bool hidden = false;
    bool tabSelected = false; // M106 (D-123): sheet grouping
    std::optional<CalcEng::StyleColor> tabColor; // M99 (D-115)
    CalcEng::CellAddr cursor{0, 0};
    CalcEng::Sheet::Display display;
    CalcEng::SheetBackground background;
    std::optional<CalcEng::CellRange> printArea;
    std::optional<CalcEng::CellRange> printTitleRows;
    std::optional<CalcEng::CellRange> printTitleCols;
    CalcEng::Sheet::PageSetup pageSetup;
    // M66 (D-075): links, outline and hidden lines, protection, and the tie
    // to the source package (the carry stage maps through its journal, so
    // an undone insert un-moves the carried parts too).
    QList<CalcEng::Hyperlink> hyperlinks;
    CalcEng::SheetOutline outline;
    CalcEng::SheetProtection protection;
    QList<CalcEng::ProtectedRange> protectedRanges;
    bool protectedRangesInitialized = true;
    CalcEng::SheetSource source;
    bool chartSheet = false; // M69 (D-078)
    // M74 (D-083): the sheet's PivotTables — their layouts ride along (shared,
    // so a snapshot copies pointers), and restore lays out any that lack one.
    QList<CalcEng::PivotTable> pivots;
    // M78 (D-087): scenarios, data tables and the rules kept as written.
    CalcEng::ScenarioSet scenarios;
    QList<CalcEng::DataTableSpec> dataTables;
    QList<CalcEng::KeptRule> keptRules;
    QList<CalcEng::Sheet::CustomView> customViews; // M82 (D-091): its part of each Custom View
    QList<CalcEng::SparklineGroup> sparklines;      // M90 (D-098)
    // M104 (D-121): Show Formulas, Ignore Error and the Watch Window's cells.
    bool showFormulas = false;
    QList<CalcEng::IgnoredError> ignoredErrors;
    QList<CalcEng::CellAddr> watches;
};

struct WorkbookSnapshot {
    CalcEng::RangeRevision rangeRevision; // runtime only; never recovery JSON
    QVector<SheetSnapshot> sheets;
    QVector<CalcEng::CellStyle> styles;
    QHash<QString, CalcEng::RangeRef> names;
    // Scoped, constant and formula names, and the source package's theme
    // and properties (M61, D-069): document state an undo must not drop.
    QList<CalcEng::DefinedName> definedNames;
    CalcEng::WorkbookSource source;
    QList<CalcEng::ChartSpec> charts;
    QList<CalcEng::ImageSpec> images;
    QList<CalcEng::ShapeSpec> shapes;
    CalcEng::WorkbookProtection protection; // M66 (D-075)
    QList<CalcEng::PivotCache> pivotCaches; // M74 (D-083)
    QList<CalcEng::SelectorCache> selectorCaches;
    QList<CalcEng::SelectorView> selectorViews;
    QList<CalcEng::CustomViewSpec> customViews; // M82 (D-091)
    // M103 (D-119): the links to other workbooks, with their caches and
    // statuses — Update Values, Change Source and Break Link undo with it.
    QList<CalcEng::ExternalLink> externalLinks;
    CalcEng::CalcSettings calc;                 // M104 (D-121): calculation mode, iteration, precision
    CalcEng::WorkbookVba vba;                   // M114 (D-131): the macros
    CalcEng::WorkbookFormats formats;           // M107 (D-124): cell styles, table styles
    // M108 (D-125): the text queries behind tables from Data ▸ From Text/CSV.
    QList<CalcEng::TextQuery> textQueries;
    qint32 activeSheet = 0;
};

[[nodiscard]] WorkbookSnapshot takeSnapshot(const CalcEng::Workbook &workbook,
                                            qint32 activeSheet);

// Rebuilds the workbook from the snapshot: fresh book assembled through
// public mutators, dependency graph re-registered from the stored ASTs,
// one full recalc (restores volatile/cycle state), then move-assigned in.
// Callers emit dirty/content signals (see SpreadsheetDocument).
void restoreSnapshot(CalcEng::Workbook *workbook, const WorkbookSnapshot &snapshot);
// Disposable planning copy: preserves cached cells, has no UDF provider or
// dependency rebuild, and keeps recalculation suppressed. Discard it without
// ending its bulk scope; never install it as a live document or Undo state.
void restoreSnapshotForPlanning(CalcEng::Workbook *, const WorkbookSnapshot &);

// One undo step: swap between the before/after workbook states and notify
// the document layer so views, title and journal see the change.
class WorkbookUndoCommand final : public QUndoCommand {
public:
    WorkbookUndoCommand(SpreadsheetDocument *document, const WorkbookSnapshot &before,
                        const WorkbookSnapshot &after, const QString &text,
                        QUndoCommand *parent = nullptr);
    void undo() override;
    void redo() override;

private:
    void apply(const WorkbookSnapshot &snapshot);

    SpreadsheetDocument *m_document;
    WorkbookSnapshot m_before;
    WorkbookSnapshot m_after;
    // QUndoStack::push() redoes immediately; the first one is a no-op here.
    bool m_pushed = false;
};

} // namespace QindaOffice::Apps::QindaCalc
