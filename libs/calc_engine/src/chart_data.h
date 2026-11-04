// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Charts and the workbook (M105, D-122): the glue between a ChartSpec — a
// DrawingML tree whose series are formulas — and the cells those formulas
// name. It reads cells for office_chart (the resolver behind live drawing and
// cache refresh), builds the model a painter draws, makes the chart of an
// Insert Chart request, mirrors a part into the older ChartSpec fields and
// rewrites a part's formulas when rows, columns and sheets change.
//
// AGENT-CONTRACT: office_chart never reads the workbook and the workbook
// never reads chart XML; everything that needs both lives here.

#include "chart_model.h"
#include "chart_refs.h"
#include "chart_spec.h"
#include "workbook.h"

#include "ooxml_theme.h"

#include <functional>

namespace QindaOffice::Calc {

// The cells a chart formula names, as office_chart's Resolver wants them.
[[nodiscard]] Chart::Resolver chartResolver(const Workbook &book);

// The workbook's theme (the one its package carried, else Office's).
[[nodiscard]] Ooxml::Theme workbookTheme(const Workbook &book);

// The tree of a chart: its part's, else one generated from the older fields
// (kind, range or series list) — what a chart made before M105 or by the
// agent API is written and drawn as.
[[nodiscard]] Ooxml::XmlElementPtr chartTree(const ChartSpec &spec, const Workbook &book);

// The model to paint: the tree read against the workbook's theme with the
// live data of its cells.
[[nodiscard]] Chart::Model chartModel(const ChartSpec &spec, const Workbook &book);

// Puts the tree into `spec` as an edited part and mirrors it into the older
// fields (kind, title, series).
void setChartTree(ChartSpec &spec, Ooxml::XmlElementPtr tree, bool edited = true);
// Mirrors the part's kind, title and series into the older fields.
void syncChartFields(ChartSpec &spec);

// ---- Insert Chart ----------------------------------------------------------------

// How a block of cells is read as a chart: Excel's rule of thumb — series in
// columns unless there are more columns than rows, the first row naming the
// series when it holds text, the first column naming categories when it holds
// text or dates.
struct ChartLayout {
    bool seriesInColumns = true;
    bool headerRow = false;      // the first row names the series
    bool headerColumn = false;   // the first column names the categories
};
[[nodiscard]] ChartLayout guessChartLayout(const Workbook &book, qint32 sheet, const CellRange &range, const QString &kindId);

// A new chart on `sheet` at (row, col) showing `range`.
[[nodiscard]] ChartSpec makeChart(const Workbook &book, const QString &kindId, qint32 sheet, const CellRange &range,
                                  const ChartLayout &layout, const QString &title, int row, int col);

// ---- structural edits ------------------------------------------------------------

// A copy of the part with every formula mapped through `fn` (see
// Chart::mapFormulas); series whose values ended as #REF! are dropped. The
// result has no series when the whole chart's data is gone.
[[nodiscard]] std::shared_ptr<const ChartPart> mappedPart(const ChartPart &part, const std::function<QString(const QString &)> &fn);
[[nodiscard]] bool chartHasSeries(const ChartSpec &spec);

} // namespace QindaOffice::Calc
