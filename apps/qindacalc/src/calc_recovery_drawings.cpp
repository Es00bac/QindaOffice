// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_recovery_drawings.h"
#include "drawing_doc.h"
#include "drawing_anchor_json.h"
#include <QJsonArray>
namespace CalcEng = QindaOffice::Calc;
namespace QindaOffice::Apps::QindaCalc {
QJsonObject imageToJson(const Calc::ImageSpec &image)
{
    auto object = CalcEng::drawingAnchorToJson(image);
    object.insert(QStringLiteral("bytes"), QString::fromLatin1(image.bytes->toBase64()));
    object.insert(QStringLiteral("format"), image.format);
    object.insert(QStringLiteral("cropLeft"), image.cropLeft); object.insert(QStringLiteral("cropTop"), image.cropTop);
    object.insert(QStringLiteral("cropRight"), image.cropRight); object.insert(QStringLiteral("cropBottom"), image.cropBottom);
    return object;
}
Calc::ImageSpec imageFromJson(const QJsonObject &object)
{
    Calc::ImageSpec image; static_cast<Calc::DrawingAnchor &>(image) = CalcEng::drawingAnchorFromJson(object);
    image.bytes = QSharedPointer<const QByteArray>::create(QByteArray::fromBase64(object.value(QStringLiteral("bytes")).toString().toLatin1()));
    image.format = object.value(QStringLiteral("format")).toString(QStringLiteral("png"));
    image.cropLeft = object.value(QStringLiteral("cropLeft")).toDouble(); image.cropTop = object.value(QStringLiteral("cropTop")).toDouble();
    image.cropRight = object.value(QStringLiteral("cropRight")).toDouble(); image.cropBottom = object.value(QStringLiteral("cropBottom")).toDouble();
    return image;
}
QJsonObject shapeToJson(const Calc::ShapeSpec &shape)
{
    auto object = CalcEng::drawingAnchorToJson(shape);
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
    Calc::ShapeSpec shape; static_cast<Calc::DrawingAnchor &>(shape) = CalcEng::drawingAnchorFromJson(object);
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
