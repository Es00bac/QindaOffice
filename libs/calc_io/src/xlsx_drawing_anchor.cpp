// SPDX-License-Identifier: GPL-3.0-or-later
#include "xlsx_drawing_anchor.h"
#include "drawing_geometry.h"
#include "sheet.h"
#include <cmath>
namespace QindaOffice::Calc::IO {
namespace {
const QString xdr = QStringLiteral("http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing");
const QString mc = QStringLiteral("http://schemas.openxmlformats.org/markup-compatibility/2006");
bool isAnchor(const Ooxml::XmlElement &e) { return e.ns == xdr && (e.name == u"oneCellAnchor" || e.name == u"twoCellAnchor" || e.name == u"absoluteAnchor"); }
bool flag(const Ooxml::XmlElement *e, const char16_t *name) { return !e || !e->hasAttribute({}, name) || (e->attr(name) != u"0" && e->attr(name) != u"false"); }
QString emu(qreal value) { return QString::number(qRound64(value * 9525)); }
}
bool readDrawingAnchor(const Ooxml::XmlElement &xml, const Sheet &sheet, DrawingAnchor *target, bool allowLine)
{
    if (!target || !isAnchor(xml)) return false;
    DrawingAnchor next = *target;
    bool valid = true;
    const auto attribute = [&](const Ooxml::XmlElement *element, const char16_t *name) {
        bool ok = false; const qreal value = element ? element->attr(name).toDouble(&ok) / 9525.0 : 0;
        if (!ok || !std::isfinite(value) || std::abs(value) > 1e10) valid = false;
        return value;
    };
    const auto marker = [&](const char16_t *name, int &row, int &col, qreal &x, qreal &y) {
        const auto *element = xml.child(xdr, name);
        const auto index = [&](const char16_t *key, int limit) {
            const auto *child = element ? element->child(xdr, key) : nullptr;
            bool ok = false; const int value = child ? child->text().toInt(&ok) : 0;
            if (!ok || value < 0 || value >= limit) valid = false;
            return value;
        };
        const auto offset = [&](const char16_t *key) {
            const auto *child = element ? element->child(xdr, key) : nullptr;
            bool ok = false; const qreal value = child ? child->text().toDouble(&ok) / 9525.0 : 0;
            if (!ok || !std::isfinite(value) || std::abs(value) > 1e10) valid = false;
            return value;
        };
        row = index(u"row", Sheet::kMaxRows); col = index(u"col", Sheet::kMaxCols);
        x = offset(u"colOff"); y = offset(u"rowOff");
    };
    next.endRow = next.endCol = -1;
    next.placement = DrawingAnchor::Placement::Move;
    if (xml.name != u"absoluteAnchor") marker(u"from", next.anchorRow, next.anchorCol, next.offsetX, next.offsetY);
    if (xml.name == u"twoCellAnchor") {
        marker(u"to", next.endRow, next.endCol, next.endOffsetX, next.endOffsetY);
        next.placement = DrawingAnchor::Placement::MoveAndSize;
        const auto frame = drawingFrame(next, sheet);
        next.widthPx = frame.width(); next.heightPx = frame.height();
        if (xml.attr(u"editAs") == u"oneCell") next.placement = DrawingAnchor::Placement::Move;
        else if (xml.attr(u"editAs") == u"absolute") {
            next.placement = DrawingAnchor::Placement::Free;
            next.absoluteX = frame.x(); next.absoluteY = frame.y();
        }
    } else {
        const auto *extent = xml.child(xdr, u"ext");
        next.widthPx = attribute(extent, u"cx"); next.heightPx = attribute(extent, u"cy");
        if (xml.name == u"absoluteAnchor") {
            next.placement = DrawingAnchor::Placement::Free;
            const auto *pos = xml.child(xdr, u"pos");
            next.absoluteX = attribute(pos, u"x"); next.absoluteY = attribute(pos, u"y");
        }
    }
    next.locked = flag(xml.child(xdr, u"clientData"), u"fLocksWithSheet");
    next.printable = flag(xml.child(xdr, u"clientData"), u"fPrintsWithSheet");
    next.sourceFrame = drawingFrame(next, sheet);
    DrawingAnchor normalized = next;
    // Hidden rows/columns may collapse a valid two-cell object to zero on
    // screen. Preserve those markers so unhiding the grid restores it.
    const bool collapsed = xml.name == u"twoCellAnchor" && next.placement != DrawingAnchor::Placement::Free
        && (next.sourceFrame.width() == 0 || next.sourceFrame.height() == 0);
    if (!valid || (!collapsed && !setDrawingFrame(normalized, sheet, next.sourceFrame, {}, allowLine))) return false;
    // Retain legal source marker spelling (including boundary offsets); absolute
    // anchors need normalized marker hints for cell hit-testing and cut/paste.
    if (next.placement == DrawingAnchor::Placement::Free) next = normalized;
    *target = next;
    return true;
}
Ooxml::XmlElementPtr drawingAnchorShell(const DrawingAnchor &anchor, const QRectF &frame)
{
    const bool free = anchor.placement == DrawingAnchor::Placement::Free;
    const bool two = anchor.placement == DrawingAnchor::Placement::MoveAndSize;
    auto xml = std::make_shared<Ooxml::XmlElement>(xdr, free ? QStringLiteral("absoluteAnchor") : two ? QStringLiteral("twoCellAnchor") : QStringLiteral("oneCellAnchor"));
    const auto marker = [&](const char16_t *name, int row, int col, qreal x, qreal y) {
        auto &m = xml->appendElement(xdr, QString::fromUtf16(name));
        m.appendElement(xdr, QStringLiteral("col")).appendText(QString::number(col));
        m.appendElement(xdr, QStringLiteral("colOff")).appendText(emu(x));
        m.appendElement(xdr, QStringLiteral("row")).appendText(QString::number(row));
        m.appendElement(xdr, QStringLiteral("rowOff")).appendText(emu(y));
    };
    if (free) xml->appendElement(xdr, QStringLiteral("pos")).setAttribute({}, QStringLiteral("x"), emu(frame.x())).setAttribute({}, QStringLiteral("y"), emu(frame.y()));
    else marker(u"from", anchor.anchorRow, anchor.anchorCol, anchor.offsetX, anchor.offsetY);
    if (two) marker(u"to", anchor.endRow, anchor.endCol, anchor.endOffsetX, anchor.endOffsetY);
    else xml->appendElement(xdr, QStringLiteral("ext")).setAttribute({}, QStringLiteral("cx"), emu(frame.width())).setAttribute({}, QStringLiteral("cy"), emu(frame.height()));
    xml->appendElement(xdr, QStringLiteral("clientData")).setAttribute({}, QStringLiteral("fLocksWithSheet"), anchor.locked ? QStringLiteral("1") : QStringLiteral("0"))
        .setAttribute({}, QStringLiteral("fPrintsWithSheet"), anchor.printable ? QStringLiteral("1") : QStringLiteral("0"));
    return xml;
}
void updateDrawingAnchorFlags(Ooxml::XmlElement &xml, const DrawingAnchor &anchor)
{
    if (isAnchor(xml)) {
        auto *client = xml.child(xdr, u"clientData");
        if (!client) client = &xml.appendElement(xdr, QStringLiteral("clientData"));
        if (flag(client, u"fLocksWithSheet") != anchor.locked)
            client->setAttribute({}, QStringLiteral("fLocksWithSheet"), anchor.locked ? QStringLiteral("1") : QStringLiteral("0"));
        if (flag(client, u"fPrintsWithSheet") != anchor.printable)
            client->setAttribute({}, QStringLiteral("fPrintsWithSheet"), anchor.printable ? QStringLiteral("1") : QStringLiteral("0"));
        return;
    }
    if (xml.ns == mc) for (auto &child : xml.children) if (child.element) updateDrawingAnchorFlags(*child.element, anchor);
}
void updateDrawingAnchor(Ooxml::XmlElement &xml, const DrawingAnchor &anchor, const QRectF &frame)
{
    if (isAnchor(xml)) {
        auto shell = drawingAnchorShell(anchor, frame);
        xml.name = shell->name;
        xml.removeAttribute({}, u"editAs");
        for (const auto name : {u"from", u"to", u"pos", u"ext"}) xml.removeChildren(xdr, name);
        const auto oldChildren = xml.children;
        xml.children.clear();
        for (const auto *child : shell->elements()) if (child->name != u"clientData") xml.appendElement(child->clone());
        xml.children.append(oldChildren);
        updateDrawingAnchorFlags(xml, anchor);
        return;
    }
    if (xml.ns == mc) for (auto &child : xml.children) if (child.element) updateDrawingAnchor(*child.element, anchor, frame);
}
}
