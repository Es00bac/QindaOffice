// SPDX-License-Identifier: GPL-3.0-or-later
#include "shape_paint.h"
#include "drawing_doc.h"
#include <QPainter>
#include <QTransform>
namespace QindaOffice::Calc {
QRectF shapePaintBounds(const ShapeSpec &spec, const QRectF &frame,
                       const Drawing::IO::ThemeContext *theme, qreal unitsPerPoint)
{
    const auto look = Drawing::Doc(spec.part).read(theme);
    qreal pad = qMax<qreal>(1, look.line.width * unitsPerPoint / 2);
    if (!look.line.style.head.isNone() || !look.line.style.tail.isNone())
        pad *= 8;
    QTransform transform; transform.translate(frame.center().x(), frame.center().y()); transform.rotate(spec.rotation);
    const QRectF local(-frame.width() / 2, -frame.height() / 2, frame.width(), frame.height());
    return transform.mapRect(local.adjusted(-pad, -pad, pad, pad));
}
void paintShape(QPainter &painter, const ShapeSpec &spec, const QRectF &frame,
                const Drawing::IO::ThemeContext *theme, qreal unitsPerPoint, bool drawText)
{
    if (!spec.isValid() || spec.hidden || unitsPerPoint <= 0 || frame.width() < 0 || frame.height() < 0) return;
    painter.save(); painter.translate(frame.center()); painter.rotate(spec.rotation);
    painter.scale((spec.flipH ? -1 : 1) * unitsPerPoint, (spec.flipV ? -1 : 1) * unitsPerPoint);
    Drawing::Doc(spec.part).paint(&painter, QRectF(-frame.width() / unitsPerPoint / 2, -frame.height() / unitsPerPoint / 2,
                                                frame.width() / unitsPerPoint, frame.height() / unitsPerPoint), theme, drawText);
    painter.restore();
}
}
