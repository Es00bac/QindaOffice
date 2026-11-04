// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QJsonObject>
#include <QString>

namespace QindaOffice::Calc {
// Accessibility metadata of a floating object, independent of its visible
// chart title or image bytes. Value-owned by snapshots; no GUI dependency.
struct DrawingInfo {
    QString name;
    QString title;
    QString description;
    bool decorative = false;
    // Missing in old recovery payloads: hydrate from the retained source.
    bool initialized = true;
    // A carried chart keeps its whole nonvisual XML until metadata is edited.
    bool edited = false;
    bool operator==(const DrawingInfo &) const = default;
};
[[nodiscard]] QJsonObject drawingInfoToJson(const DrawingInfo &info);
[[nodiscard]] DrawingInfo drawingInfoFromJson(const QJsonObject &object);
} // namespace QindaOffice::Calc
