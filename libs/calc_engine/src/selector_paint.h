// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "selector.h"
#include <QColor>
#include <QFont>
#include <QHash>
#include <QRectF>
class QPainter;
namespace QindaOffice::Calc {
enum class SelectorHitKind : quint8 { Item, Clear, MultiSelect, Previous, Next, Level };
struct SelectorPaintStyle {
    QColor fill, ink, border;
    QFont font;
};
struct SelectorHit {
    SelectorHitKind kind = SelectorHitKind::Item;
    QRectF rect;
    QString label;
    Value value{};
    std::optional<TimelineRange> dates{};
    qint32 index = -1; // displayed item or visible timeline bucket
    bool selected = false, hasData = true;
};
// Detached layout, style and hit regions. Build once on content/settings change
// (or once per print job); painting and pointer movement never query reports.
// Document geometry is in 96-dpi worksheet pixels; chrome uses QindaTK separately.
struct SelectorPresentation {
    QSizeF size;
    QString caption, selectionLabel, problem;
    QRectF captionRect, selectionRect, body;
    QList<SelectorHit> hits;
    QList<QPair<QRectF, QString>> groupLabels;
    QHash<QString, SelectorPaintStyle> styles;
    SelectorKind kind = SelectorKind::Slicer;
    bool filtered = false;
    qint32 totalItems = 0, pageItems = 0;
};
[[nodiscard]] QStringList selectorStyleNames(const Workbook &, SelectorKind);
[[nodiscard]] SelectorPresentation selectorPresentation(const Workbook &, const SelectorView &, const QSizeF &size = {});
// Owns rotation/flips inside target. Caller owns clipping, visibility and print
// policy. Pointer hit-testing uses the exact inverse through selectorLocalPoint.
void paintSelector(QPainter &, const SelectorView &, const SelectorPresentation &, const QRectF &target,
                   qint32 hoveredHit = -1, qint32 focusedHit = -1);
[[nodiscard]] QPointF selectorLocalPoint(const SelectorView &, const SelectorPresentation &, const QRectF &target, const QPointF &point);
[[nodiscard]] qint32 selectorHitAt(const SelectorPresentation &, const QPointF &localPoint);
}
