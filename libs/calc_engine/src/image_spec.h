// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// ImageSpec (M39, D-040): a picture anchored on a sheet as a floating
// object, the image sibling of ChartSpec. The engine holds the ENCODED
// bytes, never a QImage — the file's own bytes have to survive a round trip
// (re-encoding a photo as PNG
// would inflate the package and lose the author's format).

#include "value.h"
#include "drawing_info.h"

#include <QByteArray>
#include <QList>
#include <QSharedPointer>
#include <QString>
#include <QUuid>
#include <QRectF>

namespace QindaOffice::Calc {

struct ImageSpec {
    // Runtime identity follows snapshots and sheet moves; a duplicate gets
    // a new id. UI selection must never silently retarget after deletion.
    QUuid id = QUuid::createUuid();
    // Shared and immutable: an image is never edited in place, and every
    // undo step copies the whole workbook — a two-megabyte photo copied per
    // keystroke is the difference between a responsive grid and a stalled
    // one. Equality therefore compares the pointer, which is exactly what a
    // snapshot comparison wants: same bytes object, same image.
    QSharedPointer<const QByteArray> bytes;
    QString format = QStringLiteral("png"); // the media part's extension
    qint32 sheet = 0;
    int anchorRow = 0;
    int anchorCol = 0;
    qreal offsetX = 0, offsetY = 0;
    qreal widthPx = 0;  // on-sheet size; 0 means "ask the decoded image"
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
    qreal cropLeft = 0, cropTop = 0, cropRight = 0, cropBottom = 0; // fractions
    bool lockAspect = true;
    bool locked = true, printable = true, hidden = false;
    DrawingInfo info;
    // Provenance in the retained drawing, not runtime identity. A copy may
    // keep this source to retain its styling, but receives a fresh id above.
    QString sourceSheet;
    qint32 sourceObject = -1;
    QRectF sourceFrame; // import geometry, used to retain untouched DrawingML transforms

    [[nodiscard]] bool isValid() const { return bytes && !bytes->isEmpty(); }
    bool operator==(const ImageSpec &) const = default;
};

// The media content type for a format extension ("png" -> "image/png").
// Unknown extensions fall back to PNG, the one every consumer reads.
[[nodiscard]] QString imageContentType(const QString &format);

} // namespace QindaOffice::Calc
