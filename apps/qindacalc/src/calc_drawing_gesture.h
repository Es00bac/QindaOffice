// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "drawing_anchor.h"
#include <QTransform>
namespace QindaOffice::Apps::QindaCalc {
QPointF drawingHandle(const QRectF &, int handle);
QTransform drawingTurn(const QRectF &, qreal rotation);
struct DrawingGesture { QRectF frame; qreal rotation = 0; };
// Pure viewport geometry shared by picture and shape drags. The caller owns
// identity/protection checks and commits exactly one document command on release.
DrawingGesture drawingGesture(const Calc::DrawingAnchor &, const QRectF &original,
                              const QPointF &origin, const QPointF &position, int handle,
                              Qt::KeyboardModifiers, qreal minimumSize);
}
