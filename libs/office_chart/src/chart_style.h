// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// The formatting vocabulary of a chart (M105, D-122): fills, outlines,
// text, markers, number formats and manual layouts as DrawingML spells them
// (c:spPr, c:txPr, c:marker, c:numFmt, c:layout) with colours already
// resolved against the theme. "Auto" means the element carries no choice of
// its own and the chart's style decides (the painter's defaults).
//
// Plain value types, owned and copyable; no behaviour beyond comparison.

#include <QColor>
#include <QList>
#include <QString>

#include <Qt>

#include <optional>

namespace QindaOffice::Chart {

struct GradientStop {
    qreal position = 0; // 0..1
    QColor color;
    bool operator==(const GradientStop &) const = default;
};

struct Fill {
    enum class Kind { Auto, None, Solid, Gradient, Pattern, Picture };
    Kind kind = Kind::Auto;
    QColor color;                // Solid; a pattern's foreground
    QColor background;           // a pattern's background
    QList<GradientStop> stops;   // Gradient
    qreal angle = 90;            // degrees, a linear gradient's direction (a:lin/@ang)
    bool path = false;           // a:path gradient (radial)
    QString preset;              // a pattern's preset ("ltUpDiag", ...)
    [[nodiscard]] bool isAuto() const { return kind == Kind::Auto; }
    bool operator==(const Fill &) const = default;
};

struct Stroke {
    enum class Kind { Auto, None, Solid };
    Kind kind = Kind::Auto;
    QColor color;
    qreal width = -1;            // points; < 0 = auto
    Qt::PenStyle dash = Qt::SolidLine;
    Qt::PenCapStyle cap = Qt::FlatCap;
    Qt::PenJoinStyle join = Qt::RoundJoin;
    bool operator==(const Stroke &) const = default;
};

// c:spPr: a shape's fill and outline (and whether it casts a shadow).
struct ShapeFormat {
    bool present = false;        // the element exists
    Fill fill;
    Stroke line;
    bool shadow = false;
    [[nodiscard]] bool isAuto() const { return fill.isAuto() && line.kind == Stroke::Kind::Auto; }
    bool operator==(const ShapeFormat &) const = default;
};

// c:txPr / a:defRPr / a:rPr.
struct TextStyle {
    bool present = false;
    QString family;              // "" = the chart's
    qreal size = 0;              // points; 0 = default
    int bold = -1;               // -1 = unset
    int italic = -1;
    QString underline;           // "" = unset; "none", "sng", ...
    QColor color;                // invalid = default
    std::optional<qreal> rotation; // degrees, clockwise (a:bodyPr/@rot / 60000)
    QString vert;                // "horz", "vert", "vert270", "wordArtVert", ...
    bool operator==(const TextStyle &) const = default;
};

struct Marker {
    bool present = false;        // c:marker exists
    QString symbol;              // "" = auto; none circle dash diamond dot plus square star triangle x picture
    int size = -1;               // 2..72; -1 = auto
    ShapeFormat shape;
    bool operator==(const Marker &) const = default;
};

struct NumberFormat {
    bool present = false;
    QString code;
    bool sourceLinked = false;
    bool operator==(const NumberFormat &) const = default;
};

// c:layout/c:manualLayout: positions as fractions of the chart (mode
// "edge") or offsets from the default place (mode "factor").
struct ManualLayout {
    bool present = false;
    QString target;              // "inner" | "outer" (the plot area)
    QString xMode, yMode, wMode, hMode;
    std::optional<qreal> x, y, w, h;
    bool operator==(const ManualLayout &) const = default;
};

} // namespace QindaOffice::Chart
