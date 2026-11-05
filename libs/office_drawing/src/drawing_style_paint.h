// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "drawing_style.h"
#include "ooxml_geometry.h"
#include <QPainterPath>
#include <QPen>
class QPainter;
namespace QindaOffice::Drawing::Render {
void paintFill(QPainter *, const QPainterPath &, const QColor &, const FillStyle &,
               const QRectF &bounds = {}, Ooxml::Geometry::PathFill modifier = Ooxml::Geometry::PathFill::Normal);
void paintOutline(QPainter *, const Ooxml::Geometry::Outline &, const QRectF &,
                  const QColor &fill, const FillStyle &, const QPen &);
QPen outlinePen(const QColor &, qreal, const LineStyle &);
void paintLineEnd(QPainter *, const LineEnd &, const QPointF &, const QPointF &, const QPen &, bool legacy = false);
}
