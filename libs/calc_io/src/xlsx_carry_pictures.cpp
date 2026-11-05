// SPDX-License-Identifier: GPL-3.0-or-later
#include "xlsx_carry_phases.h"
#include "xlsx_picture.h"
#include "xlsx_drawing_info.h"
#include "ooxml_namespaces.h"

namespace QindaOffice::Calc::IO::Carry {
bool carryPictureProperties(Context &ctx, QString *error)
{
    const QString xdr = QStringLiteral("http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing");
    const QString a = QString::fromUtf16(Ooxml::Ns::A), r = QString::fromUtf16(Ooxml::Ns::R);
    QHash<QString, Ooxml::XmlElementPtr> written, sources;
    QHash<QString, int> ordinals;
    for (const auto &patch : ctx.manifest().images) {
        // applyImagePatches writes pictures in manifest order, before any
        // opaque anchors are carried. Replace each picture IN PLACE: appending
        // imported pictures after new ones would silently reverse their order.
        QString destDrawing;
        if (const auto rels = parse(ctx.part(relsPathFor(patch.sheetPart))))
            for (const auto *rel : rels->elements())
                if (rel->attr(u"Type").endsWith(u"/drawing")) {
                    destDrawing = Ooxml::Package::resolveTarget(patch.sheetPart, rel->attr(u"Target")); break;
                }
        if (!written.contains(destDrawing)) written.insert(destDrawing, parse(ctx.part(destDrawing)));
        auto target = written.value(destDrawing);
        const int ordinal = ordinals[destDrawing]++;
        if (patch.spec.sourceSheet.isEmpty() || patch.spec.sourceObject < 0) continue;
        const QString sourceDrawing = sourceTarget(ctx.source(), patch.spec.sourceSheet, QStringLiteral("drawing"));
        if (!sources.contains(sourceDrawing)) sources.insert(sourceDrawing, parse(ctx.source().data(sourceDrawing)));
        const auto root = sources.value(sourceDrawing);
        if (!root || !target) {
            if (error) *error = QStringLiteral("Could not retain the source picture drawing.");
            return false;
        }
        const auto anchors = root->elements();
        if (patch.spec.sourceObject >= anchors.size()) {
            if (error) *error = QStringLiteral("The source picture anchor is missing.");
            return false;
        }
        const auto *oldAnchor = anchors.at(patch.spec.sourceObject);
        const auto *oldPic = oldAnchor->child(xdr, u"pic");
        Ooxml::XmlElement *newAnchor = nullptr;
        int current = 0;
        for (auto &child : target->children)
            if (child.element && child.element->child(xdr, u"pic") && current++ == ordinal) { newAnchor = child.element.get(); break; }
        if (!oldPic || !newAnchor) {
            if (error) *error = QStringLiteral("The written picture could not be matched to its source.");
            return false;
        }
        const auto *newPic = newAnchor->child(xdr, u"pic");
        const QString mediaId = newPic->child(xdr, u"blipFill")->child(a, u"blip")->attribute(r, u"embed");
        auto pic = oldPic->clone();
        mergePictureProperties(*pic, *newPic, patch.frame != patch.spec.sourceFrame);
        if (patch.spec.info.edited) applyObjectDrawingInfo(*pic, patch.spec.info);
        auto *blip = pic->child(xdr, u"blipFill")->child(a, u"blip");
        blip->removeAttribute(r, u"embed");
        ctx.rewrite(*pic, sourceDrawing, destDrawing);
        blip->setAttribute(r, QStringLiteral("embed"), mediaId);
        for (auto &child : newAnchor->children)
            if (child.element && child.element->is(xdr, u"pic")) { child.element = pic; break; }
        if (const auto *client = oldAnchor->child(xdr, u"clientData")) {
            auto copy = client->clone();
            copy->setAttribute({}, QStringLiteral("fLocksWithSheet"), patch.spec.locked ? QStringLiteral("1") : QStringLiteral("0"));
            copy->setAttribute({}, QStringLiteral("fPrintsWithSheet"), patch.spec.printable ? QStringLiteral("1") : QStringLiteral("0"));
            newAnchor->removeChildren(xdr, u"clientData"); newAnchor->appendElement(copy);
        }
    }
    for (auto it = written.cbegin(); it != written.cend(); ++it)
        if (it.value()) ctx.setPart(it.key(), Ooxml::serializeDocument(*it.value()));
    return true;
}
} // namespace QindaOffice::Calc::IO::Carry
