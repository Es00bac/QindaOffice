// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// ChartSpec (plan section 7.2): a chart anchored on a sheet as a floating
// object. The spec is plain data in the workbook so xlsx export flows
// through the model; the app renders live previews with Qt Charts when
// QQO_WITH_CHARTS is enabled. QXlsx has no public chart-read API, so
// loading a file with charts drops them with a warning (documented
// limitation, plan section 7.2).

#include "value.h"
#include "drawing_info.h"

#include "ooxml_xml.h"

#include <QList>
#include <QString>

#include <memory>

namespace QindaOffice::Calc {

// One chart series as an imported file spells it: explicit category and
// value ranges (sheet-qualified, xlsx reference syntax) plus the series
// title. Imported charts are usually NOT one contiguous block (a shared
// category column with scattered value columns), which the single-range
// form cannot say.
struct ChartSeriesSpec {
    QString name;
    QString catRange;
    QString valRange;
    bool operator==(const ChartSeriesSpec &) const = default;
};

// M105 (D-122): a chart as DrawingML — the c:chartSpace of a chart read from
// a file or made here. The tree IS the chart: the model a painter reads
// (office_chart/chart_read.h) and the edit operations (chart_doc.h) are
// derived from it, and a save writes the source part byte for byte unless a
// chart command changed it.
//
// AGENT-CONTRACT: published parts are shared and never mutated; an edit
// clones the tree (Chart::Doc), and the document stores a new part.
// structure.cpp rewrites the tree's formulas through row and column edits
// (they do not set `edited`); calc_io's writer carries the source part from
// WorkbookSource::carried while it can.
struct ChartPart {
    Ooxml::XmlElementPtr tree;       // the c:chartSpace
    QString sourcePart;              // the part it was read from; empty: made here
    QString sourceSheet;             // the worksheet part whose drawing held it (a chart sheet: its part)
    qint32 sourceObject = -1;        // its anchor's position among the source drawing's children
    bool edited = false;             // changed by a chart command since it was read
    bool operator==(const ChartPart &) const = default;
};

struct ChartSpec {
    enum class Kind { Bar, StackedBar, Line, Area, Pie, Scatter };
    Kind kind = Kind::Bar;
    QString title;
    QString rangeText; // "A1:B5" form, on `sheet`
    bool headerH = false; // first row carries series/categories names
    bool headerV = false;
    // A non-empty series list wins for rendering and export; rangeText +
    // headerH/V remains the UI authoring path (ChartDialog).
    QList<ChartSeriesSpec> series;
    qint32 sheet = 0;
    int anchorRow = 0; // floating-object anchor cell
    int anchorCol = 0;
    int offsetX = 0;   // M105: pixels into the anchor cell (Excel's colOff / rowOff)
    int offsetY = 0;
    int widthPx = 480;
    int heightPx = 320;
    // A PivotChart's PivotTable as Excel names it ("[Book1.xlsx]Pivot!
    // PivotTable1", c:pivotSource; M74, D-083). Such a chart is shown but
    // never written from the model: the save carries its anchor and chart
    // part as read, so Excel still finds a PivotChart (xlsx_read_drawings).
    QString pivotSource;
    // M105 (D-122): the chart as DrawingML. Set for every chart read from a
    // file and every chart made by the Insert Chart dialog; the fields above
    // are then a mirror of it (kept for the older code paths and tests).
    std::shared_ptr<const ChartPart> part;
    // Moved or resized here: a save rewrites the anchor's corners.
    bool geometryEdited = false;
    DrawingInfo info;

    bool operator==(const ChartSpec &) const = default;
};

// Parses "A1:B5" (case-insensitive, optional $ anchors) into a CellRange;
// returns an invalid range on malformed input. Whole rows/columns are not
// supported for charts (v1).
[[nodiscard]] CellRange parseChartRange(const QString &text);

} // namespace QindaOffice::Calc
