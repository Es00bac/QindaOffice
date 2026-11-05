// SPDX-License-Identifier: GPL-3.0-or-later
#include "drawing_order.h"
#include "xlsx_shapes.h"
#include "xlsx_object_anchor.h"
#include "xlsx_drawing_ids.h"
#include "xlsx_post_images.h"
#include "xlsx_xml.h"
#include "drawing_doc.h"
#include "ooxml_namespaces.h"
#include <QFileInfo>
#include <functional>
namespace QindaOffice::Calc::IO {
namespace {
const QString xdr = QStringLiteral("http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing");
const QString r = QString::fromUtf16(Ooxml::Ns::R);
bool relations(Ooxml::XmlElement &node, const std::function<bool(QString &)> &visit)
{
    for (auto &attr : node.attributes)
        if (attr.ns == r && !attr.value.isEmpty() && !visit(attr.value)) return false;
    for (auto &child : node.children)
        if (child.element && !relations(*child.element, visit)) return false;
    return true;
}
}
bool readShapeAnchor(const Ooxml::XmlElement &anchor, const Sheet &sheet, const Ooxml::Package &package,
                     const QString &drawingPart, ShapeSpec *out)
{
    const auto *object = anchor.child(xdr, u"sp");
    if (!object) object = anchor.child(xdr, u"cxnSp");
    if (!object || !out) return false;
    ShapeSpec shape;
    if (!readObjectAnchor(anchor, *object, sheet, &shape)) return false;
    auto part = std::make_shared<Drawing::Part>(); part->tree = object->clone();
    if (!relations(*part->tree, [&](QString &id) {
        if (part->assets.contains(id)) return true;
        const auto rel = package.relationship(drawingPart, id);
        if (!rel) return false;
        Drawing::Asset asset; asset.type = rel->type; asset.external = rel->external;
        if (rel->external) {
            if (!rel->type.endsWith(u"/hyperlink") && !rel->type.endsWith(u"/image")) return false;
            asset.target = rel->target;
        } else {
            if (!rel->type.endsWith(u"/image")) return false;
            const auto target = package.targetPart(drawingPart, *rel);
            if (!package.relationships(target).isEmpty()) return false;
            asset.bytes = package.data(target); asset.contentType = package.contentType(target);
            asset.target = target;
            if (asset.bytes.isEmpty() || asset.contentType.isEmpty()) return false;
        }
        part->assets.insert(id, asset); return true;
    })) return false;
    shape.part = part;
    if (!shape.isValid()) return false;
    *out = std::move(shape); return true;
}

bool applyShapePatches(QHash<QString, QByteArray> *parts, const QList<PatchManifest::ShapePatch> &shapes,
                       DrawingIds &ids, int *drawingCount, int *mediaCount, QString *error)
{
    QList<quint32> allocated;
    for (const auto &patch : shapes)
        allocated.append(ids.take(patch.sheetPart, {}, patch.spec.sourceSheet, patch.spec.sourceObject, drawingZOrder(patch.spec, DrawingObject::Kind::Shape)));
    for (int index = 0; index < shapes.size(); ++index) {
        const auto &patch = shapes[index];
        if (!patch.spec.isValid()) continue;
        QString drawing;
        if (!ensureDrawingPart(parts, patch.sheetPart, drawingCount, &drawing, error)) return false;
        auto object = patch.spec.part->tree->clone();
        if (!patch.spec.sourceSheet.isEmpty()) {
            std::function<void(Ooxml::XmlElement &)> reconnect = [&](Ooxml::XmlElement &node) {
                node.children.removeIf([&](const Ooxml::XmlChild &child) {
                    if (!child.element) return false;
                    auto &element = *child.element;
                    if (element.ns == Ooxml::Ns::A && (element.name == u"stCxn" || element.name == u"endCxn")) {
                        const auto target = ids.connection(patch.sheetPart, patch.spec.sourceSheet, element.attr(u"id").toUInt());
                        if (!target) return true; // deleted or left on another worksheet
                        element.setAttribute({}, QStringLiteral("id"), QString::number(target));
                    }
                    reconnect(element); return false;
                });
            };
            reconnect(*object);
        }
        const QString relsPart = Ooxml::relationshipsPartFor(drawing);
        auto rels = parts->value(relsPart); QHash<QString, QString> mapped;
        if (!relations(*object, [&](QString &id) {
            if (mapped.contains(id)) { id = mapped.value(id); return true; }
            const auto asset = patch.spec.part->assets.constFind(id);
            if (asset == patch.spec.part->assets.cend()) return false;
            QString target = asset->target;
            if (!asset->external) {
                if (asset->bytes.isEmpty() || asset->contentType.isEmpty()) return false;
                QString extension = QFileInfo(target).suffix();
                if (extension.isEmpty()) extension = QStringLiteral("bin");
                do { target = QStringLiteral("xl/media/shape%1.%2").arg(++*mediaCount).arg(extension); }
                while (parts->contains(target));
                parts->insert(target, asset->bytes);
                appendContentTypeOverride(&(*parts)[QStringLiteral("[Content_Types].xml")], QLatin1Char('/') + target, asset->contentType);
                target = Ooxml::relativeTargetFor(drawing, target);
            }
            const QString fresh = asset->external ? appendExternalRelationship(&rels, asset->type, target)
                                                   : appendRelationship(&rels, asset->type, target);
            if (fresh.isEmpty()) return false;
            mapped.insert(id, fresh); id = fresh; return true;
        })) {
            if (error) *error = QStringLiteral("Cannot save a shape with an unresolved drawing relationship.");
            return false;
        }
        auto tree = Ooxml::parseXml(parts->value(drawing));
        if (!tree) { if (error) *error = QStringLiteral("Cannot read the generated shape drawing."); return false; }
        tree->appendElement(objectAnchor(patch.spec, patch.frame, object, allocated[index]));
        parts->insert(drawing, Ooxml::serializeDocument(*tree)); parts->insert(relsPart, rels);
    }
    return true;
}
}
