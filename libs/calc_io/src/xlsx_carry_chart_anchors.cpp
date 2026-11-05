// SPDX-License-Identifier: GPL-3.0-or-later
#include "xlsx_carry_phases.h"
#include "xlsx_chart_anchor.h"
#include "xlsx_carry_chart_assets.h"
#include "ooxml_namespaces.h"
namespace QindaOffice::Calc::IO::Carry {
bool carryChartFrameProperties(Context &ctx, QString *error)
{
    const QString xdr = QStringLiteral("http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing");
    const QString a = QString::fromUtf16(Ooxml::Ns::A), r = QString::fromUtf16(Ooxml::Ns::R);
    QHash<QString, Ooxml::XmlElementPtr> written, sources;
    QHash<QString, int> ordinals;
    for (const auto &patch : ctx.manifest().charts) {
        if (!patch.generate) continue;
        QString destDrawing;
        if (const auto rels = parse(ctx.part(relsPathFor(patch.sheetPart)))) for (const auto *rel : rels->elements())
            if (rel->attr(u"Type").endsWith(u"/drawing")) { destDrawing = Ooxml::Package::resolveTarget(patch.sheetPart, rel->attr(u"Target")); break; }
        if (!written.contains(destDrawing)) written.insert(destDrawing, parse(ctx.part(destDrawing)));
        const auto target = written.value(destDrawing);
        const int ordinal = ordinals[destDrawing]++;
        if (patch.spec.sourceSheet.isEmpty() || patch.spec.sourceObject < 0) continue;
        const QString sourceDrawing = sourceTarget(ctx.source(), patch.spec.sourceSheet, QStringLiteral("drawing"));
        if (!sources.contains(sourceDrawing)) sources.insert(sourceDrawing, parse(ctx.source().data(sourceDrawing)));
        const auto source = sources.value(sourceDrawing);
        if (!source || !target || patch.spec.sourceObject >= source->elements().size()) {
            if (error) *error = QStringLiteral("The copied chart's source drawing is unavailable.");
            return false;
        }
        const auto old = findChartAnchor(*source->elements()[patch.spec.sourceObject]);
        Ooxml::XmlElement *newAnchor = nullptr; int index = 0;
        for (auto &child : target->children) if (child.element && findChartAnchor(*child.element) && index++ == ordinal) { newAnchor = child.element.get(); break; }
        const auto next = newAnchor ? findChartAnchor(*newAnchor) : ChartAnchorView{};
        if (!old || !next) { if (error) *error = QStringLiteral("The copied chart's frame could not be matched."); return false; }
        auto frame = old.frame->clone();
        // The new part owns the chart. Everything else on the source frame
        // (hyperlinks, locks, extension relationships) retains its own graph.
        const auto locate = [&](const auto &self, Ooxml::XmlElement &node) -> Ooxml::XmlElement * {
            if (node.ns == old.chart->ns && node.name == old.chart->name && node.attribute(r, u"id") == old.chart->attribute(r, u"id")) return &node;
            for (auto &child : node.children) if (child.element) if (auto *found = self(self, *child.element)) return found;
            return nullptr;
        };
        auto *reference = locate(locate, *frame);
        if (!reference) { if (error) *error = QStringLiteral("The source chart reference is missing."); return false; }
        reference->removeAttribute(r, u"id"); reference->ns = next.chart->ns;
        if (auto *graphic = frame->child(a, u"graphic")) if (auto *data = graphic->child(a, u"graphicData")) data->setAttribute({}, QStringLiteral("uri"), next.chart->ns);
        if (!chartReferencesAvailable(ctx.source(), sourceDrawing, *frame, error)) return false;
        ctx.rewrite(*frame, sourceDrawing, destDrawing);
        reference->setAttribute(r, QStringLiteral("id"), next.chart->attribute(r, u"id"));
        auto *nv = frame->child(xdr, u"nvGraphicFramePr"); const auto *newNv = next.frame->child(xdr, u"nvGraphicFramePr");
        if (nv && newNv && nv->child(xdr, u"cNvPr") && newNv->child(xdr, u"cNvPr"))
            nv->child(xdr, u"cNvPr")->setAttribute({}, QStringLiteral("id"), newNv->child(xdr, u"cNvPr")->attr(u"id"));
        updateChartAnchorProperties(*frame, patch.spec);
        for (auto &child : newAnchor->children) if (child.element.get() == next.frame) { child.element = frame; break; }
    }
    for (auto it = written.cbegin(); it != written.cend(); ++it) if (it.value()) ctx.setPart(it.key(), Ooxml::serializeDocument(*it.value()));
    return true;
}
}
