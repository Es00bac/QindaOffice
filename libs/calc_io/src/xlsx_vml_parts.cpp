// SPDX-License-Identifier: GPL-3.0-or-later
#include "xlsx_vml_parts.h"
#include "xlsx_carry_xml.h"
#include "ooxml_namespaces.h"
#include <QCoreApplication>
#include <QMap>
#include <QRegularExpression>
#include <QXmlStreamReader>
#include <algorithm>
namespace QindaOffice::Calc::IO::Carry {
namespace {
const QString vml = QStringLiteral("urn:schemas-microsoft-com:vml");
const QString office = QStringLiteral("urn:schemas-microsoft-com:office:office");
const QString excel = QStringLiteral("urn:schemas-microsoft-com:office:excel");
QString tr(const char *text) { return QCoreApplication::translate("CalcVml", text); }
QString shapeNumber(const QString &id)
{
    static const QRegularExpression pattern(QStringLiteral("^_x0000_s([0-9]+)$"));
    return pattern.match(id).captured(1);
}
bool object(QStringView name)
{
    static const QStringList names{QStringLiteral("group"), QStringLiteral("shape"), QStringLiteral("rect"),
        QStringLiteral("roundrect"), QStringLiteral("oval"), QStringLiteral("line"), QStringLiteral("polyline"),
        QStringLiteral("curve"), QStringLiteral("arc"), QStringLiteral("image")};
    return names.contains(name);
}
}
VmlParts vmlParts(const QString &xml)
{
    VmlParts out;
    QXmlStreamReader reader(xml);
    QList<QMap<QString, QString>> scopes;
    int captureDepth = -1;
    qsizetype begin = -1, openingEnd = -1;
    QString kind, id;
    bool note = false;
    QMap<QString, QString> namespaces;
    QStringList ids;
    QSet<QString> types;
    while (!reader.atEnd()) {
        const auto token = reader.readNext();
        if (token == QXmlStreamReader::DTD) { out.error = tr("A legacy drawing contains an unsupported DTD."); return out; }
        if (token == QXmlStreamReader::StartElement) {
            auto scope = scopes.isEmpty() ? QMap<QString, QString>{} : scopes.last();
            for (const auto &ns : reader.namespaceDeclarations()) scope.insert(ns.prefix().toString(), ns.namespaceUri().toString());
            scopes.append(scope);
            if (captureDepth < 0 && reader.namespaceUri() == vml && (object(reader.name()) || reader.name() == QLatin1String("shapetype"))) {
                captureDepth = int(scopes.size());
                openingEnd = reader.characterOffset();
                begin = xml.lastIndexOf(QLatin1Char('<'), openingEnd - 1);
                kind = reader.name().toString();
                id = reader.attributes().value(QLatin1String("id")).toString();
                namespaces = scope;
                note = false;
                ids.clear(); types.clear();
            }
            if (captureDepth >= 0) {
                const auto number = shapeNumber(reader.attributes().value(QLatin1String("id")).toString());
                if (!number.isEmpty() && !ids.contains(number)) ids.append(number);
                const auto type = reader.attributes().value(QLatin1String("type")).toString();
                if (type.startsWith(QLatin1Char('#'))) types.insert(type.mid(1));
                if (kind != QLatin1String("group") && reader.namespaceUri() == excel && reader.name() == QLatin1String("ClientData")
                    && reader.attributes().value(QLatin1String("ObjectType")) == QLatin1String("Note")) note = true;
            }
        } else if (token == QXmlStreamReader::EndElement) {
            if (captureDepth == scopes.size()) {
                const auto end = reader.characterOffset();
                if (begin < 0 || end < openingEnd || end > xml.size()) { out.error = tr("A legacy drawing has invalid object boundaries."); return out; }
                auto fragment = xml.mid(begin, end - begin);
                auto opening = fragment.left(openingEnd - begin);
                for (auto it = namespaces.cbegin(); it != namespaces.cend(); ++it) {
                    const auto attribute = it.key().isEmpty() ? QStringLiteral("xmlns") : QStringLiteral("xmlns:") + it.key();
                    if (!it.value().isEmpty() && tagAttribute(opening, attribute).isEmpty()) opening = withTagAttribute(opening, attribute, it.value());
                }
                fragment.replace(0, openingEnd - begin, opening);
                if (kind == QLatin1String("shapetype")) out.types.insert(id, fragment);
                else if (!note) {
                    out.objects.append(fragment);
                    out.typeRefs.unite(types);
                    for (const auto &number : ids) if (!out.shapeIds.contains(number)) out.shapeIds.append(number);
                }
                captureDepth = -1;
            }
            if (!scopes.isEmpty()) scopes.removeLast();
        }
    }
    if (reader.hasError()) out.error = tr("A legacy drawing is malformed: %1").arg(reader.errorString());
    return out;
}
std::optional<QString> rewriteVmlObject(const QString &xml, const QHash<QString, QString> &ids,
    const std::function<QString(const QString &)> &copyRelationship, QString *error)
{
    struct Edit { qsizetype start, length; QString text; };
    QList<Edit> edits;
    QXmlStreamReader reader(xml);
    while (!reader.atEnd()) {
        if (reader.readNext() != QXmlStreamReader::StartElement) continue;
        const auto end = reader.characterOffset();
        const auto start = xml.lastIndexOf(QLatin1Char('<'), end - 1);
        if (start < 0) { if (error) *error = tr("A legacy object has invalid XML boundaries."); return std::nullopt; }
        auto tag = xml.mid(start, end - start);
        const auto original = tag;
        for (const auto &attribute : reader.attributes()) {
            const auto value = attribute.value().toString();
            QString replacement = value;
            if ((attribute.namespaceUri() == office && attribute.name() == QLatin1String("relid"))
                || (attribute.namespaceUri() == QStringView(Ooxml::Ns::R) && (attribute.name() == QLatin1String("id")
                    || attribute.name() == QLatin1String("embed") || attribute.name() == QLatin1String("link")))) {
                const auto copied = copyRelationship(value);
                if (!copied.isEmpty()) replacement = copied;
            } else if ((reader.namespaceUri() == vml && object(reader.name()) && attribute.namespaceUri().isEmpty() && attribute.name() == QLatin1String("id"))
                || (attribute.namespaceUri() == office && attribute.name() == QLatin1String("spid"))) {
                // AGENT-GUARD: opaque attributes and user captions may contain
                // the same string as an id. Only actual identities/references
                // participate in the shape-id map.
                const auto number = shapeNumber(value.startsWith(QLatin1Char('#')) ? value.mid(1) : value);
                if (ids.contains(number)) replacement = (value.startsWith(QLatin1Char('#')) ? QStringLiteral("#") : QString()) + QStringLiteral("_x0000_s") + ids.value(number);
            }
            if (replacement != value) tag = withTagAttribute(tag, attribute.qualifiedName().toString(), replacement);
        }
        if (tag != original) edits.append({start, end - start, tag});
    }
    if (reader.hasError()) { if (error) *error = reader.errorString(); return std::nullopt; }
    QString out = xml;
    for (auto it = edits.crbegin(); it != edits.crend(); ++it) out.replace(it->start, it->length, it->text);
    return out;
}
} // namespace QindaOffice::Calc::IO::Carry
