// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// DrawingML shape outlines for the renderer (M62, D-070): the preset
// geometries Office decks actually use (ECMA-376 Part 1 §20.1.10.56 names,
// adjust values as in a:avLst), and a:custGeom paths with their guide
// formulas. An unknown preset yields an empty path; the caller chooses its
// visible fallback. Its native name remains in the document for saving.

#include <QPainterPath>
#include <QPair>
#include <QRectF>
#include <QString>
#include <QStringList>
#include <optional>

namespace QindaOffice::Ooxml::Geometry {

using Adjustments = QList<QPair<QString, qint64>>;
[[nodiscard]] QStringList presetNames();

enum class PathFill { None, Normal, Lighten, LightenLess, Darken, DarkenLess };
struct PathLayer {
    QPainterPath path;
    PathFill fill = PathFill::Normal;
    bool stroke = true;
};

struct Outline {
    QPainterPath fill;   // the filled area (empty for stroke-only presets)
    QPainterPath stroke; // what the outline pen draws
    // Ordered native paths. Combined fill/stroke remain hit-test boundaries.
    QList<PathLayer> layers{};
    std::optional<QRectF> textBounds{};
    [[nodiscard]] bool isEmpty() const { return fill.isEmpty() && stroke.isEmpty(); }
};

// Coordinates are points (72 dpi). Internal guide coordinates are EMUs or a
// path's explicit w/h space, mapped to rect. Empty for unknown geometry.
[[nodiscard]] Outline presetOutline(const QString &name, const QRectF &rect, const Adjustments &adjust = {});

// An a:custGeom fragment (Ooxml::serializeFragment) drawn into `rect`.
[[nodiscard]] Outline customOutline(const QString &fragment, const QRectF &rect);
[[nodiscard]] QRectF customTextRect(const QString &fragment, const QRectF &rect);

// Defaults use native guide units (angles: 1/60000 degree). User adjustments
// replace defaults before dependent guides are evaluated.
[[nodiscard]] Adjustments presetDefaults(const QString &name);

// Where a preset puts its text (an ellipse's inscribed box, …); `rect`
// itself for most shapes.
[[nodiscard]] QRectF textRect(const QString &name, const QRectF &rect, const Adjustments &adjust = {});

// True for the line-like presets (line, connectors, arcs, brackets): they
// are stroked, never filled.
[[nodiscard]] bool isOpenPreset(const QString &name);

} // namespace QindaOffice::Ooxml::Geometry
