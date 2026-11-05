// SPDX-License-Identifier: GPL-3.0-or-later
#include "xlsx_background.h"
#include "workbook.h"
#include <QImageReader>
#include <QBuffer>
#include "xlsx_parts.h"
#include "xlsx_xml.h"
#include "ooxml_package.h"
#include "ooxml_namespaces.h"
#include "xlsxzipreader_p.h"
#include <QFileInfo>
#include <QMimeDatabase>
#include <QObject>
#include <QXmlStreamReader>
namespace QindaOffice::Calc::IO {
namespace {
QString mediaType(QXlsx::ZipReader &zip, const QString &part, const QByteArray &data)
{
    QXmlStreamReader xml(zip.fileData(QStringLiteral("[Content_Types].xml")));
    QString fallback;
    const auto suffix = QFileInfo(part).suffix();
    while (!xml.atEnd()) {
        if (xml.readNext() != QXmlStreamReader::StartElement) continue;
        const auto attributes = xml.attributes();
        if (xml.name() == u"Override" && attributes.value(QLatin1String("PartName")) == QLatin1Char('/') + part)
            return attributes.value(QLatin1String("ContentType")).toString();
        if (xml.name() == u"Default" && attributes.value(QLatin1String("Extension")).compare(suffix, Qt::CaseInsensitive) == 0)
            fallback = attributes.value(QLatin1String("ContentType")).toString();
    }
    return fallback.isEmpty() ? QMimeDatabase().mimeTypeForData(data).name() : fallback;
}
}
SheetBackground readSheetBackground(QXlsx::ZipReader &zip, const QString &sheetPart, QString *error)
{
    SheetBackground result;
    const auto root = Ooxml::parseXml(zip.fileData(sheetPart));
    const auto *picture = root ? root->child(root->ns, u"picture") : nullptr;
    if (!picture) return result;
    const auto id = picture->attribute(Ooxml::Ns::R, u"id");
    const auto relations = readRels(zip, Ooxml::relationshipsPartFor(sheetPart));
    const auto relation = relations.value(id);
    const auto target = resolveTarget(QFileInfo(sheetPart).path(), relation.second);
    if (id.isEmpty() || !relation.first.endsWith(QLatin1String("/image")) || target.isEmpty()) {
        result.initialized = false;
        if (error) *error = QObject::tr("The worksheet background has no valid image relationship.");
        return result;
    }
    result.data = zip.fileData(target);
    if (result.data.isEmpty()) {
        result.initialized = false;
        if (error) *error = QObject::tr("The worksheet background image is missing from the file.");
        return result;
    }
    result.mediaType = mediaType(zip, target, result.data);
    result.extension = QFileInfo(target).suffix().toLower();
    QBuffer buffer(&result.data); buffer.open(QIODevice::ReadOnly);
    QImageReader decoder(&buffer);
    if (!decoder.canRead() && error) *error = QObject::tr("The worksheet background uses an image format that cannot be displayed; its original data is preserved.");
    return result;
}
void rehydrateSheetBackgrounds(Workbook &book)
{
    bool needed = false;
    for (int s = 0; s < book.sheetCount(); ++s) needed = needed || !book.sheetAt(s).background().initialized;
    if (!needed) return;
    if (book.source.carried.isEmpty()) {
        for (int s = 0; s < book.sheetCount(); ++s)
            if (!book.sheetAt(s).background().initialized) book.sheetAt(s).setBackground({});
        return;
    }
    const auto package = Ooxml::Package::fromData(book.source.carried);
    if (!package) return;
    for (int s = 0; s < book.sheetCount(); ++s) {
        auto &sheet = book.sheetAt(s);
        if (sheet.background().initialized) continue;
        const auto part = sheet.source().part;
        const auto root = package->xml(part);
        if (!root) continue;
        const auto *picture = root->child(root->ns, u"picture");
        if (!picture) { sheet.setBackground({}); continue; }
        const auto relation = package->relationship(part, picture->attribute(Ooxml::Ns::R, u"id"));
        if (!relation || !relation->type.endsWith(QLatin1String("/image")) || relation->external) continue;
        const auto target = package->targetPart(part, *relation);
        SheetBackground background;
        background.data = package->data(target);
        if (background.data.isEmpty()) continue;
        background.extension = QFileInfo(target).suffix().toLower();
        background.mediaType = package->contentType(target);
        sheet.setBackground(std::move(background));
    }
}
bool writeSheetBackground(QHash<QString, QByteArray> *parts, const QString &sheetPart,
                          const SheetBackground &background, QString *error)
{
    if (!background.initialized || background.data.isEmpty()) return true;
    QString extension = background.extension;
    if (extension.isEmpty()) extension = QMimeDatabase().mimeTypeForName(background.mediaType).preferredSuffix();
    if (extension.isEmpty()) extension = QStringLiteral("bin");
    // An extension is a filename component, never a caller-supplied path.
    for (const auto character : extension) if (!character.isLetterOrNumber()) {
        if (error) *error = QObject::tr("The worksheet background has an invalid image extension.");
        return false;
    }
    int number = 1; QString part;
    do { part = QStringLiteral("xl/media/background%1.%2").arg(number++).arg(extension); } while (parts->contains(part));
    const auto relsPart = Ooxml::relationshipsPartFor(sheetPart);
    QByteArray rels = parts->value(relsPart);
    const auto id = appendRelationship(&rels, QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/image"),
                                      Ooxml::relativeTargetFor(sheetPart, part));
    QByteArray sheet = parts->value(sheetPart);
    const auto fragment = QByteArrayLiteral("<picture r:id=\"") + xmlAttribute(id) + QByteArrayLiteral("\"/>");
    if (id.isEmpty() || !insertBeforeAny(&sheet, {QStringLiteral("oleObjects"), QStringLiteral("controls"),
        QStringLiteral("webPublishItems"), QStringLiteral("tableParts"), QStringLiteral("extLst"), QStringLiteral("/worksheet")}, fragment)) {
        if (error) *error = QObject::tr("The worksheet background could not be written.");
        return false;
    }
    QByteArray types = parts->value(QStringLiteral("[Content_Types].xml"));
    appendContentTypeOverride(&types, QLatin1Char('/') + part,
        background.mediaType.isEmpty() ? QStringLiteral("application/octet-stream") : background.mediaType);
    parts->insert(part, background.data); parts->insert(relsPart, rels); parts->insert(sheetPart, sheet);
    parts->insert(QStringLiteral("[Content_Types].xml"), types);
    return true;
}
}
