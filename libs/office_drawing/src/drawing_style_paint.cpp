// SPDX-License-Identifier: GPL-3.0-or-later
#include "drawing_style_paint.h"
#include <QPainter>
#include <QImage>
#include <QtMath>
namespace QindaOffice::Drawing::Render {
namespace {
QBrush gradientBrush(const FillStyle &style, const QRectF &bounds)
{
    QGradient gradient;
    if (style.path.isEmpty()) {
        const qreal radians = qDegreesToRadians(style.angle);
        const QPointF direction(std::cos(radians), std::sin(radians));
        const qreal half = (std::abs(bounds.width() * direction.x()) + std::abs(bounds.height() * direction.y())) / 2.0;
        gradient = QLinearGradient(bounds.center() - direction * half, bounds.center() + direction * half);
    } else {
        gradient = QRadialGradient(bounds.center(), std::hypot(bounds.width(), bounds.height()) / 2.0);
    }
    for (const GradientStop &stop : style.stops) {
        gradient.setColorAt(qBound(0.0, stop.position, 1.0), stop.color);
    }
    return QBrush(gradient);
}

Qt::BrushStyle patternStyle(const QString &name)
{
    if (name.contains(QLatin1String("Horz")) || name == u"horz") {
        return Qt::HorPattern;
    }
    if (name.contains(QLatin1String("Vert")) || name == u"vert") {
        return Qt::VerPattern;
    }
    if (name.contains(QLatin1String("DnDiag")) || name == u"dnDiag") {
        return Qt::FDiagPattern;
    }
    if (name.contains(QLatin1String("UpDiag")) || name == u"upDiag") {
        return Qt::BDiagPattern;
    }
    if (name.contains(QLatin1String("Grid")) || name == u"cross") {
        return Qt::CrossPattern;
    }
    if (name.contains(QLatin1String("diagCross")) || name.contains(QLatin1String("Check"))) {
        return Qt::DiagCrossPattern;
    }
    if (name.startsWith(QLatin1String("pct"))) {
        const int pct = name.mid(3).toInt();
        return pct >= 75 ? Qt::Dense2Pattern : pct >= 50 ? Qt::Dense4Pattern : pct >= 25 ? Qt::Dense5Pattern : Qt::Dense6Pattern;
    }
    return Qt::Dense4Pattern;
}

QList<qreal> dashPattern(const QString &dash)
{
    if (dash == u"dash") {
        return {4, 3};
    }
    if (dash == u"dashDot") {
        return {4, 3, 1, 3};
    }
    if (dash == u"dot") {
        return {1, 3};
    }
    if (dash == u"lgDash") {
        return {8, 3};
    }
    if (dash == u"lgDashDot") {
        return {8, 3, 1, 3};
    }
    if (dash == u"lgDashDotDot") {
        return {8, 3, 1, 3, 1, 3};
    }
    if (dash == u"sysDash") {
        return {3, 1};
    }
    if (dash == u"sysDashDot") {
        return {3, 1, 1, 1};
    }
    if (dash == u"sysDashDotDot") {
        return {3, 1, 1, 1, 1, 1};
    }
    if (dash == u"sysDot") {
        return {1, 1};
    }
    return {};
}

}
void paintLineEnd(QPainter *painter, const LineEnd &end, const QPointF &tip, const QPointF &from, const QPen &pen,
                  bool legacy)
{
    const QLineF axis(from, tip);
    if (axis.length() < 0.01 || end.isNone() || pen.style() == Qt::NoPen) {
        return;
    }
    const qreal unit = qMax<qreal>(pen.widthF(), 1.5);
    const auto factor = [](const QString &size) { return size == u"sm" ? 2.0 : size == u"lg" ? 5.0 : 3.0; };
    // The pre-M62 Arrow kind drew fixed 12 pt barbs; keep its look.
    const qreal length = legacy ? 10.4 : unit * factor(end.length);
    const qreal halfWidth = legacy ? 6.0 : unit * factor(end.width) / 2.0;
    const QLineF unitBack = QLineF(tip, from).unitVector();
    const QPointF back(unitBack.dx(), unitBack.dy());
    const QPointF normal(-back.y(), back.x());
    const QPointF base = tip + back * length;
    painter->save();
    QPen outline = pen;
    outline.setStyle(Qt::SolidLine);
    outline.setJoinStyle(Qt::MiterJoin);
    painter->setPen(outline);
    painter->setBrush(pen.color());
    if (end.type == u"arrow") {
        painter->setBrush(Qt::NoBrush);
        painter->drawPolyline(QPolygonF({base + normal * halfWidth, tip, base - normal * halfWidth}));
    } else if (end.type == u"oval") {
        painter->drawEllipse(tip, halfWidth, halfWidth);
    } else if (end.type == u"diamond") {
        const QPointF mid = tip + back * (length / 2.0);
        painter->drawPolygon(QPolygonF({tip, mid + normal * halfWidth, base, mid - normal * halfWidth}));
    } else if (end.type == u"stealth") {
        const QPointF notch = tip + back * (length * 0.6);
        painter->drawPolygon(QPolygonF({tip, base + normal * halfWidth, notch, base - normal * halfWidth}));
    } else {
        painter->drawPolygon(QPolygonF({tip, base + normal * halfWidth, base - normal * halfWidth}));
    }
    painter->restore();
}

QPen outlinePen(const QColor &color, qreal width, const LineStyle &line)
{
    if (width <= 0 || !color.isValid() || color.alpha() == 0) {
        return Qt::NoPen;
    }
    QPen pen(color, width);
    pen.setCapStyle(line.cap == u"rnd" ? Qt::RoundCap : line.cap == u"sq" ? Qt::SquareCap : Qt::FlatCap);
    pen.setJoinStyle(line.join == u"bevel" ? Qt::BevelJoin : line.join == u"miter" ? Qt::MiterJoin : Qt::RoundJoin);
    const QList<qreal> pattern = dashPattern(line.dash);
    if (!pattern.isEmpty()) {
        pen.setDashPattern(pattern);
    }
    return pen;
}

void paintFill(QPainter *painter, const QPainterPath &path, const QColor &plain, const FillStyle &style)
{
    if (path.isEmpty()) {
        return;
    }
    switch (style.kind) {
    case FillKind::Plain:
        if (plain.isValid() && plain.alpha() > 0) {
            painter->fillPath(path, plain);
        }
        return;
    case FillKind::Gradient:
        painter->fillPath(path, gradientBrush(style, path.boundingRect()));
        return;
    case FillKind::Picture: {
        QImage image;
        image.loadFromData(style.image);
        if (image.isNull()) {
            painter->fillPath(path, QColor(230, 230, 230));
            return;
        }
        painter->save();
        painter->setClipPath(path, Qt::IntersectClip);
        painter->setOpacity(painter->opacity() * qBound(0.0, style.imageAlpha, 1.0));
        if (style.tile) {
            painter->fillPath(path, QBrush(image));
        } else {
            painter->setRenderHint(QPainter::SmoothPixmapTransform);
            painter->drawImage(path.boundingRect(), image);
        }
        painter->restore();
        return;
    }
    case FillKind::Pattern:
        if (style.background.isValid()) {
            painter->fillPath(path, style.background);
        }
        painter->fillPath(path, QBrush(style.foreground.isValid() ? style.foreground : QColor(Qt::black),
                                       patternStyle(style.pattern)));
        return;
    }
}

}
