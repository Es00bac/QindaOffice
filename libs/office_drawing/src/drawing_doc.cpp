// SPDX-License-Identifier: GPL-3.0-or-later
#include "drawing_doc.h"
#include "drawing_text_read.h"
#include "ooxml_namespaces.h"
#include "ooxml_units.h"

namespace QindaOffice::Drawing {
namespace {
const QString a = QString::fromUtf16(Ooxml::Ns::A);
const QString xdr = QStringLiteral("http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing");
Ooxml::XmlElement &scheme(Ooxml::XmlElement &parent, const QString &name)
{
    return parent.appendElement(a, QStringLiteral("solidFill")).appendElement(a, QStringLiteral("schemeClr"))
        .setAttribute({}, QStringLiteral("val"), name);
}
}

bool Doc::isValid() const
{
    return m_part && m_part->tree && (m_part->tree->name == u"sp" || m_part->tree->name == u"cxnSp")
        && m_part->tree->child(m_part->tree->ns, u"spPr");
}

bool Doc::hasLock(QStringView name) const
{
    if (!isValid()) return false;
    const auto &root = *m_part->tree; const bool connector = root.name == u"cxnSp";
    const auto *nv = root.child(root.ns, connector ? u"nvCxnSpPr" : u"nvSpPr");
    const auto *control = nv ? nv->child(root.ns, connector ? u"cNvCxnSpPr" : u"cNvSpPr") : nullptr;
    const auto *locks = control ? control->child(a, connector ? u"cxnSpLocks" : u"spLocks") : nullptr;
    // DrawingML lock attributes default false; they are not Word's optional
    // on/off elements, for which parseOnOff's default-true mode is intended.
    return locks && Ooxml::Units::parseOnOff(locks->attr(name), false);
}

Doc Doc::create(const QString &geometry, bool textBox)
{
    if (!Ooxml::Geometry::presetNames().contains(geometry)) return Doc{};
    auto part = std::make_shared<Part>();
    const bool open = Ooxml::Geometry::isOpenPreset(geometry);
    const bool line = !textBox && (geometry == u"line" || geometry == u"lineInv" || geometry.contains(QStringLiteral("Connector")));
    part->tree = std::make_shared<Ooxml::XmlElement>(xdr, line ? QStringLiteral("cxnSp") : QStringLiteral("sp"));
    auto &root = *part->tree;
    auto &nv = root.appendElement(xdr, line ? QStringLiteral("nvCxnSpPr") : QStringLiteral("nvSpPr"));
    auto &info = nv.appendElement(xdr, QStringLiteral("cNvPr"));
    info.setAttribute({}, QStringLiteral("id"), QStringLiteral("1"));
    info.setAttribute({}, QStringLiteral("name"), textBox ? QStringLiteral("Text Box") : QStringLiteral("Shape"));
    auto &props = nv.appendElement(xdr, line ? QStringLiteral("cNvCxnSpPr") : QStringLiteral("cNvSpPr"));
    if (textBox) props.setAttribute({}, QStringLiteral("txBox"), QStringLiteral("1"));
    auto &shape = root.appendElement(xdr, QStringLiteral("spPr"));
    auto &preset = shape.appendElement(a, QStringLiteral("prstGeom"));
    preset.setAttribute({}, QStringLiteral("prst"), geometry);
    preset.appendElement(a, QStringLiteral("avLst"));
    if (textBox || open) shape.appendElement(a, QStringLiteral("noFill"));
    else scheme(shape, QStringLiteral("accent1"));
    auto &outline = shape.appendElement(a, QStringLiteral("ln"));
    outline.setAttribute({}, QStringLiteral("w"), QStringLiteral("12700"));
    if (textBox) outline.appendElement(a, QStringLiteral("noFill"));
    else scheme(outline, QStringLiteral("accent1")).appendElement(a, QStringLiteral("shade"))
        .setAttribute({}, QStringLiteral("val"), QStringLiteral("50000"));
    if (!line) {
        auto &body = root.appendElement(xdr, QStringLiteral("txBody"));
        auto &bodyPr = body.appendElement(a, QStringLiteral("bodyPr"));
        bodyPr.setAttribute({}, QStringLiteral("wrap"), QStringLiteral("square"));
        bodyPr.setAttribute({}, QStringLiteral("anchor"), textBox ? QStringLiteral("t") : QStringLiteral("ctr"));
        body.appendElement(a, QStringLiteral("lstStyle"));
        auto &paragraph = body.appendElement(a, QStringLiteral("p"));
        paragraph.appendElement(a, QStringLiteral("pPr"))
            .setAttribute({}, QStringLiteral("algn"), textBox ? QStringLiteral("l") : QStringLiteral("ctr"));
        auto &run = paragraph.appendElement(a, QStringLiteral("r"));
        auto &font = run.appendElement(a, QStringLiteral("rPr"));
        font.setAttribute({}, QStringLiteral("sz"), QStringLiteral("1100"));
        scheme(font, textBox || open ? QStringLiteral("dk1") : QStringLiteral("lt1"));
        font.appendElement(a, QStringLiteral("latin")).setAttribute({}, QStringLiteral("typeface"), QStringLiteral("+mn-lt"));
        run.appendElement(a, QStringLiteral("t"));
    }
    return Doc(part);
}

IO::PartContext Doc::context(const IO::ThemeContext *theme) const
{
    static const auto fallback = IO::parseThemeContext(nullptr);
    IO::PartContext ctx; ctx.theme = theme ? theme : &fallback;
    const auto part = m_part;
    ctx.image = [part](const QString &id) -> QPair<QByteArray, QString> {
        if (!part) return {};
        const auto asset = part->assets.constFind(id);
        return asset == part->assets.cend() || asset->external ? QPair<QByteArray, QString>()
            : qMakePair(asset->bytes, asset->contentType);
    };
    ctx.hyperlink = [part](const QString &id) {
        if (!part) return QString();
        const auto asset = part->assets.constFind(id);
        return asset == part->assets.cend() || !asset->external ? QString() : asset->target;
    };
    return ctx;
}

Look Doc::read(const IO::ThemeContext *theme) const
{
    Look out;
    if (!isValid()) return out;
    const auto ctx = context(theme);
    const auto &root = *m_part->tree;
    const auto *shape = root.child(root.ns, u"spPr");
    const auto *style = root.child(root.ns, u"style");
    out.geometry = QStringLiteral("rect");
    if (const auto *preset = shape->child(a, u"prstGeom")) {
        out.geometry = preset->attr(u"prst", QStringLiteral("rect"));
        if (const auto *adjust = preset->child(a, u"avLst"))
            for (const auto *guide : adjust->elements(a, u"gd"))
                if (guide->attr(u"fmla").startsWith(u"val "))
                    out.adjustments.append({guide->attr(u"name"), guide->attr(u"fmla").mid(4).toLongLong()});
    } else if (const auto *custom = shape->child(a, u"custGeom")) out.customGeometry = Ooxml::serializeFragment(*custom);
    out.fill = IO::fillFrom(ctx, shape);
    if (!out.fill.present && style) out.fill = IO::fillFromReference(ctx, style->child(a, u"fillRef"));
    if (style) out.line = IO::lineFromReference(ctx, style->child(a, u"lnRef"));
    if (const auto *line = shape->child(a, u"ln")) {
        auto own = IO::lineFrom(ctx, line);
        if (out.line.present) {
            if (!own.colorSet) own.color = out.line.color;
            if (!line->hasAttribute({}, u"w")) own.width = out.line.width;
            if (!line->hasAttribute({}, u"cap")) own.style.cap = out.line.style.cap;
            if (!line->child(a, u"prstDash") && !line->child(a, u"custDash")) own.style.dash = out.line.style.dash;
            if (!line->child(a, u"round") && !line->child(a, u"bevel") && !line->child(a, u"miter")) own.style.join = out.line.style.join;
            if (!line->child(a, u"headEnd")) own.style.head = out.line.style.head;
            if (!line->child(a, u"tailEnd")) own.style.tail = out.line.style.tail;
        }
        out.line = own;
    }
    const auto *nv = root.child(root.ns, u"nvSpPr");
    const auto *nonVisual = nv ? nv->child(root.ns, u"cNvSpPr") : nullptr;
    out.textBox = nonVisual && Ooxml::Units::parseOnOff(nonVisual->attr(u"txBox"), false);
    const auto *body = root.child(root.ns, u"txBody");
    out.body = IO::officeBodyDefaults();
    IO::applyBodyProps(out.body, body ? body->child(a, u"bodyPr") : nullptr);
    IO::ListStyle inherited;
    for (auto &level : inherited.levels) level.run.size = 11;
    IO::RunProps font;
    if (const auto *ref = style ? style->child(a, u"fontRef") : nullptr) {
        const auto color = IO::childColor(ctx, ref); if (color.isValid()) font.color = color;
        font.latin = IO::resolveTypeface(ctx, ref->attr(u"idx") == u"major" ? QStringLiteral("+mj-lt") : QStringLiteral("+mn-lt"));
    }
    out.text = IO::readTextBody(ctx, body, inherited, font);
    return out;
}

QString Doc::plainText(const IO::ThemeContext *theme) const
{
    QStringList paragraphs;
    for (const auto &paragraph : read(theme).text) {
        QString text;
        for (const auto &run : paragraph.runs) text += run.text;
        paragraphs.append(text);
    }
    return paragraphs.join(u'\n');
}

QVariantMap Doc::state(const IO::ThemeContext *theme) const
{
    if (!isValid()) return {};
    const auto model = read(theme);
    TextRun font; font.pointSize = 11;
    for (const auto &paragraph : model.text) if (!paragraph.runs.isEmpty()) { font = paragraph.runs.first(); break; }
    return {{QStringLiteral("geometry"), model.geometry}, {QStringLiteral("text"), plainText(theme)},
        {QStringLiteral("textBox"), model.textBox}, {QStringLiteral("canEditText"), m_part->tree->name != u"cxnSp"},
        {QStringLiteral("fillColor"), model.fill.plain}, {QStringLiteral("strokeColor"), model.line.color},
        {QStringLiteral("strokeWidth"), model.line.width}, {QStringLiteral("strokeDash"), model.line.style.dash},
        {QStringLiteral("startArrow"), model.line.style.head.type}, {QStringLiteral("endArrow"), model.line.style.tail.type},
        {QStringLiteral("fontFamily"), font.fontFamily}, {QStringLiteral("fontSize"), font.pointSize},
        {QStringLiteral("fontColor"), font.color}, {QStringLiteral("bold"), font.bold}, {QStringLiteral("italic"), font.italic},
        {QStringLiteral("underline"), font.underline}, {QStringLiteral("strikeout"), !font.strike.isEmpty() && font.strike != u"noStrike"}, {QStringLiteral("wrap"), model.body.wrap}, {QStringLiteral("autoFit"), int(model.body.autoFit)},
        {QStringLiteral("verticalAlignment"), int(model.body.anchor)},
        {QStringLiteral("alignment"), model.text.isEmpty() ? int(Qt::AlignLeft) : model.text.first().alignment},
        {QStringLiteral("marginLeft"), model.body.insetLeft}, {QStringLiteral("marginTop"), model.body.insetTop},
        {QStringLiteral("marginRight"), model.body.insetRight}, {QStringLiteral("marginBottom"), model.body.insetBottom}};
}
} // namespace QindaOffice::Drawing
