// SPDX-License-Identifier: GPL-3.0-or-later
#include "drawing_order.h"
#include "workbook.h"
#include <algorithm>
#include <limits>
namespace QindaOffice::Calc {
namespace {
constexpr qint64 newObjectBase = qint64(1) << 32;
}
qint64 drawingZOrder(const DrawingAnchor &anchor, DrawingObject::Kind kind)
{
    if (anchor.zOrder >= 0) return anchor.zOrder;
    if (anchor.sourceObject >= 0) return anchor.sourceObject;
    return newObjectBase + qint64(kind);
}
QList<DrawingObject> orderedDrawings(const Workbook &book, qint32 sheet)
{
    struct Entry { DrawingObject object; qint64 order; };
    QList<Entry> entries;
    const auto append = [&](const auto &list, DrawingObject::Kind kind) {
        for (qsizetype i = 0; i < list.size(); ++i) {
            if (list[i].sheet != sheet) continue;
            const DrawingObject object{kind, i, &list[i]};
            entries.append({object, drawingZOrder(*object.anchor, kind)});
        }
    };
    append(book.images, DrawingObject::Kind::Picture);
    append(book.charts, DrawingObject::Kind::Chart);
    append(book.shapes, DrawingObject::Kind::Shape);
    append(book.selectorViews, DrawingObject::Kind::Selector);
    std::stable_sort(entries.begin(), entries.end(), [](const auto &a, const auto &b) { return a.order < b.order; });
    QList<DrawingObject> result; result.reserve(entries.size());
    for (const auto &entry : entries) result.append(entry.object);
    return result;
}
qint64 nextDrawingZOrder(const Workbook &book, qint32 sheet)
{
    qint64 highest = newObjectBase + qint64(DrawingObject::Kind::Selector);
    const auto objects = orderedDrawings(book, sheet);
    for (const auto &object : objects) highest = qMax(highest, drawingZOrder(*object.anchor, object.kind));
    return highest == std::numeric_limits<qint64>::max() ? highest : highest + 1;
}
}
