// SPDX-License-Identifier: GPL-3.0-or-later
// Reading Excel's externalLink parts (xlsx_extlinks.h, M103, D-119).

#include "xlsx_extlinks.h"

#include "xlsx_parts.h"
#include "xlsx_read_features.h"
#include "xlsx_text.h"

#include "ooxml_namespaces.h"
#include "ooxml_package.h"

#include <xlsxzipreader_p.h>

namespace QindaOffice::Calc::IO {

namespace {

const QString kExternalLinkPathType = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/externalLinkPath");

// A cached cell: t="str" is text, "b" a boolean, "e" an error, anything
// else a number (an empty <v/> is a blank cell and is not stored).
Value cachedValue(const QString &type, const QString &v)
{
    if (type == QLatin1String("b")) {
        const QString flag = v.trimmed();
        return flag == QLatin1String("1") || flag.compare(QLatin1String("true"), Qt::CaseInsensitive) == 0;
    }
    if (type == QLatin1String("e")) {
        return errorFromFile(v.trimmed());
    }
    if (type == QLatin1String("str") || type == QLatin1String("inlineStr") || type == QLatin1String("s")) {
        return decodeXString(v);
    }
    const QString number = v.trimmed();
    if (number.isEmpty()) {
        return Value();
    }
    bool ok = false;
    const double d = number.toDouble(&ok);
    return ok ? Value(d) : Value(decodeXString(v));
}

ExternalLink readLink(QXlsx::ZipReader &zip, const QString &part, const Ooxml::XmlElement &root)
{
    const QString s = QString::fromUtf16(Ooxml::Ns::S);
    ExternalLink link;
    link.sourcePart = part;
    const Ooxml::XmlElement *book = root.child(s, u"externalBook");
    if (book == nullptr) {
        link.kind = root.child(s, u"oleLink") != nullptr ? ExternalLink::Kind::Ole : ExternalLink::Kind::Dde;
        return link; // kept as the file has it; nothing here to read from it
    }
    const auto rel = readRels(zip, Ooxml::relationshipsPartFor(part)).value(book->attribute(QString::fromUtf16(Ooxml::Ns::R), u"id"));
    link.target = rel.second;
    link.targetType = rel.first == kExternalLinkPathType ? QString() : rel.first;
    if (const Ooxml::XmlElement *names = book->child(s, u"sheetNames")) {
        for (const Ooxml::XmlElement *name : names->elements(s, u"sheetName")) {
            link.sheetNames.append(name->attr(u"val"));
        }
    }
    if (const Ooxml::XmlElement *defined = book->child(s, u"definedNames")) {
        for (const Ooxml::XmlElement *name : defined->elements(s, u"definedName")) {
            bool scoped = false;
            const int sheetId = name->attr(u"sheetId").toInt(&scoped);
            link.names.append({name->attr(u"name"), name->attr(u"refersTo"), scoped ? sheetId : -1});
        }
    }
    if (const Ooxml::XmlElement *set = book->child(s, u"sheetDataSet")) {
        for (const Ooxml::XmlElement *data : set->elements(s, u"sheetData")) {
            ExternalSheetCache cache;
            cache.sheetId = data->attr(u"sheetId").toInt();
            const QString refresh = data->attr(u"refreshError");
            cache.refreshError = refresh == QLatin1String("1") || refresh == QLatin1String("true");
            for (const Ooxml::XmlElement *row : data->elements(s, u"row")) {
                for (const Ooxml::XmlElement *cell : row->elements(s, u"cell")) {
                    const std::optional<CellAddr> addr = addrFromText(cell->attr(u"r"));
                    const Ooxml::XmlElement *v = cell->child(s, u"v");
                    if (!addr || v == nullptr) {
                        continue;
                    }
                    const Value value = cachedValue(cell->attr(u"t"), v->text());
                    if (!isBlank(value)) {
                        cache.cells.insert(addr->key(), value);
                    }
                }
            }
            link.caches.append(cache);
        }
    }
    return link;
}

} // namespace

void readExternalLinks(QXlsx::ZipReader &zip, Workbook *out)
{
    const Ooxml::XmlElementPtr root = Ooxml::parseXml(zip.fileData(QStringLiteral("xl/workbook.xml")));
    const QString s = QString::fromUtf16(Ooxml::Ns::S);
    const Ooxml::XmlElement *references = root ? root->child(s, u"externalReferences") : nullptr;
    if (references == nullptr) {
        return;
    }
    const auto rels = readRels(zip, QStringLiteral("xl/_rels/workbook.xml.rels"));
    for (const Ooxml::XmlElement *reference : references->elements(s, u"externalReference")) {
        const QString target = rels.value(reference->attribute(QString::fromUtf16(Ooxml::Ns::R), u"id")).second;
        const QString part = target.isEmpty() ? QString() : resolveTarget(QStringLiteral("xl"), target);
        const Ooxml::XmlElementPtr xml = part.isEmpty() ? nullptr : Ooxml::parseXml(zip.fileData(part));
        if (!xml) {
            // The place stays taken — the formulas after it count on it —
            // and Edit Links lists it as an unreadable link.
            ExternalLink placeholder;
            placeholder.kind = ExternalLink::Kind::Dde; // never evaluated or updated, never written as a workbook
            placeholder.sourcePart = part;              // what the file has is written back as it is
            out->externalLinks.append(placeholder);
            continue;
        }
        out->externalLinks.append(readLink(zip, part, *xml));
    }
}

} // namespace QindaOffice::Calc::IO
