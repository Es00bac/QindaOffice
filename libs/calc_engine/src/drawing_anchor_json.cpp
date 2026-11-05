// SPDX-License-Identifier: GPL-3.0-or-later
#include "drawing_anchor_json.h"
#include <QJsonArray>

namespace QindaOffice::Calc {
QJsonObject drawingAnchorToJson(const DrawingAnchor &anchor)
{
    return {
        {QStringLiteral("sheet"), anchor.sheet}, {QStringLiteral("row"), anchor.anchorRow}, {QStringLiteral("col"), anchor.anchorCol},
        {QStringLiteral("w"), anchor.widthPx}, {QStringLiteral("h"), anchor.heightPx},
        {QStringLiteral("info"), drawingInfoToJson(anchor.info)},
        {QStringLiteral("sourceSheet"), anchor.sourceSheet}, {QStringLiteral("sourceObject"), anchor.sourceObject},
        {QStringLiteral("offsetX"), anchor.offsetX}, {QStringLiteral("offsetY"), anchor.offsetY},
        {QStringLiteral("endOffsetX"), anchor.endOffsetX}, {QStringLiteral("endOffsetY"), anchor.endOffsetY},
        {QStringLiteral("absoluteX"), anchor.absoluteX}, {QStringLiteral("absoluteY"), anchor.absoluteY},
        {QStringLiteral("endRow"), anchor.endRow}, {QStringLiteral("endCol"), anchor.endCol},
        {QStringLiteral("rotation"), anchor.rotation}, {QStringLiteral("flipH"), anchor.flipH}, {QStringLiteral("flipV"), anchor.flipV},
        {QStringLiteral("lockAspect"), anchor.lockAspect}, {QStringLiteral("locked"), anchor.locked},
        {QStringLiteral("printable"), anchor.printable}, {QStringLiteral("hidden"), anchor.hidden},
        {QStringLiteral("id"), anchor.id.toString()}, {QStringLiteral("zOrder"), anchor.zOrder}, {QStringLiteral("placement"), int(anchor.placement)},
        {QStringLiteral("sourceFrame"), QJsonArray{anchor.sourceFrame.x(), anchor.sourceFrame.y(), anchor.sourceFrame.width(), anchor.sourceFrame.height()}}
    };
}
DrawingAnchor drawingAnchorFromJson(const QJsonObject &object, const DrawingAnchor &defaults)
{
    DrawingAnchor anchor = defaults;
    anchor.sheet = object.value(QStringLiteral("sheet")).toInt(defaults.sheet);
    anchor.anchorRow = object.value(QStringLiteral("row")).toInt(defaults.anchorRow);
    anchor.anchorCol = object.value(QStringLiteral("col")).toInt(defaults.anchorCol);
    anchor.widthPx = object.value(QStringLiteral("w")).toDouble(defaults.widthPx);
    anchor.heightPx = object.value(QStringLiteral("h")).toDouble(defaults.heightPx);
    if (object.contains(QStringLiteral("info"))) anchor.info = drawingInfoFromJson(object.value(QStringLiteral("info")).toObject());
    else anchor.info.initialized = false; // old recovery records need native-source metadata hydration
    anchor.sourceSheet = object.value(QStringLiteral("sourceSheet")).toString(defaults.sourceSheet);
    anchor.sourceObject = object.value(QStringLiteral("sourceObject")).toInt(defaults.sourceObject);
    anchor.offsetX = object.value(QStringLiteral("offsetX")).toDouble(defaults.offsetX);
    anchor.offsetY = object.value(QStringLiteral("offsetY")).toDouble(defaults.offsetY);
    anchor.endOffsetX = object.value(QStringLiteral("endOffsetX")).toDouble(defaults.endOffsetX);
    anchor.endOffsetY = object.value(QStringLiteral("endOffsetY")).toDouble(defaults.endOffsetY);
    anchor.absoluteX = object.value(QStringLiteral("absoluteX")).toDouble(defaults.absoluteX);
    anchor.absoluteY = object.value(QStringLiteral("absoluteY")).toDouble(defaults.absoluteY);
    anchor.endRow = object.value(QStringLiteral("endRow")).toInt(defaults.endRow);
    anchor.endCol = object.value(QStringLiteral("endCol")).toInt(defaults.endCol);
    anchor.rotation = object.value(QStringLiteral("rotation")).toDouble(defaults.rotation);
    anchor.flipH = object.value(QStringLiteral("flipH")).toBool(defaults.flipH);
    anchor.flipV = object.value(QStringLiteral("flipV")).toBool(defaults.flipV);
    anchor.lockAspect = object.value(QStringLiteral("lockAspect")).toBool(defaults.lockAspect);
    anchor.locked = object.value(QStringLiteral("locked")).toBool(defaults.locked);
    anchor.printable = object.value(QStringLiteral("printable")).toBool(defaults.printable);
    anchor.hidden = object.value(QStringLiteral("hidden")).toBool(defaults.hidden);
    const QUuid id(object.value(QStringLiteral("id")).toString()); if (!id.isNull()) anchor.id = id;
    anchor.zOrder = qMax(qint64(-1), object.value(QStringLiteral("zOrder")).toInteger(defaults.zOrder));
    const int placement = object.value(QStringLiteral("placement")).toInt(int(defaults.placement));
    if (placement >= 0 && placement <= 2) anchor.placement = DrawingAnchor::Placement(placement);
    const auto frame = object.value(QStringLiteral("sourceFrame")).toArray();
    if (frame.size() == 4) anchor.sourceFrame = QRectF(frame[0].toDouble(), frame[1].toDouble(), frame[2].toDouble(), frame[3].toDouble());
    return anchor;
}
} // namespace QindaOffice::Calc
