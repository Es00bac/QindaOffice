// SPDX-License-Identifier: GPL-3.0-or-later
// Reading Excel's legacy text-query connections and the query tables that
// tie them to tables (xlsx_queries.h, M108, D-125).

#include "xlsx_queries.h"

#include "xlsx_parts.h"

#include <QMap>
#include <QXmlStreamReader>

#include <xlsxzipreader_p.h>

namespace QindaOffice::Calc::IO {

namespace {

bool boolAttr(const QXmlStreamAttributes &attributes, const char *name, bool fallback)
{
    const QStringView v = attributes.value(QLatin1String(name));
    if (v.isEmpty()) {
        return fallback;
    }
    return v == QLatin1String("1") || v.compare(QLatin1String("true"), Qt::CaseInsensitive) == 0;
}

// The text connections of a connections part, by their id in the file.
QMap<int, TextQuery> parseTextConnections(const QByteArray &xml)
{
    QMap<int, TextQuery> out;
    QXmlStreamReader reader(xml);
    TextQuery current;
    bool inConnection = false;
    bool sawText = false;
    bool fixedWidth = false;
    while (!reader.atEnd()) {
        const QXmlStreamReader::TokenType token = reader.readNext();
        if (token == QXmlStreamReader::EndElement && reader.name() == QLatin1String("connection")) {
            if (inConnection && sawText && !fixedWidth && current.id > 0) {
                out.insert(current.id, current);
            }
            inConnection = false;
            continue;
        }
        if (token != QXmlStreamReader::StartElement) {
            continue;
        }
        const QXmlStreamAttributes a = reader.attributes();
        const QStringView name = reader.name();
        if (name == QLatin1String("connection")) {
            current = TextQuery();
            sawText = false;
            fixedWidth = false;
            inConnection = true;
            current.id = a.value(QLatin1String("id")).toInt();
            current.name = a.value(QLatin1String("name")).toString();
            current.description = a.value(QLatin1String("description")).toString();
            current.sourceFile = a.value(QLatin1String("sourceFile")).toString();
            current.refreshOnOpen = boolAttr(a, "refreshOnLoad", false);
            current.refreshMinutes = std::max(0, a.value(QLatin1String("interval")).toInt());
        } else if (inConnection && name == QLatin1String("textPr")) {
            sawText = true;
            fixedWidth = !boolAttr(a, "delimited", true);
            TextFormat &f = current.format;
            f.codePage = a.hasAttribute(QLatin1String("codePage")) ? a.value(QLatin1String("codePage")).toInt() : 1252;
            if (a.hasAttribute(QLatin1String("sourceFile"))) {
                current.sourceFile = a.value(QLatin1String("sourceFile")).toString();
            }
            f.firstRow = std::max(1, a.hasAttribute(QLatin1String("firstRow")) ? a.value(QLatin1String("firstRow")).toInt() : 1);
            f.tab = boolAttr(a, "tab", true);
            f.comma = boolAttr(a, "comma", false);
            f.semicolon = boolAttr(a, "semicolon", false);
            f.space = boolAttr(a, "space", false);
            f.consecutive = boolAttr(a, "consecutive", false);
            f.other = a.value(QLatin1String("delimiter")).toString().left(1);
            const QStringView q = a.value(QLatin1String("qualifier"));
            f.qualifier = q == QLatin1String("none") ? QString() : q == QLatin1String("singleQuote") ? QStringLiteral("'") : QStringLiteral("\"");
        } else if (inConnection && sawText && name == QLatin1String("textField")) {
            const QString type = a.value(QLatin1String("type")).toString();
            current.fieldTypes.append(type.isEmpty() ? QStringLiteral("general") : type);
        }
    }
    return out;
}

} // namespace

void attachTextQueries(QXlsx::ZipReader *zipReader, Workbook *wb)
{
    if (zipReader == nullptr) {
        return;
    }
    QXlsx::ZipReader &zip = *zipReader;
    // The connections part, from the workbook's relationships.
    const auto workbookRels = readRels(zip, QStringLiteral("xl/_rels/workbook.xml.rels"));
    QString connectionsPart;
    for (auto it = workbookRels.constBegin(); it != workbookRels.constEnd(); ++it) {
        if (it.value().first.endsWith(QLatin1String("/connections"))) {
            connectionsPart = resolveTarget(QStringLiteral("xl"), it.value().second);
        }
    }
    if (connectionsPart.isEmpty()) {
        return;
    }
    const QMap<int, TextQuery> byId = parseTextConnections(zip.fileData(connectionsPart));
    if (byId.isEmpty()) {
        return;
    }
    QSet<int> attached;
    for (qint32 s = 0; s < wb->sheetCount(); ++s) {
        QList<TableSpec> tables = wb->sheetAt(s).tables();
        bool changed = false;
        for (TableSpec &table : tables) {
            if (table.sourcePart.isEmpty()) {
                continue;
            }
            const int slash = table.sourcePart.lastIndexOf(QLatin1Char('/'));
            const QString ownerDir = table.sourcePart.left(slash);
            const QString relsPath = ownerDir + QStringLiteral("/_rels") + table.sourcePart.mid(slash) + QStringLiteral(".rels");
            const auto rels = readRels(zip, relsPath);
            for (auto rel = rels.constBegin(); rel != rels.constEnd(); ++rel) {
                if (!rel.value().first.endsWith(QLatin1String("/queryTable"))) {
                    continue;
                }
                const QByteArray xml = zip.fileData(resolveTarget(ownerDir, rel.value().second));
                QXmlStreamReader reader(xml);
                int connectionId = 0;
                bool headers = true;
                int fields = 0;
                while (!reader.atEnd()) {
                    if (reader.readNext() != QXmlStreamReader::StartElement) {
                        continue;
                    }
                    if (reader.name() == QLatin1String("queryTable")) {
                        connectionId = reader.attributes().value(QLatin1String("connectionId")).toInt();
                        headers = boolAttr(reader.attributes(), "headers", true);
                    } else if (reader.name() == QLatin1String("queryTableField")) {
                        ++fields;
                    }
                }
                if (!byId.contains(connectionId) || attached.contains(connectionId)) {
                    continue;
                }
                TextQuery query = byId.value(connectionId);
                query.format.header = headers;
                query.fieldCount = fields > 0 ? fields : int(table.range.bottomRight.col - table.range.topLeft.col + 1);
                table.queryId = connectionId;
                changed = true;
                attached.insert(connectionId);
                wb->textQueries.append(query);
                wb->source.textConnections.append(connectionId);
            }
        }
        if (changed) {
            wb->sheetAt(s).setTables(tables);
        }
    }
}

} // namespace QindaOffice::Calc::IO
