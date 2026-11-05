// SPDX-License-Identifier: GPL-3.0-or-later
#include "xlsx_drawing_info.h"
#include "ooxml_namespaces.h"
#include <QXmlStreamWriter>
namespace QindaOffice::Calc::IO {
namespace {
const QString xdr = QStringLiteral("http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing");
const QString decorative = QStringLiteral("http://schemas.microsoft.com/office/drawing/2017/decorative");
const QString decorativeUri = QStringLiteral("{C183D7F6-B498-43B3-948B-1728B52AA6E4}");
const Ooxml::XmlElement *nonVisual(const Ooxml::XmlElement &root, int depth = 0)
{
    if (depth > 128) return nullptr;
    if (root.is(xdr, u"cNvPr")) return &root;
    if (root.ns == xdr) {
        const std::pair<const char16_t *, const char16_t *> containers[] = {
            {u"pic", u"nvPicPr"}, {u"graphicFrame", u"nvGraphicFramePr"}, {u"grpSp", u"nvGrpSpPr"},
            {u"sp", u"nvSpPr"}, {u"cxnSp", u"nvCxnSpPr"}};
        for (const auto &[object, container] : containers) if (root.name == QStringView(object)) {
            const auto *nv = root.child(xdr, container);
            // A malformed group must not borrow its first member's metadata.
            return nv ? nv->child(xdr, u"cNvPr") : nullptr;
        }
    }
    for (const auto *child : root.elements()) if (const auto *nv = nonVisual(*child, depth + 1)) return nv;
    return nullptr;
}
Ooxml::XmlElement *find(Ooxml::XmlElement &root, QStringView ns, QStringView name)
{
    if (root.is(ns, name)) return &root;
    for (auto &entry : root.children) if (entry.element)
        if (auto *found = find(*entry.element, ns, name)) return found;
    return nullptr;
}
}
DrawingInfo readDrawingInfo(const Ooxml::XmlElement &object)
{
    DrawingInfo info;
    info.initialized = true;
    const auto *nv = nonVisual(object);
    if (!nv) return info;
    info.name = nv->attr(u"name");
    info.title = nv->attr(u"title");
    info.description = nv->attr(u"descr");
    if (const auto *flag = nv->descendant(decorative, u"decorative"))
        info.decorative = flag->attr(u"val") == QLatin1String("1") || flag->attr(u"val") == QLatin1String("true");
    return info;
}
void applyDrawingInfo(Ooxml::XmlElement &nv, const DrawingInfo &info)
{
    if (!info.name.isEmpty()) nv.setAttribute(QString(), QStringLiteral("name"), info.name);
    const std::pair<const char16_t *, QString> attributes[] = {{u"title", info.title}, {u"descr", info.description}};
    for (const auto &[name, value] : attributes) {
        if (value.isEmpty()) nv.removeAttribute(QString(), name);
        else nv.setAttribute(QString(), QString(name), value);
    }
    if (auto *flag = find(nv, decorative, u"decorative")) {
        flag->setAttribute(QString(), QStringLiteral("val"), info.decorative ? QStringLiteral("1") : QStringLiteral("0"));
    } else if (info.decorative) {
        auto *list = nv.child(Ooxml::Ns::A, u"extLst");
        if (!list) list = &nv.appendElement(QString(Ooxml::Ns::A), QStringLiteral("extLst"));
        auto &extension = list->appendElement(QString(Ooxml::Ns::A), QStringLiteral("ext"));
        extension.setAttribute(QString(), QStringLiteral("uri"), decorativeUri);
        auto &flag = extension.appendElement(decorative, QStringLiteral("decorative"));
        flag.setAttribute(QString(), QStringLiteral("val"), QStringLiteral("1"));
    }
}
bool applyObjectDrawingInfo(Ooxml::XmlElement &object, const DrawingInfo &info)
{
    // The caller owns this mutable clone; the const traversal shares the
    // same object-boundary rules with the reader without duplicating them.
    auto *nv = const_cast<Ooxml::XmlElement *>(nonVisual(object));
    if (!nv) return false;
    applyDrawingInfo(*nv, info);
    return true;
}
void writeDrawingInfo(QXmlStreamWriter &writer, quint32 id, const QString &fallbackName, const DrawingInfo &info)
{
    writer.writeStartElement(QStringLiteral("xdr:cNvPr"));
    writer.writeAttribute(QStringLiteral("id"), QString::number(id));
    writer.writeAttribute(QStringLiteral("name"), info.name.isEmpty() ? fallbackName : info.name);
    if (!info.title.isEmpty()) writer.writeAttribute(QStringLiteral("title"), info.title);
    if (!info.description.isEmpty()) writer.writeAttribute(QStringLiteral("descr"), info.description);
    if (info.decorative) {
        writer.writeStartElement(QStringLiteral("a:extLst"));
        writer.writeNamespace(QString(Ooxml::Ns::A), QStringLiteral("a"));
        writer.writeStartElement(QStringLiteral("a:ext"));
        writer.writeAttribute(QStringLiteral("uri"), decorativeUri);
        writer.writeEmptyElement(QStringLiteral("adec:decorative"));
        writer.writeNamespace(decorative, QStringLiteral("adec"));
        writer.writeAttribute(QStringLiteral("val"), QStringLiteral("1"));
        writer.writeEndElement();
        writer.writeEndElement();
    }
    writer.writeEndElement();
}
QByteArray drawingInfoXml(quint32 id, const QString &fallbackName, const DrawingInfo &info)
{
    QByteArray xml;
    QXmlStreamWriter writer(&xml);
    writeDrawingInfo(writer, id, fallbackName, info);
    return xml;
}
} // namespace QindaOffice::Calc::IO
