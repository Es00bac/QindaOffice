// SPDX-License-Identifier: GPL-3.0-or-later
#include "selector_paint.h"
#include <QPainter>
#include <QPainterPath>
#include <QFontMetricsF>
#include <QTransform>
namespace QindaOffice::Calc {
namespace {
QTransform transform(const SelectorView &view, const SelectorPresentation &presentation, const QRectF &target)
{
    QTransform out;
    out.translate(target.center().x(), target.center().y()); out.rotate(view.rotation);
    out.scale(view.flipH ? -1 : 1, view.flipV ? -1 : 1);
    out.translate(-target.width() / 2, -target.height() / 2);
    if (presentation.size.width() > 0 && presentation.size.height() > 0)
        out.scale(target.width() / presentation.size.width(), target.height() / presentation.size.height());
    return out;
}
void text(QPainter &p, const QRectF &rect, const QString &label, const SelectorPaintStyle &style, int alignment = Qt::AlignLeft | Qt::AlignVCenter)
{
    p.setFont(style.font); p.setPen(style.ink);
    const auto clipped = QFontMetricsF(style.font).elidedText(label, Qt::ElideRight, qMax(0.0, rect.width()));
    p.drawText(rect, alignment, clipped);
}
}
QPointF selectorLocalPoint(const SelectorView &view, const SelectorPresentation &presentation, const QRectF &target, const QPointF &point)
{
    return transform(view, presentation, target).inverted().map(point);
}
void paintSelector(QPainter &p, const SelectorView &view, const SelectorPresentation &presentation, const QRectF &target,
                   qint32 hoveredHit, qint32 focusedHit)
{
    if (target.width() <= 0 || target.height() <= 0 || presentation.size.width() <= 0 || presentation.size.height() <= 0) return;
    const auto &styles = presentation.styles;
    const auto whole = styles.value(QStringLiteral("whole"));
    const auto header = styles.value(QStringLiteral("header"));
    p.save(); p.setTransform(transform(view, presentation, target), true); p.setRenderHint(QPainter::Antialiasing);
    const QRectF bounds(QPointF(), presentation.size); p.setClipRect(bounds, Qt::IntersectClip);
    p.fillRect(bounds, whole.fill); p.setPen(QPen(whole.border, 1)); p.setBrush(Qt::NoBrush); p.drawRect(bounds.adjusted(0.5, 0.5, -0.5, -0.5));
    if (view.showHeader) { p.fillRect(QRectF(1, 1, bounds.width() - 2, 31), header.fill); text(p, presentation.captionRect, presentation.caption, header); }
    if (!presentation.problem.isEmpty()) text(p, presentation.body, presentation.problem, whole);
    if (!presentation.selectionRect.isEmpty()) text(p, presentation.selectionRect, presentation.selectionLabel, styles.value(QStringLiteral("selectionLabel"), whole));
    for (const auto &[rect, label] : presentation.groupLabels) text(p, rect, label, styles.value(QStringLiteral("periodLabel1"), whole));
    for (qsizetype i = 0; i < presentation.hits.size(); ++i) {
        const auto &hit = presentation.hits.at(i); auto style = whole;
        if (hit.kind == SelectorHitKind::Item) {
            QString key;
            if (presentation.kind == SelectorKind::Timeline) key = hit.selected ? QStringLiteral("selectedTimeBlock") : QStringLiteral("unselectedTimeBlock");
            else key = (hit.selected ? QStringLiteral("selectedItem") : QStringLiteral("unselectedItem")) + (hit.hasData ? QStringLiteral("WithData") : QStringLiteral("WithNoData"));
            if (i == hoveredHit && presentation.kind == SelectorKind::Slicer) { key[0] = key.at(0).toUpper(); key.prepend(QStringLiteral("hovered")); }
            style = styles.value(key, whole); p.setBrush(style.fill); p.setPen(QPen(style.border, 1));
            p.drawRect(hit.rect.adjusted(0.5, 0.5, -0.5, -0.5));
            text(p, hit.rect.adjusted(6, 0, -6, 0), hit.label, style, (presentation.kind == SelectorKind::Timeline ? Qt::AlignHCenter : Qt::AlignLeft) | Qt::AlignVCenter);
        } else if (hit.kind == SelectorHitKind::Level) {
            style = styles.value(QStringLiteral("timeLevel"), whole); text(p, hit.rect.adjusted(3, 0, -10, 0), hit.label, style);
            p.setPen(QPen(style.ink, 1.3)); const auto c = hit.rect.topRight() + QPointF(-5, hit.rect.height() / 2);
            p.drawLine(c + QPointF(-3, -1), c + QPointF(0, 2)); p.drawLine(c + QPointF(0, 2), c + QPointF(3, -1));
        } else {
            const auto box = hit.rect.adjusted(5, 5, -5, -5); const auto c = box.center();
            if (i == hoveredHit || hit.selected) p.fillRect(hit.rect, styles.value(QStringLiteral("selectedItemWithData"), whole).fill);
            p.setPen(QPen(view.showHeader && (hit.kind == SelectorHitKind::Clear || hit.kind == SelectorHitKind::MultiSelect) ? header.ink : whole.ink, 1.4)); p.setBrush(Qt::NoBrush);
            if (hit.kind == SelectorHitKind::Clear) {
                QPainterPath funnel; funnel.moveTo(box.topLeft()); funnel.lineTo(box.topRight()); funnel.lineTo(c + QPointF(1, 1)); funnel.lineTo(c + QPointF(1, 5)); funnel.lineTo(c + QPointF(-2, 7)); funnel.lineTo(c + QPointF(-2, 1)); funnel.closeSubpath(); p.drawPath(funnel);
                if (presentation.filtered) { p.drawLine(box.topRight() + QPointF(-3, -2), box.topRight() + QPointF(3, 4)); p.drawLine(box.topRight() + QPointF(3, -2), box.topRight() + QPointF(-3, 4)); }
            } else if (hit.kind == SelectorHitKind::MultiSelect) {
                for (int row = 0; row < 2; ++row) { const auto y = box.top() + row * 7; p.drawRect(QRectF(box.left(), y, 4, 4)); p.drawLine(QPointF(box.left() + 7, y + 2), QPointF(box.right(), y + 2)); }
            } else {
                const bool backward = hit.kind == SelectorHitKind::Previous; const qreal sign = backward ? -1 : 1;
                if (presentation.kind == SelectorKind::Timeline) { p.drawLine(c + QPointF(-sign * 2, -4), c + QPointF(sign * 2, 0)); p.drawLine(c + QPointF(sign * 2, 0), c + QPointF(-sign * 2, 4)); }
                else { p.drawLine(c + QPointF(-4, -sign * 2), c + QPointF(0, sign * 2)); p.drawLine(c + QPointF(0, sign * 2), c + QPointF(4, -sign * 2)); }
            }
        }
        if (i == focusedHit) { p.setBrush(Qt::NoBrush); p.setPen(QPen(style.ink, 1, Qt::DashLine)); p.drawRect(hit.rect.adjusted(2, 2, -2, -2)); }
    }
    p.restore();
}
}
