// SPDX-License-Identifier: GPL-3.0-or-later
#include "xlsx_cf_theme.h"
#include "cond_theme.h"
#include "xlsx_parts.h"
#include "ooxml_xml.h"
namespace QindaOffice::Calc::IO::Rules {
namespace {
void remember(CondFormatRule &rule, const QString &key, const QXmlStreamAttributes &attributes, const ThemePalette &palette)
{
    rule.themeColors.remove(key);
    bool ok = false; const int index = attributes.value(QLatin1String("theme")).toInt(&ok);
    const auto color = colorFromAttributes(attributes, palette);
    const auto current = conditionalRuleColor(rule, key);
    if (!ok || index < 0 || !color || color != current) return;
    rule.themeColors.insert(key, StyleColor::theme(index, attributes.value(QLatin1String("tint")).toDouble(), *color));
}
QXmlStreamAttributes attributes(const Ooxml::XmlElement *element)
{
    QXmlStreamAttributes out;
    if (element) for (const auto &attribute : element->attributes)
        if (attribute.ns.isEmpty()) out.append(attribute.name, attribute.value);
    return out;
}
void bar(CondFormatRule &rule, const RawNode &node, const ThemePalette &palette)
{
    const QMap<QString, QString> keys{{QStringLiteral("color"), QStringLiteral("bar")},
        {QStringLiteral("fillColor"), QStringLiteral("bar")}, {QStringLiteral("borderColor"), QStringLiteral("border")},
        {QStringLiteral("negativeFillColor"), QStringLiteral("negative")},
        {QStringLiteral("negativeBorderColor"), QStringLiteral("negativeBorder")}, {QStringLiteral("axisColor"), QStringLiteral("axis")}};
    for (const auto &child : node.children) if (keys.contains(child.name)) remember(rule, keys.value(child.name), child.attributes, palette);
    if (rule.bar.border && node.child(u"borderColor") == nullptr) {
        if (const auto reference = conditionalThemeColor(rule, u"bar")) rule.themeColors.insert(QStringLiteral("border"), *reference);
    }
}
void colorNode(Ooxml::XmlElement *element, const StyleColor &color)
{
    if (!element) return;
    for (const auto key : {u"rgb", u"indexed", u"auto", u"theme", u"tint"}) element->removeAttribute({}, key);
    element->setAttribute({}, QStringLiteral("theme"), QString::number(color.index));
    if (color.tint != 0) element->setAttribute({}, QStringLiteral("tint"), QString::number(color.tint, 'g', 17));
}
}
void captureCfThemeColors(CondFormatRule &rule, const RawNode &node, const RuleContext &context)
{
    rule.themeColorsInitialized = true;
    if (rule.dxfId >= 0 && rule.dxfId < context.dxfs.size()) {
        const auto root = Ooxml::parseFragment(context.dxfs.at(rule.dxfId));
        const auto *font = root ? root->child(root->ns, u"font") : nullptr;
        remember(rule, QStringLiteral("foreground"), attributes(font ? font->child(font->ns, u"color") : nullptr), context.palette);
        const auto *fill = root ? root->child(root->ns, u"fill") : nullptr;
        const auto *pattern = fill ? fill->child(fill->ns, u"patternFill") : nullptr;
        const auto *background = pattern ? pattern->child(pattern->ns, u"bgColor") : nullptr;
        if (!colorFromAttributes(attributes(background), context.palette)) background = pattern ? pattern->child(pattern->ns, u"fgColor") : nullptr;
        remember(rule, QStringLiteral("background"), attributes(background), context.palette);
    }
    if (const auto *scale = node.child(u"colorScale")) {
        int index = 0;
        for (const auto &child : scale->children) if (child.name == u"color")
            remember(rule, QStringLiteral("scale%1").arg(index++), child.attributes, context.palette);
    }
    if (const auto *data = node.child(u"dataBar")) bar(rule, *data, context.palette);
    if (!rule.x14Id.isEmpty() && node.ns != QString(kX14Ns) && context.twin) {
        const RawNode *partner = nullptr;
        if (context.twin(rule.x14Id, &partner) == TwinLookup::Usable && partner)
            if (const auto *data = partner->child(u"dataBar")) bar(rule, *data, context.palette);
    }
}
bool dxfThemeColorsMatch(const QString &xml, const CondFormatRule &rule)
{
    const auto root = Ooxml::parseFragment(xml);
    if (!root) return false;
    const auto match = [](const Ooxml::XmlElement *element, const StyleColor &reference) {
        if (!element) return false;
        bool ok = false; const int index = element->attr(u"theme").toInt(&ok);
        return ok && index == reference.index && element->attr(u"tint").toDouble() == reference.tint;
    };
    if (const auto reference = conditionalThemeColor(rule, u"foreground")) {
        const auto *font = root->child(root->ns, u"font");
        if (!match(font ? font->child(font->ns, u"color") : nullptr, *reference)) return false;
    }
    if (const auto reference = conditionalThemeColor(rule, u"background")) {
        const auto *fill = root->child(root->ns, u"fill");
        const auto *pattern = fill ? fill->child(fill->ns, u"patternFill") : nullptr;
        const auto *color = pattern ? pattern->child(pattern->ns, u"bgColor") : nullptr;
        if (!color && pattern) color = pattern->child(pattern->ns, u"fgColor");
        if (!match(color, *reference)) return false;
    }
    return true;
}
QByteArray restoreDxfThemeColors(const QByteArray &xml, const CondFormatRule &rule)
{
    const auto foreground = conditionalThemeColor(rule, u"foreground"), background = conditionalThemeColor(rule, u"background");
    if (!foreground && !background) return xml;
    const auto root = Ooxml::parseXml(xml); if (!root) return xml;
    if (foreground) if (auto *font = root->child(root->ns, u"font")) colorNode(font->child(font->ns, u"color"), *foreground);
    if (background) if (auto *fill = root->child(root->ns, u"fill")) if (auto *pattern = fill->child(fill->ns, u"patternFill")) {
        auto *color = pattern->child(pattern->ns, u"bgColor");
        if (!color) color = pattern->child(pattern->ns, u"fgColor");
        colorNode(color, *background);
    }
    return Ooxml::serializeFragment(*root).toUtf8();
}
}
