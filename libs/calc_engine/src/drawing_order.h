// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "drawing_anchor.h"
#include <QList>
namespace QindaOffice::Calc {
class Workbook;
struct DrawingObject {
    enum class Kind { Picture, Chart, Shape, Selector };
    Kind kind;
    qsizetype index;
    // Borrowed from the workbook: invalid after its object lists mutate.
    const DrawingAnchor *anchor;
};
// Unspecified legacy objects retain the old type order until an explicit
// order is assigned. The value is stable when another object list grows.
qint64 drawingZOrder(const DrawingAnchor &, DrawingObject::Kind);
// Back to front, including hidden objects. Painting/hit testing applies its
// own visibility/protection checks. Does not mutate workbook state.
QList<DrawingObject> orderedDrawings(const Workbook &, qint32 sheet);
// New objects go above all imported/source and legacy objects. Call before
// appending a new object; copied sheets retain the originals' relative order.
qint64 nextDrawingZOrder(const Workbook &, qint32 sheet);
}
