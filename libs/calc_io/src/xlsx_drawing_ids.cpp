// SPDX-License-Identifier: GPL-3.0-or-later
#include "xlsx_drawing_ids.h"
#include <functional>
#include <algorithm>
#include <limits>
namespace QindaOffice::Calc::IO {
namespace {
void scan(const Ooxml::XmlElement &node, QSet<quint32> &ids)
{
    if (node.name == u"cNvPr") {
        bool ok = false; const auto id = node.attr(u"id").toUInt(&ok);
        if (ok && id) ids.insert(id);
    }
    for (const auto *child : node.elements()) scan(*child, ids);
}
}
DrawingIds::DrawingIds(const PatchManifest &manifest)
{
    const auto source = manifest.source.carried.isEmpty() ? nullptr : Ooxml::Package::fromData(manifest.source.carried);
    if (!source) return;
    const QString xdr = QStringLiteral("http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing");
    for (const auto &sheet : manifest.sheets) {
        auto &ids = m_sheets[sheet.sheetPart]; ids.source = sheet.source.part;
        for (const auto &rel : source->relationships(ids.source)) {
            if (!rel.type.endsWith(u"/drawing") || rel.external) continue;
            const auto tree = source->xml(source->targetPart(ids.source, rel));
            if (!tree) continue;
            scan(*tree, ids.reserved);
            const auto anchors = tree->elements();
            for (int i = 0; i < anchors.size(); ++i) {
                const auto *nv = anchors[i]->descendant(xdr, u"cNvPr");
                if (nv) ids.original.insert(i, nv->attr(u"id").toUInt());
                if (!sheet.source.modelledObjects.contains(i) || sheet.chartCarries.contains(i)) {
                    QSet<quint32> retained; scan(*anchors[i], retained);
                    for (const auto id : retained) ids.mapped.insert({ids.source, id}, id);
                }
            }
            m_original.insert(ids.source, ids.original);
        }
    }
    QSet<QString> owners;
    for (const auto &patch : manifest.images) owners.insert(patch.spec.sourceSheet);
    for (const auto &patch : manifest.shapes) owners.insert(patch.spec.sourceSheet);
    for (const auto &patch : manifest.charts) owners.insert(patch.spec.sourceSheet);
    for (const auto &sheet : manifest.sheets) if (sheet.chartSheet) owners.insert(sheet.chartSheetAnchor.sourceSheet);
    for (const auto &owner : owners) {
        if (owner.isEmpty() || m_original.contains(owner)) continue;
        for (const auto &rel : source->relationships(owner)) {
            if (!rel.type.endsWith(u"/drawing") || rel.external) continue;
            const auto tree = source->xml(source->targetPart(owner, rel)); if (!tree) continue;
            const auto anchors = tree->elements();
            for (int i = 0; i < anchors.size(); ++i)
                if (const auto *nv = anchors[i]->descendant(xdr, u"cNvPr")) m_original[owner].insert(i, nv->attr(u"id").toUInt());
        }
    }
}
quint32 DrawingIds::take(const QString &sheetPart, const QByteArray &written,
                        const QString &sourceSheet, qint32 sourceObject, qint64 zOrder)
{
    auto &ids = m_sheets[sheetPart];
    if (const auto tree = Ooxml::parseXml(written)) scan(*tree, ids.assigned);
    const auto old = m_original.value(sourceSheet).value(sourceObject);
    quint32 id = old;
    if (!id || ids.source != sourceSheet || ids.assigned.contains(id)) {
        while (ids.reserved.contains(ids.next) || ids.assigned.contains(ids.next)) ++ids.next;
        id = ids.next++;
    }
    ids.assigned.insert(id);
    if (zOrder >= 0 || sourceObject >= 0) ids.writtenOrder.insert(id, zOrder >= 0 ? zOrder : sourceObject);
    // The first model instance owns source connections; a later duplicate
    // must not steal endpoints from its original.
    if (old && !ids.mapped.contains({sourceSheet, old})) ids.mapped.insert({sourceSheet, old}, id);
    return id;
}
quint32 DrawingIds::connection(const QString &sheetPart, const QString &sourceSheet, quint32 sourceId) const
{ return m_sheets.value(sheetPart).mapped.value({sourceSheet, sourceId}); }
void DrawingIds::restoreOrder(QHash<QString, QByteArray> *parts, const PatchManifest &manifest) const
{
    const QString xdr = QStringLiteral("http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing");
    for (const auto &sheet : manifest.sheets) {
        const auto rels = Ooxml::parseXml(parts->value(Ooxml::relationshipsPartFor(sheet.sheetPart)));
        if (!rels) continue;
        const auto ids = m_sheets.value(sheet.sheetPart); QHash<quint32, qint64> order;
        for (auto i = ids.original.cbegin(); i != ids.original.cend(); ++i) order.insert(i.value(), i.key());
        for (auto i = sheet.chartCarries.cbegin(); i != sheet.chartCarries.cend(); ++i)
            if (i->anchor.zOrder >= 0 && ids.original.contains(i.key())) order.insert(ids.original.value(i.key()), i->anchor.zOrder);
        if (sheet.chartSheet && sheet.chartSheetAnchor.zOrder >= 0 && ids.original.contains(sheet.chartSheetAnchor.sourceObject))
            order.insert(ids.original.value(sheet.chartSheetAnchor.sourceObject), sheet.chartSheetAnchor.zOrder);
        for (auto i = ids.writtenOrder.cbegin(); i != ids.writtenOrder.cend(); ++i) order.insert(i.key(), i.value());
        for (const auto *rel : rels->elements()) {
            if (!rel->attr(u"Type").endsWith(u"/drawing")) continue;
            const auto part = Ooxml::Package::resolveTarget(sheet.sheetPart, rel->attr(u"Target"));
            auto tree = Ooxml::parseXml(parts->value(part)); if (!tree) continue;
            const auto position = [&](const Ooxml::XmlChild &child) {
                const auto *nv = child.element ? child.element->descendant(xdr, u"cNvPr") : nullptr;
                return nv ? order.value(nv->attr(u"id").toUInt(), std::numeric_limits<qint64>::max()) : std::numeric_limits<qint64>::max();
            };
            std::stable_sort(tree->children.begin(), tree->children.end(), [&](const auto &a, const auto &b) { return position(a) < position(b); });
            parts->insert(part, Ooxml::serializeDocument(*tree));
        }
    }
}
}
