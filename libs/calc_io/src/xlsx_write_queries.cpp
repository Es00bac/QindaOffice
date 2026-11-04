// SPDX-License-Identifier: GPL-3.0-or-later
// Writing Excel's legacy text-query connections and query tables
// (xlsx_queries.h, M108, D-125).

#include "xlsx_queries.h"

#include "xlsx_xml.h"

#include <QRegularExpression>

#include <algorithm>

namespace QindaOffice::Calc::IO {

namespace {

const QString kWorkbookRels = QStringLiteral("xl/_rels/workbook.xml.rels");
const QString kContentTypes = QStringLiteral("[Content_Types].xml");
const QString kConnectionsRel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/connections");
const QString kQueryTableRel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/queryTable");
const QString kConnectionsType = QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.connections+xml");
const QString kQueryTableType = QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.queryTable+xml");
const QString kMain = QStringLiteral("http://schemas.openxmlformats.org/spreadsheetml/2006/main");

QByteArray attr(const char *name, const QString &value)
{
    return QByteArrayLiteral(" ") + name + QByteArrayLiteral("=\"") + xmlAttribute(value) + QByteArrayLiteral("\"");
}

QByteArray flag(const char *name, bool on)
{
    return attr(name, on ? QStringLiteral("1") : QStringLiteral("0"));
}

// The Relationship element of `type` in a .rels part: its Id and Target.
struct Rel {
    QString id;
    QString target;
};

std::optional<Rel> findRelationship(const QByteArray &relsXml, const QString &type)
{
    static const QRegularExpression element(QStringLiteral("<Relationship\\b[^>]*>"));
    const QString text = QString::fromUtf8(relsXml);
    auto it = element.globalMatch(text);
    while (it.hasNext()) {
        const QString tag = it.next().captured(0);
        const auto value = [&tag](const QString &name) {
            const QRegularExpressionMatch m = QRegularExpression(QStringLiteral("\\b%1=\"([^\"]*)\"").arg(name)).match(tag);
            return m.hasMatch() ? m.captured(1) : QString();
        };
        if (value(QStringLiteral("Type")) == type) {
            return Rel{value(QStringLiteral("Id")), value(QStringLiteral("Target"))};
        }
    }
    return std::nullopt;
}

void removeRelationship(QByteArray *relsXml, const QString &id)
{
    QString text = QString::fromUtf8(*relsXml);
    static const QRegularExpression element(QStringLiteral("<Relationship\\b[^>]*>(?:\\s*</Relationship>)?"));
    QString out;
    qsizetype last = 0;
    auto it = element.globalMatch(text);
    while (it.hasNext()) {
        const QRegularExpressionMatch m = it.next();
        if (m.captured(0).contains(QStringLiteral("Id=\"%1\"").arg(id))) {
            out += QStringView(text).mid(last, m.capturedStart() - last);
            last = m.capturedEnd();
        }
    }
    out += QStringView(text).mid(last);
    *relsXml = out.toUtf8();
}

void removeOverride(QByteArray *types, const QString &partName)
{
    QString text = QString::fromUtf8(*types);
    text.remove(QRegularExpression(QStringLiteral("<Override\\b[^>]*PartName=\"%1\"[^>]*/>").arg(QRegularExpression::escape(partName))));
    *types = text.toUtf8();
}

QString partOf(const QString &target)
{
    return target.startsWith(QLatin1Char('/')) ? target.mid(1) : QStringLiteral("xl/") + target;
}

// The <connection> elements of a connections part: id and the span in the text.
struct Span {
    int id = 0;
    qsizetype start = 0;
    qsizetype end = 0;
};

QList<Span> connectionSpans(const QString &xml)
{
    QList<Span> spans;
    static const QRegularExpression open(QStringLiteral("<connection\\s[^>]*?(/?)>"));
    auto it = open.globalMatch(xml);
    while (it.hasNext()) {
        const QRegularExpressionMatch m = it.next();
        Span span;
        const QRegularExpressionMatch id = QRegularExpression(QStringLiteral("\\bid=\"(\\d+)\"")).match(m.captured(0));
        span.id = id.hasMatch() ? id.captured(1).toInt() : 0;
        span.start = m.capturedStart();
        span.end = m.capturedEnd();
        if (m.captured(1).isEmpty()) {
            const qsizetype close = xml.indexOf(QLatin1String("</connection>"), m.capturedEnd());
            if (close < 0) {
                continue;
            }
            span.end = close + QStringLiteral("</connection>").size();
        }
        spans.append(span);
    }
    return spans;
}

} // namespace

QByteArray textConnectionXml(const TextQuery &query, int fileId)
{
    const TextFormat &f = query.format;
    QByteArray xml = QByteArrayLiteral("<connection") + attr("id", QString::number(fileId)) + attr("name", query.name);
    if (!query.description.isEmpty()) {
        xml += attr("description", query.description);
    }
    xml += attr("type", QStringLiteral("6")) + attr("refreshedVersion", QStringLiteral("6")) + flag("background", true) + flag("saveData", true);
    if (query.refreshOnOpen) {
        xml += flag("refreshOnLoad", true);
    }
    if (query.refreshMinutes > 0) {
        xml += attr("interval", QString::number(query.refreshMinutes));
    }
    xml += QByteArrayLiteral("><textPr") + attr("prompt", QStringLiteral("0")) + attr("codePage", QString::number(f.codePage))
        + attr("sourceFile", query.sourceFile);
    if (f.firstRow != 1) {
        xml += attr("firstRow", QString::number(f.firstRow));
    }
    xml += flag("tab", f.tab) + flag("comma", f.comma) + flag("semicolon", f.semicolon) + flag("space", f.space);
    if (f.consecutive) {
        xml += flag("consecutive", true);
    }
    xml += attr("qualifier", f.qualifier == QLatin1String("\"") ? QStringLiteral("doubleQuote")
                              : f.qualifier == QLatin1String("'") ? QStringLiteral("singleQuote") : QStringLiteral("none"));
    if (!f.other.isEmpty()) {
        xml += attr("delimiter", f.other.left(1));
    }
    const int fields = std::max<int>(1, query.fieldTypes.isEmpty() ? query.fieldCount : int(query.fieldTypes.size()));
    xml += QByteArrayLiteral("><textFields") + attr("count", QString::number(fields)) + QByteArrayLiteral(">");
    for (int i = 0; i < fields; ++i) {
        const QString type = query.fieldTypes.value(i, QStringLiteral("general"));
        xml += QByteArrayLiteral("<textField") + (type == QLatin1String("general") ? QByteArray() : attr("type", type))
            + QByteArrayLiteral("/>");
    }
    return xml + QByteArrayLiteral("</textFields></textPr></connection>");
}

QByteArray queryTableXml(const TextQuery &query, int fileId, const QStringList &fieldNames)
{
    QByteArray xml = QByteArrayLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<queryTable xmlns=\"")
        + kMain.toUtf8() + QByteArrayLiteral("\"") + attr("name", query.name) + attr("connectionId", QString::number(fileId))
        + attr("autoFormatId", QStringLiteral("16")) + flag("applyNumberFormats", false) + flag("applyBorderFormats", false)
        + flag("applyFontFormats", false) + flag("applyPatternFormats", false) + flag("applyAlignmentFormats", false)
        + flag("applyWidthHeightFormats", false);
    if (!query.format.header) {
        xml += flag("headers", false);
    }
    xml += QByteArrayLiteral("><queryTableRefresh") + attr("nextId", QString::number(fieldNames.size() + 1))
        + QByteArrayLiteral("><queryTableFields") + attr("count", QString::number(fieldNames.size())) + QByteArrayLiteral(">");
    for (qsizetype i = 0; i < fieldNames.size(); ++i) {
        xml += QByteArrayLiteral("<queryTableField") + attr("id", QString::number(i + 1)) + attr("name", fieldNames.at(i))
            + attr("tableColumnId", QString::number(i + 1)) + QByteArrayLiteral("/>");
    }
    return xml + QByteArrayLiteral("</queryTableFields></queryTableRefresh></queryTable>");
}

bool writeTextQueries(QHash<QString, QByteArray> *parts, const PatchManifest &manifest, const Ooxml::Package *carried, QString *error)
{
    Q_UNUSED(carried)
    const QSet<int> dropped(manifest.source.textConnections.cbegin(), manifest.source.textConnections.cend());
    if (manifest.textQueries.isEmpty() && dropped.isEmpty()) {
        return true;
    }
    QByteArray workbookRels = parts->value(kWorkbookRels);
    QByteArray types = parts->value(kContentTypes);

    // The carried connections part, less the connections the model took over.
    QString partName = QStringLiteral("xl/connections.xml");
    QString xml;
    QString relId;
    bool carriedPart = false;
    if (const std::optional<Rel> rel = findRelationship(workbookRels, kConnectionsRel)) {
        const QString name = partOf(rel->target);
        if (parts->contains(name)) {
            partName = name;
            relId = rel->id;
            xml = QString::fromUtf8(parts->value(name));
            carriedPart = true;
        }
    }
    QSet<int> kept;
    if (carriedPart) {
        const QList<Span> spans = connectionSpans(xml);
        for (auto it = spans.crbegin(); it != spans.crend(); ++it) {
            if (dropped.contains(it->id)) {
                xml.remove(it->start, it->end - it->start);
            }
        }
        for (const Span &span : connectionSpans(xml)) {
            kept.insert(span.id);
        }
    }
    int nextId = kept.isEmpty() ? 0 : *std::max_element(kept.cbegin(), kept.cend());

    // The model's queries: a connection each, a query table each, wired from the table part.
    QString connections;
    QHash<QString, QByteArray> added;
    for (const TextQuery &query : manifest.textQueries) {
        QString tablePart;
        for (auto it = parts->constBegin(); it != parts->constEnd(); ++it) {
            if (it.key().startsWith(QLatin1String("xl/tables/table")) && it.key().endsWith(QLatin1String(".xml"))) {
                static const QRegularExpression tag(QStringLiteral("<table\\b[^>]*>"));
                const QString head = tag.match(QString::fromUtf8(it.value())).captured(0);
                if (head.contains(QStringLiteral("tableType=\"queryTable\"")) && head.contains(QStringLiteral("connectionId=\"%1\"").arg(query.id))) {
                    tablePart = it.key();
                    break;
                }
            }
        }
        if (tablePart.isEmpty()) {
            continue; // its table is gone: no connection to write
        }
        const int fileId = ++nextId;
        QString table = QString::fromUtf8(parts->value(tablePart));
        table.replace(QStringLiteral("connectionId=\"%1\"").arg(query.id), QStringLiteral("connectionId=\"%1\"").arg(fileId));
        // The field names are the table's column names.
        QStringList names;
        static const QRegularExpression column(QStringLiteral("<tableColumn\\b[^>]*queryTableFieldId=\"\\d+\"[^>]*>"));
        auto columns = column.globalMatch(table);
        while (columns.hasNext()) {
            const QRegularExpressionMatch nameMatch = QRegularExpression(QStringLiteral("\\bname=\"([^\"]*)\"")).match(columns.next().captured(0));
            QString raw = nameMatch.captured(1);
            raw.replace(QStringLiteral("&amp;"), QStringLiteral("&")).replace(QStringLiteral("&lt;"), QStringLiteral("<"))
                .replace(QStringLiteral("&gt;"), QStringLiteral(">")).replace(QStringLiteral("&quot;"), QStringLiteral("\""));
            names.append(raw);
        }
        parts->insert(tablePart, table.toUtf8());
        int number = 1;
        while (parts->contains(QStringLiteral("xl/queryTables/queryTable%1.xml").arg(number)) || added.contains(QStringLiteral("xl/queryTables/queryTable%1.xml").arg(number))) {
            ++number;
        }
        const QString queryPart = QStringLiteral("xl/queryTables/queryTable%1.xml").arg(number);
        added.insert(queryPart, queryTableXml(query, fileId, names));
        const QString relsPath = QStringLiteral("xl/tables/_rels/") + tablePart.mid(tablePart.lastIndexOf(QLatin1Char('/')) + 1) + QStringLiteral(".rels");
        QByteArray tableRels = parts->value(relsPath);
        if (appendRelationship(&tableRels, kQueryTableRel, QStringLiteral("../queryTables/queryTable%1.xml").arg(number)).isEmpty()) {
            if (error != nullptr) {
                *error = QStringLiteral("post-pass: broken rels part %1").arg(relsPath);
            }
            return false;
        }
        parts->insert(relsPath, tableRels);
        appendContentTypeOverride(&types, QLatin1Char('/') + queryPart, kQueryTableType);
        connections += QString::fromUtf8(textConnectionXml(query, fileId));
    }
    for (auto it = added.constBegin(); it != added.constEnd(); ++it) {
        parts->insert(it.key(), it.value());
    }

    // The connections part: the ones that stayed and the new ones, or none.
    const bool remaining = !kept.isEmpty();
    if (!remaining && connections.isEmpty()) {
        if (carriedPart) {
            parts->remove(partName);
            removeRelationship(&workbookRels, relId);
            removeOverride(&types, QLatin1Char('/') + partName);
        }
    } else {
        if (remaining) {
            const qsizetype close = xml.lastIndexOf(QLatin1String("</connections>"));
            if (close < 0) {
                if (error != nullptr) {
                    *error = QStringLiteral("post-pass: no </connections> in %1").arg(partName);
                }
                return false;
            }
            xml.insert(close, connections);
        } else {
            xml = QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<connections xmlns=\"%1\">%2</connections>")
                      .arg(kMain, connections);
        }
        parts->insert(partName, xml.toUtf8());
        if (!carriedPart) {
            if (appendRelationship(&workbookRels, kConnectionsRel, QStringLiteral("connections.xml")).isEmpty()) {
                if (error != nullptr) {
                    *error = QStringLiteral("post-pass: broken rels part %1").arg(kWorkbookRels);
                }
                return false;
            }
            appendContentTypeOverride(&types, QLatin1Char('/') + partName, kConnectionsType);
        }
    }
    parts->insert(kWorkbookRels, workbookRels);
    parts->insert(kContentTypes, types);
    return true;
}

} // namespace QindaOffice::Calc::IO
