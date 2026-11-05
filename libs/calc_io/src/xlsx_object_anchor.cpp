// SPDX-License-Identifier: GPL-3.0-or-later
#include "xlsx_object_anchor.h"
#include "xlsx_drawing_info.h"
#include "drawing_geometry.h"
#include "sheet.h"
#include "ooxml_namespaces.h"
#include "ooxml_units.h"
#include <cmath>
namespace QindaOffice::Calc::IO {
namespace {
const QString xdr = QStringLiteral("http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing");
const QString a = QString::fromUtf16(Ooxml::Ns::A);
qreal emu(const Ooxml::XmlElement *e, const char16_t *name) { return e ? e->attr(name).toDouble() / 9525.0 : 0; }
QString toEmu(qreal value) { return QString::number(qRound64(value * 9525)); }
bool flag(const Ooxml::XmlElement *e, const char16_t *name, bool fallback = false)
{ return e ? Ooxml::Units::parseOnOff(e->attr(name), fallback) : fallback; }
QString nvName(const Ooxml::XmlElement &object) { return object.name == u"pic" ? QStringLiteral("nvPicPr") : object.name == u"cxnSp" ? QStringLiteral("nvCxnSpPr") : QStringLiteral("nvSpPr"); }
QString controlName(const Ooxml::XmlElement &object) { return object.name == u"pic" ? QStringLiteral("cNvPicPr") : object.name == u"cxnSp" ? QStringLiteral("cNvCxnSpPr") : QStringLiteral("cNvSpPr"); }
QString locksName(const Ooxml::XmlElement &object) { return object.name == u"pic" ? QStringLiteral("picLocks") : object.name == u"cxnSp" ? QStringLiteral("cxnSpLocks") : QStringLiteral("spLocks"); }
}
bool readObjectAnchor(const Ooxml::XmlElement &anchor, const Ooxml::XmlElement &object, const Sheet &sheet, DrawingAnchor *out)
{
    if (!out || anchor.ns != xdr || (anchor.name != u"oneCellAnchor" && anchor.name != u"twoCellAnchor" && anchor.name != u"absoluteAnchor")) return false;
    DrawingAnchor image; bool valid = true;
    const auto marker = [&](const char16_t *name, int *row, int *col, qreal *x, qreal *y) {
        const auto *e = anchor.child(xdr, name);
        const auto number = [&](const char16_t *n) { const auto *c = e ? e->child(xdr, n) : nullptr; return c ? c->text().toDouble() : 0.0; };
        const auto index = [&](const char16_t *n, int limit) {
            const auto *c = e ? e->child(xdr, n) : nullptr; bool ok = false;
            const int value = c ? c->text().toInt(&ok) : 0;
            if (!ok || value < 0 || value >= limit) valid = false;
            return value;
        };
        *row = index(u"row", Sheet::kMaxRows); *col = index(u"col", Sheet::kMaxCols);
        *x = number(u"colOff") / 9525; *y = number(u"rowOff") / 9525;
    };
    if (anchor.name != u"absoluteAnchor") marker(u"from", &image.anchorRow, &image.anchorCol, &image.offsetX, &image.offsetY);
    const auto *extent = anchor.child(xdr, u"ext");
    image.widthPx = emu(extent, u"cx"); image.heightPx = emu(extent, u"cy");
    if (anchor.name == u"twoCellAnchor") {
        marker(u"to", &image.endRow, &image.endCol, &image.endOffsetX, &image.endOffsetY);
        image.placement = DrawingAnchor::Placement::MoveAndSize;
        const auto frame = drawingFrame(image, sheet); image.widthPx = frame.width(); image.heightPx = frame.height();
        if (anchor.attr(u"editAs") == u"oneCell") image.placement = DrawingAnchor::Placement::Move;
        if (anchor.attr(u"editAs") == u"absolute") { image.placement = DrawingAnchor::Placement::Free; image.absoluteX = frame.x(); image.absoluteY = frame.y(); }
    } else if (anchor.name == u"absoluteAnchor") {
        image.placement = DrawingAnchor::Placement::Free;
        image.absoluteX = emu(anchor.child(xdr, u"pos"), u"x"); image.absoluteY = emu(anchor.child(xdr, u"pos"), u"y");
    }
    const auto *shape = object.child(object.ns, u"spPr"); const auto *transform = shape ? shape->child(a, u"xfrm") : nullptr;
    image.rotation = transform ? transform->attr(u"rot").toDouble() / 60000 : 0;
    image.flipH = flag(transform, u"flipH"); image.flipV = flag(transform, u"flipV");
    const auto *nv = object.child(object.ns, nvName(object));
    const auto *control = nv ? nv->child(object.ns, controlName(object)) : nullptr;
    image.lockAspect = flag(control ? control->child(a, locksName(object)) : nullptr, u"noChangeAspect");
    image.hidden = flag(nv ? nv->child(object.ns, u"cNvPr") : nullptr, u"hidden");
    image.locked = flag(anchor.child(xdr, u"clientData"), u"fLocksWithSheet", true);
    image.printable = flag(anchor.child(xdr, u"clientData"), u"fPrintsWithSheet", true);
    image.info = readDrawingInfo(anchor);
    for (const qreal value : {image.offsetX, image.offsetY, image.endOffsetX, image.endOffsetY, image.absoluteX,
            image.absoluteY, image.widthPx, image.heightPx, image.rotation})
        if (!std::isfinite(value) || std::abs(value) > 1e10) valid = false;
    if (!valid) return false;
    image.sourceFrame = drawingFrame(image, sheet);
    if (image.placement == DrawingAnchor::Placement::Free) setDrawingFrame(image, sheet, image.sourceFrame, {}, true);
    *out = image; return true;
}

Ooxml::XmlElementPtr objectAnchor(const DrawingAnchor &spec, const QRectF &frame, Ooxml::XmlElementPtr object, quint32 nativeId)
{
    const bool two = spec.placement == DrawingAnchor::Placement::MoveAndSize;
    const bool free = spec.placement == DrawingAnchor::Placement::Free;
    auto anchor = std::make_shared<Ooxml::XmlElement>(xdr, free ? QStringLiteral("absoluteAnchor") : two ? QStringLiteral("twoCellAnchor") : QStringLiteral("oneCellAnchor"));
    const auto marker = [&](const QString &name, int row, int col, qreal x, qreal y) {
        auto &node = anchor->appendElement(xdr, name);
        node.appendElement(xdr, QStringLiteral("col")).appendText(QString::number(col));
        node.appendElement(xdr, QStringLiteral("colOff")).appendText(toEmu(x));
        node.appendElement(xdr, QStringLiteral("row")).appendText(QString::number(row));
        node.appendElement(xdr, QStringLiteral("rowOff")).appendText(toEmu(y));
    };
    if (free) anchor->appendElement(xdr, QStringLiteral("pos")).setAttribute({}, QStringLiteral("x"), toEmu(frame.x())).setAttribute({}, QStringLiteral("y"), toEmu(frame.y()));
    else marker(QStringLiteral("from"), spec.anchorRow, spec.anchorCol, spec.offsetX, spec.offsetY);
    if (two) marker(QStringLiteral("to"), spec.endRow, spec.endCol, spec.endOffsetX, spec.endOffsetY);
    else anchor->appendElement(xdr, QStringLiteral("ext")).setAttribute({}, QStringLiteral("cx"), toEmu(frame.width())).setAttribute({}, QStringLiteral("cy"), toEmu(frame.height()));
    auto *nv = object->child(object->ns, nvName(*object));
    if (nv) {
        if (auto *props = nv->child(object->ns, u"cNvPr")) {
            props->setAttribute({}, QStringLiteral("id"), QString::number(nativeId));
            props->removeAttribute({}, u"hidden"); if (spec.hidden) props->setAttribute({}, QStringLiteral("hidden"), QStringLiteral("1"));
        }
        if (auto *control = nv->child(object->ns, controlName(*object))) {
            auto *locks = control->child(a, locksName(*object));
            if (!locks) locks = &control->insertElementBefore(std::make_shared<Ooxml::XmlElement>(a, locksName(*object)), {u"stCxn", u"endCxn", u"extLst"});
            locks->setAttribute({}, QStringLiteral("noChangeAspect"), spec.lockAspect ? QStringLiteral("1") : QStringLiteral("0"));
        }
    }
    if (spec.info.edited || spec.sourceObject < 0) applyObjectDrawingInfo(*object, spec.info);
    if (auto *shape = object->child(object->ns, u"spPr")) {
        auto *transform = shape->child(a, u"xfrm"); const bool absent = !transform;
        if (!transform) transform = &shape->insertElementBefore(std::make_shared<Ooxml::XmlElement>(a, QStringLiteral("xfrm")), {u"prstGeom", u"custGeom", u"noFill", u"solidFill", u"gradFill", u"blipFill", u"pattFill", u"grpFill", u"ln", u"effectLst", u"effectDag", u"scene3d", u"sp3d", u"extLst"});
        transform->setAttribute({}, QStringLiteral("rot"), QString::number(qRound64(spec.rotation * 60000)));
        transform->setAttribute({}, QStringLiteral("flipH"), spec.flipH ? QStringLiteral("1") : QStringLiteral("0"));
        transform->setAttribute({}, QStringLiteral("flipV"), spec.flipV ? QStringLiteral("1") : QStringLiteral("0"));
        if (absent || frame != spec.sourceFrame || spec.sourceObject < 0) {
            transform->removeChildren(a, u"off"); transform->removeChildren(a, u"ext");
            auto off = std::make_shared<Ooxml::XmlElement>(a, QStringLiteral("off"));
            off->setAttribute({}, QStringLiteral("x"), toEmu(frame.x())); off->setAttribute({}, QStringLiteral("y"), toEmu(frame.y()));
            auto extent = std::make_shared<Ooxml::XmlElement>(a, QStringLiteral("ext"));
            extent->setAttribute({}, QStringLiteral("cx"), toEmu(frame.width())); extent->setAttribute({}, QStringLiteral("cy"), toEmu(frame.height()));
            transform->insertElementBefore(off, {u"chOff", u"chExt"}); transform->insertElementBefore(extent, {u"chOff", u"chExt"});
        }
    }
    anchor->appendElement(object);
    anchor->appendElement(xdr, QStringLiteral("clientData"))
        .setAttribute({}, QStringLiteral("fLocksWithSheet"), spec.locked ? QStringLiteral("1") : QStringLiteral("0"))
        .setAttribute({}, QStringLiteral("fPrintsWithSheet"), spec.printable ? QStringLiteral("1") : QStringLiteral("0"));
    return anchor;
}
}
