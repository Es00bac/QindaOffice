// SPDX-License-Identifier: GPL-3.0-or-later
// Cell formats and rich text as JSON (calc_style_json.h, M99, D-115).

#include "calc_style_json.h"

#include <QJsonArray>

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;

namespace {

QJsonArray rgbArray(const Rgb &c)
{
    return QJsonArray{c.r, c.g, c.b};
}

std::optional<Rgb> rgbFromArray(const QJsonArray &array)
{
    if (array.size() != 3) {
        return std::nullopt;
    }
    return Rgb{quint8(array.at(0).toInt()), quint8(array.at(1).toInt()), quint8(array.at(2).toInt())};
}

QString key(const char *name)
{
    return QString::fromLatin1(name);
}

void putFlag(QJsonObject &out, const char *name, bool on)
{
    if (on) {
        out.insert(key(name), true);
    }
}

void putColor(QJsonObject &out, const char *name, const std::optional<StyleColor> &color)
{
    if (color.has_value()) {
        out.insert(key(name), colorToJson(*color));
    }
}

QJsonObject edgeToJson(const BorderEdge &edge)
{
    QJsonObject out{{key("s"), int(edge.style)}};
    putColor(out, "c", edge.color);
    return out;
}

BorderEdge edgeFromJson(const QJsonValue &value)
{
    BorderEdge edge;
    const QJsonObject object = value.toObject();
    edge.style = BorderStyle(qBound(0, object.value(key("s")).toInt(), kBorderStyleCount - 1));
    edge.color = colorFromJson(object.value(key("c")));
    return edge;
}

QJsonObject runFontToJson(const RunFont &font)
{
    QJsonObject out;
    if (font.family) out.insert(key("n"), *font.family);
    if (font.size) out.insert(key("z"), *font.size);
    if (font.bold) out.insert(key("b"), *font.bold);
    if (font.italic) out.insert(key("i"), *font.italic);
    if (font.strikeout) out.insert(key("x"), *font.strikeout);
    if (font.underline) out.insert(key("u"), int(font.underline->kind()));
    if (font.script) out.insert(key("v"), int(*font.script));
    putColor(out, "c", font.color);
    if (font.traits) {
        out.insert(key("t"), QJsonObject{{key("f"), font.traits->family}, {key("cs"), font.traits->charset},
                                         {key("sc"), font.traits->scheme}, {key("o"), font.traits->outline},
                                         {key("sh"), font.traits->shadow}, {key("co"), font.traits->condense},
                                         {key("ex"), font.traits->extend}});
    }
    return out;
}

RunFont runFontFromJson(const QJsonObject &o)
{
    RunFont font;
    if (o.contains(key("n"))) font.family = o.value(key("n")).toString();
    if (o.contains(key("z"))) font.size = o.value(key("z")).toDouble();
    if (o.contains(key("b"))) font.bold = o.value(key("b")).toBool();
    if (o.contains(key("i"))) font.italic = o.value(key("i")).toBool();
    if (o.contains(key("x"))) font.strikeout = o.value(key("x")).toBool();
    if (o.contains(key("u"))) font.underline = Underline(Underline::Kind(qBound(0, o.value(key("u")).toInt(), 4)));
    if (o.contains(key("v"))) font.script = FontScript(qBound(0, o.value(key("v")).toInt(), 2));
    font.color = colorFromJson(o.value(key("c")));
    if (o.contains(key("t"))) {
        const QJsonObject t = o.value(key("t")).toObject();
        FontTraits traits;
        traits.family = qint16(t.value(key("f")).toInt());
        traits.charset = qint16(t.value(key("cs")).toInt(-1));
        traits.scheme = t.value(key("sc")).toString();
        traits.outline = t.value(key("o")).toBool();
        traits.shadow = t.value(key("sh")).toBool();
        traits.condense = t.value(key("co")).toBool();
        traits.extend = t.value(key("ex")).toBool();
        font.traits = traits;
    }
    return font;
}

} // namespace

QJsonValue colorToJson(const StyleColor &color)
{
    if (color.kind == StyleColor::Kind::Rgb) {
        return rgbArray(color); // the shape every older payload has
    }
    return QJsonObject{{key("k"), int(color.kind)}, {key("i"), int(color.index)}, {key("t"), color.tint},
                       {key("rgb"), rgbArray(color)}};
}

std::optional<StyleColor> colorFromJson(const QJsonValue &value)
{
    if (value.isArray()) {
        if (const auto rgb = rgbFromArray(value.toArray())) {
            return StyleColor(*rgb);
        }
        return std::nullopt;
    }
    if (!value.isObject()) {
        return std::nullopt;
    }
    const QJsonObject o = value.toObject();
    const std::optional<Rgb> rgb = rgbFromArray(o.value(key("rgb")).toArray());
    if (!rgb) {
        return std::nullopt;
    }
    StyleColor color(*rgb);
    color.kind = StyleColor::Kind(qBound(0, o.value(key("k")).toInt(), 3));
    color.index = qint16(o.value(key("i")).toInt());
    color.tint = o.value(key("t")).toDouble();
    return color;
}

QJsonObject styleToJson(const CellStyle &style)
{
    QJsonObject out;
    out.insert(key("fmt"), style.numberFormat);
    if (!style.fontFamily.isEmpty()) out.insert(key("font"), style.fontFamily);
    if (style.fontSize > 0) out.insert(key("size"), style.fontSize);
    putFlag(out, "b", style.bold);
    putFlag(out, "i", style.italic);
    if (style.underline) out.insert(key("u"), int(style.underline.kind()));
    putFlag(out, "strike", style.strikeout);
    if (style.script != FontScript::Baseline) out.insert(key("script"), int(style.script));
    putColor(out, "fg", style.fg);
    if (!(style.fontTraits == FontTraits())) {
        out.insert(key("ft"), runFontToJson(RunFont{.traits = style.fontTraits}).value(key("t")));
    }
    putColor(out, "bg", style.bg);
    if (style.pattern != FillPattern::Solid) out.insert(key("pat"), int(style.pattern));
    putColor(out, "pbg", style.patternBg);
    if (style.gradient) {
        QJsonArray stops;
        for (const GradientStop &stop : style.gradient->stops) {
            stops.append(QJsonObject{{key("p"), stop.position}, {key("c"), colorToJson(stop.color)}});
        }
        out.insert(key("grad"), QJsonObject{{key("path"), style.gradient->path}, {key("deg"), style.gradient->degree},
                                            {key("l"), style.gradient->left}, {key("r"), style.gradient->right},
                                            {key("t"), style.gradient->top}, {key("b"), style.gradient->bottom},
                                            {key("stops"), stops}});
    }
    putFlag(out, "wrap", style.wrap);
    if (style.alignment != kAlignGeneral) out.insert(key("align"), style.alignment);
    if (style.vAlign != kVAlignCenter) out.insert(key("valign"), style.vAlign);
    if (style.indent != 0) out.insert(key("indent"), style.indent);
    if (style.rotation != 0) out.insert(key("rot"), style.rotation);
    putFlag(out, "shrink", style.shrinkToFit);
    if (style.readingOrder != 0) out.insert(key("ro"), style.readingOrder);
    putFlag(out, "jll", style.justifyLastLine);
    if (style.relativeIndent != 0) out.insert(key("rel"), style.relativeIndent);
    const CellBorders &b = style.borders;
    if (b.left.visible()) out.insert(key("bl"), edgeToJson(b.left));
    if (b.right.visible()) out.insert(key("br"), edgeToJson(b.right));
    if (b.top.visible()) out.insert(key("bt"), edgeToJson(b.top));
    if (b.bottom.visible()) out.insert(key("bb"), edgeToJson(b.bottom));
    if (b.diagonal.visible()) out.insert(key("bd"), edgeToJson(b.diagonal));
    putFlag(out, "dup", b.diagonalUp);
    putFlag(out, "ddn", b.diagonalDown);
    putFlag(out, "unlocked", !style.locked); // M66
    putFlag(out, "hiddenFormula", style.hiddenFormula);
    putFlag(out, "quote", style.quotePrefix);
    if (style.parentStyle != 0) out.insert(key("parent"), style.parentStyle);
    return out;
}

CellStyle styleFromJson(const QJsonObject &o)
{
    CellStyle style;
    style.numberFormat = o.value(key("fmt")).toString(QStringLiteral("General"));
    style.fontFamily = o.value(key("font")).toString();
    style.fontSize = o.value(key("size")).toDouble(0);
    style.bold = o.value(key("b")).toBool(false);
    style.italic = o.value(key("i")).toBool(false);
    const QJsonValue underline = o.value(key("u"));
    style.underline = underline.isBool() ? Underline(underline.toBool())
                                         : Underline(Underline::Kind(qBound(0, underline.toInt(), 4)));
    style.strikeout = o.value(key("strike")).toBool(false);
    style.script = FontScript(qBound(0, o.value(key("script")).toInt(), 2));
    style.fg = colorFromJson(o.value(key("fg")));
    if (o.contains(key("ft"))) {
        style.fontTraits = runFontFromJson(QJsonObject{{key("t"), o.value(key("ft"))}}).traits.value_or(FontTraits());
    }
    style.bg = colorFromJson(o.value(key("bg")));
    style.pattern = FillPattern(qBound(0, o.value(key("pat")).toInt(int(FillPattern::Solid)), kFillPatternCount - 1));
    style.patternBg = colorFromJson(o.value(key("pbg")));
    if (o.contains(key("grad"))) {
        const QJsonObject g = o.value(key("grad")).toObject();
        GradientFill gradient;
        gradient.path = g.value(key("path")).toBool();
        gradient.degree = g.value(key("deg")).toDouble();
        gradient.left = g.value(key("l")).toDouble();
        gradient.right = g.value(key("r")).toDouble();
        gradient.top = g.value(key("t")).toDouble();
        gradient.bottom = g.value(key("b")).toDouble();
        for (const QJsonValue &entry : g.value(key("stops")).toArray()) {
            const QJsonObject stop = entry.toObject();
            gradient.stops.append({stop.value(key("p")).toDouble(), colorFromJson(stop.value(key("c"))).value_or(StyleColor(Rgb{}))});
        }
        style.gradient = gradient;
    }
    style.wrap = o.value(key("wrap")).toBool(false);
    style.alignment = o.value(key("align")).toInt(kAlignGeneral);
    // Absent means centered: payloads from before vAlign existed must not
    // flip every cell to the top.
    style.vAlign = o.value(key("valign")).toInt(kVAlignCenter);
    style.indent = o.value(key("indent")).toInt();
    style.rotation = o.value(key("rot")).toInt();
    style.shrinkToFit = o.value(key("shrink")).toBool();
    style.readingOrder = o.value(key("ro")).toInt();
    style.justifyLastLine = o.value(key("jll")).toBool();
    style.relativeIndent = o.value(key("rel")).toInt();
    if (o.contains(key("borders"))) {
        style.borders = o.value(key("borders")).toInt(); // the older presence mask: thin edges
    }
    if (o.contains(key("bl"))) style.borders.left = edgeFromJson(o.value(key("bl")));
    if (o.contains(key("br"))) style.borders.right = edgeFromJson(o.value(key("br")));
    if (o.contains(key("bt"))) style.borders.top = edgeFromJson(o.value(key("bt")));
    if (o.contains(key("bb"))) style.borders.bottom = edgeFromJson(o.value(key("bb")));
    if (o.contains(key("bd"))) style.borders.diagonal = edgeFromJson(o.value(key("bd")));
    style.borders.diagonalUp = o.value(key("dup")).toBool();
    style.borders.diagonalDown = o.value(key("ddn")).toBool();
    style.locked = !o.value(key("unlocked")).toBool(false);
    style.hiddenFormula = o.value(key("hiddenFormula")).toBool(false);
    style.quotePrefix = o.value(key("quote")).toBool();
    style.parentStyle = o.value(key("parent")).toInt();
    return style;
}

QJsonObject richToJson(const RichText &rich)
{
    QJsonObject out;
    QJsonArray runs;
    for (const TextRun &run : rich.runs) {
        QJsonObject item{{key("t"), run.text}};
        if (!run.font.isEmpty()) {
            item.insert(key("f"), runFontToJson(run.font));
        }
        runs.append(item);
    }
    if (!runs.isEmpty()) {
        out.insert(key("runs"), runs);
    }
    QJsonArray guides;
    for (const PhoneticRun &guide : rich.phonetic) {
        guides.append(QJsonObject{{key("s"), guide.start}, {key("e"), guide.end}, {key("t"), guide.text}});
    }
    if (!guides.isEmpty()) {
        out.insert(key("ph"), guides);
    }
    if (rich.phoneticSettings.present) {
        QJsonObject settings{{key("type"), rich.phoneticSettings.type}, {key("align"), rich.phoneticSettings.alignment}};
        if (rich.phoneticSettings.font) {
            settings.insert(key("f"), runFontToJson(*rich.phoneticSettings.font));
        }
        out.insert(key("pp"), settings);
    }
    return out;
}

RichTextPtr richFromJson(const QJsonObject &o)
{
    RichText rich;
    for (const QJsonValue &entry : o.value(key("runs")).toArray()) {
        const QJsonObject item = entry.toObject();
        TextRun run;
        run.text = item.value(key("t")).toString();
        run.font = runFontFromJson(item.value(key("f")).toObject());
        rich.runs.append(run);
    }
    for (const QJsonValue &entry : o.value(key("ph")).toArray()) {
        const QJsonObject item = entry.toObject();
        rich.phonetic.append({item.value(key("s")).toInt(), item.value(key("e")).toInt(), item.value(key("t")).toString()});
    }
    if (o.contains(key("pp"))) {
        const QJsonObject settings = o.value(key("pp")).toObject();
        rich.phoneticSettings.present = true;
        rich.phoneticSettings.type = settings.value(key("type")).toString();
        rich.phoneticSettings.alignment = settings.value(key("align")).toString();
        if (settings.contains(key("f"))) {
            rich.phoneticSettings.font = runFontFromJson(settings.value(key("f")).toObject());
        }
    }
    if (rich.isTrivial()) {
        return nullptr;
    }
    return std::make_shared<const RichText>(std::move(rich));
}

} // namespace QindaOffice::Apps::QindaCalc
