// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "shape_spec.h"
#include "drawing_context.h"
class QPainter;
namespace QindaOffice::Calc {
// Frame is in destination units; unitsPerPoint scales both native geometry
// and typography. Screen uses zoom*96/72, a printer uses scale*deviceDpi/72.
QRectF shapePaintBounds(const ShapeSpec &, const QRectF &,
                       const Drawing::IO::ThemeContext *theme = nullptr, qreal unitsPerPoint = 96.0 / 72);
void paintShape(QPainter &, const ShapeSpec &, const QRectF &,
                const Drawing::IO::ThemeContext *theme = nullptr, qreal unitsPerPoint = 96.0 / 72, bool drawText = true);
}
