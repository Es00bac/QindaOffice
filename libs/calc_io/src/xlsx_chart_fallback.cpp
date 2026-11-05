// SPDX-License-Identifier: GPL-3.0-or-later
#include "xlsx_chart_fallback.h"
#include "xlsx_chart_anchor.h"
#include "xlsx_drawing_anchor.h"
#include "drawing_geometry.h"
#include "sheet.h"
#include "xlsx_xml.h"
#include "chart_ex.h"
#include "chart_snapshot.h"
#include "number_format.h"
#include "ooxml_copier.h"
#include "ooxml_namespaces.h"
#include <QCryptographicHash>
#include <QGuiApplication>
#include <QSet>
#include <QXmlStreamReader>
#include <cmath>
#include <algorithm>
namespace QindaOffice::Calc::IO {
namespace {
using Ooxml::XmlElement;
using Ooxml::XmlElementPtr;
const QString xdr = QStringLiteral("http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing");
const QString a = QString::fromUtf16(Ooxml::Ns::A), r = QString::fromUtf16(Ooxml::Ns::R), mc = QString::fromUtf16(Ooxml::Ns::MC);
const QString imageType = r + QStringLiteral("/image");
const QString imagePrefix = QStringLiteral("xl/media/qindaChartFallback_");
XmlElementPtr element(const QString &ns, const QString &name) { return std::make_shared<XmlElement>(ns, name); }
QSet<QString> references(const XmlElement &node)
{
    QSet<QString> ids;
    for (const auto &attr : node.attributes) if (Ooxml::isRelationshipIdAttribute(node, attr) && !attr.value.isEmpty()) ids.insert(attr.value);
    for (const auto *child : node.elements()) ids.unite(references(*child));
    return ids;
}
QString targetOf(const QHash<QString, QByteArray> &parts, const QString &owner, const QString &id)
{
    const auto rels = Ooxml::parseXml(parts.value(Ooxml::relationshipsPartFor(owner)));
    if (rels) for (const auto *rel : rels->elements())
        if (rel->attr(u"Id") == id && rel->attr(u"TargetMode") != u"External") return Ooxml::Package::resolveTarget(owner, rel->attr(u"Target"));
    return {};
}
QString imageRelationship(QHash<QString, QByteArray> &parts, const QString &owner, const QString &image)
{
    const auto path = Ooxml::relationshipsPartFor(owner);
    auto xml = parts.value(path);
    if (const auto tree = Ooxml::parseXml(xml)) for (const auto *rel : tree->elements())
        if (rel->attr(u"Type") == imageType && rel->attr(u"TargetMode") != u"External"
            && Ooxml::Package::resolveTarget(owner, rel->attr(u"Target")) == image) return rel->attr(u"Id");
    const auto id = appendRelationship(&xml, imageType, Ooxml::relativeTargetFor(owner, image));
    if (!id.isEmpty()) parts.insert(path, xml);
    return id;
}
XmlElementPtr picture(const XmlElement &frame, const QString &rid)
{
    auto pic = element(xdr, QStringLiteral("pic"));
    auto &nv = pic->appendElement(xdr, QStringLiteral("nvPicPr"));
    const auto *oldNv = frame.child(xdr, u"nvGraphicFramePr");
    const auto *oldProps = oldNv ? oldNv->child(xdr, u"cNvPr") : nullptr;
    if (!oldProps) return {};
    // Choice and Fallback are the same logical object. The identical cNvPr
    // ID makes existing connectors target either consumer's selected branch.
    nv.appendElement(oldProps->clone());
    auto &locks = nv.appendElement(xdr, QStringLiteral("cNvPicPr")).appendElement(a, QStringLiteral("picLocks"));
    const auto *oldControl = oldNv->child(xdr, u"cNvGraphicFramePr");
    const auto *oldLocks = oldControl ? oldControl->child(a, u"graphicFrameLocks") : nullptr;
    if (oldLocks) for (const auto &attr : oldLocks->attributes)
        if (attr.ns.isEmpty() && (attr.name == u"noChangeAspect" || attr.name == u"noMove" || attr.name == u"noResize"
            || attr.name == u"noSelect" || attr.name == u"noGrp")) locks.attributes.append(attr);
    auto &fill = pic->appendElement(xdr, QStringLiteral("blipFill"));
    fill.appendElement(a, QStringLiteral("blip")).setAttribute(r, QStringLiteral("embed"), rid);
    fill.appendElement(a, QStringLiteral("stretch")).appendElement(a, QStringLiteral("fillRect"));
    auto &shape = pic->appendElement(xdr, QStringLiteral("spPr"));
    shape.appendElement(a, QStringLiteral("prstGeom")).setAttribute({}, QStringLiteral("prst"), QStringLiteral("rect"))
        .appendElement(a, QStringLiteral("avLst"));
    return pic;
}
bool pathTo(XmlElement &node, const XmlElement *target, QList<XmlElement *> &path)
{
    path.append(&node);
    if (&node == target) return true;
    for (auto &child : node.children) if (child.element && pathTo(*child.element, target, path)) return true;
    path.removeLast(); return false;
}
bool installAlternative(XmlElement &root, const ChartAnchorView &view, const XmlElementPtr &pic)
{
    QList<XmlElement *> path;
    if (!pathTo(root, view.frame, path) || path.size() < 2) return false;
    XmlElement *alternative = nullptr;
    for (auto *node : path) if (node->is(mc, u"AlternateContent")) { alternative = node; break; }
    XmlElementPtr fallback = pic;
    if (alternative) {
        // Some producers wrap a complete anchor, others just its object.
        // Match that boundary and replace stale pixels in its actual fallback.
        const int anchorIndex = int(path.indexOf(const_cast<XmlElement *>(view.anchor)));
        if (anchorIndex > path.indexOf(alternative)) {
            fallback = view.anchor->clone();
            fallback->children.removeIf([&](const auto &child) {
                return child.element && !(child.element->ns == xdr && (child.element->name == u"from" || child.element->name == u"to"
                    || child.element->name == u"pos" || child.element->name == u"ext" || child.element->name == u"clientData"));
            });
            fallback->insertElementBefore(pic, {u"clientData"});
        }
        alternative->removeChildren(mc, u"Fallback");
        alternative->appendElement(mc, QStringLiteral("Fallback")).appendElement(fallback);
        return true;
    }
    auto wrapper = element(mc, QStringLiteral("AlternateContent"));
    wrapper->appendElement(mc, QStringLiteral("Choice")).setAttribute({}, QStringLiteral("Requires"), u'{' + Chart::Ex::ns() + u'}')
        .appendElement(view.frame->clone());
    wrapper->appendElement(mc, QStringLiteral("Fallback")).appendElement(pic);
    auto *parent = path[path.size() - 2];
    for (auto &child : parent->children) if (child.element.get() == view.frame) { child.element = wrapper; return true; }
    return false;
}
QHash<QString, std::shared_ptr<Sheet>> drawingSheets(const QHash<QString, QByteArray> &parts, const QSet<QString> &requested)
{
    QHash<QString, std::shared_ptr<Sheet>> result;
    const auto types = Ooxml::parseXml(parts.value(QStringLiteral("[Content_Types].xml")));
    if (!types) return result;
    for (const auto *type : types->elements()) {
        if (type->attr(u"ContentType") != u"application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml") continue;
        const QString owner = type->attr(u"PartName").mid(1);
        bool needed = false;
        if (const auto rels = Ooxml::parseXml(parts.value(Ooxml::relationshipsPartFor(owner))))
            for (const auto *rel : rels->elements())
                if (rel->attr(u"Type").endsWith(u"/drawing") && rel->attr(u"TargetMode") != u"External")
                    needed |= requested.contains(Ooxml::Package::resolveTarget(owner, rel->attr(u"Target")));
        if (!needed) continue;
        auto sheet = std::make_shared<Sheet>(); auto outline = sheet->outline(); QString drawing;
        QXmlStreamReader reader(parts.value(owner));
        // Only sparse dimensions/visibility are needed, never worksheet cells.
        while (!reader.atEnd()) {
            if (reader.readNext() != QXmlStreamReader::StartElement) continue;
            const auto name = reader.name(); const auto attrs = reader.attributes();
            if (name == u"sheetFormatPr") {
                const double width = attrs.value(u"defaultColWidth").toDouble();
                if (width > 0) sheet->setDefaultColumnWidth(width * 7 + 5);
            } else if (name == u"col") {
                const int first = qMax(1, attrs.value(u"min").toInt()), last = qMin(int(Sheet::kMaxCols), attrs.value(u"max").toInt());
                const double width = attrs.value(u"width").toDouble(); const bool hidden = attrs.value(u"hidden") == u"1" || attrs.value(u"hidden") == u"true";
                for (int col = first - 1; col < last; ++col) { if (width > 0) sheet->setColumnWidth(col, width * 7 + 5); if (hidden) outline.cols[col].hidden = true; }
            } else if (name == u"row") {
                const int row = attrs.value(u"r").toInt() - 1; const double height = attrs.value(u"ht").toDouble();
                if (row >= 0 && row < Sheet::kMaxRows) {
                    if (height > 0) sheet->setRowHeight(row, height * 96 / 72);
                    if (attrs.value(u"hidden") == u"1" || attrs.value(u"hidden") == u"true") outline.rows[row].hidden = true;
                }
                reader.skipCurrentElement();
            } else if (name == u"drawing") drawing = targetOf(parts, owner, attrs.value(r, u"id").toString());
        }
        sheet->setOutline(outline);
        if (!drawing.isEmpty()) result.insert(drawing, sheet);
    }
    return result;
}
bool supportedNative(const XmlElement &chart)
{
    if (!chart.attr(u"featureList").trimmed().isEmpty() || (!chart.attr(u"version").isEmpty() && chart.attr(u"version") != u"0.0")) return false;
    const auto *region = chart.descendant(Chart::Ex::ns(), u"plotAreaRegion");
    if (!region) return false;
    for (const auto *series : region->elements(Chart::Ex::ns(), u"series")) {
        if (series->attr(u"hidden") == u"1" || series->attr(u"hidden") == u"true") continue;
        const auto layout = series->attr(u"layoutId");
        if (layout != u"clusteredColumn" && layout != u"paretoLine" && layout != u"boxWhisker" && layout != u"waterfall"
            && layout != u"funnel" && layout != u"treemap" && layout != u"sunburst") return false;
    }
    return true;
}
QSizeF frameSize(const XmlElement &anchor, const std::shared_ptr<Sheet> &geometry)
{
    const Sheet defaults; DrawingAnchor placement;
    const auto &sheet = geometry ? *geometry : defaults;
    if (readDrawingAnchor(anchor, sheet, &placement)) {
        const auto size = drawingFrame(placement, sheet).size();
        if (size.width() > 0 && size.height() > 0) return size;
    }
    return {480, 320}; // a completely collapsed hidden anchor has no pixel extent
}
void removeOldGeneratedImages(QHash<QString, QByteArray> &parts)
{
    QSet<QString> referenced;
    const auto names = parts.keys();
    for (const auto &name : names) {
        if (!name.endsWith(u".rels")) continue;
        const int directory = int(name.lastIndexOf(QStringLiteral("/_rels/")));
        if (directory < 0) continue;
        const QString owner = name.left(directory) + u'/' + name.mid(directory + 7).chopped(5);
        auto rels = Ooxml::parseXml(parts.value(name));
        if (!rels) continue;
        bool generatedImage = false;
        for (const auto *rel : rels->elements())
            generatedImage |= rel->attr(u"TargetMode") != u"External" && Ooxml::Package::resolveTarget(owner, rel->attr(u"Target")).startsWith(imagePrefix);
        if (!generatedImage) continue; // do not materialize unrelated worksheet XML
        const auto xml = Ooxml::parseXml(parts.value(owner));
        const auto live = xml ? references(*xml) : QSet<QString>(); bool changed = false;
        rels->children.removeIf([&](const auto &child) {
            if (!child.element || child.element->attr(u"TargetMode") == u"External") return false;
            const auto target = Ooxml::Package::resolveTarget(owner, child.element->attr(u"Target"));
            if (!target.startsWith(imagePrefix)) return false;
            if (xml && child.element->attr(u"Type") == imageType && !live.contains(child.element->attr(u"Id"))) { changed = true; return true; }
            referenced.insert(target); return false;
        });
        if (changed) parts.insert(name, Ooxml::serializeDocument(*rels));
    }
    for (const auto &name : names) if (name.startsWith(imagePrefix) && !referenced.contains(name)) {
        parts.remove(name);
        auto types = Ooxml::parseXml(parts.value(QStringLiteral("[Content_Types].xml")));
        if (types) {
            types->children.removeIf([&](const auto &child) { return child.element && child.element->attr(u"PartName") == u'/' + name; });
            parts[QStringLiteral("[Content_Types].xml")] = Ooxml::serializeDocument(*types);
        }
    }
}
}
bool writeChartFallbacks(QHash<QString, QByteArray> *parts, QStringList *warnings, QString *error)
{
    const auto contentTypes = Ooxml::parseXml(parts->value(QStringLiteral("[Content_Types].xml")));
    bool native = false;
    if (contentTypes) for (const auto *type : contentTypes->elements()) native |= type->attr(u"ContentType") == u"application/vnd.ms-office.chartex+xml";
    if (!native) return true;
    if (!qobject_cast<QGuiApplication *>(QCoreApplication::instance())) {
        const auto warning = QStringLiteral("Chart compatibility images need an initialized GUI font service. Existing compatibility images were retained.");
        if (warnings && !warnings->contains(warning)) warnings->append(warning);
        return true;
    }
    auto theme = Ooxml::defaultOfficeTheme();
    const auto themeXml = Ooxml::parseXml(parts->value(QStringLiteral("xl/theme/theme1.xml")));
    if (themeXml) { const auto parsed = Ooxml::parseTheme(*themeXml); if (parsed.isValid()) theme = parsed; }
    const auto warn = [&](const QString &message) { if (warnings && !warnings->contains(message)) warnings->append(message); };
    QHash<QString, QString> rendered; QSet<QString> unavailable;
    QStringList names; QHash<QString, XmlElementPtr> drawings;
    if (const auto types = Ooxml::parseXml(parts->value(QStringLiteral("[Content_Types].xml"))))
        for (const auto *type : types->elements())
            if (type->attr(u"ContentType") == u"application/vnd.openxmlformats-officedocument.drawing+xml")
                names.append(type->attr(u"PartName").mid(1));
    for (const auto &name : names) {
        auto drawing = Ooxml::parseXml(parts->value(name)); if (!drawing || !drawing->is(xdr, u"wsDr")) continue;
        for (const auto *child : drawing->elements()) if (const auto view = findChartAnchor(*child); view && view.chart->ns == Chart::Ex::ns()) { drawings.insert(name, drawing); break; }
    }
    names = drawings.keys(); std::sort(names.begin(), names.end());
    const auto geometry = drawingSheets(*parts, QSet<QString>(names.begin(), names.end()));
    for (const auto &drawingPart : names) {
        auto drawing = drawings.value(drawingPart);
        bool changed = false;
        for (auto &child : drawing->children) {
            if (!child.element) continue;
            const auto view = findChartAnchor(*child.element);
            if (!view || view.chart->ns != Chart::Ex::ns()) continue;
            const auto chartPart = targetOf(*parts, drawingPart, view.chart->attribute(r, u"id"));
            if (unavailable.contains(chartPart)) continue;
            auto chart = Ooxml::parseXml(parts->value(chartPart)); if (!chart || !Chart::Ex::isChart(*chart)) continue;
            if (!supportedNative(*chart)) {
                unavailable.insert(chartPart);
                warn(QStringLiteral("A chart uses an unsupported native feature or version. Its existing compatibility image was retained."));
                continue;
            }
            auto imagePart = rendered.value(chartPart);
            if (imagePart.isEmpty()) {
                Chart::ReadOptions options; options.theme = theme;
                Chart::PaintOptions paint; paint.surface = Qt::white;
                paint.formatter = [](double value, const QString &format) { return formatWithCode(Value(value), format.isEmpty() ? QStringLiteral("General") : format).text; };
                QString why; const auto bytes = Chart::snapshotPng(Chart::readModel(*chart, options), frameSize(*view.anchor, geometry.value(drawingPart)), paint, &why);
                if (bytes.isEmpty()) { unavailable.insert(chartPart); warn(why + QStringLiteral(" Existing compatibility images were retained.")); continue; }
                imagePart = imagePrefix + QString::fromLatin1(QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex()) + QStringLiteral(".png");
                parts->insert(imagePart, bytes);
                appendContentTypeOverride(&(*parts)[QStringLiteral("[Content_Types].xml")], u'/' + imagePart, QStringLiteral("image/png"));
                const auto id = imageRelationship(*parts, chartPart, imagePart);
                if (id.isEmpty()) { if (error) *error = QStringLiteral("Cannot write the chart compatibility image relationship."); return false; }
                chart->setAttribute({}, QStringLiteral("fallbackImg"), id);
                parts->insert(chartPart, Ooxml::serializeDocument(*chart)); rendered.insert(chartPart, imagePart);
            }
            const auto id = imageRelationship(*parts, drawingPart, imagePart);
            const auto pic = id.isEmpty() ? XmlElementPtr{} : picture(*view.frame, id);
            if (!pic || !installAlternative(*child.element, view, pic)) { if (error) *error = QStringLiteral("Cannot write the chart's compatibility picture branch."); return false; }
            changed = true;
        }
        if (changed) parts->insert(drawingPart, Ooxml::serializeDocument(*drawing));
    }
    removeOldGeneratedImages(*parts);
    return true;
}
}
