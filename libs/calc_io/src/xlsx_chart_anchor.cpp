// SPDX-License-Identifier: GPL-3.0-or-later
#include "xlsx_chart_anchor.h"
#include "xlsx_drawing_anchor.h"
#include "xlsx_drawing_info.h"
#include "chart_ex.h"
#include "ooxml_namespaces.h"
namespace QindaOffice::Calc::IO {
namespace {
const QString xdr = QStringLiteral("http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing");
const QString mc = QStringLiteral("http://schemas.openxmlformats.org/markup-compatibility/2006");
const QString a = QString::fromUtf16(Ooxml::Ns::A), r = QString::fromUtf16(Ooxml::Ns::R), c = QString::fromUtf16(Ooxml::Ns::C);
bool wrapper(const Ooxml::XmlElement &e) { return e.ns == mc && (e.name == u"AlternateContent" || e.name == u"Choice" || e.name == u"Fallback"); }
const Ooxml::XmlElement *reference(const Ooxml::XmlElement &e, bool native, int depth = 0)
{
    if (depth > 32) return nullptr;
    if (e.is(native ? Chart::Ex::ns() : c, u"chart") && !e.attribute(r, u"id").isEmpty()) return &e;
    if (!wrapper(e) && !e.is(a, u"graphicData")) return nullptr;
    for (const auto *child : e.elements()) if (auto *found = reference(*child, native, depth + 1)) return found;
    return nullptr;
}
ChartAnchorView find(const Ooxml::XmlElement &e, bool native, const Ooxml::XmlElement *anchor = nullptr, int depth = 0)
{
    if (depth > 32) return {};
    if (e.ns == xdr && (e.name == u"oneCellAnchor" || e.name == u"twoCellAnchor" || e.name == u"absoluteAnchor")) anchor = &e;
    else if (e.is(xdr, u"graphicFrame")) {
        const auto *graphic = e.child(a, u"graphic");
        const auto *data = graphic ? graphic->child(a, u"graphicData") : nullptr;
        if (data) if (const auto *chart = reference(*data, native)) return {anchor, &e, chart};
        return {};
    } else if (!wrapper(e)) return {};
    for (const auto *child : e.elements()) if (auto found = find(*child, native, anchor, depth + 1)) return found;
    return {};
}
bool flag(const Ooxml::XmlElement *e, const char16_t *name) { const auto value = e ? e->attr(name) : QString(); return value == u"1" || value == u"true" || value == u"on"; }
}
ChartAnchorView findChartAnchor(const Ooxml::XmlElement &element)
{
    if (const auto native = find(element, true)) return native;
    return find(element, false);
}
void updateChartAnchorProperties(Ooxml::XmlElement &element, const DrawingAnchor &anchor)
{
    if (element.is(xdr, u"graphicFrame") || element.is(xdr, u"pic")) {
        const bool picture = element.name == u"pic";
        auto *nv = element.child(xdr, picture ? u"nvPicPr" : u"nvGraphicFramePr");
        if (!nv) return;
        if (auto *props = nv->child(xdr, u"cNvPr")) {
            if (anchor.info.edited) applyDrawingInfo(*props, anchor.info);
            if (flag(props, u"hidden") != anchor.hidden) {
                props->removeAttribute({}, u"hidden");
                if (anchor.hidden) props->setAttribute({}, QStringLiteral("hidden"), QStringLiteral("1"));
            }
        }
        if (auto *props = nv->child(xdr, picture ? u"cNvPicPr" : u"cNvGraphicFramePr")) {
            const QString name = picture ? QStringLiteral("picLocks") : QStringLiteral("graphicFrameLocks");
            auto *locks = props->child(a, name);
            if (flag(locks, u"noChangeAspect") != anchor.lockAspect) {
                if (!locks) locks = &props->insertElementBefore(std::make_shared<Ooxml::XmlElement>(a, name), {u"extLst"});
                locks->setAttribute({}, QStringLiteral("noChangeAspect"), anchor.lockAspect ? QStringLiteral("1") : QStringLiteral("0"));
            }
        }
        return;
    }
    if (wrapper(element) || (element.ns == xdr && (element.name == u"oneCellAnchor" || element.name == u"twoCellAnchor" || element.name == u"absoluteAnchor")))
        for (auto &child : element.children) if (child.element) updateChartAnchorProperties(*child.element, anchor);
}
QString readChartAnchor(const Ooxml::XmlElement &element, const Sheet &sheet, ChartSpec *chart)
{
    const auto view = findChartAnchor(element);
    if (!view || !readDrawingAnchor(*view.anchor, sheet, chart)) return {};
    chart->info = readDrawingInfo(*view.frame);
    const auto *nv = view.frame->child(xdr, u"nvGraphicFramePr");
    chart->hidden = flag(nv ? nv->child(xdr, u"cNvPr") : nullptr, u"hidden");
    const auto *locks = nv ? nv->child(xdr, u"cNvGraphicFramePr") : nullptr;
    chart->lockAspect = flag(locks ? locks->child(a, u"graphicFrameLocks") : nullptr, u"noChangeAspect");
    return view.chart->attribute(r, u"id");
}
}
