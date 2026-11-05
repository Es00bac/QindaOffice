// SPDX-License-Identifier: GPL-3.0-or-later
#include "picture_package.h"
#include "xlsx_picture.h"
#include "xlsx_theme.h"
#include "xlsx_drawing_info.h"
#include "image_geometry.h"
#include "ooxml_package.h"
#include "ooxml_copier.h"
#include "ooxml_namespaces.h"
#include "ooxml_theme.h"
#include <QBuffer>
#include <QImageReader>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <cmath>

namespace QindaOffice::Calc::IO {
namespace {
const QString xdr = QStringLiteral("http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing");
const QString a = QString::fromUtf16(Ooxml::Ns::A), r = QString::fromUtf16(Ooxml::Ns::R);
const QString s = QString::fromUtf16(Ooxml::Ns::S);
const QString picturePart = QStringLiteral("picture.xml");
const QString metaPart = QStringLiteral("picture.json");
const QString drawingType = QStringLiteral("application/vnd.openxmlformats-officedocument.drawing+xml");
QString relType(const char *kind) { return QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/") + QString::fromLatin1(kind); }
QString targetOf(const Ooxml::Package &package, const QString &owner, const char *kind)
{
    const auto rel = package.firstOfType(owner, relType(kind));
    return rel ? package.targetPart(owner, *rel) : QString();
}

// A clipboard fragment may follow picture media and hyperlinks, never a
// workbook/worksheet/cache relationship. Validate before using the generic
// OPC copier, which correctly follows ALL relationships for ordinary saves.
bool pictureRelationships(const Ooxml::XmlElement &element, const Ooxml::Package &source,
                           const QString &owner, QString *error)
{
    for (const auto &attribute : element.attributes) {
        if (!Ooxml::isRelationshipIdAttribute(attribute) || attribute.value.isEmpty()) continue;
        const auto rel = source.relationship(owner, attribute.value);
        if (!rel) { if (error) *error = QStringLiteral("A picture relationship is missing."); return false; }
        if (rel->external && rel->type == relType("hyperlink")) continue;
        const QString target = source.targetPart(owner, *rel);
        if (rel->external || rel->type != relType("image") || !source.contentType(target).startsWith(u"image/")
            || !source.contains(target) || !source.relationships(target).isEmpty()) {
            if (error) *error = QStringLiteral("This picture refers to a document part that cannot be copied independently.");
            return false;
        }
    }
    for (const auto &child : element.children)
        if (child.element && !pictureRelationships(*child.element, source, owner, error)) return false;
    return true;
}

// Make theme colours explicit before crossing workbooks. Style references
// are expanded from the source matrix, retaining unknown effect markup.
void concreteColors(Ooxml::XmlElement &element, const Ooxml::Theme &theme, const QColor &placeholder = {})
{
    if (element.is(a, u"schemeClr")) {
        const QColor color = Ooxml::resolveColor(&element, theme, {}, placeholder);
        if (color.isValid()) {
            element.name = QStringLiteral("srgbClr"); element.attributes.clear(); element.children.clear();
            element.setAttribute({}, QStringLiteral("val"), color.name(QColor::HexRgb).mid(1).toUpper());
            if (color.alpha() != 255)
                element.appendElement(a, QStringLiteral("alpha")).setAttribute({}, QStringLiteral("val"), QString::number(qRound(color.alphaF() * 100000)));
        }
    }
    for (auto &child : element.children) if (child.element) concreteColors(*child.element, theme, placeholder);
}

bool concreteStyle(Ooxml::XmlElement &pic, const QByteArray &themeXml,
                   const Ooxml::Package &source, Ooxml::RelationshipCopier &copier,
                   const QString &themePart, QString *error)
{
    const auto root = Ooxml::parseXml(themeXml);
    const auto theme = root ? Ooxml::parseTheme(*root) : Ooxml::defaultOfficeTheme();
    auto *shape = pic.child(xdr, u"spPr");
    const auto *style = pic.child(xdr, u"style");
    const auto *elements = root ? root->child(a, u"themeElements") : nullptr;
    const auto *matrix = elements ? elements->child(a, u"fmtScheme") : nullptr;
    bool valid = true;
    if (shape && style && matrix) {
        const auto inherited = [&](const char16_t *refName, const char16_t *listName) -> Ooxml::XmlElementPtr {
            const auto *ref = style->child(a, refName);
            int index = ref ? ref->attr(u"idx").toInt() - 1 : -1;
            const auto *list = matrix->child(a, listName);
            if (QStringView(refName) == u"fillRef" && index >= 1000) {
                list = matrix->child(a, u"bgFillStyleLst"); index -= 1000;
            }
            const auto entries = list ? list->elements() : QList<const Ooxml::XmlElement *>{};
            if (index < 0 || index >= entries.size()) return {};
            auto value = entries.at(index)->clone();
            concreteColors(*value, theme, Ooxml::resolveChildColor(ref, theme));
            // Matrix assets belong to the theme part, not the drawing. Drawing
            // relationships were copied before this expansion so ids cannot collide.
            if (!pictureRelationships(*value, source, themePart, error)) { valid = false; return {}; }
            copier.rewrite(*value, themePart, picturePart);
            return value;
        };
        const auto hasAny = [](const Ooxml::XmlElement &element, const QList<QStringView> &names) {
            for (const auto name : names) if (element.child(a, name)) return true;
            return false;
        };
        const QList<QStringView> fills{u"noFill", u"solidFill", u"gradFill", u"blipFill", u"pattFill", u"grpFill"};
        if (!hasAny(*shape, fills)) {
            if (auto fill = inherited(u"fillRef", u"fillStyleLst"))
                shape->insertElementBefore(fill, {u"ln", u"effectLst", u"effectDag", u"scene3d", u"sp3d", u"extLst"});
        }
        if (auto line = inherited(u"lnRef", u"lnStyleLst")) {
            if (auto *own = shape->child(a, u"ln")) {
                for (const auto &attribute : line->attributes)
                    if (!own->hasAttribute(attribute.ns, attribute.name)) own->setAttribute(attribute.ns, attribute.name, attribute.value);
                const QList<QStringView> dashes{u"prstDash", u"custDash"}, joins{u"round", u"bevel", u"miter"};
                for (const auto *child : line->elements()) {
                    if (own->child(child->ns, child->name)) continue;
                    if (fills.contains(child->name) && hasAny(*own, fills)) continue;
                    if (dashes.contains(child->name) && hasAny(*own, dashes)) continue;
                    if (joins.contains(child->name) && hasAny(*own, joins)) continue;
                    QList<QStringView> before;
                    if (fills.contains(child->name)) before = {u"prstDash", u"custDash", u"round", u"bevel", u"miter", u"headEnd", u"tailEnd", u"extLst"};
                    else if (dashes.contains(child->name)) before = {u"round", u"bevel", u"miter", u"headEnd", u"tailEnd", u"extLst"};
                    else if (joins.contains(child->name)) before = {u"headEnd", u"tailEnd", u"extLst"};
                    else if (child->name == u"headEnd") before = {u"tailEnd", u"extLst"};
                    else if (child->name == u"tailEnd") before = {u"extLst"};
                    own->insertElementBefore(child->clone(), before);
                }
            } else shape->insertElementBefore(line, {u"effectLst", u"effectDag", u"scene3d", u"sp3d", u"extLst"});
        }
        if (auto effects = inherited(u"effectRef", u"effectStyleLst")) {
            for (const auto *effect : effects->elements()) {
                if (shape->child(effect->ns, effect->name)) continue;
                if ((effect->name == u"effectLst" || effect->name == u"effectDag") && hasAny(*shape, {u"effectLst", u"effectDag"})) continue;
                const QList<QStringView> before = effect->name == u"scene3d" ? QList<QStringView>{u"sp3d", u"extLst"}
                    : effect->name == u"sp3d" ? QList<QStringView>{u"extLst"} : QList<QStringView>{u"scene3d", u"sp3d", u"extLst"};
                shape->insertElementBefore(effect->clone(), before);
            }
        }
    }
    concreteColors(pic, theme);
    return valid;
}

bool seed(Ooxml::PackageWriter &writer, const QByteArray &bytes, QString *error)
{
    if (bytes.isEmpty()) return true;
    const auto source = Ooxml::Package::fromData(bytes, error); if (!source) return false;
    const auto names = source->partNames();
    for (const auto &name : names)
        if (name != u"[Content_Types].xml" && !name.endsWith(u".rels")) writer.addPart(name, source->data(name), source->contentType(name));
    for (const auto &owner : QStringList{QString()} + writer.partNames())
        for (const auto &rel : source->relationships(owner))
            writer.addRelationshipWithId(owner, rel.id, rel.type, rel.external ? rel.target : source->targetPart(owner, rel), rel.external);
    return true;
}
}

QByteArray picturePackage(const Workbook &book, const ImageSpec &image, QString *error)
{
    const auto fail = [&](const QString &why) { if (error) *error = why; return QByteArray(); };
    if (!image.isValid() || image.sheet < 0 || image.sheet >= book.sheetCount()) return fail(QStringLiteral("This picture is unavailable."));
    QBuffer buffer; buffer.setData(*image.bytes); buffer.open(QIODevice::ReadOnly);
    const auto frame = imageFrame(image, book.sheetAt(image.sheet), QImageReader(&buffer).size(), book.sheetAt(image.sheet).filteredOutRows());
    if (frame.isEmpty() || !std::isfinite(frame.width()) || !std::isfinite(frame.height())) return fail(QStringLiteral("This picture has no visible size."));
    auto normalized = image;
    normalized.placement = ImageSpec::Placement::Free; normalized.absoluteX = normalized.absoluteY = 0;
    normalized.widthPx = frame.width(); normalized.heightPx = frame.height();
    Ooxml::PackageWriter writer;
    static const QRegularExpression extension(QStringLiteral("^[A-Za-z0-9]+$"));
    if (!extension.match(image.format).hasMatch()) return fail(QStringLiteral("The picture's media format is invalid."));
    const QString media = QStringLiteral("media/picture.") + image.format;
    writer.addPart(media, *image.bytes, imageContentType(image.format));
    const QString mediaId = writer.addRelationship(picturePart, relType("image"), media);
    auto anchor = Ooxml::parseXml(pictureAnchorXml(mediaId, 1, normalized, QRectF(QPointF(), frame.size())));
    if (!anchor) return fail(QStringLiteral("Could not describe the picture."));
    if (!image.sourceSheet.isEmpty() && image.sourceObject >= 0) {
        const auto source = Ooxml::Package::fromData(book.source.carried, error); if (!source) return {};
        const QString drawingPart = targetOf(*source, image.sourceSheet, "drawing");
        const auto drawing = source->xml(drawingPart);
        const auto anchors = drawing ? drawing->elements() : QList<const Ooxml::XmlElement *>{};
        if (image.sourceObject >= anchors.size()) return fail(QStringLiteral("The original picture drawing is missing."));
        const auto *original = anchors.at(image.sourceObject)->child(xdr, u"pic");
        if (!original) return fail(QStringLiteral("The original picture could not be read."));
        auto pic = original->clone();
        mergePictureProperties(*pic, *anchor->child(xdr, u"pic"), true);
        if (image.info.edited) applyObjectDrawingInfo(*pic, image.info);
        auto *fill = pic->child(xdr, u"blipFill");
        auto *blip = fill ? fill->child(a, u"blip") : nullptr;
        if (!blip) return fail(QStringLiteral("The original picture has no media reference."));
        blip->removeAttribute(r, u"embed");
        if (!pictureRelationships(*pic, *source, drawingPart, error)) return {};
        Ooxml::RelationshipCopier copier(source, &writer); copier.rewrite(*pic, drawingPart, picturePart);
        const auto resources = workbookThemeResources(book.source);
        auto themeSource = resources.package;
        if (!themeSource) {
            // No owner means no theme assets. Never reinterpret ids against an
            // old drawing package after an explicit theme has been replaced.
            Ooxml::PackageWriter empty;
            themeSource = Ooxml::Package::fromEntries(empty.entries(), error);
            if (!themeSource) return {};
        }
        QByteArray themeXml = book.source.themeXml;
        if (themeXml.isEmpty()) themeXml = themeSource->data(resources.themePart);
        if (themeXml.isEmpty()) themeXml = defaultThemeXml();
        Ooxml::RelationshipCopier themeCopier(themeSource, &writer);
        if (!concreteStyle(*pic, themeXml, *themeSource, themeCopier, resources.themePart, error)) return {};
        blip->setAttribute(r, QStringLiteral("embed"), mediaId);
        for (auto &child : anchor->children) if (child.element && child.element->is(xdr, u"pic")) { child.element = pic; break; }
    }
    writer.addXmlPart(picturePart, *anchor, drawingType);
    writer.addPart(metaPart, QJsonDocument(QJsonObject{{QStringLiteral("version"), 1}, {QStringLiteral("placement"), int(image.placement)}}).toJson(QJsonDocument::Compact), QStringLiteral("application/json"));
    return writer.toZip(error);
}

std::optional<PreparedPictureImport> preparePictureImport(const QByteArray &bytes, const WorkbookSource &destination, QString *error)
{
    const auto fail = [&](const QString &why) -> std::optional<PreparedPictureImport> { if (error) *error = why; return std::nullopt; };
    const auto package = Ooxml::Package::fromData(bytes, error); if (!package) return std::nullopt;
    const auto meta = QJsonDocument::fromJson(package->data(metaPart)).object();
    const int placement = meta.value(QStringLiteral("placement")).toInt(-1);
    if (meta.value(QStringLiteral("version")).toInt() != 1 || placement < 0 || placement > 2) return fail(QStringLiteral("This picture clipboard format is not supported."));
    auto anchor = package->xml(picturePart); if (!anchor) return fail(QStringLiteral("The picture drawing is missing."));
    if (!pictureRelationships(*anchor, *package, picturePart, error)) return std::nullopt;
    PreparedPictureImport out; Sheet sheet(QStringLiteral("Picture"));
    const auto rid = readPictureAnchor(*anchor, sheet, &out.image);
    const auto rel = package->relationship(picturePart, rid);
    const auto media = rel ? package->targetPart(picturePart, *rel) : QString();
    const auto encoded = package->data(media);
    if (rid.isEmpty() || encoded.isEmpty() || out.image.widthPx <= 0 || out.image.heightPx <= 0) return fail(QStringLiteral("The clipboard picture is invalid."));
    out.image.bytes = QSharedPointer<const QByteArray>::create(encoded);
    out.image.format = media.mid(media.lastIndexOf(u'.') + 1).toLower();
    out.image.placement = ImageSpec::Placement(placement);
    out.image.sourceFrame = QRectF(0, 0, out.image.widthPx, out.image.heightPx);
    out.source = destination;
    Ooxml::PackageWriter writer; if (!seed(writer, destination.carried, error)) return std::nullopt;
    const QString sheetPart = writer.uniquePartName(QStringLiteral("qindacalc/pictureSource"), QStringLiteral(".xml"));
    const QString drawingPart = writer.uniquePartName(QStringLiteral("qindacalc/pictureDrawing"), QStringLiteral(".xml"));
    Ooxml::RelationshipCopier copier(package, &writer); copier.rewrite(*anchor, picturePart, drawingPart);
    Ooxml::XmlElement drawing(xdr, QStringLiteral("wsDr")); drawing.appendElement(anchor);
    writer.addXmlPart(drawingPart, drawing, drawingType);
    const QString drawingId = writer.addRelationship(sheetPart, relType("drawing"), drawingPart);
    Ooxml::XmlElement worksheet(s, QStringLiteral("worksheet")); worksheet.appendElement(s, QStringLiteral("sheetData"));
    worksheet.appendElement(s, QStringLiteral("drawing")).setAttribute(r, QStringLiteral("id"), drawingId);
    writer.addXmlPart(sheetPart, worksheet, QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"));
    out.image.sourceSheet = sheetPart; out.image.sourceObject = 0;
    out.source.carried = writer.toZip(error);
    if (out.source.carried.isEmpty()) return std::nullopt;
    return out;
}
} // namespace QindaOffice::Calc::IO
