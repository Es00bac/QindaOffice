// SPDX-License-Identifier: GPL-3.0-or-later
// Writing Excel's externalLink parts (xlsx_extlinks.h, M103, D-119).

#include "xlsx_extlinks.h"

#include "xlsx_text.h"
#include "xlsx_xml.h"

#include <QMap>

#include <algorithm>

namespace QindaOffice::Calc::IO {

namespace {

const QString kWorkbookPart = QStringLiteral("xl/workbook.xml");
const QString kWorkbookRels = QStringLiteral("xl/_rels/workbook.xml.rels");
const QString kContentTypes = QStringLiteral("[Content_Types].xml");
const QString kLinkRelationship = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/externalLink");
const QString kLinkPathRelationship = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/externalLinkPath");
const QString kLinkContentType = QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.externalLink+xml");

QByteArray text(const QString &value)
{
    return xmlAttribute(value);
}

// <cell r t><v/></cell> for a cached value; empty for what has no spelling.
QByteArray cellXml(const CellAddr &addr, const Value &value)
{
    QByteArray type;
    QString v;
    if (const auto *number = std::get_if<double>(&value)) {
        v = QString::number(*number, 'g', 17);
    } else if (const auto *string = std::get_if<QString>(&value)) {
        type = QByteArrayLiteral(" t=\"str\"");
        v = encodeXString(*string);
    } else if (const auto *flag = std::get_if<bool>(&value)) {
        type = QByteArrayLiteral(" t=\"b\"");
        v = *flag ? QStringLiteral("1") : QStringLiteral("0");
    } else if (const auto *err = std::get_if<Err>(&value)) {
        v = errorForFile(*err);
        if (v.isEmpty()) {
            return {};
        }
        type = QByteArrayLiteral(" t=\"e\"");
    } else {
        return {};
    }
    return QByteArrayLiteral("<cell r=\"") + addrText(addr).toUtf8() + '"' + type + QByteArrayLiteral("><v>") + text(v)
        + QByteArrayLiteral("</v></cell>");
}

QByteArray sheetDataXml(const ExternalSheetCache &cache)
{
    // Rows ascending, cells ascending in a row: the order Excel writes.
    QMap<qint32, QMap<qint32, Value>> rows;
    for (auto it = cache.cells.constBegin(); it != cache.cells.constEnd(); ++it) {
        rows[qint32(it.key() & 0xffffffffu)].insert(qint32(it.key() >> 32), it.value());
    }
    QByteArray xml = QByteArrayLiteral("<sheetData sheetId=\"") + QByteArray::number(cache.sheetId) + '"'
        + (cache.refreshError ? QByteArrayLiteral(" refreshError=\"1\"") : QByteArray()) + '>';
    for (auto row = rows.constBegin(); row != rows.constEnd(); ++row) {
        QByteArray cells;
        for (auto cell = row.value().constBegin(); cell != row.value().constEnd(); ++cell) {
            cells += cellXml({row.key(), cell.key()}, cell.value());
        }
        if (!cells.isEmpty()) {
            xml += QByteArrayLiteral("<row r=\"") + QByteArray::number(row.key() + 1) + QByteArrayLiteral("\">") + cells
                + QByteArrayLiteral("</row>");
        }
    }
    return xml + QByteArrayLiteral("</sheetData>");
}

QByteArray relsXml(const ExternalLink &link)
{
    QByteArray rels;
    static_cast<void>(appendExternalRelationship(&rels, link.targetType.isEmpty() ? kLinkPathRelationship : link.targetType,
                                                 link.target));
    return rels;
}

} // namespace

QByteArray externalLinkXml(const ExternalLink &link)
{
    QByteArray xml = QByteArrayLiteral(
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
        "<externalLink xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" "
        "xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">");
    if (link.kind != ExternalLink::Kind::Workbook) {
        // A link that is no workbook and whose part is gone: an empty DDE
        // link keeps its number.
        return xml + QByteArrayLiteral("<ddeLink ddeService=\"\" ddeTopic=\"\"/></externalLink>");
    }
    xml += QByteArrayLiteral("<externalBook r:id=\"rId1\">");
    if (!link.sheetNames.isEmpty()) {
        xml += QByteArrayLiteral("<sheetNames>");
        for (const QString &name : link.sheetNames) {
            xml += QByteArrayLiteral("<sheetName val=\"") + text(name) + QByteArrayLiteral("\"/>");
        }
        xml += QByteArrayLiteral("</sheetNames>");
    }
    if (!link.names.isEmpty()) {
        xml += QByteArrayLiteral("<definedNames>");
        for (const ExternalName &name : link.names) {
            xml += QByteArrayLiteral("<definedName name=\"") + text(name.name) + QByteArrayLiteral("\" refersTo=\"")
                + text(name.refersTo) + '"'
                + (name.sheetId >= 0 ? QByteArrayLiteral(" sheetId=\"") + QByteArray::number(name.sheetId) + '"' : QByteArray())
                + QByteArrayLiteral("/>");
        }
        xml += QByteArrayLiteral("</definedNames>");
    }
    if (!link.caches.isEmpty()) {
        xml += QByteArrayLiteral("<sheetDataSet>");
        QList<ExternalSheetCache> caches = link.caches;
        std::sort(caches.begin(), caches.end(),
                  [](const ExternalSheetCache &a, const ExternalSheetCache &b) { return a.sheetId < b.sheetId; });
        for (const ExternalSheetCache &cache : std::as_const(caches)) {
            xml += sheetDataXml(cache);
        }
        xml += QByteArrayLiteral("</sheetDataSet>");
    }
    return xml + QByteArrayLiteral("</externalBook></externalLink>");
}

bool writeExternalLinks(QHash<QString, QByteArray> *parts, const PatchManifest &manifest, const Ooxml::Package *carried,
                        QString *error)
{
    if (manifest.externalLinks.isEmpty()) {
        return true;
    }
    QByteArray workbook = parts->value(kWorkbookPart);
    QByteArray workbookRels = parts->value(kWorkbookRels);
    QByteArray types = parts->value(kContentTypes);
    QByteArray references;
    for (qsizetype i = 0; i < manifest.externalLinks.size(); ++i) {
        const ExternalLink &link = manifest.externalLinks.at(i);
        const QString part = QStringLiteral("xl/externalLinks/externalLink%1.xml").arg(i + 1);
        const QString rels = QStringLiteral("xl/externalLinks/_rels/externalLink%1.xml.rels").arg(i + 1);
        QByteArray data;
        QByteArray relsData;
        const bool copyable = !link.modified && !link.sourcePart.isEmpty() && carried != nullptr
            && carried->contains(link.sourcePart);
        if (copyable) {
            // Untouched: the part and its relationships as the file had them.
            data = carried->data(link.sourcePart);
            const QList<Ooxml::Relationship> inner = carried->relationships(link.sourcePart);
            const bool external = std::all_of(inner.begin(), inner.end(), [](const Ooxml::Relationship &r) { return r.external; });
            if (external) {
                relsData = carried->data(Ooxml::relationshipsPartFor(link.sourcePart));
            } else {
                data.clear(); // it reaches parts of its own: written from the model instead
            }
        }
        if (data.isEmpty()) {
            data = externalLinkXml(link);
            relsData = link.kind == ExternalLink::Kind::Workbook ? relsXml(link) : QByteArray();
            if (link.kind == ExternalLink::Kind::Workbook && link.target.isEmpty()) {
                ExternalLink empty; // no file to name: an empty link keeps the number
                empty.kind = ExternalLink::Kind::Dde;
                relsData.clear();
                data = externalLinkXml(empty);
            }
        }
        parts->insert(part, data);
        if (!relsData.isEmpty()) {
            parts->insert(rels, relsData);
        }
        appendContentTypeOverride(&types, QLatin1Char('/') + part, kLinkContentType);
        const QString id = appendRelationship(&workbookRels, kLinkRelationship, QStringLiteral("externalLinks/externalLink%1.xml").arg(i + 1));
        if (id.isEmpty()) {
            if (error != nullptr) {
                *error = QStringLiteral("post-pass: broken rels part %1").arg(kWorkbookRels);
            }
            return false;
        }
        references += QByteArrayLiteral("<externalReference r:id=\"") + id.toUtf8() + QByteArrayLiteral("\"/>");
    }
    if (!insertAfterTag(&workbook, QStringLiteral("sheets"),
                        QByteArrayLiteral("<externalReferences>") + references + QByteArrayLiteral("</externalReferences>"))) {
        if (error != nullptr) {
            *error = QStringLiteral("post-pass: no </sheets> in %1").arg(kWorkbookPart);
        }
        return false;
    }
    parts->insert(kWorkbookPart, workbook);
    parts->insert(kWorkbookRels, workbookRels);
    parts->insert(kContentTypes, types);
    return true;
}

} // namespace QindaOffice::Calc::IO
