// SPDX-License-Identifier: GPL-3.0-or-later
#include "xlsx_picture.h"
#include "xlsx_drawing_info.h"
#include "image_geometry.h"
#include "sheet.h"
#include "ooxml_namespaces.h"
#include <QXmlStreamWriter>
#include <cmath>

namespace QindaOffice::Calc::IO {
namespace {
const QString xdr = QStringLiteral("http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing");
const QString a = QString::fromUtf16(Ooxml::Ns::A), r = QString::fromUtf16(Ooxml::Ns::R);
qreal emu(const Ooxml::XmlElement *e, const char16_t *name) { return e ? e->attr(name).toDouble() / 9525.0 : 0; }
bool flag(const Ooxml::XmlElement *e, const char16_t *name, bool fallback = false)
{
    if (!e || !e->hasAttribute({}, name)) return fallback;
    const QString value = e->attr(name);
    return value == u"1" || value == u"true" || value == u"on";
}
qreal percent(const Ooxml::XmlElement *e, const char16_t *name)
{
    if (!e) return 0;
    const QString value = e->attr(name);
    return value.endsWith(u'%') ? value.chopped(1).toDouble() / 100.0 : value.toDouble() / 100000.0;
}
QString toEmu(qreal value) { return QString::number(qRound64(value * 9525)); }
}

QString readPictureAnchor(const Ooxml::XmlElement &anchor, const Sheet &sheet, ImageSpec *image)
{
    if (anchor.ns != xdr || (anchor.name != u"oneCellAnchor" && anchor.name != u"twoCellAnchor" && anchor.name != u"absoluteAnchor")) return {};
    const auto *pic = anchor.child(xdr, u"pic");
    if (!pic) return {};
    const auto *fill = pic->child(xdr, u"blipFill");
    const auto *blip = fill ? fill->child(a, u"blip") : nullptr;
    const QString rid = blip ? blip->attribute(r, u"embed") : QString();
    if (rid.isEmpty()) return {};
    bool valid = true;
    const auto marker = [&](const char16_t *name, int *row, int *col, qreal *x, qreal *y) {
        const auto *e = anchor.child(xdr, name);
        const auto number = [&](const char16_t *n) { const auto *c = e ? e->child(xdr, n) : nullptr; return c ? c->text().toDouble() : 0.0; };
        const auto index = [&](const char16_t *n, int limit) {
            const auto *c = e ? e->child(xdr, n) : nullptr;
            bool ok = false; const int result = c ? c->text().toInt(&ok) : 0;
            if (!ok || result < 0 || result >= limit) valid = false;
            return result;
        };
        *row = index(u"row", Sheet::kMaxRows); *col = index(u"col", Sheet::kMaxCols);
        *x = number(u"colOff") / 9525; *y = number(u"rowOff") / 9525;
    };
    if (anchor.name != u"absoluteAnchor") marker(u"from", &image->anchorRow, &image->anchorCol, &image->offsetX, &image->offsetY);
    const auto *extent = anchor.child(xdr, u"ext");
    image->widthPx = emu(extent, u"cx"); image->heightPx = emu(extent, u"cy");
    if (anchor.name == u"twoCellAnchor") {
        marker(u"to", &image->endRow, &image->endCol, &image->endOffsetX, &image->endOffsetY);
        image->placement = ImageSpec::Placement::MoveAndSize;
        const QRectF frame = imageFrame(*image, sheet);
        image->widthPx = frame.width(); image->heightPx = frame.height();
        if (anchor.attr(u"editAs") == u"oneCell") image->placement = ImageSpec::Placement::Move;
        if (anchor.attr(u"editAs") == u"absolute") {
            image->placement = ImageSpec::Placement::Free;
            image->absoluteX = frame.x(); image->absoluteY = frame.y();
        }
    } else if (anchor.name == u"absoluteAnchor") {
        image->placement = ImageSpec::Placement::Free;
        const auto *pos = anchor.child(xdr, u"pos");
        image->absoluteX = emu(pos, u"x"); image->absoluteY = emu(pos, u"y");
    }
    const auto *shape = pic->child(xdr, u"spPr");
    const auto *transform = shape ? shape->child(a, u"xfrm") : nullptr;
    image->rotation = transform ? transform->attr(u"rot").toDouble() / 60000 : 0;
    image->flipH = flag(transform, u"flipH"); image->flipV = flag(transform, u"flipV");
    const auto *crop = fill->child(a, u"srcRect");
    image->cropLeft = percent(crop, u"l"); image->cropTop = percent(crop, u"t");
    image->cropRight = percent(crop, u"r"); image->cropBottom = percent(crop, u"b");
    const auto *nonVisual = pic->child(xdr, u"nvPicPr");
    const auto *props = nonVisual ? nonVisual->child(xdr, u"cNvPicPr") : nullptr;
    image->lockAspect = flag(props ? props->child(a, u"picLocks") : nullptr, u"noChangeAspect");
    image->hidden = flag(nonVisual ? nonVisual->child(xdr, u"cNvPr") : nullptr, u"hidden");
    const auto *client = anchor.child(xdr, u"clientData");
    image->locked = flag(client, u"fLocksWithSheet", true); image->printable = flag(client, u"fPrintsWithSheet", true);
    image->info = readDrawingInfo(anchor);
    for (const qreal value : {image->offsetX, image->offsetY, image->endOffsetX, image->endOffsetY,
            image->absoluteX, image->absoluteY, image->widthPx, image->heightPx, image->rotation,
            image->cropLeft, image->cropTop, image->cropRight, image->cropBottom})
        if (!std::isfinite(value) || std::abs(value) > 1e10) valid = false;
    if (!valid) return {};
    image->sourceFrame = imageFrame(*image, sheet);
    if (image->placement == ImageSpec::Placement::Free) setImageFrame(*image, sheet, image->sourceFrame);
    return rid;
}

QByteArray pictureAnchorXml(const QString &rid, int shapeId, const ImageSpec &image, const QRectF &frame)
{
    QByteArray xml;
    QXmlStreamWriter w(&xml);
    const bool two = image.placement == ImageSpec::Placement::MoveAndSize;
    const bool free = image.placement == ImageSpec::Placement::Free;
    w.writeStartElement(free ? u"xdr:absoluteAnchor" : two ? u"xdr:twoCellAnchor" : u"xdr:oneCellAnchor");
    w.writeNamespace(xdr, u"xdr"); w.writeNamespace(a, u"a"); w.writeNamespace(r, u"r");
    const auto marker = [&](const QString &name, int row, int col, qreal x, qreal y) {
        w.writeStartElement(name);
        w.writeTextElement(u"xdr:col", QString::number(col)); w.writeTextElement(u"xdr:colOff", toEmu(x));
        w.writeTextElement(u"xdr:row", QString::number(row)); w.writeTextElement(u"xdr:rowOff", toEmu(y)); w.writeEndElement();
    };
    const auto extent = [&](const QString &name) {
        w.writeEmptyElement(name); w.writeAttribute(u"cx", toEmu(frame.width())); w.writeAttribute(u"cy", toEmu(frame.height()));
    };
    if (free) {
        w.writeEmptyElement(u"xdr:pos"); w.writeAttribute(u"x", toEmu(frame.x())); w.writeAttribute(u"y", toEmu(frame.y()));
    } else marker(QStringLiteral("xdr:from"), image.anchorRow, image.anchorCol, image.offsetX, image.offsetY);
    if (two) marker(QStringLiteral("xdr:to"), image.endRow, image.endCol, image.endOffsetX, image.endOffsetY);
    else extent(QStringLiteral("xdr:ext"));
    w.writeStartElement(u"xdr:pic"); w.writeStartElement(u"xdr:nvPicPr");
    writeDrawingInfo(w, shapeId, QStringLiteral("Picture %1").arg(shapeId), image.info);
    w.writeStartElement(u"xdr:cNvPicPr"); w.writeEmptyElement(u"a:picLocks");
    w.writeAttribute(u"noChangeAspect", image.lockAspect ? u"1" : u"0"); w.writeEndElement(); w.writeEndElement();
    w.writeStartElement(u"xdr:blipFill"); w.writeEmptyElement(u"a:blip"); w.writeAttribute(u"r:embed", rid);
    w.writeEmptyElement(u"a:srcRect");
    for (const auto &[name, value] : std::initializer_list<std::pair<QString, qreal>>{{QStringLiteral("l"), image.cropLeft}, {QStringLiteral("t"), image.cropTop}, {QStringLiteral("r"), image.cropRight}, {QStringLiteral("b"), image.cropBottom}})
        w.writeAttribute(name, QString::number(qRound64(value * 100000)));
    w.writeStartElement(u"a:stretch"); w.writeEmptyElement(u"a:fillRect"); w.writeEndElement(); w.writeEndElement();
    w.writeStartElement(u"xdr:spPr"); w.writeStartElement(u"a:xfrm");
    w.writeAttribute(u"rot", QString::number(qRound64(image.rotation * 60000)));
    w.writeAttribute(u"flipH", image.flipH ? u"1" : u"0"); w.writeAttribute(u"flipV", image.flipV ? u"1" : u"0");
    w.writeEmptyElement(u"a:off"); w.writeAttribute(u"x", toEmu(frame.x())); w.writeAttribute(u"y", toEmu(frame.y()));
    extent(QStringLiteral("a:ext")); w.writeEndElement();
    w.writeStartElement(u"a:prstGeom"); w.writeAttribute(u"prst", u"rect"); w.writeEmptyElement(u"a:avLst"); w.writeEndElement();
    w.writeEndElement(); w.writeEndElement();
    w.writeEmptyElement(u"xdr:clientData"); w.writeAttribute(u"fLocksWithSheet", image.locked ? u"1" : u"0");
    w.writeAttribute(u"fPrintsWithSheet", image.printable ? u"1" : u"0"); w.writeEndElement();
    if (image.hidden) {
        auto tree = Ooxml::parseXml(xml);
        tree->child(xdr, u"pic")->child(xdr, u"nvPicPr")->child(xdr, u"cNvPr")->setAttribute({}, QStringLiteral("hidden"), QStringLiteral("1"));
        return Ooxml::serializeFragment(*tree).toUtf8();
    }
    return xml;
}

void mergePictureProperties(Ooxml::XmlElement &source, const Ooxml::XmlElement &written, bool geometryChanged)
{
    const auto overlay = [](Ooxml::XmlElement &dst, const Ooxml::XmlElement &src, const std::initializer_list<QStringView> &names) {
        for (const auto name : names) {
            dst.removeAttribute({}, name);
            if (src.hasAttribute({}, name)) dst.setAttribute({}, name.toString(), src.attr(name));
        }
    };
    auto *nv = source.child(xdr, u"nvPicPr"); const auto *newNv = written.child(xdr, u"nvPicPr");
    if (nv && newNv) {
        if (auto *props = nv->child(xdr, u"cNvPr")) {
            overlay(*props, *newNv->child(xdr, u"cNvPr"), {u"id", u"hidden"});
        }
        if (auto *props = nv->child(xdr, u"cNvPicPr")) {
            auto *locks = props->child(a, u"picLocks");
            if (!locks) locks = &props->insertElementBefore(std::make_shared<Ooxml::XmlElement>(a, QStringLiteral("picLocks")), {u"extLst"});
            overlay(*locks, *newNv->child(xdr, u"cNvPicPr")->child(a, u"picLocks"), {u"noChangeAspect"});
        }
    }
    auto *fill = source.child(xdr, u"blipFill"); const auto *newFill = written.child(xdr, u"blipFill");
    if (fill && newFill) {
        // The caller substitutes the newly written media relation AFTER copying
        // all other source relationships. A shared source media part is never edited.
        fill->removeChildren(a, u"srcRect");
        fill->insertElementBefore(newFill->child(a, u"srcRect")->clone(), {u"tile", u"stretch"});
    }
    if (auto *shape = source.child(xdr, u"spPr")) {
        const auto *newTransform = written.child(xdr, u"spPr")->child(a, u"xfrm");
        auto *transform = shape->child(a, u"xfrm");
        if (!transform) shape->insertElementBefore(newTransform->clone(), {u"prstGeom", u"custGeom", u"noFill", u"solidFill", u"gradFill", u"blipFill", u"pattFill", u"grpFill", u"ln", u"effectLst", u"effectDag", u"scene3d", u"sp3d", u"extLst"});
        else {
            overlay(*transform, *newTransform, {u"rot", u"flipH", u"flipV"});
            if (geometryChanged) {
                transform->removeChildren(a, u"off"); transform->removeChildren(a, u"ext");
                transform->insertElementBefore(newTransform->child(a, u"off")->clone(), {u"chOff", u"chExt"});
                transform->insertElementBefore(newTransform->child(a, u"ext")->clone(), {u"chOff", u"chExt"});
            }
        }
    }
}
} // namespace QindaOffice::Calc::IO
