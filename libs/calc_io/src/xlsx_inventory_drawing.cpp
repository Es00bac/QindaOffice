// SPDX-License-Identifier: GPL-3.0-or-later
#include "xlsx_inventory_internal.h"
#include "xlsx_drawing_info.h"
#include "drawing_doc.h"
#include "ooxml_namespaces.h"
#include <QCoreApplication>
#include <QSet>
#include <algorithm>

namespace QindaOffice::Calc::IO {
namespace {
using Ooxml::XmlElement;
using Kind = InventoryObject::Kind;
const QString xdr = QStringLiteral("http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing");
const QString mc = QStringLiteral("http://schemas.openxmlformats.org/markup-compatibility/2006");
const QString vml = QStringLiteral("urn:schemas-microsoft-com:vml");
const QString excel = QStringLiteral("urn:schemas-microsoft-com:office:excel");
QString tr(const char *text) { return QCoreApplication::translate("CalcInventory", text); }
const XmlElement *child(const XmlElement &node, QStringView name)
{
    for (const auto *c : node.elements()) if (c->name == name) return c;
    return nullptr;
}
const XmlElement *descendant(const XmlElement &node, QStringView name)
{
    if (node.name == name) return &node;
    for (const auto *c : node.elements()) if (const auto *found = descendant(*c, name)) return found;
    return nullptr;
}
QString shapeId(QString id)
{
    if (id.startsWith(QLatin1String("_x0000_s"))) id.remove(0, 8);
    bool ok = false;
    const auto number = id.toUInt(&ok);
    return ok ? QString::number(number) : id;
}
QString pathKey(const QString &part, const QList<int> &path)
{
    QStringList numbers;
    for (const auto n : path) numbers.append(QString::number(n));
    return part + QLatin1Char('#') + numbers.join(QLatin1Char('/'));
}
void metadata(const DrawingInfo &info, InventoryObject *object)
{
    object->name = info.name;
    object->title = info.title;
    object->description = info.description;
    object->decorative = info.decorative;
    object->metadataKnown = info.initialized;
}
std::optional<CellAddr> anchor(const XmlElement &node, const SheetSource &source, bool *positioned)
{
    const auto *from = child(node, u"from");
    if (!from) { *positioned = false; return CellAddr{}; }
    const auto *row = child(*from, u"row"), *col = child(*from, u"col");
    if (!row || !col) { *positioned = false; return CellAddr{}; }
    bool rowOk = false, colOk = false;
    CellRange range{{row->text().toInt(&rowOk), col->text().toInt(&colOk)}, {}};
    if (!rowOk || !colOk || !range.topLeft.isValid()) { *positioned = false; return CellAddr{}; }
    range.bottomRight = range.topLeft;
    if (const auto *to = child(node, u"to")) {
        const auto *lastRow = child(*to, u"row"), *lastCol = child(*to, u"col");
        if (lastRow && lastCol) range.bottomRight = {lastRow->text().toInt(), lastCol->text().toInt()};
    }
    *positioned = true;
    const auto moved = mapSourceRange(source.steps, range);
    return moved ? std::optional<CellAddr>(moved->topLeft) : std::nullopt;
}
QString controlId(const XmlElement &node)
{
    if (const auto *compat = descendant(node, u"compatExt")) return shapeId(compat->attr(u"spid"));
    if (const auto *nv = node.descendant(xdr, u"cNvPr")) return shapeId(nv->attr(u"id"));
    return {};
}
struct Control { Kind kind = Kind::FormControl; QString name; CellAddr cell; bool deleted = false; };
struct Walker {
    const Workbook &book;
    qint32 sheet;
    const Ooxml::Package &package;
    SheetInventory &out;
    QHash<QString, Control> controls;
    QSet<QString> seenControls;
    QHash<int, int> chartAnchors; // source top-level anchor → native inventory index
    QHash<int, int> imageAnchors;
    QHash<int, int> shapeAnchors;
    QSet<int> seenImages;
    QHash<QString, int> absoluteCharts; // a chart sheet's part → native inventory index
    QSet<QString> drawingIds, vmlIds;
    bool incomplete = false;
    Walker(const Workbook &b, qint32 s, const Ooxml::Package &p, SheetInventory &o) : book(b), sheet(s), package(p), out(o) {}

    void sheetElements(const XmlElement &node)
    {
        if (node.is(mc, u"AlternateContent")) {
            const auto *choice = child(node, u"Choice");
            if (!choice) choice = child(node, u"Fallback");
            if (choice) sheetElements(*choice); else incomplete = true;
            return;
        }
        if (node.is(Ooxml::Ns::S, u"drawing")) drawingIds.insert(node.attribute(Ooxml::Ns::R, u"id"));
        if (node.is(Ooxml::Ns::S, u"legacyDrawing")) vmlIds.insert(node.attribute(Ooxml::Ns::R, u"id"));
        if (node.is(Ooxml::Ns::S, u"control") || node.is(Ooxml::Ns::S, u"oleObject")) {
            const QString id = shapeId(node.attr(u"shapeId"));
            if (id.isEmpty()) { incomplete = true; return; }
            Control control;
            control.name = node.attr(u"name");
            if (node.name == QLatin1String("oleObject")) control.kind = Kind::Ole;
            else if (const auto rel = package.relationship(book.sheetAt(sheet).source().part, node.attribute(Ooxml::Ns::R, u"id"));
                     rel && (rel->type.endsWith(QLatin1String("/control")) || rel->type.contains(QLatin1String("/activeX")))) control.kind = Kind::ActiveX;
            if (const auto *where = descendant(node, u"anchor")) {
                bool positioned = false;
                if (const auto at = anchor(*where, book.sheetAt(sheet).source(), &positioned)) control.cell = *at;
                else control.deleted = true;
            }
            controls.insert(id, control);
            return;
        }
        for (const auto *c : node.elements()) sheetElements(*c);
    }
    void discardControls(const XmlElement &node, int depth = 0)
    {
        if (depth > 128) { incomplete = true; return; }
        const auto id = controlId(node);
        if (controls.contains(id)) seenControls.insert(id);
        for (const auto *c : node.elements()) discardControls(*c, depth + 1);
    }
    void drawing(const XmlElement &node, const QString &part, const QList<int> &path, int topIndex,
                 CellAddr at = {}, const QString &parent = {}, int depth = 0)
    {
        if (depth > 128) { incomplete = true; return; }
        if (node.is(mc, u"AlternateContent")) {
            // One logical representation, never both a Choice and its fallback.
            int selected = -1;
            for (int i = 0; i < node.children.size(); ++i)
                if (node.children.at(i).element && node.children.at(i).element->is(mc, u"Choice")) { selected = i; break; }
            if (selected < 0) for (int i = 0; i < node.children.size(); ++i)
                if (node.children.at(i).element && node.children.at(i).element->is(mc, u"Fallback")) { selected = i; break; }
            if (selected < 0) { incomplete = true; return; }
            drawing(*node.children.at(selected).element, part, path + QList<int>{selected}, topIndex, at, parent, depth + 1);
            return;
        }
        if (node.ns == xdr && (node.name == QLatin1String("twoCellAnchor") || node.name == QLatin1String("oneCellAnchor"))) {
            bool positioned = false;
            const auto moved = anchor(node, book.sheetAt(sheet).source(), &positioned);
            if (!moved) { discardControls(node); return; } // carry drops this anchor too
            at = *moved;
        }
        if (node.ns == xdr && node.name.endsWith(QLatin1String("Anchor"))) {
            const auto items = node.elements();
            const bool recognized = std::any_of(items.cbegin(), items.cend(), [](const auto *c) {
                return c->is(mc, u"AlternateContent") || (c->ns == xdr && (c->name == QLatin1String("pic")
                    || c->name == QLatin1String("sp") || c->name == QLatin1String("grpSp") || c->name == QLatin1String("graphicFrame")
                    || c->name == QLatin1String("cxnSp") || c->name == QLatin1String("contentPart")));
            });
            if (!recognized) incomplete = true;
        }
        const bool object = node.ns == xdr && (node.name == QLatin1String("pic") || node.name == QLatin1String("sp")
            || node.name == QLatin1String("grpSp") || node.name == QLatin1String("graphicFrame")
            || node.name == QLatin1String("cxnSp") || node.name == QLatin1String("contentPart"));
        QString group = parent;
        if (object) {
            InventoryObject item;
            item.kind = node.name == QLatin1String("pic") ? Kind::Image : node.name == QLatin1String("grpSp") ? Kind::Group : Kind::Shape;
            item.cell = at;
            item.sourcePart = part;
            item.sourcePath = path;
            item.sourceObject = topIndex;
            item.key = pathKey(part, path);
            item.parentKey = parent;
            metadata(readDrawingInfo(node), &item);
            const QString control = controlId(node);
            if (controls.contains(control)) {
                if (seenControls.contains(control)) return;
                const auto record = controls.value(control);
                item.kind = record.kind;
                if (item.name.isEmpty()) item.name = record.name;
                seenControls.insert(control);
            }
            const auto *chart = node.name == QLatin1String("graphicFrame") ? descendant(node, u"chart") : nullptr;
            QString chartPart;
            if (chart) {
                item.kind = Kind::Chart;
                if (const auto rel = package.relationship(part, chart->attribute(Ooxml::Ns::R, u"id"))) chartPart = package.targetPart(part, *rel);
            }
            int native = item.kind == Kind::Chart ? chartAnchors.value(topIndex, absoluteCharts.value(chartPart, -1)) : -1;
            if (item.kind == Kind::Shape && parent.isEmpty()) native = shapeAnchors.value(topIndex, -1);
            if (item.kind == Kind::Image && parent.isEmpty() && book.sheetAt(sheet).source().modelledObjects.contains(topIndex)) {
                native = imageAnchors.value(topIndex, -1);
                if (native < 0) { // older recovery payloads had no picture source identity
                    const auto *blip = node.descendant(Ooxml::Ns::A, u"blip");
                    const auto rel = blip ? package.relationship(part, blip->attribute(Ooxml::Ns::R, u"embed")) : std::nullopt;
                    const auto bytes = rel && !rel->external ? package.data(package.targetPart(part, *rel)) : QByteArray();
                    QList<int> candidates;
                    for (int i = 0; i < out.drawingObjects.size(); ++i) {
                        const auto &candidate = out.drawingObjects.at(i);
                        if (candidate.kind != Kind::Image || candidate.modelIndex < 0 || candidate.metadataKnown || seenImages.contains(i) || candidate.cell != at) continue;
                        const auto &image = book.images.at(candidate.modelIndex);
                        if (image.bytes && !bytes.isEmpty() && *image.bytes == bytes) candidates.append(i);
                    }
                    if (candidates.size() == 1) native = candidates.first();
                }
                if (native >= 0) seenImages.insert(native);
            }
            if (native >= 0) {
                // Metadata belongs to the carried anchor; geometry belongs to
                // the live chart. A move/deletion must never count it twice.
                auto &model = out.drawingObjects[native];
                model.sourcePart = item.sourcePart;
                model.sourcePath = item.sourcePath;
                model.sourceObject = topIndex;
                if (!model.metadataKnown) {
                    model.title = item.title;
                    model.description = item.description;
                    model.decorative = item.decorative;
                    model.name = item.name;
                    model.metadataKnown = item.metadataKnown;
                }
                return;
            }
            if (book.sheetAt(sheet).source().modelledObjects.contains(topIndex) && parent.isEmpty()) return;
            out.drawingObjects.append(item);
            if (item.kind != Kind::Group) return;
            group = item.key;
        }
        for (int i = 0; i < node.children.size(); ++i) if (node.children.at(i).element)
            drawing(*node.children.at(i).element, part, path + QList<int>{i}, topIndex, at, group, depth + 1);
    }
    void legacy(const XmlElement &node, const QString &part, QList<int> path = {}, int depth = 0, const QString &parent = {})
    {
        if (depth > 128) { incomplete = true; return; }
        QString group = parent;
        const bool isGroup = node.is(vml, u"group");
        const bool isShape = node.ns == vml && (node.name == QLatin1String("shape") || node.name == QLatin1String("rect")
            || node.name == QLatin1String("roundrect") || node.name == QLatin1String("oval") || node.name == QLatin1String("line")
            || node.name == QLatin1String("polyline") || node.name == QLatin1String("curve") || node.name == QLatin1String("arc")
            || node.name == QLatin1String("image"));
        if (isShape || isGroup) {
            const auto *data = node.child(excel, u"ClientData");
            if (data && data->attr(u"ObjectType") == QLatin1String("Note")) return;
            const QString id = shapeId(node.attr(u"id"));
            if (seenControls.contains(id)) return;
            InventoryObject item;
            item.key = pathKey(part, path);
            item.sourcePart = part;
            item.sourcePath = path;
            item.parentKey = parent;
            item.name = node.attr(u"title");
            item.title = node.attr(u"title");
            item.description = node.attr(u"alt");
            item.kind = isGroup ? Kind::Group : node.child(vml, u"imagedata") || node.name == QLatin1String("image") ? Kind::Image : Kind::Shape;
            if (controls.contains(id)) {
                const auto record = controls.value(id);
                item.kind = record.kind;
                item.cell = record.cell;
                if (item.name.isEmpty()) item.name = record.name;
                seenControls.insert(id);
            } else if (data && !data->attr(u"ObjectType").isEmpty() && data->attr(u"ObjectType") != QLatin1String("Pict")) {
                item.kind = Kind::FormControl;
                seenControls.insert(id);
            }
            if (data) {
                if (const auto *where = data->child(excel, u"Anchor")) {
                    const auto values = where->text().split(QLatin1Char(','));
                    if (values.size() == 8) {
                        const CellRange range{{values.at(2).trimmed().toInt(), values.at(0).trimmed().toInt()},
                                               {values.at(6).trimmed().toInt(), values.at(4).trimmed().toInt()}};
                        const auto moved = mapSourceRange(book.sheetAt(sheet).source().steps, range);
                        if (!moved) return;
                        item.cell = moved->topLeft;
                    }
                }
            }
            out.drawingObjects.append(item);
            if (!isGroup) return;
            group = item.key;
        }
        for (int i = 0; i < node.children.size(); ++i) if (node.children.at(i).element)
            legacy(*node.children.at(i).element, part, path + QList<int>{i}, depth + 1, group);
    }
};
}
void inventoryDrawings(const Workbook &book, qint32 sheet, const Ooxml::Package *package, SheetInventory *out)
{
    const auto &source = book.sheetAt(sheet).source();
    QHash<int, int> nativeCharts;
    QHash<int, int> nativeImages;
    QHash<int, int> nativeShapes;
    QHash<QString, int> absoluteCharts;
    for (int i = 0; i < book.charts.size(); ++i) {
        const auto &chart = book.charts.at(i);
        if (chart.sheet != sheet) continue;
        InventoryObject item;
        item.kind = Kind::Chart;
        item.key = QStringLiteral("chart:%1").arg(i);
        metadata(chart.info, &item);
        if (item.name.isEmpty()) item.name = chart.title;
        item.cell = {chart.anchorRow, chart.anchorCol};
        item.modelIndex = i;
        if (chart.part && chart.part->sourceSheet == source.part) {
            if (chart.part->sourceObject >= 0) nativeCharts.insert(chart.part->sourceObject, out->drawingObjects.size());
            else absoluteCharts.insert(chart.part->sourcePart, out->drawingObjects.size());
        }
        out->drawingObjects.append(item);
    }
    for (int i = 0; i < book.images.size(); ++i) {
        const auto &image = book.images.at(i);
        if (image.sheet != sheet || !image.isValid()) continue;
        InventoryObject item;
        item.kind = Kind::Image;
        item.key = QStringLiteral("image:%1").arg(i);
        item.cell = {image.anchorRow, image.anchorCol};
        item.modelIndex = i;
        metadata(image.info, &item);
        if (image.sourceSheet == source.part && image.sourceObject >= 0) nativeImages.insert(image.sourceObject, out->drawingObjects.size());
        out->drawingObjects.append(item);
    }
    for (int i = 0; i < book.shapes.size(); ++i) {
        const auto &shape = book.shapes.at(i);
        if (shape.sheet != sheet || !shape.isValid()) continue;
        InventoryObject item;
        item.kind = Kind::Shape;
        item.key = QStringLiteral("shape:") + shape.id.toString(QUuid::WithoutBraces);
        item.cell = {shape.anchorRow, shape.anchorCol};
        item.modelIndex = i;
        metadata(shape.info.initialized ? shape.info : readDrawingInfo(*shape.part->tree), &item);
        if (shape.sourceSheet == source.part && shape.sourceObject >= 0) nativeShapes.insert(shape.sourceObject, out->drawingObjects.size());
        out->drawingObjects.append(item);
    }
    for (int i = 0; i < book.selectorViews.size(); ++i) {
        const auto &view = book.selectorViews.at(i); if (view.sheet != sheet) continue;
        InventoryObject item; item.kind = Kind::Selector;
        item.key = QStringLiteral("selector:") + view.id.toString(QUuid::WithoutBraces);
        item.cell = {view.anchorRow, view.anchorCol}; item.modelIndex = i; metadata(view.info, &item);
        if (item.name.isEmpty()) item.name = view.name;
        if (view.sourceSheet == source.part && view.sourceObject >= 0) nativeShapes.insert(view.sourceObject, out->drawingObjects.size());
        out->drawingObjects.append(item);
    }
    bool incomplete = false;
    if (!source.part.isEmpty()) {
        const auto root = package ? package->xml(source.part) : nullptr;
        if (!root) incomplete = true;
        else {
            Walker walk{book, sheet, *package, *out};
            walk.chartAnchors = nativeCharts;
            walk.imageAnchors = nativeImages;
            walk.shapeAnchors = nativeShapes;
            walk.absoluteCharts = absoluteCharts;
            walk.sheetElements(*root);
            // DrawingML metadata takes precedence over a VML fallback.
            auto drawings = walk.drawingIds.values(), legacyDrawings = walk.vmlIds.values();
            std::sort(drawings.begin(), drawings.end());
            std::sort(legacyDrawings.begin(), legacyDrawings.end());
            const auto wanted = drawings + legacyDrawings;
            for (const auto &id : wanted) {
                const auto rel = package->relationship(source.part, id);
                if (!rel || rel->external) { incomplete = true; continue; }
                const bool legacy = walk.vmlIds.contains(id);
                if (!rel->type.endsWith(legacy ? QLatin1String("/vmlDrawing") : QLatin1String("/drawing"))) { incomplete = true; continue; }
                const QString part = package->targetPart(source.part, *rel);
                const auto data = package->xml(part);
                if (!data) { incomplete = true; continue; }
                if (legacy) walk.legacy(*data, part);
                else if (data->is(xdr, u"wsDr")) {
                    int top = 0;
                    for (int i = 0; i < data->children.size(); ++i) if (data->children.at(i).element)
                        walk.drawing(*data->children.at(i).element, part, {i}, top++);
                } else incomplete = true;
            }
            auto controlKeys = walk.controls.keys();
            std::sort(controlKeys.begin(), controlKeys.end());
            for (const auto &key : controlKeys) if (!walk.seenControls.contains(key) && !walk.controls.value(key).deleted) {
                const auto record = walk.controls.value(key);
                InventoryObject item;
                item.kind = record.kind;
                item.key = source.part + QStringLiteral("#control:") + key;
                item.name = record.name;
                item.cell = record.cell;
                out->drawingObjects.append(item);
            }
            incomplete = incomplete || walk.incomplete;
        }
    }
    for (const auto &item : out->drawingObjects) {
        if (item.parentKey.isEmpty()) ++out->objects.value;
        if (item.kind == Kind::Chart) ++out->charts.value;
        if (item.kind == Kind::Image) ++out->images.value;
        if (item.kind == Kind::FormControl) ++out->formControls.value;
    }
    if (incomplete) {
        out->objects.complete = out->charts.complete = out->images.complete = out->formControls.complete = false;
        out->warnings.append(tr("Some retained drawing or control metadata could not be inspected."));
    }
}
} // namespace QindaOffice::Calc::IO
