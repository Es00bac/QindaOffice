// SPDX-License-Identifier: GPL-3.0-or-later
#include "xlsx_selectors.h"
#include "xlsx_selector_xml.h"
#include "xlsx_drawing_anchor.h"
#include "xlsx_drawing_info.h"
#include "xlsx_drawing_ids.h"
#include "xlsx_post_images.h"
#include "xlsx_carry_context.h"
#include <QObject>
namespace QindaOffice::Calc::IO {
namespace {
using namespace SelectorXml;
Ooxml::XmlElementPtr makeAnchor(const SelectorView &view, bool timeline, const QRectF &frame, quint32 id)
{
    auto native = drawingAnchorShell(view, frame);
    auto object = std::make_shared<Ooxml::XmlElement>(XDR, QStringLiteral("graphicFrame"));
    attr(*object, QStringLiteral("macro"), QString());
    auto &nv = object->appendElement(XDR, QStringLiteral("nvGraphicFramePr"));
    auto &props = nv.appendElement(XDR, QStringLiteral("cNvPr"));
    attr(props, QStringLiteral("id"), id); attr(props, QStringLiteral("name"), view.name);
    applyDrawingInfo(props, view.info);
    auto &locks = nv.appendElement(XDR, QStringLiteral("cNvGraphicFramePr")).appendElement(A, QStringLiteral("graphicFrameLocks"));
    attr(locks, QStringLiteral("noChangeAspect"), view.lockAspect);
    auto &transform = object->appendElement(XDR, QStringLiteral("xfrm"));
    auto &offset = transform.appendElement(A, QStringLiteral("off")); attr(offset, QStringLiteral("x"), 0); attr(offset, QStringLiteral("y"), 0);
    auto &size = transform.appendElement(A, QStringLiteral("ext")); attr(size, QStringLiteral("cx"), qRound64(frame.width() * 9525)); attr(size, QStringLiteral("cy"), qRound64(frame.height() * 9525));
    auto &data = object->appendElement(A, QStringLiteral("graphic")).appendElement(A, QStringLiteral("graphicData"));
    attr(data, QStringLiteral("uri"), timeline ? TSLE : SLE);
    attr(data.appendElement(timeline ? TSLE : SLE, timeline ? QStringLiteral("timeslicer") : QStringLiteral("slicer")), QStringLiteral("name"), encodeXString(view.name));
    native->insertElementBefore(object, {u"clientData"});
    auto wrapper = std::make_shared<Ooxml::XmlElement>(MC, QStringLiteral("AlternateContent"));
    auto &choice = wrapper->appendElement(MC, QStringLiteral("Choice"));
    attr(choice, QStringLiteral("Requires"), QLatin1Char('{') + (timeline ? TSLE : SLE) + QLatin1Char('}'));
    choice.appendElement(native);
    // A standard DrawingML fallback keeps the object understandable in readers
    // without Office's extension. It is never imported as a second object.
    auto fallback = drawingAnchorShell(view, frame);
    auto shape = std::make_shared<Ooxml::XmlElement>(XDR, QStringLiteral("sp"));
    auto &fallbackNv = shape->appendElement(XDR, QStringLiteral("nvSpPr"));
    auto &fallbackProps = fallbackNv.appendElement(XDR, QStringLiteral("cNvPr"));
    attr(fallbackProps, QStringLiteral("id"), id); attr(fallbackProps, QStringLiteral("name"), view.name);
    fallbackNv.appendElement(XDR, QStringLiteral("cNvSpPr"));
    auto &sp = shape->appendElement(XDR, QStringLiteral("spPr"));
    auto &geometry = sp.appendElement(A, QStringLiteral("prstGeom")); attr(geometry, QStringLiteral("prst"), QStringLiteral("rect")); geometry.appendElement(A, QStringLiteral("avLst"));
    auto &text = shape->appendElement(XDR, QStringLiteral("txBody")); text.appendElement(A, QStringLiteral("bodyPr")); text.appendElement(A, QStringLiteral("lstStyle"));
    text.appendElement(A, QStringLiteral("p")).appendElement(A, QStringLiteral("r")).appendElement(A, QStringLiteral("t")).appendText(view.caption);
    fallback->insertElementBefore(shape, {u"clientData"});
    wrapper->appendElement(MC, QStringLiteral("Fallback")).appendElement(fallback);
    return wrapper;
}
void updateObject(Ooxml::XmlElement &xml, const SelectorView &view, quint32 id, const QRectF &frame)
{
    if (xml.is(XDR, u"graphicFrame")) if (auto *transform = xml.child(XDR, u"xfrm")) {
        if (view.rotation != 0) attr(*transform, QStringLiteral("rot"), qRound64(view.rotation * 60000));
        else transform->removeAttribute({}, u"rot");
        if (view.flipH) attr(*transform, QStringLiteral("flipH"), 1); else transform->removeAttribute({}, u"flipH");
        if (view.flipV) attr(*transform, QStringLiteral("flipV"), 1); else transform->removeAttribute({}, u"flipV");
        if (frame.size() != view.sourceFrame.size()) if (auto *size = transform->child(A, u"ext")) {
            attr(*size, QStringLiteral("cx"), qRound64(frame.width() * 9525));
            attr(*size, QStringLiteral("cy"), qRound64(frame.height() * 9525));
        }
    }
    if (xml.is(XDR, u"cNvPr")) {
        attr(xml, QStringLiteral("id"), id);
        if (view.info.edited) applyDrawingInfo(xml, view.info);
        if (view.hidden) attr(xml, QStringLiteral("hidden"), 1); else xml.removeAttribute({}, u"hidden");
    }
    if (xml.is(SLE, u"slicer") || xml.is(TSLE, u"timeslicer")) attr(xml, QStringLiteral("name"), encodeXString(view.name));
    if (xml.is(A, u"graphicFrameLocks")) attr(xml, QStringLiteral("noChangeAspect"), view.lockAspect);
    for (auto &child : xml.children) if (child.element) updateObject(*child.element, view, id, frame);
}
}
bool applySelectorDrawings(QHash<QString, QByteArray> *parts, const PatchManifest &manifest, DrawingIds &ids,
                           int *drawingCount, QString *error)
{
    if (manifest.selectorViews.isEmpty()) return true;
    auto source = manifest.source.carried.isEmpty() ? Ooxml::Package::fromEntries(Ooxml::PackageWriter{}.entries())
                                                   : Ooxml::Package::fromData(manifest.source.carried);
    if (!source) { if (error) *error = QObject::tr("The selector's original drawing assets cannot be read."); return false; }
    // The same relationship copier used by carried objects retains unknown
    // graphic-frame links and MC fallback assets when a view is moved/copied.
    for (const auto &patch : manifest.selectorViews) {
        const auto &view = patch.spec;
        const SelectorCache *cache = nullptr;
        for (const auto &candidate : manifest.selectorCaches) if (candidate.spec.id == view.cache) cache = &candidate.spec;
        if (!cache) continue;
        QString drawingPart;
        // Flush before another owner is created outside Context: its seeded
        // relationship inventory must never overwrite newer direct additions.
        if (!ensureDrawingPart(parts, patch.sheetPart, drawingCount, &drawingPart, error)) return false;
        Carry::Context context(parts, manifest, source);
        auto tree = Ooxml::parseXml(parts->value(drawingPart));
        if (!tree) { if (error) *error = QObject::tr("The worksheet drawing could not be read."); return false; }
        const quint32 id = ids.take(patch.sheetPart, parts->value(drawingPart), view.sourceSheet, view.sourceObject, view.zOrder);
        Ooxml::XmlElementPtr anchor;
        QString originalDrawing;
        if (!view.sourceSheet.isEmpty() && view.sourceObject >= 0) {
            for (const auto &rel : source->relationships(view.sourceSheet))
                if (rel.type.endsWith(u"/drawing")) originalDrawing = source->targetPart(view.sourceSheet, rel);
            const auto original = source->xml(originalDrawing);
            if (original && view.sourceObject < original->elements().size()) { anchor = original->elements().at(view.sourceObject)->clone(); inheritCompatibility(*original, *anchor); }
            if (!anchor || !findSelectorAnchor(*anchor)) {
                if (error) *error = QObject::tr("The original selector drawing is unavailable.");
                return false;
            }
            updateDrawingAnchor(*anchor, view, patch.frame);
            context.rewrite(*anchor, originalDrawing, drawingPart);
        } else anchor = makeAnchor(view, cache->kind == SelectorKind::Timeline, patch.frame, id);
        updateObject(*anchor, view, id, patch.frame);
        tree->appendElement(anchor); parts->insert(drawingPart, Ooxml::serializeDocument(*tree));
        if (!context.flush(error)) return false;
    }
    return true;
}
}
