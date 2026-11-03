// SPDX-License-Identifier: GPL-3.0-or-later
// The elements of xl/styles.xml and of a rich run (xlsx_styles_elements.h,
// M99, D-115).

#include "xlsx_styles_elements.h"

#include "xlsx_xml.h"

#include <QLocale>

namespace QindaOffice::Calc::IO {

QByteArray numberXml(double value)
{
    // The shortest text that reads back as the same double: a tint of
    // 0.39997558519241921 survives a save as written.
    return QByteArray::number(value, 'g', QLocale::FloatingPointShortest);
}

QByteArray argbHex(const Rgb &color)
{
    const QByteArray hex = QByteArray::number((0xFFu << 24) | (quint32(color.r) << 16) | (quint32(color.g) << 8) | color.b, 16)
                               .toUpper();
    return hex.rightJustified(8, '0');
}

QByteArray colorXml(const char *element, const StyleColor &color)
{
    QByteArray out = QByteArrayLiteral("<") + element;
    switch (color.kind) {
    case StyleColor::Kind::Rgb:
        out += QByteArrayLiteral(" rgb=\"") + argbHex(color) + '"';
        break;
    case StyleColor::Kind::Theme:
        out += QByteArrayLiteral(" theme=\"") + QByteArray::number(color.index) + '"';
        if (color.tint != 0.0) {
            out += QByteArrayLiteral(" tint=\"") + numberXml(color.tint) + '"';
        }
        break;
    case StyleColor::Kind::Indexed:
        out += QByteArrayLiteral(" indexed=\"") + QByteArray::number(color.index) + '"';
        break;
    case StyleColor::Kind::Auto:
        out += QByteArrayLiteral(" auto=\"1\"");
        break;
    }
    return out + QByteArrayLiteral("/>");
}

namespace {

QByteArray toggleXml(const char *element, const std::optional<bool> &on, bool run)
{
    if (!on.has_value() || (!*on && !run)) {
        return {};
    }
    return QByteArrayLiteral("<") + element + (*on ? QByteArray() : QByteArrayLiteral(" val=\"0\"")) + QByteArrayLiteral("/>");
}

QByteArray valXml(const char *element, const QByteArray &value)
{
    return QByteArrayLiteral("<") + element + QByteArrayLiteral(" val=\"") + value + QByteArrayLiteral("\"/>");
}

} // namespace

QByteArray fontChildrenXml(const RunFont &font, bool run)
{
    QByteArray out;
    out += toggleXml("b", font.bold, run);
    out += toggleXml("i", font.italic, run);
    out += toggleXml("strike", font.strikeout, run);
    const FontTraits traits = font.traits.value_or(FontTraits());
    out += toggleXml("condense", traits.condense ? std::optional<bool>(true) : std::nullopt, run);
    out += toggleXml("extend", traits.extend ? std::optional<bool>(true) : std::nullopt, run);
    out += toggleXml("outline", traits.outline ? std::optional<bool>(true) : std::nullopt, run);
    out += toggleXml("shadow", traits.shadow ? std::optional<bool>(true) : std::nullopt, run);
    if (font.underline.has_value() && (font.underline->kind() != Underline::None || run)) {
        out += font.underline->kind() == Underline::Single
            ? QByteArrayLiteral("<u/>")
            : valXml("u", QByteArray(underlineName(*font.underline).data(), qsizetype(underlineName(*font.underline).size())));
    }
    if (font.script.has_value() && (*font.script != FontScript::Baseline || run)) {
        out += valXml("vertAlign", *font.script == FontScript::Superscript ? QByteArrayLiteral("superscript")
                                       : *font.script == FontScript::Subscript ? QByteArrayLiteral("subscript")
                                                                               : QByteArrayLiteral("baseline"));
    }
    if (font.size.has_value()) {
        out += valXml("sz", numberXml(*font.size));
    }
    if (font.color.has_value()) {
        out += colorXml("color", *font.color);
    }
    if (font.family.has_value() && !font.family->isEmpty()) {
        out += valXml(run ? "rFont" : "name", xmlAttribute(*font.family));
    }
    if (traits.family > 0) {
        out += valXml("family", QByteArray::number(traits.family));
    }
    if (traits.charset >= 0) {
        out += valXml("charset", QByteArray::number(traits.charset));
    }
    if (!traits.scheme.isEmpty()) {
        out += valXml("scheme", xmlAttribute(traits.scheme));
    }
    return out;
}

namespace {

QByteArray edgeXml(const char *element, const BorderEdge &edge)
{
    if (!edge.visible()) {
        return QByteArrayLiteral("<") + element + QByteArrayLiteral("/>");
    }
    const QLatin1StringView style = borderStyleName(edge.style);
    return QByteArrayLiteral("<") + element + QByteArrayLiteral(" style=\"") + QByteArray(style.data(), qsizetype(style.size()))
        + QByteArrayLiteral("\">")
        + (edge.color.has_value() ? colorXml("color", *edge.color) : QByteArrayLiteral("<color auto=\"1\"/>"))
        + QByteArrayLiteral("</") + element + '>';
}

} // namespace

QByteArray borderXml(const CellBorders &b)
{
    return QByteArrayLiteral("<border") + (b.diagonalUp ? QByteArrayLiteral(" diagonalUp=\"1\"") : QByteArray())
        + (b.diagonalDown ? QByteArrayLiteral(" diagonalDown=\"1\"") : QByteArray()) + '>' + edgeXml("left", b.left)
        + edgeXml("right", b.right) + edgeXml("top", b.top) + edgeXml("bottom", b.bottom) + edgeXml("diagonal", b.diagonal)
        + QByteArrayLiteral("</border>");
}

QByteArray fillXml(const CellStyle &style)
{
    if (style.gradient.has_value()) {
        const GradientFill &g = *style.gradient;
        QByteArray out = QByteArrayLiteral("<fill><gradientFill");
        if (g.path) {
            out += QByteArrayLiteral(" type=\"path\"");
        }
        if (g.degree != 0.0) {
            out += QByteArrayLiteral(" degree=\"") + numberXml(g.degree) + '"';
        }
        for (const auto &[name, value] : {std::pair{"left", g.left}, std::pair{"right", g.right}, std::pair{"top", g.top},
                                          std::pair{"bottom", g.bottom}}) {
            if (value != 0.0) {
                out += ' ' + QByteArray(name) + QByteArrayLiteral("=\"") + numberXml(value) + '"';
            }
        }
        out += '>';
        for (const GradientStop &stop : g.stops) {
            out += QByteArrayLiteral("<stop position=\"") + numberXml(stop.position) + QByteArrayLiteral("\">")
                + colorXml("color", stop.color) + QByteArrayLiteral("</stop>");
        }
        return out + QByteArrayLiteral("</gradientFill></fill>");
    }
    const bool plain = style.pattern == FillPattern::Solid && !style.bg.has_value();
    if (plain || style.pattern == FillPattern::None) {
        return QByteArrayLiteral("<fill><patternFill patternType=\"none\"/></fill>");
    }
    const QLatin1StringView name = fillPatternName(style.pattern);
    QByteArray out = QByteArrayLiteral("<fill><patternFill patternType=\"") + QByteArray(name.data(), qsizetype(name.size()))
        + QByteArrayLiteral("\">");
    if (style.bg.has_value()) {
        out += colorXml("fgColor", *style.bg);
    }
    if (style.patternBg.has_value()) {
        out += colorXml("bgColor", *style.patternBg);
    } else if (style.pattern == FillPattern::Solid) {
        out += QByteArrayLiteral("<bgColor indexed=\"64\"/>"); // Excel's "automatic" paper under a solid fill
    }
    return out + QByteArrayLiteral("</patternFill></fill>");
}

QByteArray alignmentXml(const CellStyle &s)
{
    static const char *const horizontal[] = {"general", "center", "right", "fill", "left", "justify", "centerContinuous", "distributed"};
    static const char *const vertical[] = {"top", "center", "bottom", "justify", "distributed"};
    QByteArray out;
    if (s.alignment > kAlignGeneral && s.alignment <= kAlignDistributed) {
        out += QByteArrayLiteral(" horizontal=\"") + horizontal[s.alignment] + '"';
    }
    if (s.vAlign != kVAlignBottom && s.vAlign >= kVAlignTop && s.vAlign <= kVAlignDistributed) {
        out += QByteArrayLiteral(" vertical=\"") + vertical[s.vAlign] + '"';
    }
    if (s.rotation != 0) {
        out += QByteArrayLiteral(" textRotation=\"") + QByteArray::number(s.rotation) + '"';
    }
    if (s.wrap) {
        out += QByteArrayLiteral(" wrapText=\"1\"");
    }
    if (s.indent != 0) {
        out += QByteArrayLiteral(" indent=\"") + QByteArray::number(s.indent) + '"';
    }
    if (s.relativeIndent != 0) {
        out += QByteArrayLiteral(" relativeIndent=\"") + QByteArray::number(s.relativeIndent) + '"';
    }
    if (s.justifyLastLine) {
        out += QByteArrayLiteral(" justifyLastLine=\"1\"");
    }
    if (s.shrinkToFit) {
        out += QByteArrayLiteral(" shrinkToFit=\"1\"");
    }
    if (s.readingOrder != 0) {
        out += QByteArrayLiteral(" readingOrder=\"") + QByteArray::number(s.readingOrder) + '"';
    }
    return out.isEmpty() ? QByteArray() : QByteArrayLiteral("<alignment") + out + QByteArrayLiteral("/>");
}

QByteArray protectionXml(const CellStyle &s)
{
    if (s.locked && !s.hiddenFormula) {
        return {};
    }
    return QByteArrayLiteral("<protection") + (s.locked ? QByteArray() : QByteArrayLiteral(" locked=\"0\""))
        + (s.hiddenFormula ? QByteArrayLiteral(" hidden=\"1\"") : QByteArray()) + QByteArrayLiteral("/>");
}

} // namespace QindaOffice::Calc::IO
