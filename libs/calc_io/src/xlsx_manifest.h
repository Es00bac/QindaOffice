// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// The PatchManifest: the write half of the bridge builds one while the model
// is in hand, and the post-pass (xlsx_post.cpp) applies it to the saved
// package — package surgery for the parts QXlsx has no model for, without
// touching the vendored library (the write-side mirror of xlsx_package.h's
// read-side normalization).

#include "chart_spec.h"
#include "image_spec.h"
#include "sheet_rules.h"
#include "workbook.h"
#include "xlsx_strings_write.h"

#include <QByteArray>
#include <QHash>
#include <QSet>
#include <QString>

namespace QindaOffice::Calc::IO {

struct PatchManifest {
    // A table part as the post-pass writes it (M69, D-078): the model's
    // record — its column names already the file's (tableForFile) — and,
    // per column, what the cells say: the calculated column formula and the
    // totals row's function, label or formula, in Excel's spelling.
    struct TablePart {
        TableSpec spec;
        struct Column {
            QString calculatedFormula;
            QString totalsFunction; // sum, average, count, countNums, max, min, stdDev, var, custom; empty: none
            QString totalsLabel;
            QString totalsFormula;  // with totalsFunction "custom"
        };
        QList<Column> columns;
        // M108 (D-125): the part's <autoFilter> (with the table's criteria and
        // sort state), or its <sortState> alone, written by xlsx_write_filter.cpp
        // while the save's dxf table is in hand; empty: none.
        QByteArray autoFilterXml;
        // M108 (D-125): the columns a text query fills (TextQuery::fieldCount)
        // when the table has one (TableSpec::queryId): each carries a
        // queryTableFieldId; 0 for a table of the owner's.
        int queryFields = 0;
    };

    // A cell QXlsx can only write as a number (it has no API for an error
    // cell, and writeFormula caches a double): the t attribute and <v> text
    // it really needs (M61, D-069). t is "e", "str" or "b".
    struct CellType {
        QByteArray type;
        QString value;
    };

    // One sheet's additions, keyed by the sheet's part name (deterministic
    // from QXlsx: xl/worksheets/sheet<N>.xml in document order).
    struct SheetPatch {
        QString sheetPart;       // "xl/worksheets/sheet1.xml"
        QHash<QString, CellType> cellTypes; // A1 reference -> real type and value
        QByteArray autoFilterXml; // "<autoFilter ...>...</autoFilter>", or empty
        QString commentsPart;    // "xl/comments1.xml", or empty
        QByteArray commentsXml;  // the comments part's content
        CommentThreads threads; // M111: native threaded messages and author identities
        QList<CellAddr> commentCells; // where the notes sit (their legacy VML shapes)
        int vmlNumber = 0;       // N of xl/drawings/vmlDrawingN.vml (and its shape-id block)
        QList<TablePart> tables; // structured tables (parts + tableParts element)
        // View state: frozen panes (0/0 = none) and the selection cell.
        // Written by expanding QXlsx's self-closed <sheetView>.
        qint32 freezeRows = 0;
        qint32 freezeCols = 0;
        Sheet::Display display; // M113: worksheet view, separate from print options
        SheetBackground background;
        QString activeCell;      // A1 text; empty = none
        bool tabSelected = false; // M106 (D-123): the tab is selected (several selected tabs are grouped sheets)

        // ---- M66 (D-075): xlsx_post_sheet.cpp writes these ----
        QString name;            // the sheet's name (the carry stage maps sources by it)
        SheetSource source;      // the source part and its structural journal (carry stage)
        // <sheetPr>: the VBA code name and where outline summaries sit.
        bool summaryBelow = true;
        bool summaryRight = true;
        // Rows with outline state (level, hidden, collapsed), patched onto
        // QXlsx's <row> elements (rows it did not write are added).
        QMap<qint32, LineOutline> rowOutline;
        // A <cols> replacing QXlsx's when columns are hidden or grouped.
        QByteArray colsXml;
        quint8 outlineLevelRow = 0;
        quint8 outlineLevelCol = 0;
        QByteArray sheetProtectionXml; // "<sheetProtection …/>", or empty
        QByteArray protectedRangesXml; // persistent exceptions, even on an unprotected sheet
        // Hyperlinks: the ref, the external target (written to the sheet's
        // rels, TargetMode External) or the in-workbook location.
        struct Link {
            QString ref;
            QString target;
            QString location;
            QString display;
            QString tooltip;
        };
        QList<Link> hyperlinks;
        // Dynamic-array anchors: A1 → the spill ref its <f t="array"> got.
        // The post-pass gives each cm="1" (the XLDAPR block of metadata.xml).
        QHash<QString, QString> arrayRefs;
        // M99 (D-115): the sheet's <sheetPr><tabColor/>, or empty.
        QByteArray tabColorXml;
        // M107 (D-124): <sheetFormatPr defaultColWidth> in characters; 0: not stated.
        double defaultColWidth = 0;
        // Table parts in this sheet's order → the source table part each
        // came from (empty: a new table), for query tables.
        QStringList tableSources;
        // M69 (D-078): the sheet is a chart sheet. QXlsx writes an empty
        // worksheet in its place (every sheet keeps its part number) and
        // the carry stage swaps in the source chartsheet part.
        bool chartSheet = false;

        // ---- M78 (D-087): xlsx_post_m78.cpp puts these in place ----
        // Conditional formats and validations in Excel's markup
        // (xlsx_rules.h): every <conditionalFormatting> element — modelled
        // and kept, in precedence order —, the <dataValidations> element,
        // and the <ext> entries of Excel 2010's rules
        // (x14:conditionalFormattings, x14:dataValidations) for the
        // worksheet's <extLst>.
        QByteArray condFormatXml;
        QByteArray dataValidationsXml;
        QByteArray extXml;
        // Print settings (xlsx_print.h): <printOptions>, <pageMargins>,
        // <pageSetup>, <headerFooter>, <rowBreaks>, <colBreaks>, in schema
        // order; and sheetPr's <pageSetUpPr fitToPage="1"/>.
        QByteArray printXml;
        bool fitToPage = false;
        // What-if (xlsx_whatif.h): <scenarios>, and the <f> elements cells
        // get (a data table's top-left result cell: A1 → <f t="dataTable" …/>).
        QByteArray scenariosXml;
        QHash<QString, QByteArray> cellFormulaXml;
        // M82 (D-091): the sheet's <customSheetViews> (xlsx_views.h).
        QByteArray customViewsXml;
        // M104 (D-121): the Formulas tab's per-sheet state (xlsx_formulas.h):
        // <sheetView showFormulas="1">, <ignoredErrors> and <cellWatches>.
        bool showFormulas = false;
        QByteArray ignoredErrorsXml;
        QByteArray cellWatchesXml;

        // ---- M105 (D-122): charts read from this sheet's drawing ----
        // A chart that is still on the sheet it was read from is carried with
        // its anchor, by the anchor's position in the source drawing. Its
        // part is the source's bytes unless `partXml` says the chart was
        // edited (or its caches went stale): then those bytes replace them.
        struct ChartCarry {
            QByteArray partXml;
            DrawingInfo info;
            bool geometry = false; // replace source geometry; no second journal remap
            DrawingAnchor anchor;
            QRectF frame;
        };
        QHash<qint32, ChartCarry> chartCarries;
        // A chart sheet's chart, written from its tree: the part's bytes (empty:
        // carried from the source as it is), and whether the sheet has no
        // source part at all (a chart sheet made here: Move Chart).
        QString chartSheetSourcePart; // source chart asset graph for a newly generated chart sheet
        QByteArray chartSheetPartXml;
        DrawingInfo chartSheetInfo;
        DrawingAnchor chartSheetAnchor;
        QRectF chartSheetFrame{0, 0, 980, 638};
        quint32 chartSheetObjectId = 0; // reserved before connector endpoints are written
        bool chartSheetNew = false;
    };
    QList<SheetPatch> sheets;

    // Every defined name the file gets — user names, sheet-scoped and
    // formula names, print areas and titles — written as one <definedNames>
    // block by the post-pass (QXlsx's defineName knows neither hidden names
    // nor comments; D-069).
    struct DefinedNameEntry {
        QString name;
        int localSheetId = -1; // -1: workbook scope
        QString body;          // file spelling, no '='
        bool hidden = false;
        QString comment;
    };
    QList<DefinedNameEntry> definedNames;

    // The source package's theme and document properties (D-069): written
    // over QXlsx's fixed theme and "Qt Xlsx Library" properties. Since M66
    // also the carried package (xlsx_carry_write.cpp copies from it).
    WorkbookSource source;

    // ---- M66 (D-075) ----
    WorkbookProtection protection; // <workbookProtection>, written when set
    CalcSettings calc;             // M104 (D-121): <calcPr>, written whole (xlsx_formulas.h)
    bool dynamicArrays = false;    // some cell spills: xl/metadata.xml with XLDAPR
    // The file is a macro-enabled workbook (.xlsm): the main part's content
    // type says so and the source's VBA project is carried. For .xlsx the
    // project stays behind (Excel refuses an .xlsx that holds one).
    bool macroEnabled = false;
    bool templateWorkbook = false;
    QString outputFileName; // M112: c:pivotSource names the actual destination workbook
    // Save-time notes for the user: a part the carry stage had to leave
    // behind (a thread whose note was edited, macros left out of an .xlsx).
    QStringList *warnings = nullptr;

    // ---- M78 (D-087) ----
    // The <dxfs> element of xl/styles.xml (xlsx_rules.h, DxfTable): the
    // source package's dxfs as read — kept rules and unchanged formats keep
    // their dxfId — then the ones new and changed formats need. Empty: no
    // conditional formats at all (an empty <dxfs count="0"/> is written).
    QByteArray dxfsXml;

    // ---- M99 (D-115): cell formats and rich text ----
    // QXlsx numbers the cell formats (xf indices) and the post-pass writes
    // xl/styles.xml itself from these: xfStyles[i] is the format of xf
    // i + 1 (xf 0 is the Normal style's). richStrings are the texts whose
    // runs or phonetic guides QXlsx cannot write: each cell holds
    // richMarker(its index) until the post-pass swaps in the real <si>.
    QList<CellStyle> xfStyles;
    QList<RichString> richStrings;
    // M107 (D-124): the workbook's cell styles (cellStyleXfs, cellStyles) and
    // its <tableStyles> element (written with the dxfs the rules have taken).
    QList<NamedStyle> namedStyles;
    QByteArray tableStylesXml;

    // ---- M82 (D-091) ----
    // workbook.xml's <customWorkbookViews> (xlsx_views.h); empty: none.
    QByteArray customWorkbookViewsXml;

    // ---- M103 (D-119) ----
    // The workbook's links to other workbooks, in the order a formula's [n]
    // counts them: written last by xlsx_write_extlinks.cpp.
    QList<ExternalLink> externalLinks;

    // ---- M108 (D-125) ----
    // The legacy text queries behind tables (xlsx_queries.h), written with
    // the connections part by the carry stage's last pass.
    QList<TextQuery> textQueries;

    // ---- M74 (D-083): PivotTables (xlsx_write_pivot.h) ----
    // The pivots and caches written from the model, and what the carry
    // stage must do with the source's pivot parts: skip the replaced ones,
    // carry the untouched ones byte for byte (refreshOnLoad only when the
    // source data changed), keep slicers whose pivot was rewritten over an
    // unchanged cache.
    struct PivotPart {
        QString sheetPart; // the written worksheet part it hangs from
        PivotTable pivot;  // with its render: rowItems, colItems, location
    };
    QList<PivotPart> pivots;
    QList<PivotCache> pivotCaches;
    QHash<QString, QString> replacedPivotParts; // source pivot part → the name its replacement has
    QSet<QString> replacedCacheParts;
    QSet<QString> sameItemsCacheParts;          // replaced caches whose items did not change
    QSet<QString> untouchedCacheParts;          // modelled caches carried as read
    QSet<QString> staleCacheParts;              // … whose source data changed: refreshOnLoad
    QSet<QString> modelPivotParts;              // source pivot parts a PivotTable still names

    // M112: caches own filtering, worksheet views own presentation. Native
    // source ownership is retained independently so deleting every view still
    // removes exactly the former modeled definitions and drawing anchors.
    struct SelectorCachePatch {
        SelectorCache spec;
        QList<SelectorItem> items;
        QList<Value> indexedValues;
        QList<QPair<qint32, QString>> reports; // worksheet index, current report name
        std::optional<TimelineRange> bounds;
        qint32 nativeCacheId = -1;
        qint32 sourceField = -1;
        bool unchanged = false;
    };
    struct SelectorViewPatch {
        QString sheetPart;
        SelectorView spec;
        QRectF frame;
        bool unchanged = false;
    };
    QList<SelectorCachePatch> selectorCaches;
    QList<SelectorViewPatch> selectorViews;
    QHash<qint32, qint32> selectorPivotCacheIds;
    QHash<qint32, QSet<qint32>> selectorListedFields;

    // Charts. Grouping-only patches target a chart part QXlsx already wrote
    // (its grouping serialization is commented out upstream); generated
    // charts carry the full spec + anchor and land as new parts with an
    // anchor merged into the sheet's drawing.
    struct ChartPatch {
        QString sheetPart;      // the sheet the chart is anchored on
        QString qxlsxChartPart; // set for grouping-only patches ("xl/charts/chartN.xml")
        bool stacked = false;
        bool generate = false;  // true → generate part + anchor from `spec`
        ChartSpec spec;
        QRectF frame; // evaluated while the workbook geometry is available
        // M105 (D-122): the chart part's bytes — the chart's tree with caches
        // from the live cells. Empty: chartPartXml(spec), the older path.
        QByteArray partXml;
    };
    QList<ChartPatch> charts;

    // Pictures: the file's own bytes into xl/media plus an <xdr:pic> anchor
    // merged into the sheet's drawing (QXlsx re-encodes images as PNG and
    // sizes them from DPI, so it cannot carry these — see xlsx_post_images).
    struct ImagePatch {
        QString sheetPart;
        ImageSpec spec;
        QRectF frame;
    };
    QList<ImagePatch> images;

    struct ShapePatch {
        QString sheetPart;
        ShapeSpec spec;
        QRectF frame;
    };
    QList<ShapePatch> shapes;

    // ---- M114 (D-131): macros (xlsx_vba.h) ----
    // xl/vbaProject.bin written from the model because its code changed;
    // empty: the source's project is carried as read (or there is none).
    QByteArray vbaProject;
};

} // namespace QindaOffice::Calc::IO
