// SPDX-License-Identifier: GPL-3.0-or-later
// xl/styles.xml read in full (xlsx_styles_read.h, M99, D-115).

#include "xlsx_styles_read.h"

#include "number_format.h"
#include "theme_colors.h"
#include "xlsx_rules_internal.h"

#include <QXmlStreamReader>

#include <array>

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

// An element such as <b/> or <b val="0"/>: its stated truth, true when bare.
bool toggle(const QXmlStreamAttributes &a)
{
    return flag(a, QLatin1StringView("val"), true);
}

std::optional<Rgb> rgbFromHex(const QString &text)
{
    if (text.size() != 8 && text.size() != 6) {
        return std::nullopt;
    }
    bool ok = false;
    const quint32 value = text.right(6).toUInt(&ok, 16);
    if (!ok) {
        return std::nullopt;
    }
    return Rgb{quint8((value >> 16) & 0xff), quint8((value >> 8) & 0xff), quint8(value & 0xff)};
}

// One border side: <left style="thin"><color indexed="64"/></left>.
BorderEdge readEdge(QXmlStreamReader &reader, const ColorContext &colors)
{
    BorderEdge edge;
    const QString style = reader.attributes().value(QLatin1String("style")).toString();
    if (const auto parsed = borderStyleFromName(style)) {
        edge.style = *parsed;
    }
    while (!reader.atEnd()) {
        const auto token = reader.readNext();
        if (token == QXmlStreamReader::EndElement) {
            break;
        }
        if (token != QXmlStreamReader::StartElement) {
            continue;
        }
        if (reader.name() == QLatin1String("color")) {
            edge.color = readColor(reader.attributes(), colors);
        }
        reader.skipCurrentElement();
    }
    // An automatic colour is the absence of one (ink), the way Excel draws it.
    if (edge.color && edge.color->kind == StyleColor::Kind::Auto) {
        edge.color.reset();
    }
    if (edge.color && edge.color->kind == StyleColor::Kind::Indexed && edge.color->index == 64) {
        edge.color.reset(); // indexed 64: the system foreground, i.e. automatic
    }
    return edge;
}

CellBorders readBorder(QXmlStreamReader &reader, const ColorContext &colors)
{
    CellBorders border;
    border.diagonalUp = flag(reader.attributes(), QLatin1StringView("diagonalUp"), false);
    border.diagonalDown = flag(reader.attributes(), QLatin1StringView("diagonalDown"), false);
    std::optional<BorderEdge> start;
    std::optional<BorderEdge> end;
    while (!reader.atEnd()) {
        const auto token = reader.readNext();
        if (token == QXmlStreamReader::EndElement) {
            break;
        }
        if (token != QXmlStreamReader::StartElement) {
            continue;
        }
        const QStringView name = reader.name();
        if (name == QLatin1String("left")) {
            border.left = readEdge(reader, colors);
        } else if (name == QLatin1String("right")) {
            border.right = readEdge(reader, colors);
        } else if (name == QLatin1String("top")) {
            border.top = readEdge(reader, colors);
        } else if (name == QLatin1String("bottom")) {
            border.bottom = readEdge(reader, colors);
        } else if (name == QLatin1String("diagonal")) {
            border.diagonal = readEdge(reader, colors);
        } else if (name == QLatin1String("start")) {
            start = readEdge(reader, colors);
        } else if (name == QLatin1String("end")) {
            end = readEdge(reader, colors);
        } else {
            reader.skipCurrentElement();
        }
    }
    // The bidi-aware sides (start/end) stand for left/right when those are not stated.
    if (start && !border.left.visible()) {
        border.left = *start;
    }
    if (end && !border.right.visible()) {
        border.right = *end;
    }
    return border;
}

// What a <fill> adds to a style: pattern, colours or a gradient.
struct FillRecord {
    FillPattern pattern = FillPattern::Solid;
    std::optional<StyleColor> fg;
    std::optional<StyleColor> bg;
    std::optional<GradientFill> gradient;
};

FillRecord readFill(QXmlStreamReader &reader, const ColorContext &colors)
{
    FillRecord fill;
    while (!reader.atEnd()) {
        const auto token = reader.readNext();
        if (token == QXmlStreamReader::EndElement) {
            break;
        }
        if (token != QXmlStreamReader::StartElement) {
            continue;
        }
        if (reader.name() == QLatin1String("patternFill")) {
            const QString type = reader.attributes().value(QLatin1String("patternType")).toString();
            const auto pattern = fillPatternFromName(type);
            if (pattern && *pattern != FillPattern::None) {
                fill.pattern = *pattern;
            }
            const bool none = !pattern || *pattern == FillPattern::None;
            while (!reader.atEnd()) {
                const auto inner = reader.readNext();
                if (inner == QXmlStreamReader::EndElement) {
                    break;
                }
                if (inner != QXmlStreamReader::StartElement) {
                    continue;
                }
                // A "none" pattern paints nothing whatever colours it names.
                if (!none && reader.name() == QLatin1String("fgColor")) {
                    fill.fg = readColor(reader.attributes(), colors);
                } else if (!none && reader.name() == QLatin1String("bgColor")) {
                    fill.bg = readColor(reader.attributes(), colors);
                }
                reader.skipCurrentElement();
            }
        } else if (reader.name() == QLatin1String("gradientFill")) {
            GradientFill gradient;
            const QXmlStreamAttributes a = reader.attributes();
            gradient.path = a.value(QLatin1String("type")) == QLatin1String("path");
            gradient.degree = a.value(QLatin1String("degree")).toDouble();
            gradient.left = a.value(QLatin1String("left")).toDouble();
            gradient.right = a.value(QLatin1String("right")).toDouble();
            gradient.top = a.value(QLatin1String("top")).toDouble();
            gradient.bottom = a.value(QLatin1String("bottom")).toDouble();
            while (!reader.atEnd()) {
                const auto inner = reader.readNext();
                if (inner == QXmlStreamReader::EndElement) {
                    break;
                }
                if (inner != QXmlStreamReader::StartElement) {
                    continue;
                }
                if (reader.name() == QLatin1String("stop")) {
                    GradientStop stop;
                    stop.position = reader.attributes().value(QLatin1String("position")).toDouble();
                    while (!reader.atEnd()) {
                        const auto colorToken = reader.readNext();
                        if (colorToken == QXmlStreamReader::EndElement) {
                            break;
                        }
                        if (colorToken == QXmlStreamReader::StartElement) {
                            if (reader.name() == QLatin1String("color")) {
                                stop.color = readColor(reader.attributes(), colors).value_or(StyleColor(Rgb{}));
                            }
                            reader.skipCurrentElement();
                        }
                    }
                    gradient.stops.append(stop);
                } else {
                    reader.skipCurrentElement();
                }
            }
            fill.gradient = gradient;
        } else {
            reader.skipCurrentElement();
        }
    }
    return fill;
}

// The raw <xf> attributes and children, before the tables are joined.
struct XfRecord {
    int numFmtId = 0;
    int fontId = 0;
    int fillId = 0;
    int borderId = 0;
    int xfId = 0;
    bool quotePrefix = false;
    CellStyle alignment; // alignment and protection fields only
};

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

} // namespace

std::optional<StyleColor> readColor(const QXmlStreamAttributes &a, const ColorContext &colors)
{
    if (a.hasAttribute(QLatin1String("rgb"))) {
        if (const auto rgb = rgbFromHex(a.value(QLatin1String("rgb")).toString())) {
            return StyleColor(*rgb);
        }
        return std::nullopt;
    }
    if (a.hasAttribute(QLatin1String("theme"))) {
        const int slot = a.value(QLatin1String("theme")).toInt();
        const double tint = a.value(QLatin1String("tint")).toDouble();
        return StyleColor::theme(slot, tint, themeColor(colors.theme, slot, tint, Rgb{0, 0, 0}));
    }
    if (a.hasAttribute(QLatin1String("indexed"))) {
        const int index = a.value(QLatin1String("indexed")).toInt();
        Rgb resolved{0, 0, 0}; // 64: the system foreground
        if (index == 65) {
            resolved = Rgb{255, 255, 255}; // the system background
        } else if (index >= 0 && index < colors.indexed.size()) {
            resolved = colors.indexed.at(index);
        }
        return StyleColor::indexed(index, resolved);
    }
    if (flag(a, QLatin1StringView("auto"), false)) {
        return StyleColor::automatic(Rgb{0, 0, 0});
    }
    return std::nullopt;
}

ColorContext ColorContext::forPackage(const QByteArray &themeXml, const QByteArray &stylesXml)
{
    ColorContext colors;
    colors.theme = themePalette(themeXml);
    colors.indexed.reserve(64);
    for (int i = 0; i < 64; ++i) {
        colors.indexed.append(defaultIndexedColor(i).value_or(Rgb{0, 0, 0}));
    }
    // A workbook may define its own palette: <colors><indexedColors><rgbColor rgb/>….
    if (stylesXml.contains("indexedColors")) {
        QXmlStreamReader reader(stylesXml);
        bool inside = false;
        int at = 0;
        while (!reader.atEnd()) {
            const auto token = reader.readNext();
            if (token == QXmlStreamReader::StartElement && reader.name() == QLatin1String("indexedColors")) {
                inside = true;
            } else if (token == QXmlStreamReader::EndElement && reader.name() == QLatin1String("indexedColors")) {
                break;
            } else if (inside && token == QXmlStreamReader::StartElement && reader.name() == QLatin1String("rgbColor")) {
                if (const auto rgb = rgbFromHex(reader.attributes().value(QLatin1String("rgb")).toString());
                    rgb && at < colors.indexed.size()) {
                    colors.indexed[at] = *rgb;
                }
                ++at;
            }
        }
    }
    return colors;
}

RunFont readRunFont(QXmlStreamReader &reader, const ColorContext &colors)
{
    RunFont font;
    FontTraits traits;
    bool traited = false;
    while (!reader.atEnd()) {
        const auto token = reader.readNext();
        if (token == QXmlStreamReader::EndElement) {
            break;
        }
        if (token != QXmlStreamReader::StartElement) {
            continue;
        }
        const QStringView name = reader.name();
        const QXmlStreamAttributes a = reader.attributes();
        if (name == QLatin1String("b")) {
            font.bold = toggle(a);
        } else if (name == QLatin1String("i")) {
            font.italic = toggle(a);
        } else if (name == QLatin1String("strike")) {
            font.strikeout = toggle(a);
        } else if (name == QLatin1String("u")) {
            const QString value = a.hasAttribute(QLatin1String("val")) ? a.value(QLatin1String("val")).toString()
                                                                       : QStringLiteral("single");
            font.underline = underlineFromName(value).value_or(Underline(Underline::Single));
        } else if (name == QLatin1String("vertAlign")) {
            const QStringView value = a.value(QLatin1String("val"));
            font.script = value == QLatin1String("superscript") ? FontScript::Superscript
                : value == QLatin1String("subscript")           ? FontScript::Subscript
                                                                : FontScript::Baseline;
        } else if (name == QLatin1String("sz")) {
            bool ok = false;
            const double size = a.value(QLatin1String("val")).toDouble(&ok);
            if (ok && size > 0) {
                font.size = size;
            }
        } else if (name == QLatin1String("color")) {
            font.color = readColor(a, colors);
        } else if (name == QLatin1String("name") || name == QLatin1String("rFont")) {
            font.family = a.value(QLatin1String("val")).toString();
        } else if (name == QLatin1String("family")) {
            traits.family = qint16(a.value(QLatin1String("val")).toInt());
            traited = true;
        } else if (name == QLatin1String("charset")) {
            traits.charset = qint16(a.value(QLatin1String("val")).toInt());
            traited = true;
        } else if (name == QLatin1String("scheme")) {
            traits.scheme = a.value(QLatin1String("val")).toString();
            traited = true;
        } else if (name == QLatin1String("outline")) {
            traits.outline = toggle(a);
            traited = true;
        } else if (name == QLatin1String("shadow")) {
            traits.shadow = toggle(a);
            traited = true;
        } else if (name == QLatin1String("condense")) {
            traits.condense = toggle(a);
            traited = true;
        } else if (name == QLatin1String("extend")) {
            traits.extend = toggle(a);
            traited = true;
        }
        reader.skipCurrentElement();
    }
    if (traited) {
        font.traits = traits;
    }
    return font;
}

StyleSheet readStyleSheet(const QByteArray &stylesXml, const ColorContext &colors)
{
    StyleSheet sheet;
    QMap<int, QString> numFmts;
    QVector<FillRecord> fills;
    QVector<CellBorders> borders;
    QVector<XfRecord> xfs;
    QXmlStreamReader reader(stylesXml);
    // Only <cellXfs> holds the formats cells use; <cellStyleXfs> has xf
    // children too (the named styles), kept as written below.
    bool inCellXfs = false;
    while (!reader.atEnd()) {
        const auto token = reader.readNext();
        if (token == QXmlStreamReader::EndElement && reader.name() == QLatin1String("cellXfs")) {
            inCellXfs = false;
            continue;
        }
        if (token != QXmlStreamReader::StartElement) {
            continue;
        }
        const QStringView name = reader.name();
        if (name == QLatin1String("numFmt")) {
            numFmts.insert(reader.attributes().value(QLatin1String("numFmtId")).toInt(),
                           reader.attributes().value(QLatin1String("formatCode")).toString());
        } else if (name == QLatin1String("fonts")) {
            continue; // descend: the <font> children are read below
        } else if (name == QLatin1String("font")) {
            sheet.fonts.append(readRunFont(reader, colors));
        } else if (name == QLatin1String("fill")) {
            fills.append(readFill(reader, colors));
        } else if (name == QLatin1String("border")) {
            borders.append(readBorder(reader, colors));
        } else if (name == QLatin1String("cellXfs")) {
            inCellXfs = true;
        } else if (name == QLatin1String("xf") && inCellXfs) {
            xfs.append(readXf(reader));
        } else if (name == QLatin1String("cellStyleXfs") || name == QLatin1String("cellStyles")
                   || name == QLatin1String("dxfs") || name == QLatin1String("tableStyles")
                   || name == QLatin1String("colors") || name == QLatin1String("extLst")) {
            reader.skipCurrentElement(); // not cell formats; kept (or read elsewhere)
        }
    }
    sheet.xfs.reserve(xfs.size());
    for (const XfRecord &xf : std::as_const(xfs)) {
        CellStyle style = xf.alignment;
        style.numberFormat = numFmts.contains(xf.numFmtId) ? numFmts.value(xf.numFmtId)
                                                           : NumberFormat::builtinCode(xf.numFmtId);
        if (xf.fontId >= 0 && xf.fontId < sheet.fonts.size()) {
            applyFont(&style, sheet.fonts.at(xf.fontId));
        }
        if (xf.fillId >= 0 && xf.fillId < fills.size()) {
            const FillRecord &fill = fills.at(xf.fillId);
            style.pattern = fill.pattern;
            style.bg = fill.fg;
            style.patternBg = fill.bg;
            style.gradient = fill.gradient;
            // A solid fill whose own colour is automatic (auto, or the system
            // colours indexed 64 and 65) paints nothing; a fill that states
            // nothing at all is "no fill" (the defaults).
            const bool automatic = style.bg
                && (style.bg->kind == StyleColor::Kind::Auto
                    || (style.bg->kind == StyleColor::Kind::Indexed && style.bg->index >= 64));
            if (automatic && style.pattern == FillPattern::Solid) {
                style.bg.reset();
            }
        }
        if (xf.borderId >= 0 && xf.borderId < borders.size()) {
            style.borders = borders.at(xf.borderId);
        }
        style.quotePrefix = xf.quotePrefix;
        style.parentStyle = xf.xfId;
        sheet.xfs.append(style);
    }
    // The parts a save gives back as written.
    sheet.kept.numFmts = numFmts;
    QString text;
    const QHash<QString, Rules::RawNode> parts = Rules::scanStyleParts(stylesXml, &text);
    const QHash<QString, QString> scope{{QString(), QString::fromUtf16(Rules::kMainNs)}};
    const auto slice = [&](const QString &key) {
        const auto found = parts.constFind(key);
        return found == parts.constEnd() ? QString() : Rules::selfContained(text, *found, scope);
    };
    const auto sliceChildren = [&](const QString &key) {
        QStringList list;
        if (const auto found = parts.constFind(key); found != parts.constEnd()) {
            for (const Rules::RawNode &child : found->children) {
                list.append(Rules::selfContained(text, child, scope));
            }
        }
        return list;
    };
    sheet.kept.fonts = sliceChildren(QStringLiteral("fonts"));
    sheet.kept.fills = sliceChildren(QStringLiteral("fills"));
    sheet.kept.borders = sliceChildren(QStringLiteral("borders"));
    sheet.kept.cellStyleXfs = slice(QStringLiteral("cellStyleXfs"));
    sheet.kept.cellStyles = slice(QStringLiteral("cellStyles"));
    sheet.kept.tableStyles = slice(QStringLiteral("tableStyles"));
    sheet.kept.colors = slice(QStringLiteral("colors"));
    sheet.kept.extLst = slice(QStringLiteral("extLst"));
    return sheet;
}

} // namespace QindaOffice::Calc::IO
