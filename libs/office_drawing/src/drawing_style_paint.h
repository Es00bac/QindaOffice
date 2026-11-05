// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "drawing_style.h"
#include <QPainterPath>
#include <QPen>
class QPainter;
namespace QindaOffice::Drawing::Render {
void paintFill(QPainter *, const QPainterPath &, const QColor &, const FillStyle &);
QPen outlinePen(const QColor &, qreal, const LineStyle &);
void paintLineEnd(QPainter *, const LineEnd &, const QPointF &, const QPointF &, const QPen &, bool legacy = false);
}
