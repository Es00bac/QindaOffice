// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Painting a chart (M105, D-122): the read model drawn with QPainter, the
// way Excel draws it — every classic chart type (column and bar, line, area,
// pie and doughnut, pie of pie and bar of pie, scatter, bubble, radar,
// stock, surface), combo charts with a secondary value axis, and every
// element: titles, axes (scaling, log, reversed, units, number formats),
// gridlines, legend, data labels, data table, error bars, trendlines, up /
// down bars, high-low and drop lines, series lines.
//
// AGENT-NOTE: honest limits, recorded in D-122. The 3-D variants (3-D
// column, bar, line, area, pie, surface) are drawn in their 2-D projection:
// the view3D rotation, depth and walls are read, kept and written back but
// not rendered; a 3-D surface is drawn as its contour view (coloured value
// bands). Picture fills draw as a plain colour. Pie of pie / bar of pie
// split by Excel's rules for "auto" only approximately. The painter is an
// approximation of Excel's layout engine: element positions follow Excel's
// defaults and manual layouts, not Excel's pixel-exact text metrics.

#include "chart_model.h"
#include "chart_numfmt.h"

#include <QPainter>
#include <QRectF>

namespace QindaOffice::Chart {

struct PaintOptions {
    // Number formatting for labels (default: basicFormat).
    NumberFormatter formatter;
    // Device pixels per point: 96/72 draws a 480×288 px chart as Excel does
    // at 100 %. 0: derived from `rect` so the chart keeps the proportions of
    // a 480×288 px original (a slide's or a page's scaled chart).
    qreal pointScale = 0;
    QString fontFamily;           // "" = the chart's own, else the application's
    // What shows through a chart area that has no fill of its own.
    QColor surface;               // invalid: nothing is painted under it
    // Draws the series colours this chart style's automatic palette would
    // use for series `index` of `count` (exposed for galleries and tests).
    int highlightSeries = -1;     // a series to draw emphasised (selection), -1 none
};

// Draws `model` into `rect`.
void paint(QPainter *painter, const QRectF &rect, const Model &model, const PaintOptions &options = {});

// The colour the chart gives series `index` when it has no fill of its own.
[[nodiscard]] QColor automaticSeriesColor(const Model &model, int index);

// What a series is drawn in: its own fill, else its line, else the
// automatic colour.
[[nodiscard]] QColor seriesColor(const Model &model, int index);

} // namespace QindaOffice::Chart
