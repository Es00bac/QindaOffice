// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_recovery_drawings.h"
#include "drawing_doc.h"
#include <QJsonArray>
namespace CalcEng = QindaOffice::Calc;
namespace QindaOffice::Apps::QindaCalc {
namespace {
QJsonObject anchorToJson(const CalcEng::DrawingAnchor &image)
{
    return QJsonObject{
        {QStringLiteral("sheet"), image.sheet},
        {QStringLiteral("row"), image.anchorRow},
        {QStringLiteral("col"), image.anchorCol},
        {QStringLiteral("w"), image.widthPx},
        {QStringLiteral("h"), image.heightPx},
        {QStringLiteral("info"), CalcEng::drawingInfoToJson(image.info)},
        {QStringLiteral("sourceSheet"), image.sourceSheet},
        {QStringLiteral("sourceObject"), image.sourceObject},
        {QStringLiteral("offsetX"), image.offsetX},
        {QStringLiteral("offsetY"), image.offsetY},
        {QStringLiteral("endOffsetX"), image.endOffsetX},
        {QStringLiteral("endOffsetY"), image.endOffsetY},
        {QStringLiteral("absoluteX"), image.absoluteX},
        {QStringLiteral("absoluteY"), image.absoluteY},
        {QStringLiteral("rotation"), image.rotation},
        {QStringLiteral("endRow"), image.endRow},
        {QStringLiteral("endCol"), image.endCol},
        {QStringLiteral("flipH"), image.flipH},
        {QStringLiteral("flipV"), image.flipV},
        {QStringLiteral("lockAspect"), image.lockAspect},
        {QStringLiteral("locked"), image.locked},
        {QStringLiteral("printable"), image.printable},
        {QStringLiteral("hidden"), image.hidden},
        {QStringLiteral("id"), image.id.toString()},
        {QStringLiteral("placement"), int(image.placement)},
        {QStringLiteral("sourceFrame"), QJsonArray{image.sourceFrame.x(), image.sourceFrame.y(), image.sourceFrame.width(), image.sourceFrame.height()}},

    };
}

CalcEng::DrawingAnchor anchorFromJson(const QJsonObject &object)
{
    CalcEng::DrawingAnchor image;
    image.sheet = object.value(QStringLiteral("sheet")).toInt(0);
    image.anchorRow = object.value(QStringLiteral("row")).toInt(0);
    image.anchorCol = object.value(QStringLiteral("col")).toInt(0);
    image.widthPx = object.value(QStringLiteral("w")).toDouble();
    image.heightPx = object.value(QStringLiteral("h")).toDouble();
    image.info = CalcEng::drawingInfoFromJson(object.value(QStringLiteral("info")).toObject());
    image.sourceSheet = object.value(QStringLiteral("sourceSheet")).toString();
    image.sourceObject = object.value(QStringLiteral("sourceObject")).toInt(-1);
    image.offsetX = object.value(QStringLiteral("offsetX")).toDouble();
    image.offsetY = object.value(QStringLiteral("offsetY")).toDouble();
    image.endOffsetX = object.value(QStringLiteral("endOffsetX")).toDouble();
    image.endOffsetY = object.value(QStringLiteral("endOffsetY")).toDouble();
    image.absoluteX = object.value(QStringLiteral("absoluteX")).toDouble();
    image.absoluteY = object.value(QStringLiteral("absoluteY")).toDouble();
    image.rotation = object.value(QStringLiteral("rotation")).toDouble();
    image.endRow = object.value(QStringLiteral("endRow")).toInt(-1);
    image.endCol = object.value(QStringLiteral("endCol")).toInt(-1);
    image.flipH = object.value(QStringLiteral("flipH")).toBool(false);
    image.flipV = object.value(QStringLiteral("flipV")).toBool(false);
    image.lockAspect = object.value(QStringLiteral("lockAspect")).toBool(true);
    image.locked = object.value(QStringLiteral("locked")).toBool(true);
    image.printable = object.value(QStringLiteral("printable")).toBool(true);
    image.hidden = object.value(QStringLiteral("hidden")).toBool(false);
    const QUuid id(object.value(QStringLiteral("id")).toString());
    if (!id.isNull()) image.id = id;
    const int placement = object.value(QStringLiteral("placement")).toInt();
    if (placement >= 0 && placement <= 2) image.placement = CalcEng::DrawingAnchor::Placement(placement);
    const auto frame = object.value(QStringLiteral("sourceFrame")).toArray();
    if (frame.size() == 4) image.sourceFrame = QRectF(frame.at(0).toDouble(), frame.at(1).toDouble(), frame.at(2).toDouble(), frame.at(3).toDouble());
    return image;
}


}
QJsonObject imageToJson(const Calc::ImageSpec &image)
{
    auto object = anchorToJson(image);
    object.insert(QStringLiteral("bytes"), QString::fromLatin1(image.bytes->toBase64()));
    object.insert(QStringLiteral("format"), image.format);
    object.insert(QStringLiteral("cropLeft"), image.cropLeft); object.insert(QStringLiteral("cropTop"), image.cropTop);
    object.insert(QStringLiteral("cropRight"), image.cropRight); object.insert(QStringLiteral("cropBottom"), image.cropBottom);
    return object;
}
Calc::ImageSpec imageFromJson(const QJsonObject &object)
{
    Calc::ImageSpec image; static_cast<Calc::DrawingAnchor &>(image) = anchorFromJson(object);
    image.bytes = QSharedPointer<const QByteArray>::create(QByteArray::fromBase64(object.value(QStringLiteral("bytes")).toString().toLatin1()));
    image.format = object.value(QStringLiteral("format")).toString(QStringLiteral("png"));
    image.cropLeft = object.value(QStringLiteral("cropLeft")).toDouble(); image.cropTop = object.value(QStringLiteral("cropTop")).toDouble();
    image.cropRight = object.value(QStringLiteral("cropRight")).toDouble(); image.cropBottom = object.value(QStringLiteral("cropBottom")).toDouble();
    return image;
}
QJsonObject shapeToJson(const Calc::ShapeSpec &shape)
{
    auto object = anchorToJson(shape);
    object.insert(QStringLiteral("xml"), QString::fromUtf8(Ooxml::serializeDocument(*shape.part->tree)));
    QJsonArray assets;
    for (auto it = shape.part->assets.cbegin(); it != shape.part->assets.cend(); ++it)
        assets.append(QJsonObject{{QStringLiteral("id"), it.key()}, {QStringLiteral("type"), it->type},
            {QStringLiteral("mime"), it->contentType}, {QStringLiteral("bytes"), QString::fromLatin1(it->bytes.toBase64())},
            {QStringLiteral("external"), it->external}, {QStringLiteral("target"), it->target}});
    object.insert(QStringLiteral("assets"), assets); return object;
}
std::optional<Calc::ShapeSpec> shapeFromJson(const QJsonObject &object)
{
    Calc::ShapeSpec shape; static_cast<Calc::DrawingAnchor &>(shape) = anchorFromJson(object);
    auto part = std::make_shared<Drawing::Part>(); part->tree = Ooxml::parseXml(object.value(QStringLiteral("xml")).toString().toUtf8());
    for (const auto &entry : object.value(QStringLiteral("assets")).toArray()) {
        const auto item = entry.toObject(); const auto id = item.value(QStringLiteral("id")).toString();
        if (id.isEmpty() || part->assets.contains(id)) return std::nullopt;
        Drawing::Asset asset; asset.type = item.value(QStringLiteral("type")).toString();
        asset.contentType = item.value(QStringLiteral("mime")).toString(); asset.external = item.value(QStringLiteral("external")).toBool();
        asset.target = item.value(QStringLiteral("target")).toString();
        asset.bytes = QByteArray::fromBase64(item.value(QStringLiteral("bytes")).toString().toLatin1(), QByteArray::AbortOnBase64DecodingErrors);
        if (asset.type.isEmpty() || (asset.external ? asset.target.isEmpty() : asset.bytes.isEmpty())) return std::nullopt;
        part->assets.insert(id, asset);
    }
    shape.part = part; if (!shape.isValid()) return std::nullopt;
    return shape;
}
}
