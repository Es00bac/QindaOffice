// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// A chart's formulas and caches (M105, D-122). A chart series is a set of
// formulas into a workbook (c:f: Sheet1!$B$2:$B$5) with caches holding what
// they showed (c:numCache, c:strCache). This file reads the formulas of a
// part, maps them through an edit (a moved row, a renamed sheet), refreshes
// the caches from live cells, fills a model with live data, and does the
// A1-range arithmetic Select Data and Switch Row/Column need.
//
// AGENT-CONTRACT: office_chart never reads cells. The host hands in a
// Resolver (QindaCalc's reads the workbook); everything here works on the
// data that resolver returns.

#include "chart_model.h"

#include "ooxml_xml.h"

#include <QList>
#include <QString>
#include <QStringList>

#include <functional>

namespace QindaOffice::Chart {

// What a formula's cells hold.
struct CellData {
    QStringList texts;           // the display text of each cell (the innermost level)
    QList<double> numbers;       // classic chart coercion (text may plot as zero)
    QList<double> rawNumbers;    // optional equally-sized numeric observations; text/logical/error/blank = NaN
    QList<QStringList> outer;    // outer levels of a multi-column / multi-row category range, nearest first
    QString formatCode;          // number format of the first cell ("" = General)
    bool allNumbers = false;     // every non-empty cell is a number
    bool isSingleCell = false;
};

// False when the formula names nothing the host can read (a constant, an
// external workbook): the cache stays as it is. `visibleOnly` (the chart's
// plotVisOnly): cells in hidden rows and columns are left out.
using Resolver = std::function<bool(const QString &formula, bool visibleOnly, CellData *out)>;

// Every c:f of the tree, in document order.
[[nodiscard]] QStringList formulasOf(const Ooxml::XmlElement &chartSpace);
// A copy of the tree with each formula replaced by fn(formula). An empty
// result leaves the formula as it was.
[[nodiscard]] Ooxml::XmlElementPtr mapFormulas(const Ooxml::XmlElement &chartSpace, const std::function<QString(const QString &)> &fn);

// Refreshes every cache of the tree from `resolve`; true when something
// changed (the tree is edited in place). Caches that already hold the data
// stay byte for byte as they are.
bool refreshCaches(Ooxml::XmlElement &chartSpace, const Resolver &resolve);

// The model with its series' data from the live cells (names, categories,
// values, x values, sizes, custom error amounts), as the formulas name them.
void applyData(Model &model, const Resolver &resolve);

// A copy of the tree without what points into other parts of its package — the
// embedded workbook (c:externalData), user shapes (c:userShapes), picture fills —
// for a chart that is written without its source's relationships.
[[nodiscard]] Ooxml::XmlElementPtr detachedFromParts(const Ooxml::XmlElement &chartSpace);

// ---- A1 ranges ------------------------------------------------------------------

struct RangeText {
    QString sheet;               // as written, quotes removed ("" = none)
    int row1 = 0, col1 = 0, row2 = 0, col2 = 0; // 0-based, normalised
    bool valid = false;
    [[nodiscard]] int rows() const { return row2 - row1 + 1; }
    [[nodiscard]] int columns() const { return col2 - col1 + 1; }
    [[nodiscard]] bool isCell() const { return rows() == 1 && columns() == 1; }
};

// "Sheet1!$A$1:$B$4", "'My Data'!B2", "A1:A5" (one area; a union gives invalid).
[[nodiscard]] RangeText parseRange(const QString &text);
// The formula text Excel writes: 'My Data'!$A$1:$B$4 (absolute).
[[nodiscard]] QString formatRange(const RangeText &range);
[[nodiscard]] QString columnName(int zeroBasedColumn);

// One series as Select Data names it.
struct SeriesRef {
    int index = -1;              // c:idx of the series it comes from (-1: a new one)
    QString name;                // a typed name (when nameFormula is empty)
    QString nameFormula;
    QString categoryFormula;
    QString valueFormula;
    QString xFormula;            // scatter and bubble
    QString sizeFormula;         // bubble
    bool operator==(const SeriesRef &) const = default;
};

// The series of the tree's plots as references, in c:order order.
[[nodiscard]] QList<SeriesRef> seriesRefs(const Ooxml::XmlElement &chartSpace);

// Switch Row/Column: the same cells read the other way round (series from
// rows instead of columns and the reverse). Empty when the references are
// not a rectangular block it can transpose.
[[nodiscard]] QList<SeriesRef> switchedRefs(const QList<SeriesRef> &refs, bool xy);

// The block of cells a chart plots, from its series (their union's bounding
// box on one sheet); invalid when they name several sheets or none.
[[nodiscard]] RangeText plottedBlock(const QList<SeriesRef> &refs);

} // namespace QindaOffice::Chart
