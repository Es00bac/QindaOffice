// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// The read model of a DrawingML chart (M105, D-122): everything a painter
// and a chart editor need to know about a c:chartSpace — plots of every
// kind, their series with the data each draws, axes, titles, the legend,
// data labels, error bars, trendlines, the data table — derived from the
// part's XML tree by chart_read.h and never edited directly. Changes go
// through chart_doc.h (they patch a copy of the XML tree, so everything the
// model does not name survives) and the model is read again.
//
// AGENT-NOTE: the model holds the data it DRAWS (series values, category
// labels). Where those come from is the owner's business: the reader fills
// them from the part's caches (c:numCache / c:strCache), QindaCalc then
// replaces them with the live cells the series formulas (c:f) name.
// AGENT-CONTRACT: a series' `values` etc. hold NaN for a gap (an empty cell
// or a #N/A); the painter treats NaN as c:dispBlanksAs says.

#include "chart_style.h"

#include <QList>
#include <QString>
#include <QStringList>

#include <cmath>
#include <limits>

namespace QindaOffice::Chart {

inline constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

// ---- text --------------------------------------------------------------------

// A chart title, an axis title or a display-unit label: its text (paragraphs
// joined by '\n'), or the cell it is linked to.
struct Title {
    bool present = false;
    bool overlay = false;
    QString text;
    QString formula;             // c:tx/c:strRef/c:f ("" = typed text)
    TextStyle style;             // the first run's look over the element's txPr
    ShapeFormat shape;
    ManualLayout layout;
    bool operator==(const Title &) const = default;
};

// ---- data labels -------------------------------------------------------------

// The choices of c:dLbls (series or plot level) and of one c:dLbl.
struct LabelFormat {
    NumberFormat numFmt;
    ShapeFormat shape;
    TextStyle text;
    QString position;            // "" = the kind's default; ctr inEnd inBase outEnd bestFit l r t b
    bool showLegendKey = false;
    bool showValue = false;
    bool showCategory = false;
    bool showSeries = false;
    bool showPercent = false;
    bool showBubbleSize = false;
    QString separator;           // "" = ", "
    bool operator==(const LabelFormat &) const = default;
};

// One point's c:dLbl: deleted, or its own choices and/or its own text.
struct PointLabel {
    int index = 0;
    bool deleted = false;
    LabelFormat format;
    QString text;                // custom text ("" = the shown parts)
    ManualLayout layout;
    bool operator==(const PointLabel &) const = default;
};

struct DataLabels {
    bool present = false;        // a c:dLbls element exists
    bool deleted = false;        // c:delete val="1"
    LabelFormat format;
    bool leaderLines = false;
    ShapeFormat leaderLine;
    QList<PointLabel> points;
    // Whether anything would be drawn for the series' points.
    [[nodiscard]] bool anyShown() const
    {
        return present && !deleted
            && (format.showValue || format.showCategory || format.showSeries || format.showPercent
                || format.showBubbleSize || !points.isEmpty());
    }
    bool operator==(const DataLabels &) const = default;
};

// ---- series decorations ------------------------------------------------------

struct ErrorBars {
    bool present = false;
    QString direction;           // "x" | "y" ("" = y; a bar/line chart has only y)
    QString barType = QStringLiteral("both"); // both | plus | minus
    QString valueType = QStringLiteral("fixedVal"); // fixedVal percentage stdDev stdErr cust
    bool noEndCap = false;
    double value = 1;            // c:val
    QString plusFormula, minusFormula;
    QList<double> plus, minus;   // custom amounts, per point (NaN = none)
    ShapeFormat line;
    bool operator==(const ErrorBars &) const = default;
};

struct Trendline {
    QString name;                // "" = Excel's "Linear (Series1)"
    QString type = QStringLiteral("linear"); // linear exp log poly power movingAvg
    int order = 2;               // polynomial
    int period = 2;              // moving average
    double forward = 0;
    double backward = 0;
    std::optional<double> intercept;
    bool displayRSquared = false;
    bool displayEquation = false;
    ShapeFormat line;
    NumberFormat labelFormat;
    ManualLayout labelLayout;
    TextStyle labelText;
    bool operator==(const Trendline &) const = default;
};

// c:dPt: one point's own look.
struct PointFormat {
    int index = 0;
    ShapeFormat shape;
    Marker marker;
    int explosion = -1;          // pie slices; -1 = none given
    int invertIfNegative = -1;
    bool operator==(const PointFormat &) const = default;
};

// Native ChartEx layout options (M110, D-127). Raw observations stay in
// Series::values; binning/quartiles are computed views, never baked caches.
struct ModernOptions {
    std::optional<double> binWidth, underflow, overflow;
    int binCount = 0; // 0 = Scott's normal-reference rule
    bool aggregateCategories = false;
    bool closedRight = true;
    bool inclusiveMedian = false;
    bool showMean = true, showMeanLine = false, showOutliers = true, showInnerPoints = false;
    bool connectors = true;
    QList<int> totals;
    QString parentLabels = QStringLiteral("banner");
    bool operator==(const ModernOptions &) const = default;
};

// ---- series ------------------------------------------------------------------

struct Series {
    int index = 0;               // c:idx
    int order = 0;               // c:order (the legend's and the stack's order)
    int plot = 0;                // its plot in Model::plots
    // What it draws.
    QString name;
    QString nameFormula;
    QStringList categories;      // the labels of the innermost level
    QList<QStringList> outerLevels; // multi-level categories, nearest first
    QList<double> categoryNumbers;  // numeric categories (dates, numbers); NaN = text
    QString categoryFormula;
    QString categoryFormat;      // formatCode of a numeric category cache
    QList<double> values;        // y values / bar heights / pie slices
    QString valueFormula;
    QString valueFormat;         // formatCode of the values ("General")
    QList<double> xValues;       // scatter and bubble x
    QString xFormula;
    QList<double> sizes;         // bubble sizes
    QString sizeFormula;
    // ChartEx layoutPr belongs to the individual series. Classic charts leave
    // this unset; Plot::modern remains the first-series default for callers.
    std::optional<ModernOptions> modern;
    // How it looks.
    ShapeFormat shape;
    Marker marker;
    bool smooth = false;
    bool hasSmooth = false;
    int explosion = 0;           // pie: percent of the radius
    int invertIfNegative = -1;
    QList<PointFormat> points;
    DataLabels labels;
    QList<ErrorBars> errorBars;
    QList<Trendline> trendlines;
    // The series count of its data, for the painter's loops.
    [[nodiscard]] int pointCount() const
    {
        return int(qMax(qMax(values.size(), categories.size()), qMax(xValues.size(), sizes.size())));
    }
    [[nodiscard]] const PointFormat *pointFormat(int idx) const
    {
        for (const PointFormat &p : points) {
            if (p.index == idx) {
                return &p;
            }
        }
        return nullptr;
    }
};

// ---- plots -------------------------------------------------------------------

enum class PlotKind { Bar, Line, Area, Pie, Doughnut, OfPie, Scatter, Bubble, Radar, Stock, Surface,
                      Histogram, Pareto, BoxWhisker, Waterfall, Funnel, Treemap, Sunburst };

[[nodiscard]] inline bool isModern(PlotKind kind) { return kind >= PlotKind::Histogram; }

struct Plot {
    ModernOptions modern;
    PlotKind kind = PlotKind::Bar;
    bool threeD = false;         // bar3DChart, line3DChart, ... (drawn flat, see chart_paint.h)
    QString element;             // "barChart", "lineChart", ...
    QString barDir = QStringLiteral("col"); // bar charts: col | bar
    QString grouping = QStringLiteral("clustered"); // clustered stacked percentStacked standard
    bool varyColors = false;
    int gapWidth = 150;
    int overlap = 0;
    int gapDepth = 150;
    bool lineMarkers = true;     // c:lineChart/c:marker
    QString scatterStyle = QStringLiteral("lineMarker");
    QString radarStyle = QStringLiteral("standard"); // standard marker filled
    int firstSliceAngle = 0;
    int holeSize = 50;           // doughnut, percent
    QString ofPieType = QStringLiteral("pie"); // pie | bar
    QString splitType = QStringLiteral("auto"); // auto pos val percent cust
    double splitPos = 0;
    int secondPieSize = 75;
    int bubbleScale = 100;
    bool showNegativeBubbles = false;
    QString sizeRepresents = QStringLiteral("area"); // area | w
    bool bubble3D = false;
    bool wireframe = false;      // surface
    QList<QColor> bandColors;    // surface bands c:bandFmts, in order (invalid = auto)
    // Lines and bars the plot adds.
    bool hiLowLines = false;
    ShapeFormat hiLowLineFormat;
    bool dropLines = false;
    ShapeFormat dropLineFormat;
    bool upDownBars = false;
    int upDownGapWidth = 150;
    ShapeFormat upBarFormat, downBarFormat;
    bool serLines = false;
    ShapeFormat serLineFormat;
    DataLabels labels;           // plot-level c:dLbls
    QList<int> axisIds;
    [[nodiscard]] bool stacked() const { return grouping == u"stacked" || grouping == u"percentStacked"; }
    [[nodiscard]] bool percent() const { return grouping == u"percentStacked"; }
    [[nodiscard]] bool horizontal() const { return kind == PlotKind::Bar && barDir == u"bar"; }
    [[nodiscard]] bool hasAxes() const
    {
        return kind != PlotKind::Pie && kind != PlotKind::Doughnut && kind != PlotKind::OfPie
            && kind != PlotKind::Funnel && kind != PlotKind::Treemap && kind != PlotKind::Sunburst;
    }
};

// ---- axes --------------------------------------------------------------------

struct Axis {
    enum class Kind { Category, Value, Date, Series };
    Kind kind = Kind::Value;
    int id = 0;
    bool deleted = false;
    QString position;            // l b r t
    int crossAxisId = 0;
    QString crosses = QStringLiteral("autoZero"); // autoZero | min | max
    std::optional<double> crossesAt;
    std::optional<double> min, max;
    double logBase = 0;          // 0 = linear scale
    bool reversed = false;       // c:orientation maxMin
    bool majorGridlines = false;
    ShapeFormat majorGridFormat;
    bool minorGridlines = false;
    ShapeFormat minorGridFormat;
    Title title;
    NumberFormat numFmt;
    QString majorTick = QStringLiteral("cross"); // none in out cross
    QString minorTick = QStringLiteral("none");
    QString tickLabelPosition = QStringLiteral("nextTo"); // high low nextTo none
    ShapeFormat shape;
    TextStyle text;
    std::optional<double> majorUnit, minorUnit;
    QString displayUnit;         // builtInUnit: hundreds thousands millions ... ; "" = none
    double customUnit = 0;       // c:custUnit
    bool displayUnitLabel = false;
    Title displayUnitTitle;
    QString crossBetween = QStringLiteral("between"); // between | midCat
    // Category axes.
    bool autoCategories = true;
    int labelOffset = 100;
    int tickLabelSkip = 0;
    int tickMarkSkip = 0;
    bool noMultiLevelLabels = false;
    // Date axes.
    QString baseTimeUnit, majorTimeUnit, minorTimeUnit;
    [[nodiscard]] bool isValue() const { return kind == Kind::Value; }
    [[nodiscard]] bool horizontal() const { return position == u"b" || position == u"t"; }
};

// ---- the rest of the chart ---------------------------------------------------

struct Legend {
    bool present = false;
    QString position = QStringLiteral("r"); // r l t b tr
    bool overlay = false;
    ShapeFormat shape;
    TextStyle text;
    ManualLayout layout;
    QList<int> deletedEntries;   // c:legendEntry with c:delete
    bool operator==(const Legend &) const = default;
};

struct DataTable {
    bool present = false;
    bool horizontalBorder = true;
    bool verticalBorder = true;
    bool outline = true;
    bool legendKeys = true;
    ShapeFormat shape;
    TextStyle text;
    bool operator==(const DataTable &) const = default;
};

struct View3D {
    bool present = false;
    int rotX = 15;
    int rotY = 20;
    int hPercent = 100;
    int depthPercent = 100;
    bool rightAngleAxes = true;
    int perspective = 30;
    bool operator==(const View3D &) const = default;
};

struct Model {
    // c:chartSpace
    bool roundedCorners = false;
    bool date1904 = false;
    int style = 2;               // c:style / c14:style (1-48, 101-148)
    ShapeFormat chartShape;      // the chart area
    TextStyle text;              // the chart's default text
    QList<QColor> palette;       // accent1..6 of the theme in force
    QString pivotSource;         // non-empty: a PivotChart
    // c:chart
    Title title;
    bool autoTitleDeleted = false;
    View3D view3D;
    ShapeFormat floor, sideWall, backWall;
    ManualLayout plotLayout;
    ShapeFormat plotShape;       // the plot area
    QList<Plot> plots;
    QList<Series> series;        // in c:order order
    QList<Axis> axes;
    Legend legend;
    DataTable dataTable;
    bool plotVisibleOnly = true;
    QString blanksAs = QStringLiteral("gap"); // gap | zero | span
    bool showLabelsOverMax = true;

    [[nodiscard]] bool isEmpty() const { return plots.isEmpty(); }
    [[nodiscard]] const Axis *axis(int id) const
    {
        for (const Axis &a : axes) {
            if (a.id == id) {
                return &a;
            }
        }
        return nullptr;
    }
    // The series drawn by plot `p`, in order.
    [[nodiscard]] QList<int> seriesOfPlot(int p) const
    {
        QList<int> out;
        for (int i = 0; i < series.size(); ++i) {
            if (series.at(i).plot == p) {
                out.append(i);
            }
        }
        return out;
    }
    // The plot's two axes (category-like first), nullptr where it has none.
    [[nodiscard]] const Axis *categoryAxisOf(int p) const
    {
        for (const int id : plots.value(p).axisIds) {
            if (const Axis *a = axis(id); a != nullptr && a->kind != Axis::Kind::Value) {
                return a;
            }
        }
        return nullptr;
    }
    [[nodiscard]] const Axis *valueAxisOf(int p) const
    {
        const Axis *found = nullptr;
        for (const int id : plots.value(p).axisIds) {
            if (const Axis *a = axis(id); a != nullptr && a->kind == Axis::Kind::Value) {
                found = a; // a scatter's second value axis is the y axis
            }
        }
        return found;
    }
};

} // namespace QindaOffice::Chart
