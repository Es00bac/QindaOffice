// SPDX-License-Identifier: GPL-3.0-or-later
#include "xlsx_accessibility_edit.h"
#include "xlsx_drawing_info.h"
#include "xlsx_inventory.h"
#include "xlsx_carry_xml.h"
#include "ooxml_namespaces.h"
#include "ooxml_xml_text.h"
#include "ooxml_package.h"
#include <KZip>
#include <QBuffer>
#include <QCoreApplication>
#include <algorithm>

namespace QindaOffice::Calc::IO {
namespace {
using Ooxml::XmlElement;
const QString xdr = QStringLiteral("http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing");
const QString vml = QStringLiteral("urn:schemas-microsoft-com:vml");
QString tr(const char *text) { return QCoreApplication::translate("CalcAccessibility", text); }
bool object(const XmlElement &node)
{
    return node.ns == xdr && (node.name == QLatin1String("pic") || node.name == QLatin1String("sp")
        || node.name == QLatin1String("grpSp") || node.name == QLatin1String("graphicFrame") || node.name == QLatin1String("cxnSp"));
}
int logicalObjects(const XmlElement &node, int depth = 0)
{
    if (depth > 128) return -1;
    if (object(node)) return 1;
    if (node.is(Ooxml::Ns::MC, u"AlternateContent")) {
        int branches = 0;
        for (const auto *child : node.elements()) {
            if (!child->is(Ooxml::Ns::MC, u"Choice") && !child->is(Ooxml::Ns::MC, u"Fallback")) continue;
            if (logicalObjects(*child, depth + 1) != 1) return -1;
            ++branches;
        }
        return branches > 0 ? 1 : -1;
    }
    int total = 0;
    for (const auto *child : node.elements()) {
        const int count = logicalObjects(*child, depth + 1);
        if (count < 0) return -1;
        total += count;
    }
    return total;
}
bool patchLogicalObject(XmlElement &node, const DrawingInfo &info)
{
    if (object(node)) return applyObjectDrawingInfo(node, info);
    bool changed = false;
    for (auto &child : node.children) if (child.element && logicalObjects(*child.element) != 0) {
        if (!patchLogicalObject(*child.element, info)) return false;
        changed = true;
    }
    return changed;
}
QByteArray replacePart(const Ooxml::Package &package, const QString &part, const QByteArray &data, QString *error)
{
    // AGENT-GUARD: do not regenerate relationships or content types here.
    // All other source-part bytes, including opaque metadata, stay identical.
    QByteArray bytes;
    QBuffer buffer(&bytes);
    KZip zip(&buffer);
    if (!zip.open(QIODevice::WriteOnly)) { *error = tr("The retained workbook package could not be opened for editing."); return {}; }
    for (const auto &name : package.partNames()) if (!zip.writeFile(name, name == part ? data : package.data(name))) {
        *error = tr("A retained workbook part could not be written.");
        zip.close();
        return {};
    }
    if (!zip.close()) { *error = tr("The retained workbook package could not be finished."); return {}; }
    return bytes;
}
}
QString setObjectDrawingInfo(Workbook &book, qint32 sheet, const QString &key, DrawingInfo info)
{
    if (sheet < 0 || sheet >= book.sheetCount()) return tr("The worksheet no longer exists.");
    if (book.sheetAt(sheet).protection().isProtected() && book.sheetAt(sheet).protection().objects)
        return tr("Unprotect the sheet before changing object descriptions.");
    if (!Ooxml::isXmlText(info.title) || !Ooxml::isXmlText(info.description)) return tr("Alt text contains characters that an XLSX file cannot store.");
    const auto inventory = workbookInventory(book);
    const auto &objects = inventory.sheets.at(sheet).drawingObjects;
    const auto found = std::find_if(objects.cbegin(), objects.cend(), [&](const auto &item) { return item.key == key; });
    if (found == objects.cend()) return tr("The drawing object changed. Refresh the accessibility check.");
    info.name = found->name; // alt-text authoring never renames an object identity
    info.initialized = info.edited = true;
    if (found->modelIndex >= 0 && found->kind == InventoryObject::Kind::Image) {
        const auto &old = book.images.at(found->modelIndex).info;
        if (old.initialized) info.name = old.name;
        book.images[found->modelIndex].info = std::move(info);
        return {};
    }
    if (found->modelIndex >= 0 && found->kind == InventoryObject::Kind::Chart) {
        const auto &old = book.charts.at(found->modelIndex).info;
        if (old.initialized) info.name = old.name;
        book.charts[found->modelIndex].info = std::move(info);
        return {};
    }
    if (found->modelIndex >= 0 && found->kind == InventoryObject::Kind::Shape) {
        const auto &old = book.shapes.at(found->modelIndex).info;
        if (old.initialized) info.name = old.name;
        book.shapes[found->modelIndex].info = std::move(info);
        return {};
    }
    if (found->modelIndex >= 0 && found->kind == InventoryObject::Kind::Selector) {
        const auto &old = book.selectorViews.at(found->modelIndex).info;
        if (old.initialized) info.name = old.name;
        book.selectorViews[found->modelIndex].info = std::move(info);
        return {};
    }
    const auto package = Ooxml::Package::fromData(book.source.carried);
    const auto original = package ? package->xml(found->sourcePart) : nullptr;
    if (!original) return tr("The retained drawing metadata cannot be edited.");
    auto root = original->clone();
    auto *node = root.get();
    auto *alternate = static_cast<XmlElement *>(nullptr);
    for (const auto index : found->sourcePath) {
        if (node->is(Ooxml::Ns::MC, u"AlternateContent") && !alternate) alternate = node;
        if (index < 0 || index >= node->children.size() || !node->children.at(index).element)
            return tr("The drawing object changed. Refresh the accessibility check.");
        node = node->children[index].element.get();
    }
    QByteArray changed;
    if (node->ns == vml) {
        if (info.decorative) return tr("This legacy drawing has no decorative flag. Supply a description instead.");
        const auto id = node->attr(u"id");
        if (id.isEmpty()) return tr("This legacy drawing has no stable object identity.");
        int matches = 0;
        changed = Carry::editStartTags(package->data(found->sourcePart), node->name, [&](const QString &tag) {
            if (Carry::tagAttribute(tag, QStringLiteral("id")) != id) return tag;
            ++matches;
            return Carry::withTagAttribute(Carry::withTagAttribute(tag, QStringLiteral("title"), info.title), QStringLiteral("alt"), info.description);
        });
        if (matches != 1) return tr("This legacy drawing's identity is ambiguous; its description was not changed.");
    } else if (alternate) {
        if (!found->parentKey.isEmpty() || logicalObjects(*alternate) != 1)
            return tr("This object's fallback representations cannot be edited together. Edit the containing group's description instead.");
        info.name.clear(); // keep each representation's own name/id
        if (!patchLogicalObject(*alternate, info)) return tr("One of this object's fallback representations has no editable alt text.");
        changed = Ooxml::serializeDocument(*root);
    } else {
        info.name.clear();
        if (!applyObjectDrawingInfo(*node, info)) return tr("This retained object has no editable alt-text properties.");
        changed = Ooxml::serializeDocument(*root);
    }
    QString error;
    const auto bytes = replacePart(*package, found->sourcePart, changed, &error);
    if (bytes.isEmpty()) return error.isEmpty() ? tr("The retained workbook package could not be edited.") : error;
    book.source.carried = bytes;
    return {};
}
} // namespace QindaOffice::Calc::IO
