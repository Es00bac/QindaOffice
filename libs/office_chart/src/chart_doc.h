// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Editing a chart (M105, D-122): the operations behind Excel's Chart Design
// and Format tabs — Add Chart Element, Quick Layout, Change Colors, Chart
// Styles, Select Data, Change Chart Type, the Format panes — as changes to a
// COPY of the part's XML tree. The tree is the chart; the read model
// (chart_model.h) is a view of it, read again after every change. Because
// each operation touches only the elements it names, everything it does not
// (extensions, per-point formats, text runs, the chart style parts' links)
// survives an edit, and an edited chart is still the chart Excel wrote.
//
// Series and plots are addressed by their position in the read model
// (Model::series, Model::plots); axes by their role in the chart.
//
// AGENT-GUARD: every element goes in through the schema order tables
// (chart_xml.h) and the part is validated against dml-chart.xsd by the tests
// after each operation; an operation returns false, leaving the tree
// untouched, when it does not apply (a gridline on a pie, a trendline on a
// stacked series — Excel refuses those too).

#include "chart_catalog.h"
#include "chart_model.h"
#include "chart_read.h"
#include "chart_refs.h"

#include "ooxml_xml.h"

namespace QindaOffice::Chart {

enum class AxisRole { PrimaryHorizontal, PrimaryVertical, SecondaryHorizontal, SecondaryVertical, Depth };

enum class TitleMode { None, Above, Overlay };

enum class LegendMode { None, Right, Top, Left, Bottom, TopRight, OverlayRight, OverlayLeft };

struct DataLabelOptions {
    bool value = true;
    bool category = false;
    bool series = false;
    bool percent = false;
    bool bubbleSize = false;
    bool legendKey = false;
    QString position;            // "" = the kind's default; ctr inEnd inBase outEnd bestFit l r t b
    QString separator;           // "" = default
    QString numberFormat;        // "" = the data's
    bool leaderLines = false;
};

struct ErrorBarOptions {
    QString direction;           // "x" | "y" ("" = the chart's only direction)
    QString barType = QStringLiteral("both");
    QString valueType = QStringLiteral("fixedVal");
    bool noEndCap = false;
    double value = 1;
    QString plusFormula;         // custom ranges
    QString minusFormula;
};

class Doc {
public:
    // Edits a copy of `chartSpace`.
    explicit Doc(const Ooxml::XmlElement &chartSpace);
    // Takes the tree over (the caller no longer shares it).
    explicit Doc(Ooxml::XmlElementPtr ownedTree);

    [[nodiscard]] Ooxml::XmlElementPtr tree() const { return m_root; }
    [[nodiscard]] Model model(const ReadOptions &options = {}) const { return readModel(*m_root, options); }

    // ---- Add Chart Element ----
    bool setModernOptions(const ModernOptions &options, int seriesIndex = -1); // -1 applies to all native series
    bool setChartTitle(TitleMode mode, const QString &text = QString());
    bool setAxisTitle(AxisRole role, const QString &text); // "" removes
    bool setAxisVisible(AxisRole role, bool visible);
    bool setGridlines(AxisRole role, bool major, bool minor);
    bool setLegend(LegendMode mode);
    // `series` -1: every series. nullopt removes the labels.
    bool setDataLabels(int series, const std::optional<DataLabelOptions> &options);
    bool setDataTable(bool on, bool legendKeys = true);
    bool setErrorBars(int series, const std::optional<ErrorBarOptions> &options);
    bool setTrendline(int series, const std::optional<Trendline> &line); // replaces the series' trendlines
    bool addTrendline(int series, const Trendline &line);
    bool setUpDownBars(bool on);
    bool setHighLowLines(bool on);
    bool setDropLines(bool on);
    bool setSeriesLines(bool on);

    // ---- Format Axis ----
    bool setAxisMin(AxisRole role, std::optional<double> value);
    bool setAxisMax(AxisRole role, std::optional<double> value);
    bool setAxisMajorUnit(AxisRole role, std::optional<double> value);
    bool setAxisMinorUnit(AxisRole role, std::optional<double> value);
    bool setAxisLogBase(AxisRole role, double base); // 0 = linear
    bool setAxisReversed(AxisRole role, bool reversed);
    bool setAxisCrosses(AxisRole role, const QString &crosses, std::optional<double> at = std::nullopt);
    bool setAxisNumberFormat(AxisRole role, const QString &code, bool sourceLinked);
    bool setAxisTickLabels(AxisRole role, const QString &position); // high low nextTo none
    bool setAxisTickMarks(AxisRole role, const QString &major, const QString &minor); // none in out cross
    bool setDisplayUnits(AxisRole role, const QString &unit, bool showLabel); // "" = none

    // ---- Format series, points, areas ----
    bool setSeriesFill(int series, const Fill &fill);
    bool setSeriesLine(int series, const Stroke &stroke);
    bool setSeriesMarker(int series, const QString &symbol, int size = -1);
    bool setSeriesSmooth(int series, bool smooth);
    bool setPointFill(int series, int point, const Fill &fill);
    bool setPlotGap(int plot, int gapWidth, std::optional<int> overlap = std::nullopt);
    bool setVaryColors(int plot, bool vary);
    bool setPieOptions(int plot, std::optional<int> firstSliceAngle, std::optional<int> holeSize, std::optional<int> explosion);
    bool setChartAreaFill(const Fill &fill);
    bool setChartAreaLine(const Stroke &stroke);
    bool setPlotAreaFill(const Fill &fill);

    // ---- Change Chart Type ----
    // Every series of `plot` as `kindId`; false for a kind that cannot
    // replace it (a pie beside other plots).
    bool changeKind(int plot, const QString &kindId);
    // A combo chart: series `series` drawn as `kindId`, on the secondary
    // value axis or not. Plots are made and removed as needed.
    bool setSeriesKind(int series, const QString &kindId, bool secondary);

    // ---- Select Data ----
    // The series as `refs` name them (see SeriesRef::index): kept series keep
    // their look, new ones are copies of the last series of the first plot in
    // the next accent, dropped ones go. Caches of changed series are emptied
    // (refreshCaches fills them).
    bool setSeries(const QList<SeriesRef> &refs);
    bool setBlanks(const QString &mode); // gap | zero | span
    bool setPlotVisibleOnly(bool on);

    // ---- Chart Design ----
    bool applyStyle(int style);          // 1..14, the Chart Styles gallery
    bool applyColors(int palette);       // 1..4 colourful, 5..17 monochromatic
    bool applyQuickLayout(int layout);   // 1..11

private:
    Ooxml::XmlElementPtr m_root;
};

// What a plot allows, as Excel does (the edit operations refuse the rest): the
// data label positions ("ctr", "inEnd", "inBase", "outEnd", "bestFit", "l",
// "r", "t", "b"), trendlines and error bars.
[[nodiscard]] QStringList allowedLabelPositions(const Plot &plot);
[[nodiscard]] bool allowsTrendlines(const Plot &plot);
[[nodiscard]] bool allowsErrorBars(const Plot &plot);
// The axis `role` names in a read model (the primary pair is the first plot's
// axes, the secondary the next different pair); nullptr when the chart has none.
[[nodiscard]] const Axis *axisOfRole(const Model &model, AxisRole role);

// The palettes Change Colors offers: name and the colours of the first six
// series (theme accents are written, so a palette follows the theme).
struct ColorPalette {
    int id;
    QString name;
    QList<QColor> swatch;
};
[[nodiscard]] QList<ColorPalette> colorPalettes(const QList<QColor> &accents);
[[nodiscard]] QString styleName(int style);
[[nodiscard]] QString quickLayoutName(int layout);

} // namespace QindaOffice::Chart
