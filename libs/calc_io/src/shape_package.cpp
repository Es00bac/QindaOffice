// SPDX-License-Identifier: GPL-3.0-or-later
#include "shape_package.h"
#include "drawing_fragment_style.h"
#include "drawing_doc.h"
#include "drawing_geometry.h"
#include "xlsx_object_anchor.h"
#include "xlsx_drawing_info.h"
#include "xlsx_shapes.h"
#include "ooxml_namespaces.h"
#include "ooxml_copier.h"
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <cmath>
#include <functional>
namespace QindaOffice::Calc::IO {
namespace {
const QString xdr = QStringLiteral("http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing");
const QString nativePart = QStringLiteral("shape.xml"), metaPart = QStringLiteral("shape.json");
const QString nativeType = QStringLiteral("application/vnd.openxmlformats-officedocument.drawing+xml");
QString relType(const char *kind) { return QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/") + QString::fromLatin1(kind); }
void detachConnections(Ooxml::XmlElement &node)
{
    node.children.removeIf([](const auto &child) {
        return child.element && child.element->ns == Ooxml::Ns::A && (child.element->name == u"stCxn" || child.element->name == u"endCxn");
    });
    for (auto &child : node.children) if (child.element) detachConnections(*child.element);
}
}
QByteArray shapePackage(const Workbook &book, const ShapeSpec &shape, QString *error)
{
    const auto fail = [&](const QString &why) { if (error) *error = why; return QByteArray{}; };
    if (!shape.isValid() || shape.sheet < 0 || shape.sheet >= book.sheetCount()) return fail(QStringLiteral("This shape is unavailable."));
    const auto &sheet = book.sheetAt(shape.sheet); const auto frame = drawingFrame(shape, sheet, {}, sheet.filteredOutRows());
    if (!std::isfinite(frame.width()) || !std::isfinite(frame.height()) || frame.width() < 0 || frame.height() < 0
        || (frame.width() == 0 && frame.height() == 0)) return fail(QStringLiteral("This shape has no transferable size."));
    auto object = shape.part->tree->clone(); detachConnections(*object);
    Ooxml::PackageWriter writer; QSet<QString> copied;
    const std::function<bool(const Ooxml::XmlElement &)> assets = [&](const Ooxml::XmlElement &node) {
        for (const auto &attribute : node.attributes) {
            if (!Ooxml::isRelationshipIdAttribute(attribute) || attribute.value.isEmpty() || copied.contains(attribute.value)) continue;
            const auto found = shape.part->assets.constFind(attribute.value);
            if (found == shape.part->assets.cend()) return false;
            const auto &asset = *found; QString target = asset.target;
            if (asset.external) {
                if (target.isEmpty() || (asset.type != relType("hyperlink") && asset.type != relType("image"))) return false;
            } else {
                if (asset.bytes.isEmpty() || asset.type != relType("image") || !asset.contentType.startsWith(u"image/")) return false;
                auto extension = QFileInfo(target).suffix();
                static const QRegularExpression validExtension(QStringLiteral("^[A-Za-z0-9]+$"));
                if (!validExtension.match(extension).hasMatch()) extension = QStringLiteral("bin");
                target = writer.uniquePartName(QStringLiteral("media/shape"), QLatin1Char('.') + extension);
                writer.addPart(target, asset.bytes, asset.contentType);
            }
            writer.addRelationshipWithId(nativePart, attribute.value, asset.type, target, asset.external);
            copied.insert(attribute.value);
        }
        for (const auto *child : node.elements()) if (!assets(*child)) return false;
        return true;
    };
    if (!assets(*object)) return fail(QStringLiteral("The shape has an unresolved or unsupported drawing asset."));
    if (!freezeDrawingTheme(*object, book.source, writer, nativePart, error)) return {};
    auto placed = shape;
    if (!placed.info.initialized) placed.info = readDrawingInfo(*object);
    placed.placement = DrawingAnchor::Placement::Free; placed.absoluteX = placed.absoluteY = 0;
    placed.widthPx = frame.width(); placed.heightPx = frame.height(); placed.sourceSheet.clear(); placed.sourceObject = -1;
    auto anchor = objectAnchor(placed, QRectF(QPointF(), frame.size()), object, 1);
    writer.addXmlPart(nativePart, *anchor, nativeType);
    writer.addPart(metaPart, QJsonDocument(QJsonObject{{QStringLiteral("version"), 1},
        {QStringLiteral("placement"), int(shape.placement)}}).toJson(QJsonDocument::Compact), QStringLiteral("application/json"));
    return writer.toZip(error);
}
std::optional<ShapeSpec> shapeFromPackage(const QByteArray &bytes, QString *error)
{
    const auto fail = [&](const QString &why) -> std::optional<ShapeSpec> { if (error) *error = why; return std::nullopt; };
    const auto package = Ooxml::Package::fromData(bytes, error); if (!package) return std::nullopt;
    const auto metadata = QJsonDocument::fromJson(package->data(metaPart)).object();
    const int placement = metadata.value(QStringLiteral("placement")).toInt(-1);
    if (metadata.value(QStringLiteral("version")).toInt() != 1 || placement < 0 || placement > 2)
        return fail(QStringLiteral("This shape clipboard format is not supported."));
    const auto anchor = package->xml(nativePart); if (!anchor) return fail(QStringLiteral("The shape drawing is missing."));
    if (anchor->ns != xdr || (anchor->name != u"absoluteAnchor" && anchor->name != u"oneCellAnchor" && anchor->name != u"twoCellAnchor"))
        return fail(QStringLiteral("The clipboard drawing has no valid shape anchor."));
    int objects = 0;
    for (const auto *child : anchor->elements()) {
        if (child->ns != xdr) continue;
        if (child->name == u"sp" || child->name == u"cxnSp") ++objects;
        else if (child->name == u"pic" || child->name == u"graphicFrame" || child->name == u"grpSp" || child->name == u"contentPart")
            return fail(QStringLiteral("The clipboard drawing contains an unsupported object."));
    }
    if (objects != 1) return fail(QStringLiteral("The clipboard must contain exactly one shape."));
    if (!drawingFragmentRelationships(*anchor, *package, nativePart, error, true)) return std::nullopt;
    ShapeSpec result; Sheet sheet(QStringLiteral("Shape"));
    if (!readShapeAnchor(*anchor, sheet, *package, nativePart, &result)) return fail(QStringLiteral("The clipboard shape is invalid."));
    if (result.widthPx < 0 || result.heightPx < 0 || (result.widthPx == 0 && result.heightPx == 0))
        return fail(QStringLiteral("The clipboard shape has no transferable size."));
    result.placement = DrawingAnchor::Placement(placement);
    result.sourceSheet.clear(); result.sourceObject = -1; result.sourceFrame = {};
    // An external producer must not attach this isolated fragment to an
    // unrelated destination object merely by reusing its numeric drawing ID.
    auto part = std::make_shared<Drawing::Part>(*result.part); part->tree = result.part->tree->clone();
    detachConnections(*part->tree); result.part = part;
    if (error) error->clear();
    return result;
}
}
