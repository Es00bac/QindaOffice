// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "drawing_anchor.h"
#include <QByteArray>
#include <QSharedPointer>

namespace QindaOffice::Calc {
// Original encoded media is immutable and shared across workbook snapshots.
// A picture's common placement fields are defined by DrawingAnchor (D-153).
struct ImageSpec : DrawingAnchor {
    QSharedPointer<const QByteArray> bytes;
    QString format = QStringLiteral("png");
    qreal cropLeft = 0, cropTop = 0, cropRight = 0, cropBottom = 0;
    [[nodiscard]] bool isValid() const { return bytes && !bytes->isEmpty(); }
    bool operator==(const ImageSpec &) const = default;
};
// Unknown extensions retain the historical PNG fallback.
[[nodiscard]] QString imageContentType(const QString &format);
} // namespace QindaOffice::Calc
