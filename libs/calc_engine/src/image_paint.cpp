// SPDX-License-Identifier: GPL-3.0-or-later
#include "image_paint.h"
#include <QImage>
#include <QPainter>
#include <QTransform>

namespace QindaOffice::Calc {
QRectF imagePaintBounds(const ImageSpec &spec, const QRectF &frame)
{
    QTransform transform;
    transform.translate(frame.center().x(), frame.center().y());
    transform.rotate(spec.rotation);
    return transform.mapRect(QRectF(-frame.width() / 2, -frame.height() / 2, frame.width(), frame.height()));
}

void paintImage(QPainter &p, const ImageSpec &spec, const QRectF &frame, const QImage &image)
{
    if (image.isNull() || spec.hidden || frame.isEmpty()) return;
    const QRectF source(spec.cropLeft * image.width(), spec.cropTop * image.height(),
                        (1 - spec.cropLeft - spec.cropRight) * image.width(),
                        (1 - spec.cropTop - spec.cropBottom) * image.height());
    if (source.isEmpty()) return;
    const QRectF clipped = source.intersected(QRectF(image.rect()));
    if (clipped.isEmpty()) return;
    const qreal sx = frame.width() / source.width(), sy = frame.height() / source.height();
    const QRectF target(-frame.width() / 2 + (clipped.x() - source.x()) * sx,
                        -frame.height() / 2 + (clipped.y() - source.y()) * sy,
                        clipped.width() * sx, clipped.height() * sy);
    p.save();
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.translate(frame.center()); p.rotate(spec.rotation);
    p.scale(spec.flipH ? -1 : 1, spec.flipV ? -1 : 1);
    p.drawImage(target, image, clipped);
    p.restore();
}
} // namespace QindaOffice::Calc
