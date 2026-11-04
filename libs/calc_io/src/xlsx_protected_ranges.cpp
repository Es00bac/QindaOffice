// SPDX-License-Identifier: GPL-3.0-or-later
#include "xlsx_protected_ranges.h"
#include "xlsx_rules_internal.h"
#include "xlsx_text.h"
#include "sheet.h"
#include "workbook.h"
#include "ooxml_xml.h"
#include "ooxml_namespaces.h"
#include "ooxml_package.h"
#include <QCoreApplication>
#include <QSet>
namespace QindaOffice::Calc::IO {
namespace {
namespace Ooxml = QindaOffice::Ooxml;
const QString sml = QString::fromUtf16(Ooxml::Ns::S);
const QString x14 = QStringLiteral("http://schemas.microsoft.com/office/spreadsheetml/2009/9/main");
const QString xm = QStringLiteral("http://schemas.microsoft.com/office/excel/2006/main");
ProtectedRange read(const Ooxml::XmlElement &node)
{
    ProtectedRange range;
    range.name = decodeXString(node.attr(u"name"));
    range.algorithmName = decodeXString(node.attr(u"algorithmName"));
    range.hashValue = node.attr(u"hashValue");
    range.saltValue = node.attr(u"saltValue");
    bool spinOk = false;
    const auto spin = node.attr(u"spinCount").toLongLong(&spinOk);
    const bool strong = node.hasAttribute({}, u"algorithmName") || node.hasAttribute({}, u"hashValue")
        || node.hasAttribute({}, u"saltValue") || node.hasAttribute({}, u"spinCount");
    range.spinCount = strong ? (spinOk && spin >= 0 && spin <= 10000000 ? qint32(spin) : -1) : 0;
    range.legacyHash = node.attr(u"password");
    range.securityDescriptor = node.attr(u"securityDescriptor");
    range.sourceXml = Ooxml::serializeDocument(node);
    const auto *reference = node.child(xm, u"sqref");
    const auto sqref = node.ns == x14 ? (reference ? reference->text() : QString()) : node.attr(u"sqref");
    QString normalized = sqref.simplified(); // ST_Sqref whitespace, not just literal spaces
    range.areas = Rules::parseSqref(normalized);
    range.referencesKnown = !range.areas.isEmpty();
    for (const auto &area : range.areas) if (!area.isValid() || area.bottomRight.row >= Sheet::kMaxRows || area.bottomRight.col >= Sheet::kMaxCols)
        range.referencesKnown = false;
    if (!range.referencesKnown) { range.areas.clear(); range.unreadReference = sqref; }
    return range;
}
void collect(const Ooxml::XmlElement &node, QList<ProtectedRange> *out, int depth = 0)
{
    if (depth > 128) return;
    if ((node.ns == sml || node.ns == x14) && node.name == QLatin1String("protectedRanges")) {
        for (const auto *child : node.elements(node.ns, u"protectedRange")) out->append(read(*child));
        return;
    }
    for (const auto *child : node.elements()) collect(*child, out, depth + 1);
}
}
void readProtectedRanges(const QByteArray &sheetXml, Sheet *sheet)
{
    const auto root = Ooxml::parseXml(sheetXml);
    QList<ProtectedRange> ranges;
    if (root) collect(*root, &ranges);
    sheet->setProtectedRanges(std::move(ranges));
    sheet->setProtectedRangesInitialized(bool(root));
}
void hydrateProtectedRanges(Workbook *book, QStringList *warnings)
{
    const auto package = Ooxml::Package::fromData(book->source.carried);
    for (int s = 0; s < book->sheetCount(); ++s) {
        auto &sheet = book->sheetAt(s);
        if (sheet.protectedRangesInitialized()) continue;
        if (sheet.source().part.isEmpty()) { sheet.setProtectedRanges({}); continue; }
        const auto xml = package ? package->data(sheet.source().part) : QByteArray{};
        if (!Ooxml::parseXml(xml)) {
            if (warnings) warnings->append(QCoreApplication::translate("ProtectedRange", "Edit-range definitions on “%1” could not be recovered from the source package. Saving is blocked until they can be recovered.").arg(sheet.name()));
            continue;
        }
        Sheet source(sheet.name());
        readProtectedRanges(xml, &source);
        sheet.setProtectedRanges(mapProtectedRanges(source.protectedRanges(), [&](const CellRange &area) {
            const auto moved = mapSourceRange(sheet.source().steps, area);
            return moved ? QList<CellRange>{*moved} : QList<CellRange>{};
        }));
    }
}
QByteArray protectedRangesXml(const Sheet &sheet)
{
    if (sheet.protectedRanges().isEmpty()) return {};
    Ooxml::XmlElement container(sml, QStringLiteral("protectedRanges"));
    static const QSet<QString> modelled{QStringLiteral("name"), QStringLiteral("sqref"), QStringLiteral("password"),
        QStringLiteral("algorithmName"), QStringLiteral("hashValue"), QStringLiteral("saltValue"),
        QStringLiteral("spinCount"), QStringLiteral("securityDescriptor")};
    for (const auto &range : sheet.protectedRanges()) {
        auto node = Ooxml::parseXml(range.sourceXml);
        if (!node) node = std::make_shared<Ooxml::XmlElement>(sml, QStringLiteral("protectedRange"));
        node->ns = sml;
        node->name = QStringLiteral("protectedRange");
        // Both representations have the same attributes. Convert x14's
        // child reference to standard sqref; preserve unrelated XML/ACLs.
        node->removeChildren(xm, u"sqref");
        auto attributes = node->attributes;
        node->attributes.clear();
        for (const auto &attribute : attributes) if (!attribute.ns.isEmpty() || !modelled.contains(attribute.name)) node->attributes.append(attribute);
        node->setAttribute({}, QStringLiteral("name"), encodeXString(range.name));
        node->setAttribute({}, QStringLiteral("sqref"), range.referencesKnown ? Rules::sqrefText(range.areas) : range.unreadReference);
        const auto attribute = [&](const QString &name, const QString &value) { if (!value.isEmpty()) node->setAttribute({}, name, value); };
        attribute(QStringLiteral("algorithmName"), encodeXString(range.algorithmName));
        attribute(QStringLiteral("hashValue"), range.hashValue);
        attribute(QStringLiteral("saltValue"), range.saltValue);
        attribute(QStringLiteral("password"), range.legacyHash);
        attribute(QStringLiteral("securityDescriptor"), range.securityDescriptor);
        if (!range.algorithmName.isEmpty() || !range.hashValue.isEmpty() || !range.saltValue.isEmpty() || range.spinCount != 0) {
            // Keep a malformed source's spin spelling for honest preservation;
            // authentication refuses it instead of normalising it to zero.
            const auto old = Ooxml::parseXml(range.sourceXml);
            node->setAttribute({}, QStringLiteral("spinCount"), range.spinCount < 0 && old ? old->attr(u"spinCount") : QString::number(range.spinCount));
        }
        container.appendElement(std::move(node));
    }
    return Ooxml::serializeFragment(container).toUtf8();
}
} // namespace QindaOffice::Calc::IO
