// SPDX-License-Identifier: GPL-3.0-or-later
// The <xf> records and cell style names of xl/styles.xml (xlsx_styles_xf.h).

#include "xlsx_styles_xf.h"

#include <QHash>

namespace QindaOffice::Calc::IO {

namespace {

bool flag(const QXmlStreamAttributes &a, QLatin1StringView name, bool fallback)
{
    if (!a.hasAttribute(name)) {
        return fallback;
    }
    const QStringView value = a.value(name);
    return value == QLatin1String("1") || value.compare(QLatin1String("true"), Qt::CaseInsensitive) == 0;
}

} // namespace

XfRecord readXf(QXmlStreamReader &reader)
{
    XfRecord xf;
    const QXmlStreamAttributes a = reader.attributes();
    xf.numFmtId = a.value(QLatin1String("numFmtId")).toInt();
    xf.fontId = a.value(QLatin1String("fontId")).toInt();
    xf.fillId = a.value(QLatin1String("fillId")).toInt();
    xf.borderId = a.value(QLatin1String("borderId")).toInt();
    xf.xfId = a.value(QLatin1String("xfId")).toInt();
    xf.quotePrefix = flag(a, QLatin1StringView("quotePrefix"), false);
    const std::pair<const char *, StyleGroup> applies[] = {{"applyNumberFormat", StyleGroup::Number},
                                                           {"applyAlignment", StyleGroup::Alignment},
                                                           {"applyFont", StyleGroup::Font},
                                                           {"applyBorder", StyleGroup::Border},
                                                           {"applyFill", StyleGroup::Fill},
                                                           {"applyProtection", StyleGroup::Protection}};
    for (const auto &[attribute, group] : applies) {
        if (a.hasAttribute(QLatin1String(attribute)) && !flag(a, QLatin1String(attribute), true)) {
            xf.includes = StyleGroups(xf.includes & ~groupBit(group));
        }
    }
    xf.alignment.vAlign = kVAlignBottom; // the file's default; the painting default (center) is for styleless cells
    while (!reader.atEnd()) {
        const auto token = reader.readNext();
        if (token == QXmlStreamReader::EndElement) {
            break;
        }
        if (token != QXmlStreamReader::StartElement) {
            continue;
        }
        const QXmlStreamAttributes c = reader.attributes();
        CellStyle &s = xf.alignment;
        if (reader.name() == QLatin1String("alignment")) {
            static const QHash<QString, int> horizontal{
                {QStringLiteral("general"), kAlignGeneral}, {QStringLiteral("left"), kAlignLeft},
                {QStringLiteral("center"), kAlignCenter}, {QStringLiteral("right"), kAlignRight},
                {QStringLiteral("fill"), kAlignFill}, {QStringLiteral("justify"), kAlignJustify},
                {QStringLiteral("centerContinuous"), kAlignCenterContinuous},
                {QStringLiteral("distributed"), kAlignDistributed}};
            static const QHash<QString, int> vertical{
                {QStringLiteral("top"), kVAlignTop}, {QStringLiteral("center"), kVAlignCenter},
                {QStringLiteral("bottom"), kVAlignBottom}, {QStringLiteral("justify"), kVAlignJustify},
                {QStringLiteral("distributed"), kVAlignDistributed}};
            s.alignment = horizontal.value(c.value(QLatin1String("horizontal")).toString(), kAlignGeneral);
            s.vAlign = vertical.value(c.value(QLatin1String("vertical")).toString(), kVAlignBottom);
            s.wrap = flag(c, QLatin1StringView("wrapText"), false);
            s.indent = qBound(0, c.value(QLatin1String("indent")).toInt(), 250);
            s.relativeIndent = c.value(QLatin1String("relativeIndent")).toInt();
            s.rotation = c.value(QLatin1String("textRotation")).toInt();
            if (s.rotation < 0 || (s.rotation > 180 && s.rotation != kRotationStacked)) {
                s.rotation = 0;
            }
            s.shrinkToFit = flag(c, QLatin1StringView("shrinkToFit"), false);
            s.readingOrder = qBound(0, c.value(QLatin1String("readingOrder")).toInt(), 2);
            s.justifyLastLine = flag(c, QLatin1StringView("justifyLastLine"), false);
        } else if (reader.name() == QLatin1String("protection")) {
            s.locked = flag(c, QLatin1StringView("locked"), true);
            s.hiddenFormula = flag(c, QLatin1StringView("hidden"), false);
        }
        reader.skipCurrentElement();
    }
    return xf;
}

void nameCellStyles(const QStringList &cellStyleElements, QList<NamedStyle> *styles)
{
    QList<NamedStyle> aliases;
    for (const QString &element : cellStyleElements) {
        QXmlStreamReader cellStyle(element);
        while (!cellStyle.atEnd() && cellStyle.readNext() != QXmlStreamReader::StartElement) {
        }
        if (cellStyle.name() != QLatin1String("cellStyle")) {
            continue;
        }
        const QXmlStreamAttributes a = cellStyle.attributes();
        const int xfId = a.value(QLatin1String("xfId")).toInt();
        if (xfId < 0 || xfId >= styles->size()) {
            continue; // names an xf the part does not have
        }
        NamedStyle *target = &(*styles)[xfId];
        if (!target->name.isEmpty()) {
            aliases.append(*target);
            target = &aliases.last();
        }
        target->name = a.value(QLatin1String("name")).toString();
        target->builtinId = a.hasAttribute(QLatin1String("builtinId")) ? a.value(QLatin1String("builtinId")).toInt() : -1;
        target->iLevel = a.hasAttribute(QLatin1String("iLevel")) ? a.value(QLatin1String("iLevel")).toInt() : -1;
        target->hidden = flag(a, QLatin1StringView("hidden"), false);
        target->customBuiltin = flag(a, QLatin1StringView("customBuiltin"), false);
        const qsizetype ext = element.indexOf(QLatin1String("<extLst"));
        const qsizetype extEnd = element.lastIndexOf(QLatin1String("</extLst>"));
        if (ext >= 0 && extEnd > ext) {
            target->extLst = element.mid(ext, extEnd + 9 - ext);
        }
    }
    *styles += aliases;
}

} // namespace QindaOffice::Calc::IO
