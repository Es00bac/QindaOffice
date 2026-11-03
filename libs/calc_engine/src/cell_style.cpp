// SPDX-License-Identifier: GPL-3.0-or-later
#include "cell_style.h"

#include <QHash>

#include <array>

namespace QindaOffice::Calc {

// ---- colours -------------------------------------------------------------

StyleColor StyleColor::theme(int slot, double tint, const Rgb &resolved)
{
    StyleColor color(resolved);
    color.kind = Kind::Theme;
    color.index = qint16(slot);
    color.tint = tint;
    return color;
}

StyleColor StyleColor::indexed(int entry, const Rgb &resolved)
{
    StyleColor color(resolved);
    color.kind = Kind::Indexed;
    color.index = qint16(entry);
    return color;
}

StyleColor StyleColor::automatic(const Rgb &resolved)
{
    StyleColor color(resolved);
    color.kind = Kind::Auto;
    return color;
}

// ---- names the file spells ------------------------------------------------

namespace {

constexpr std::array<QLatin1StringView, kBorderStyleCount> kBorderNames{
    QLatin1StringView("none"),         QLatin1StringView("thin"),         QLatin1StringView("medium"),
    QLatin1StringView("dashed"),       QLatin1StringView("dotted"),       QLatin1StringView("thick"),
    QLatin1StringView("double"),       QLatin1StringView("hair"),         QLatin1StringView("mediumDashed"),
    QLatin1StringView("dashDot"),      QLatin1StringView("mediumDashDot"), QLatin1StringView("dashDotDot"),
    QLatin1StringView("mediumDashDotDot"), QLatin1StringView("slantDashDot"),
};

constexpr std::array<QLatin1StringView, kFillPatternCount> kPatternNames{
    QLatin1StringView("none"),           QLatin1StringView("solid"),          QLatin1StringView("mediumGray"),
    QLatin1StringView("darkGray"),       QLatin1StringView("lightGray"),      QLatin1StringView("darkHorizontal"),
    QLatin1StringView("darkVertical"),   QLatin1StringView("darkDown"),       QLatin1StringView("darkUp"),
    QLatin1StringView("darkGrid"),       QLatin1StringView("darkTrellis"),    QLatin1StringView("lightHorizontal"),
    QLatin1StringView("lightVertical"),  QLatin1StringView("lightDown"),     QLatin1StringView("lightUp"),
    QLatin1StringView("lightGrid"),      QLatin1StringView("lightTrellis"),   QLatin1StringView("gray125"),
    QLatin1StringView("gray0625"),
};

} // namespace

QLatin1StringView borderStyleName(BorderStyle style)
{
    return kBorderNames.at(size_t(style));
}

std::optional<BorderStyle> borderStyleFromName(QStringView name)
{
    for (size_t i = 0; i < kBorderNames.size(); ++i) {
        if (name == kBorderNames.at(i)) {
            return BorderStyle(i);
        }
    }
    return std::nullopt;
}

double borderWeight(BorderStyle style)
{
    switch (style) {
    case BorderStyle::None:
        return 0.0;
    case BorderStyle::Hair:
        return 0.5;
    case BorderStyle::Dotted:
        return 0.9;
    case BorderStyle::Dashed:
    case BorderStyle::DashDot:
    case BorderStyle::DashDotDot:
        return 0.95;
    case BorderStyle::Thin:
        return 1.0;
    case BorderStyle::MediumDashed:
    case BorderStyle::MediumDashDot:
    case BorderStyle::MediumDashDotDot:
    case BorderStyle::SlantDashDot:
        return 1.95;
    case BorderStyle::Medium:
        return 2.0;
    case BorderStyle::Double:
        return 3.0;
    case BorderStyle::Thick:
        return 3.1;
    }
    return 1.0;
}

QLatin1StringView fillPatternName(FillPattern pattern)
{
    return kPatternNames.at(size_t(pattern));
}

std::optional<FillPattern> fillPatternFromName(QStringView name)
{
    for (size_t i = 0; i < kPatternNames.size(); ++i) {
        if (name == kPatternNames.at(i)) {
            return FillPattern(i);
        }
    }
    return std::nullopt;
}

QLatin1StringView underlineName(Underline underline)
{
    switch (underline.kind()) {
    case Underline::None:
        return QLatin1StringView("none");
    case Underline::Single:
        return QLatin1StringView("single");
    case Underline::Double:
        return QLatin1StringView("double");
    case Underline::SingleAccounting:
        return QLatin1StringView("singleAccounting");
    case Underline::DoubleAccounting:
        return QLatin1StringView("doubleAccounting");
    }
    return QLatin1StringView("single");
}

std::optional<Underline> underlineFromName(QStringView name)
{
    for (const Underline::Kind kind : {Underline::None, Underline::Single, Underline::Double,
                                       Underline::SingleAccounting, Underline::DoubleAccounting}) {
        if (name == underlineName(kind)) {
            return Underline(kind);
        }
    }
    return std::nullopt;
}

// ---- borders ----------------------------------------------------------------

CellBorders &CellBorders::operator=(int mask)
{
    const auto edge = [mask](int bit) {
        BorderEdge e;
        if ((mask & bit) != 0) {
            e.style = BorderStyle::Thin;
        }
        return e;
    };
    left = edge(1);
    right = edge(2);
    top = edge(4);
    bottom = edge(8);
    return *this;
}

int CellBorders::mask() const
{
    return (left.visible() ? 1 : 0) | (right.visible() ? 2 : 0) | (top.visible() ? 4 : 0) | (bottom.visible() ? 8 : 0);
}

// ---- rich text --------------------------------------------------------------

QString RichText::plainText() const
{
    QString out;
    for (const TextRun &run : runs) {
        out += run.text;
    }
    return out;
}

bool RichText::isTrivial() const
{
    if (!phonetic.isEmpty() || phoneticSettings.present) {
        return false;
    }
    for (const TextRun &run : runs) {
        if (!run.font.isEmpty()) {
            return false;
        }
    }
    return true;
}

QString RichText::phoneticText() const
{
    QString out;
    for (const PhoneticRun &run : phonetic) {
        out += run.text;
    }
    return out;
}

// ---- fonts ------------------------------------------------------------------

RunFont fontOf(const CellStyle &style)
{
    RunFont font;
    if (!style.fontFamily.isEmpty()) {
        font.family = style.fontFamily;
    }
    if (style.fontSize > 0) {
        font.size = style.fontSize;
    }
    font.bold = style.bold;
    font.italic = style.italic;
    font.strikeout = style.strikeout;
    font.underline = style.underline;
    font.script = style.script;
    font.color = style.fg;
    font.traits = style.fontTraits;
    return font;
}

RunFont overlaid(const RunFont &base, const RunFont &top)
{
    RunFont out = base;
    const auto take = [](auto &into, const auto &from) {
        if (from.has_value()) {
            into = from;
        }
    };
    take(out.family, top.family);
    take(out.size, top.size);
    take(out.bold, top.bold);
    take(out.italic, top.italic);
    take(out.strikeout, top.strikeout);
    take(out.underline, top.underline);
    take(out.script, top.script);
    take(out.color, top.color);
    take(out.traits, top.traits);
    return out;
}

void applyFont(CellStyle *style, const RunFont &font)
{
    style->fontFamily = font.family.value_or(QString());
    style->fontSize = font.size.value_or(0.0);
    style->bold = font.bold.value_or(false);
    style->italic = font.italic.value_or(false);
    style->strikeout = font.strikeout.value_or(false);
    style->underline = font.underline.value_or(Underline());
    style->script = font.script.value_or(FontScript::Baseline);
    style->fg = font.color;
    style->fontTraits = font.traits.value_or(FontTraits());
}

// ---- hashing ------------------------------------------------------------------

namespace {

size_t mix(size_t seed, size_t value)
{
    return seed ^ (value + 0x9e3779b97f4a7c15ULL + (seed << 6) + (seed >> 2));
}

size_t hashColor(size_t seed, const std::optional<StyleColor> &color)
{
    if (!color.has_value()) {
        return mix(seed, 0x51);
    }
    seed = mix(seed, size_t(color->r) | (size_t(color->g) << 8) | (size_t(color->b) << 16)
                         | (size_t(color->kind) << 24) | (size_t(quint16(color->index)) << 32));
    return mix(seed, qHash(color->tint));
}

size_t hashEdge(size_t seed, const BorderEdge &edge)
{
    return hashColor(mix(seed, size_t(edge.style)), edge.color);
}

} // namespace

size_t styleHash(const CellStyle &s)
{
    size_t h = qHash(s.numberFormat);
    h = mix(h, qHash(s.fontFamily));
    h = mix(h, qHash(double(s.fontSize)));
    h = mix(h, size_t(s.bold) | (size_t(s.italic) << 1) | (size_t(s.underline.kind()) << 2) | (size_t(s.strikeout) << 5)
                   | (size_t(s.script) << 6) | (size_t(s.wrap) << 8) | (size_t(s.shrinkToFit) << 9)
                   | (size_t(s.locked) << 10) | (size_t(s.hiddenFormula) << 11) | (size_t(s.quotePrefix) << 12)
                   | (size_t(s.justifyLastLine) << 13));
    h = hashColor(h, s.fg);
    h = mix(h, qHash(s.fontTraits.scheme) ^ size_t(s.fontTraits.family) ^ (size_t(quint16(s.fontTraits.charset)) << 16));
    h = hashColor(h, s.bg);
    h = mix(h, size_t(s.pattern));
    h = hashColor(h, s.patternBg);
    if (s.gradient) {
        h = mix(h, qHash(s.gradient->degree) ^ size_t(s.gradient->path) ^ qHash(s.gradient->left + 3 * s.gradient->right));
        for (const GradientStop &stop : s.gradient->stops) {
            h = hashColor(mix(h, qHash(stop.position)), stop.color);
        }
    }
    h = mix(h, size_t(s.alignment) | (size_t(s.vAlign) << 4) | (size_t(s.indent) << 8) | (size_t(s.rotation) << 20)
                   | (size_t(s.readingOrder) << 30) | (size_t(s.relativeIndent) << 34));
    for (const BorderEdge *edge : {&s.borders.left, &s.borders.right, &s.borders.top, &s.borders.bottom, &s.borders.diagonal}) {
        h = hashEdge(h, *edge);
    }
    return mix(h, size_t(s.borders.diagonalUp) | (size_t(s.borders.diagonalDown) << 1) | (size_t(s.parentStyle) << 2));
}

} // namespace QindaOffice::Calc
