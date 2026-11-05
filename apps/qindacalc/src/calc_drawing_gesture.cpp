// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_drawing_gesture.h"
#include <cmath>
#include <numbers>
namespace QindaOffice::Apps::QindaCalc {
QPointF drawingHandle(const QRectF &r, int h)
{
    switch (h) {
    case 0: return r.topLeft(); case 1: return {r.center().x(), r.top()}; case 2: return r.topRight();
    case 3: return {r.right(), r.center().y()}; case 4: return r.bottomRight();
    case 5: return {r.center().x(), r.bottom()}; case 6: return r.bottomLeft();
    case 8: return {r.center().x(), r.top() - 24};
    default: return {r.left(), r.center().y()};
    }
}
QTransform drawingTurn(const QRectF &r, qreal rotation)
{
    QTransform transform; transform.translate(r.center().x(), r.center().y()); transform.rotate(rotation);
    transform.translate(-r.center().x(), -r.center().y()); return transform;
}
DrawingGesture drawingGesture(const Calc::DrawingAnchor &before, const QRectF &original,
                              const QPointF &origin, const QPointF &pos, int handle,
                              Qt::KeyboardModifiers modifiers, qreal minimumSize)
{
    DrawingGesture result{original, before.rotation};
    const auto delta = pos - origin; QRectF frame = original;
    if (handle == 8) {
        const QPointF start = origin - frame.center(), end = pos - frame.center();
        if (std::hypot(end.x(), end.y()) < 1) return {frame, before.rotation};
        const qreal angle = (std::atan2(end.y(), end.x()) - std::atan2(start.y(), start.x())) * 180 / std::numbers::pi;
        qreal rotation = before.rotation + angle;
        if (modifiers.testFlag(Qt::ShiftModifier)) rotation = std::round(rotation / 15) * 15;
        result.rotation = rotation;
    } else if (handle < 0) frame.translate(delta);
    else {
        QTransform inverse; inverse.rotate(-before.rotation);
        const auto local = inverse.map(delta);
        const int h = handle;
        const bool left = h == 0 || h == 6 || h == 7, right = h == 2 || h == 3 || h == 4;
        const bool top = h == 0 || h == 1 || h == 2, bottom = h == 4 || h == 5 || h == 6;
        const bool centre = modifiers.testFlag(Qt::ControlModifier);
        qreal w = qMax(minimumSize, frame.width() + (right ? local.x() : left ? -local.x() : 0) * (centre ? 2 : 1));
        qreal height = qMax(minimumSize, frame.height() + (bottom ? local.y() : top ? -local.y() : 0) * (centre ? 2 : 1));
        if ((before.lockAspect || modifiers.testFlag(Qt::ShiftModifier)) && frame.width() > 0 && frame.height() > 0) {
            const qreal sx = w / frame.width(), sy = height / frame.height();
            const qreal scale = left || right ? (top || bottom ? (std::abs(sx - 1) >= std::abs(sy - 1) ? sx : sy) : sx) : sy;
            w = frame.width() * scale; height = frame.height() * scale;
        }
        QPointF shift;
        if (!centre) shift = QPointF(left ? (frame.width() - w) / 2 : right ? (w - frame.width()) / 2 : 0,
                                     top ? (frame.height() - height) / 2 : bottom ? (height - frame.height()) / 2 : 0);
        QTransform rotation; rotation.rotate(before.rotation); shift = rotation.map(shift);
        frame = QRectF(frame.center() + shift - QPointF(w / 2, height / 2), QSizeF(w, height));
    }
    result.frame = frame; return result;
}
}
