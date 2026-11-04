// SPDX-License-Identifier: GPL-3.0-or-later
// Reading a chart's formatting elements (chart_read_internal.h; M105,
// D-122): c:spPr fills and outlines, c:txPr and run properties, markers,
// number formats, manual layouts, titles.

#include "chart_read_internal.h"

namespace QindaOffice::Chart::Read {

using namespace Xml;

QColor Ctx::color(const XmlElement *colorElement) const
{
    return Ooxml::resolveColor(colorElement, theme, map);
}

QColor Ctx::childColor(const XmlElement *container) const
{
    return Ooxml::resolveChildColor(container, theme, map);
}

namespace {

constexpr qreal kPercent = 100000.0; // ST_Percentage: 100000 = 100 %

QList<GradientStop> gradientStops(const XmlElement &grad, const Ctx &ctx)
{
    QList<GradientStop> stops;
    if (const XmlElement *list = grad.child(nsA(), u"gsLst")) {
        for (const XmlElement *gs : list->elements(nsA(), u"gs")) {
            stops.append({gs->attr(u"pos").toDouble() / kPercent, ctx.color(gs->elements().isEmpty() ? nullptr : gs->elements().first())});
        }
    }
    return stops;
}

Qt::PenStyle dashOf(const QString &preset)
{
    if (preset == u"dot" || preset == u"sysDot") {
        return Qt::DotLine;
    }
    if (preset == u"dash" || preset == u"sysDash" || preset == u"lgDash") {
        return Qt::DashLine;
    }
    if (preset == u"dashDot" || preset == u"sysDashDot" || preset == u"lgDashDot") {
        return Qt::DashDotLine;
    }
    if (preset == u"lgDashDotDot" || preset == u"sysDashDotDot") {
        return Qt::DashDotDotLine;
    }
    return Qt::SolidLine;
}

} // namespace

Fill fillOf(const XmlElement *parent, const Ctx &ctx)
{
    Fill fill;
    if (parent == nullptr) {
        return fill;
    }
    for (const XmlElement *e : parent->elements()) {
        if (e->ns != nsA()) {
            continue;
        }
        if (e->name == u"noFill") {
            fill.kind = Fill::Kind::None;
        } else if (e->name == u"solidFill") {
            fill.kind = Fill::Kind::Solid;
            fill.color = ctx.childColor(e);
        } else if (e->name == u"gradFill") {
            fill.kind = Fill::Kind::Gradient;
            fill.stops = gradientStops(*e, ctx);
            if (const XmlElement *lin = e->child(nsA(), u"lin")) {
                fill.angle = lin->attr(u"ang").toDouble() / 60000.0;
            }
            fill.path = e->child(nsA(), u"path") != nullptr;
            fill.color = fill.stops.isEmpty() ? QColor() : fill.stops.first().color;
        } else if (e->name == u"pattFill") {
            fill.kind = Fill::Kind::Pattern;
            fill.preset = e->attr(u"prst");
            fill.color = ctx.childColor(e->child(nsA(), u"fgClr"));
            fill.background = ctx.childColor(e->child(nsA(), u"bgClr"));
        } else if (e->name == u"blipFill") {
            fill.kind = Fill::Kind::Picture;
        } else if (e->name == u"grpFill") {
            fill.kind = Fill::Kind::Auto;
        } else {
            continue;
        }
        break;
    }
    return fill;
}

Stroke strokeOf(const XmlElement *ln, const Ctx &ctx)
{
    Stroke stroke;
    if (ln == nullptr) {
        return stroke;
    }
    if (ln->hasAttribute(QString(), u"w")) {
        stroke.width = emuToPoints(ln->attr(u"w"));
    }
    const QString cap = ln->attr(u"cap");
    stroke.cap = cap == u"rnd" ? Qt::RoundCap : (cap == u"sq" ? Qt::SquareCap : Qt::FlatCap);
    for (const XmlElement *e : ln->elements()) {
        if (e->ns != nsA()) {
            continue;
        }
        if (e->name == u"noFill") {
            stroke.kind = Stroke::Kind::None;
        } else if (e->name == u"solidFill") {
            stroke.kind = Stroke::Kind::Solid;
            stroke.color = ctx.childColor(e);
        } else if (e->name == u"gradFill") {
            const QList<GradientStop> stops = gradientStops(*e, ctx);
            stroke.kind = Stroke::Kind::Solid;
            stroke.color = stops.isEmpty() ? QColor() : stops.first().color;
        } else if (e->name == u"pattFill") {
            stroke.kind = Stroke::Kind::Solid;
            stroke.color = ctx.childColor(e->child(nsA(), u"fgClr"));
        } else if (e->name == u"prstDash") {
            stroke.dash = dashOf(e->attr(u"val"));
        } else if (e->name == u"custDash") {
            stroke.dash = Qt::DashLine;
        } else if (e->name == u"round") {
            stroke.join = Qt::RoundJoin;
        } else if (e->name == u"bevel") {
            stroke.join = Qt::BevelJoin;
        } else if (e->name == u"miter") {
            stroke.join = Qt::MiterJoin;
        }
    }
    return stroke;
}

ShapeFormat shapeFormat(const XmlElement *spPr, const Ctx &ctx)
{
    ShapeFormat shape;
    if (spPr == nullptr) {
        return shape;
    }
    shape.present = true;
    shape.fill = fillOf(spPr, ctx);
    shape.line = strokeOf(spPr->child(nsA(), u"ln"), ctx);
    if (const XmlElement *effects = spPr->child(nsA(), u"effectLst")) {
        shape.shadow = effects->child(nsA(), u"outerShdw") != nullptr;
    }
    return shape;
}

TextStyle runStyle(const XmlElement *rPr, const Ctx &ctx)
{
    TextStyle style;
    if (rPr == nullptr) {
        return style;
    }
    style.present = true;
    if (rPr->hasAttribute(QString(), u"sz")) {
        style.size = rPr->attr(u"sz").toDouble() / 100.0;
    }
    if (rPr->hasAttribute(QString(), u"b")) {
        style.bold = rPr->attr(u"b") == u"1" || rPr->attr(u"b") == u"true" ? 1 : 0;
    }
    if (rPr->hasAttribute(QString(), u"i")) {
        style.italic = rPr->attr(u"i") == u"1" || rPr->attr(u"i") == u"true" ? 1 : 0;
    }
    style.underline = rPr->attr(u"u");
    if (const XmlElement *fill = rPr->child(nsA(), u"solidFill")) {
        style.color = ctx.childColor(fill);
    }
    if (const XmlElement *latin = rPr->child(nsA(), u"latin")) {
        QString face = latin->attr(u"typeface");
        if (face == u"+mn-lt") {
            face = ctx.theme.minorLatin;
        } else if (face == u"+mj-lt") {
            face = ctx.theme.majorLatin;
        }
        style.family = face;
    }
    return style;
}

TextStyle textStyle(const XmlElement *txPr, const Ctx &ctx)
{
    TextStyle style;
    if (txPr == nullptr) {
        return style;
    }
    const XmlElement *p = txPr->child(nsA(), u"p");
    const XmlElement *pPr = p != nullptr ? p->child(nsA(), u"pPr") : nullptr;
    style = runStyle(pPr != nullptr ? pPr->child(nsA(), u"defRPr") : nullptr, ctx);
    style.present = true;
    if (const XmlElement *body = txPr->child(nsA(), u"bodyPr")) {
        // Excel writes rot="-60000000" for "not set": only a real angle
        // (within ±90°) is a rotation.
        if (body->hasAttribute(QString(), u"rot")) {
            const double rot = body->attr(u"rot").toDouble();
            if (rot >= -5400000 && rot <= 5400000) {
                style.rotation = rot / 60000.0;
            }
        }
        style.vert = body->attr(u"vert");
    }
    return style;
}

NumberFormat numberFormat(const XmlElement *numFmt)
{
    NumberFormat format;
    if (numFmt == nullptr) {
        return format;
    }
    format.present = true;
    format.code = numFmt->attr(u"formatCode");
    format.sourceLinked = numFmt->attr(u"sourceLinked") == u"1" || numFmt->attr(u"sourceLinked") == u"true";
    return format;
}

ManualLayout manualLayout(const XmlElement *layout)
{
    ManualLayout out;
    const XmlElement *manual = layout != nullptr ? layout->child(nsC(), u"manualLayout") : nullptr;
    if (manual == nullptr) {
        return out;
    }
    out.present = true;
    out.target = val(manual->child(nsC(), u"layoutTarget"));
    out.xMode = val(manual->child(nsC(), u"xMode"));
    out.yMode = val(manual->child(nsC(), u"yMode"));
    out.wMode = val(manual->child(nsC(), u"wMode"));
    out.hMode = val(manual->child(nsC(), u"hMode"));
    const auto number = [manual](QStringView name) -> std::optional<qreal> {
        const XmlElement *e = manual->child(nsC(), name);
        return e != nullptr ? std::optional<qreal>(e->attr(u"val").toDouble()) : std::nullopt;
    };
    out.x = number(u"x");
    out.y = number(u"y");
    out.w = number(u"w");
    out.h = number(u"h");
    return out;
}

Marker markerOf(const XmlElement *marker, const Ctx &ctx)
{
    Marker out;
    if (marker == nullptr) {
        return out;
    }
    out.present = true;
    out.symbol = val(marker->child(nsC(), u"symbol"));
    if (const XmlElement *size = marker->child(nsC(), u"size")) {
        out.size = size->attr(u"val").toInt();
    }
    out.shape = shapeFormat(marker->child(nsC(), u"spPr"), ctx);
    return out;
}

QString textOf(const XmlElement *tx, QString *formula)
{
    if (tx == nullptr) {
        return {};
    }
    if (const XmlElement *rich = tx->child(nsC(), u"rich")) {
        QStringList paragraphs;
        for (const XmlElement *p : rich->elements(nsA(), u"p")) {
            QString line;
            for (const XmlElement *child : p->elements()) {
                if (child->name == u"r") {
                    if (const XmlElement *t = child->child(nsA(), u"t")) {
                        line += t->text();
                    }
                } else if (child->name == u"fld") {
                    if (const XmlElement *t = child->child(nsA(), u"t")) {
                        line += t->text();
                    }
                } else if (child->name == u"br") {
                    line += QLatin1Char('\n');
                }
            }
            paragraphs.append(line);
        }
        return paragraphs.join(QLatin1Char('\n'));
    }
    if (const XmlElement *ref = tx->child(nsC(), u"strRef")) {
        if (formula != nullptr) {
            *formula = formulaOf(ref);
        }
        return cachedStrings(ref).join(QLatin1Char(' '));
    }
    if (const XmlElement *literal = tx->child(nsC(), u"v")) {
        return literal->text();
    }
    return {};
}

Title titleOf(const XmlElement *title, const Ctx &ctx)
{
    Title out;
    if (title == nullptr) {
        return out;
    }
    out.present = true;
    out.overlay = boolVal(title->child(nsC(), u"overlay"), false);
    const XmlElement *tx = title->child(nsC(), u"tx");
    out.text = textOf(tx, &out.formula);
    out.shape = shapeFormat(title->child(nsC(), u"spPr"), ctx);
    out.layout = manualLayout(title->child(nsC(), u"layout"));
    // The element's txPr, overlaid by what the first run of the rich text says.
    out.style = textStyle(title->child(nsC(), u"txPr"), ctx);
    if (const XmlElement *rich = tx != nullptr ? tx->child(nsC(), u"rich") : nullptr) {
        const XmlElement *p = rich->child(nsA(), u"p");
        const XmlElement *pPr = p != nullptr ? p->child(nsA(), u"pPr") : nullptr;
        const XmlElement *run = p != nullptr ? p->child(nsA(), u"r") : nullptr;
        for (const XmlElement *props : {pPr != nullptr ? pPr->child(nsA(), u"defRPr") : nullptr,
                                        run != nullptr ? run->child(nsA(), u"rPr") : nullptr}) {
            const TextStyle more = runStyle(props, ctx);
            if (!more.present) {
                continue;
            }
            out.style.present = true;
            out.style.size = more.size > 0 ? more.size : out.style.size;
            out.style.bold = more.bold >= 0 ? more.bold : out.style.bold;
            out.style.italic = more.italic >= 0 ? more.italic : out.style.italic;
            out.style.color = more.color.isValid() ? more.color : out.style.color;
            out.style.family = more.family.isEmpty() ? out.style.family : more.family;
            out.style.underline = more.underline.isEmpty() ? out.style.underline : more.underline;
        }
        if (const XmlElement *body = rich->child(nsA(), u"bodyPr")) {
            if (body->hasAttribute(QString(), u"rot") && body->attr(u"rot").toDouble() >= -5400000 && body->attr(u"rot").toDouble() <= 5400000) {
                out.style.rotation = body->attr(u"rot").toDouble() / 60000.0;
            }
            if (!body->attr(u"vert").isEmpty()) {
                out.style.vert = body->attr(u"vert");
            }
        }
    }
    return out;
}

} // namespace QindaOffice::Chart::Read
