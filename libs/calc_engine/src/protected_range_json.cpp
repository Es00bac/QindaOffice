// SPDX-License-Identifier: GPL-3.0-or-later
#include "protected_range.h"
#include <QJsonObject>
namespace QindaOffice::Calc {
QJsonArray protectedRangesToJson(const QList<ProtectedRange> &ranges)
{
    QJsonArray out;
    for (const auto &range : ranges) {
        QJsonArray areas;
        for (const auto &area : range.areas) areas.append(QJsonArray{area.topLeft.row, area.topLeft.col, area.bottomRight.row, area.bottomRight.col});
        out.append(QJsonObject{{QStringLiteral("identity"), range.identity.toString(QUuid::WithoutBraces)},
            {QStringLiteral("name"), range.name}, {QStringLiteral("areas"), areas},
            {QStringLiteral("algorithm"), range.algorithmName}, {QStringLiteral("hash"), range.hashValue},
            {QStringLiteral("salt"), range.saltValue}, {QStringLiteral("spin"), range.spinCount},
            {QStringLiteral("legacy"), range.legacyHash}, {QStringLiteral("descriptor"), range.securityDescriptor},
            {QStringLiteral("sourceXml"), QString::fromUtf8(range.sourceXml)}, {QStringLiteral("known"), range.referencesKnown},
            {QStringLiteral("unreadReference"), range.unreadReference}});
    }
    return out;
}
QList<ProtectedRange> protectedRangesFromJson(const QJsonArray &array)
{
    QList<ProtectedRange> out;
    for (const auto &value : array) {
        const auto object = value.toObject();
        ProtectedRange range;
        const QUuid identity(object.value(QStringLiteral("identity")).toString());
        if (!identity.isNull()) range.identity = identity;
        range.name = object.value(QStringLiteral("name")).toString();
        range.algorithmName = object.value(QStringLiteral("algorithm")).toString();
        range.hashValue = object.value(QStringLiteral("hash")).toString();
        range.saltValue = object.value(QStringLiteral("salt")).toString();
        range.spinCount = object.value(QStringLiteral("spin")).toInt();
        range.legacyHash = object.value(QStringLiteral("legacy")).toString();
        range.securityDescriptor = object.value(QStringLiteral("descriptor")).toString();
        range.sourceXml = object.value(QStringLiteral("sourceXml")).toString().toUtf8();
        range.referencesKnown = object.value(QStringLiteral("known")).toBool(true);
        range.unreadReference = object.value(QStringLiteral("unreadReference")).toString();
        for (const auto &entry : object.value(QStringLiteral("areas")).toArray()) {
            const auto quad = entry.toArray();
            if (quad.size() != 4) { range.referencesKnown = false; continue; }
            const CellRange area{{quad.at(0).toInt(-1), quad.at(1).toInt(-1)}, {quad.at(2).toInt(-1), quad.at(3).toInt(-1)}};
            if (area.isValid()) range.areas.append(area); else range.referencesKnown = false;
        }
        if (range.areas.isEmpty()) range.referencesKnown = false;
        out.append(std::move(range));
    }
    return out;
}
} // namespace QindaOffice::Calc
