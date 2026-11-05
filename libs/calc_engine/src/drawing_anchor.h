// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "value.h"
#include "drawing_info.h"
#include <QRectF>
#include <QUuid>

namespace QindaOffice::Calc {
// D-153: shared worksheet placement, identity, protection and provenance for
// floating drawing objects. Coordinates are worksheet pixels at 96 dpi.
struct DrawingAnchor {
    // Runtime identity follows snapshots and sheet moves; a duplicate gets
    // a new id. UI selection must never silently retarget after deletion.
    QUuid id = QUuid::createUuid();
    // Explicit sheet stacking order, independent of retained-object identity.
    // -1 means original source ordinal (or legacy insertion-order fallback).
    qint64 zOrder = -1;
    qint32 sheet = 0;
    int anchorRow = 0;
    int anchorCol = 0;
    qreal offsetX = 0, offsetY = 0;
    qreal widthPx = 0;  // pictures may supply a decoded natural-size fallback
    qreal heightPx = 0;
    enum class Placement { Move, MoveAndSize, Free };
    Placement placement = Placement::Move;
    // MoveAndSize keeps two cell markers; Move keeps a fixed extent;
    // Free keeps absolute worksheet pixels, independent of grid edits.
    int endRow = -1, endCol = -1;
    qreal endOffsetX = 0, endOffsetY = 0;
    qreal absoluteX = 0, absoluteY = 0;
    qreal rotation = 0; // clockwise degrees about the unrotated frame centre
    bool flipH = false, flipV = false;
    bool lockAspect = true;
    bool locked = true, printable = true, hidden = false;
    DrawingInfo info;
    // Provenance in the retained drawing, distinct from runtime identity.
    // Copies retain their source styling and receive a fresh runtime id.
    QString sourceSheet;
    qint32 sourceObject = -1;
    QRectF sourceFrame; // import geometry, used to retain untouched DrawingML transforms

    bool operator==(const DrawingAnchor &) const = default;
};
} // namespace QindaOffice::Calc
