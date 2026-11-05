// SPDX-License-Identifier: GPL-3.0-or-later
#include "shape_paint.h"
#include "drawing_doc.h"
#include "drawing_doc_paint.h"
#include <QPainter>
#include <QTransform>
namespace QindaOffice::Calc {
QRectF shapePaintBounds(const ShapeSpec &spec, const QRectF &frame,
                       const Drawing::IO::ThemeContext *theme, qreal unitsPerPoint)
{
    if (unitsPerPoint <= 0) return {};
    const auto look = Drawing::Doc(spec.part).read(theme);
    qreal pad = qMax<qreal>(1, look.line.width * unitsPerPoint / 2);
    if (!look.line.style.head.isNone() || !look.line.style.tail.isNone())
        pad *= 8;
    QTransform transform; transform.translate(frame.center().x(), frame.center().y()); transform.rotate(spec.rotation);
    transform.scale((spec.flipH ? -1 : 1) * unitsPerPoint, (spec.flipV ? -1 : 1) * unitsPerPoint);
    const QRectF local(-frame.width() / unitsPerPoint / 2, -frame.height() / unitsPerPoint / 2,
                       frame.width() / unitsPerPoint, frame.height() / unitsPerPoint);
    const auto outline = look.customGeometry.isEmpty() ? Ooxml::Geometry::presetOutline(look.geometry, local, look.adjustments)
                                                     : Ooxml::Geometry::customOutline(look.customGeometry, local);
    const auto bounds = local.united(outline.fill.boundingRect()).united(outline.stroke.boundingRect());
    return transform.mapRect(bounds.adjusted(-pad / unitsPerPoint, -pad / unitsPerPoint, pad / unitsPerPoint, pad / unitsPerPoint));
}
void paintShape(QPainter &painter, const ShapeSpec &spec, const QRectF &frame,
                const Drawing::IO::ThemeContext *theme, qreal unitsPerPoint, bool drawText)
{
    if (!spec.isValid() || spec.hidden || unitsPerPoint <= 0 || frame.width() < 0 || frame.height() < 0) return;
    painter.save(); painter.translate(frame.center()); painter.rotate(spec.rotation);
    painter.scale(unitsPerPoint, unitsPerPoint);
    const QRectF local(-frame.width() / unitsPerPoint / 2, -frame.height() / unitsPerPoint / 2,
                       frame.width() / unitsPerPoint, frame.height() / unitsPerPoint);
    const Drawing::Doc doc(spec.part);
    painter.save(); painter.scale(spec.flipH ? -1 : 1, spec.flipV ? -1 : 1);
    doc.paint(&painter, local, theme, false); painter.restore();
    // Excel mirrors the object's geometry, while native text remains readable.
    // This also matches Show's existing geometry/text transform separation.
    if (drawText) {
        const auto look = doc.read(theme);
        const auto textRect = look.customGeometry.isEmpty() ? Ooxml::Geometry::textRect(look.geometry, local, look.adjustments)
                                                          : Ooxml::Geometry::customTextRect(look.customGeometry, local);
        Drawing::paintNativeText(&painter, textRect, look);
    }
    painter.restore();
}
}
