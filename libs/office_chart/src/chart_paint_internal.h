// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Internal to chart_paint*.cpp (M105, D-122): the paint environment, the
// shared drawing helpers, axis scales and the axis groups plots are drawn
// in.

#include "chart_paint.h"

#include <QFont>
#include <QList>
#include <QPainterPath>

namespace QindaOffice::Chart::Paint {

void paintModern(const struct Env &env, const QRectF &rect);

// ---- colours of the automatic look (Excel 2013+: flat, light grey) --------------
inline const QColor kInk(0x59, 0x59, 0x59);       // tx1 65 % — text
inline const QColor kGridline(0xD9, 0xD9, 0xD9);  // tx1 15 % — gridlines, borders
inline const QColor kAxisLine(0xBF, 0xBF, 0xBF);
inline const QColor kPaper(0xFF, 0xFF, 0xFF);

struct Env {
    QPainter *p = nullptr;
    const Model *m = nullptr;
    const PaintOptions *o = nullptr;
    qreal px = 96.0 / 72.0;       // device pixels per point
    QString family;

    [[nodiscard]] qreal pt(qreal points) const { return points * px; }
    [[nodiscard]] QString format(double value, const QString &code) const;
    // The chart's text style overlaid by the element's, as a font; sizes in
    // points scaled to the device.
    [[nodiscard]] QFont font(const TextStyle &style, qreal defaultPoints, bool defaultBold = false) const;
    [[nodiscard]] QColor textColor(const TextStyle &style, const QColor &fallback = kInk) const;
};

// ---- pens, brushes, shapes ----------------------------------------------------------

[[nodiscard]] QPen penOf(const Env &env, const Stroke &stroke, const QColor &autoColor, qreal autoWidthPoints);
[[nodiscard]] QBrush brushOf(const Env &env, const Fill &fill, const QColor &autoColor, const QRectF &box);
// Fills and outlines `path` as `shape` says, the automatic colours where it
// does not.
void drawShape(const Env &env, const QPainterPath &path, const ShapeFormat &shape, const QColor &autoFill,
               const QColor &autoLine, qreal autoLineWidthPoints = 0.75);
void drawShape(const Env &env, const QRectF &rect, const ShapeFormat &shape, const QColor &autoFill,
               const QColor &autoLine, qreal autoLineWidthPoints = 0.75);

// ---- text -----------------------------------------------------------------------------

[[nodiscard]] QSizeF textSize(const QString &text, const QFont &font);
// `flags`: Qt::Alignment | Qt::TextWordWrap. Rotation in degrees about the
// box's centre.
void drawText(const Env &env, const QRectF &box, const QString &text, const QFont &font, const QColor &color,
              int flags = Qt::AlignCenter, qreal rotation = 0);

// ---- series colours -------------------------------------------------------------------

struct SeriesLook {
    QColor fill;
    QColor line;
    qreal lineWidth = 2.25;      // points
    bool filled = true;          // the shape has a fill
    bool stroked = true;         // the shape has an outline / the line is drawn
    Qt::PenStyle dash = Qt::SolidLine;
};
[[nodiscard]] SeriesLook lookOf(const Env &env, int series);
// A point's own colour, else the series', else (vary colours) the palette's.
[[nodiscard]] QColor pointColor(const Env &env, int series, int point);

// ---- scales ---------------------------------------------------------------------------

struct Scale {
    double min = 0;
    double max = 1;
    double major = 1;
    double minor = 0;            // 0 = none
    bool log = false;
    double base = 10;
    bool reversed = false;
    // Position of `v` along the axis, 0 at the start (the left or the
    // bottom), 1 at the end; reversal applied.
    [[nodiscard]] double fraction(double v) const;
    [[nodiscard]] QList<double> majorTicks() const;
    [[nodiscard]] QList<double> minorTicks() const;
};

// The scale Excel chooses for data in [lo, hi] on a `lengthPx` long axis,
// overridden by what `axis` fixes. `zeroBased`: bars and areas start at 0.
[[nodiscard]] Scale makeScale(double lo, double hi, const Axis &axis, qreal lengthPx, bool zeroBased);
// An axis label: the value in the axis' number format, display units applied.
[[nodiscard]] QString axisLabel(const Env &env, const Axis &axis, double value, const QString &sourceFormat);
// The divisor of an axis' display unit (1 when it has none) and its caption.
[[nodiscard]] double displayUnitDivisor(const Axis &axis);
[[nodiscard]] QString displayUnitName(const Axis &axis);

// ---- axis groups ----------------------------------------------------------------------

// The plots drawn on one pair of axes (the primary or the secondary group).
struct Group {
    QList<int> plots;
    const Axis *x = nullptr;     // category / date / x-value axis
    const Axis *y = nullptr;     // value axis
    bool swap = false;           // bar charts: the category axis is vertical
    bool secondary = false;
    bool xNumeric = false;       // x by value (scatter, bubble)
    bool between = true;         // points at band centres (crossBetween)
    int categories = 0;
    Scale xScale;                // numeric x
    Scale yScale;
    [[nodiscard]] double xFraction(double position) const;
    [[nodiscard]] QPointF map(const QRectF &plot, double xPosition, double yValue) const;
};

// The groups of the chart's cartesian plots, scales fitted to the data and
// to the plot's size.
[[nodiscard]] QList<Group> buildGroups(const Env &env, const QSizeF &plotSize);

// ---- the parts, one file each ----------------------------------------------------------

// chart_paint_axes.cpp: the room the axes' labels and titles need around the
// plot, and the axes and gridlines themselves.
struct AxisMargins {
    qreal left = 0, right = 0, top = 0, bottom = 0;
};
[[nodiscard]] AxisMargins measureAxes(const Env &env, const QList<Group> &groups, const QRectF &area);
void paintGridlines(const Env &env, const QList<Group> &groups, const QRectF &plot);
void paintAxes(const Env &env, const QList<Group> &groups, const QRectF &plot);
void paintDataTable(const Env &env, const QList<Group> &groups, const QRectF &plot, const QRectF &table);
[[nodiscard]] qreal dataTableHeight(const Env &env, const QList<Group> &groups);

// What a plot's painter hands to the overlays (labels, error bars,
// trendlines): where each point of a series was drawn.
struct Drawn {
    int series = -1;
    int plot = 0;
    QList<QPointF> anchors;      // the end of a bar, the point of a line (null: no point)
    QList<QPointF> bases;        // a bar's other end (= anchors elsewhere)
    QList<QPointF> outward;      // unit vector pointing away from the base
    QList<bool> valid;
    void add(const QPointF &anchor, const QPointF &base, const QPointF &direction, bool ok)
    {
        anchors.append(anchor);
        bases.append(base);
        outward.append(direction);
        valid.append(ok);
    }
};

// chart_paint_cartesian.cpp: bars, lines and areas of every group in z order,
// then the overlays.
void paintCartesianPlots(const Env &env, const QList<Group> &groups, const QRectF &plot);
// chart_paint_stock.cpp
void paintStockPlot(const Env &env, const Group &group, int plotIndex, const QRectF &plot, QList<Drawn> *out);
void paintScatterPlot(const Env &env, const Group &group, int plotIndex, const QRectF &plot, QList<Drawn> *out);
void paintBubblePlot(const Env &env, const Group &group, int plotIndex, const QRectF &plot, QList<Drawn> *out);
// chart_paint_polar.cpp
void paintPie(const Env &env, int plotIndex, const QRectF &area);
void paintRadar(const Env &env, int plotIndex, const QRectF &area);
// chart_paint_surface.cpp
void paintSurface(const Env &env, int plotIndex, const QRectF &area);
// chart_paint_labels.cpp
void paintMarker(const Env &env, const QPointF &at, const Marker &marker, const QColor &autoFill, const QColor &autoLine,
                 int automaticSymbol, qreal sizePoints);
void paintOverlays(const Env &env, const Group &group, const QRectF &plot, const QList<Drawn> &drawn);
// The label text of point `i` of series `s` (value, category, series name,
// percent, as the labels' choices say).
[[nodiscard]] QString labelText(const Env &env, const Group *group, int series, int i, const LabelFormat &format, double percentOfTotal);
// The label choices in force for a point: the point's own, the series', the plot's.
[[nodiscard]] const DataLabels *seriesLabels(const Model &model, int series);
[[nodiscard]] bool labelFor(const Model &model, int series, int point, LabelFormat *format, QString *customText, bool *deleted);
void paintLabelBox(const Env &env, const QRectF &box, const QString &text, const LabelFormat &format);

// chart_paint_legend.cpp
struct LegendEntry {
    QString text;
    SeriesLook look;
    int kind = 0;                // 0 box, 1 line with marker, 2 line only
    Marker marker;
    int series = -1;
};
[[nodiscard]] QList<LegendEntry> legendEntries(const Env &env);
[[nodiscard]] QSizeF legendSize(const Env &env, const QList<LegendEntry> &entries, bool vertical, qreal maxExtent);
void paintLegend(const Env &env, const QRectF &box, const QList<LegendEntry> &entries, bool vertical);

// The value of series `s` at point `i` as drawn: NaN stays NaN, percent
// stacking applied by the caller. Gaps as the chart's blanksAs says.
[[nodiscard]] double valueAt(const Series &series, int i);
// The category label of point `i` of the chart (the first series that has one).
[[nodiscard]] QString categoryLabel(const Env &env, int plot, int i, const Axis *axis);
[[nodiscard]] int categoryCountOf(const Model &model, int plot);

} // namespace QindaOffice::Chart::Paint
