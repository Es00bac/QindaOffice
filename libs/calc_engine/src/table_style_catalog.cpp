// SPDX-License-Identifier: GPL-3.0-or-later
// The 60 built-in table styles (table_styles.h, M107, D-124): Light 1–21,
// Medium 1–28 and Dark 1–11 as Excel's gallery names and orders them, each
// written from its family's structure — what the header, total, first and
// last column and the stripes look like, in the accent the style's number
// picks (none, then Accent 1…6) — with every colour a theme reference, so a
// workbook's theme recolours them. The preset definitions Excel keeps are
// not in a file (a table names its style); these follow the preset families:
//
//   Light 1–7    lines above and below, under the header; light stripe fills
//   Light 8–14   a filled header with the accent outline; stripes as lines
//   Light 15–21  every cell ruled in the accent; light stripes; heavy header line
//   Medium 1–7   a filled header, white rules, tinted body (Excel's default family)
//   Medium 8–14  a filled header, accent rules between rows, white body
//   Medium 15–21 a tinted body ruled in the accent, a heavy line under the header
//   Medium 22–28 a filled header, rules above and below only, tinted stripes
//   Dark 1–7     a dark body in the accent with a black header and white text
//   Dark 8–11    a tinted body, the accent and its neighbour in the stripes

#include "table_styles.h"

#include "theme_colors.h"

#include <QCoreApplication>
#include <QRegularExpression>

namespace QindaOffice::Calc {

namespace {

struct Ctx {
    const QVector<Rgb> &palette;
    int slot;     // theme slot of the style's colour: 4 … 9, or 1 (black) for the plain variant
    int slot2;    // Dark 8–11: the stripes' colour
    bool plain;   // the "no accent" variant
};

StyleColor themed(const Ctx &c, int slot, double tint = 0.0)
{
    return StyleColor::theme(slot, tint, themeColor(c.palette, slot, tint, Rgb{0, 0, 0}));
}

StyleColor accent(const Ctx &c, double tint = 0.0)
{
    return themed(c, c.slot, tint);
}

StyleColor white(const Ctx &c)
{
    return themed(c, 0);
}

StyleColor black(const Ctx &c)
{
    return themed(c, 1);
}

BorderEdge line(BorderStyle style, const StyleColor &color)
{
    return BorderEdge{style, color};
}

ElementFormat boldFormat()
{
    ElementFormat f;
    f.bold = true;
    return f;
}

// A plain variant tints black toward white, so it needs lighter tints to read as the same family.
double light(const Ctx &c, double accented)
{
    return c.plain ? accented + (accented >= 0.7 ? 0.1 : 0.2) : accented;
}

using Builder = void (*)(const Ctx &, TableStyleDef *);

void lightLines(const Ctx &c, TableStyleDef *s)
{
    ElementFormat whole;
    whole.fontColor = black(c);
    whole.top = line(BorderStyle::Thin, accent(c));
    whole.bottom = whole.top;
    ElementFormat header = boldFormat();
    header.bottom = line(BorderStyle::Thin, accent(c));
    ElementFormat total = boldFormat();
    total.top = line(BorderStyle::Double, accent(c));
    ElementFormat stripe;
    stripe.fill = accent(c, light(c, 0.8));
    s->setElement(TableElement::WholeTable, whole);
    s->setElement(TableElement::HeaderRow, header);
    s->setElement(TableElement::TotalRow, total);
    s->setElement(TableElement::FirstColumn, boldFormat());
    s->setElement(TableElement::LastColumn, boldFormat());
    s->setElement(TableElement::FirstRowStripe, stripe);
    s->setElement(TableElement::FirstColumnStripe, stripe);
}

void lightFilledHeader(const Ctx &c, TableStyleDef *s)
{
    ElementFormat whole;
    whole.fontColor = black(c);
    whole.left = line(BorderStyle::Thin, accent(c));
    whole.right = whole.left;
    whole.top = whole.left;
    whole.bottom = whole.left;
    ElementFormat header = boldFormat();
    header.fontColor = white(c);
    header.fill = accent(c);
    ElementFormat total = boldFormat();
    total.top = line(BorderStyle::Double, accent(c));
    ElementFormat rowStripe;
    rowStripe.top = line(BorderStyle::Thin, accent(c));
    rowStripe.bottom = rowStripe.top;
    ElementFormat columnStripe;
    columnStripe.left = line(BorderStyle::Thin, accent(c));
    columnStripe.right = columnStripe.left;
    s->setElement(TableElement::WholeTable, whole);
    s->setElement(TableElement::HeaderRow, header);
    s->setElement(TableElement::TotalRow, total);
    s->setElement(TableElement::FirstColumn, boldFormat());
    s->setElement(TableElement::LastColumn, boldFormat());
    s->setElement(TableElement::FirstRowStripe, rowStripe);
    s->setElement(TableElement::FirstColumnStripe, columnStripe);
}

void lightGrid(const Ctx &c, TableStyleDef *s)
{
    ElementFormat whole;
    whole.fontColor = black(c);
    whole.left = line(BorderStyle::Thin, accent(c));
    whole.right = whole.left;
    whole.top = whole.left;
    whole.bottom = whole.left;
    whole.vertical = whole.left;
    whole.horizontal = whole.left;
    ElementFormat header = boldFormat();
    header.bottom = line(BorderStyle::Medium, accent(c));
    ElementFormat total = boldFormat();
    total.top = line(BorderStyle::Medium, accent(c));
    ElementFormat stripe;
    stripe.fill = accent(c, light(c, 0.8));
    s->setElement(TableElement::WholeTable, whole);
    s->setElement(TableElement::HeaderRow, header);
    s->setElement(TableElement::TotalRow, total);
    s->setElement(TableElement::FirstColumn, boldFormat());
    s->setElement(TableElement::LastColumn, boldFormat());
    s->setElement(TableElement::FirstRowStripe, stripe);
    s->setElement(TableElement::FirstColumnStripe, stripe);
}

void mediumWhiteRules(const Ctx &c, TableStyleDef *s)
{
    ElementFormat whole;
    whole.fontColor = black(c);
    whole.fill = accent(c, light(c, 0.8));
    whole.left = line(BorderStyle::Thin, white(c));
    whole.right = whole.left;
    whole.top = whole.left;
    whole.bottom = whole.left;
    whole.vertical = whole.left;
    whole.horizontal = whole.left;
    ElementFormat header = boldFormat();
    header.fontColor = white(c);
    header.fill = accent(c);
    header.bottom = line(BorderStyle::Medium, white(c));
    ElementFormat total = boldFormat();
    total.fontColor = white(c);
    total.fill = accent(c);
    total.top = line(BorderStyle::Double, white(c));
    ElementFormat edgeColumn = boldFormat();
    edgeColumn.fontColor = white(c);
    edgeColumn.fill = accent(c);
    ElementFormat stripe;
    stripe.fill = accent(c, light(c, 0.6));
    s->setElement(TableElement::WholeTable, whole);
    s->setElement(TableElement::HeaderRow, header);
    s->setElement(TableElement::TotalRow, total);
    s->setElement(TableElement::FirstColumn, edgeColumn);
    s->setElement(TableElement::LastColumn, edgeColumn);
    s->setElement(TableElement::FirstRowStripe, stripe);
    s->setElement(TableElement::FirstColumnStripe, stripe);
}

void mediumAccentRules(const Ctx &c, TableStyleDef *s)
{
    ElementFormat whole;
    whole.fontColor = black(c);
    whole.left = line(BorderStyle::Thin, accent(c));
    whole.right = whole.left;
    whole.top = whole.left;
    whole.bottom = whole.left;
    whole.horizontal = whole.left;
    ElementFormat header = boldFormat();
    header.fontColor = white(c);
    header.fill = accent(c);
    ElementFormat total = boldFormat();
    total.top = line(BorderStyle::Double, accent(c));
    ElementFormat stripe;
    stripe.fill = accent(c, light(c, 0.8));
    s->setElement(TableElement::WholeTable, whole);
    s->setElement(TableElement::HeaderRow, header);
    s->setElement(TableElement::TotalRow, total);
    s->setElement(TableElement::FirstColumn, boldFormat());
    s->setElement(TableElement::LastColumn, boldFormat());
    s->setElement(TableElement::FirstRowStripe, stripe);
    s->setElement(TableElement::FirstColumnStripe, stripe);
}

void mediumTintedGrid(const Ctx &c, TableStyleDef *s)
{
    ElementFormat whole;
    whole.fontColor = black(c);
    whole.fill = accent(c, light(c, 0.8));
    whole.left = line(BorderStyle::Thin, accent(c));
    whole.right = whole.left;
    whole.top = whole.left;
    whole.bottom = whole.left;
    whole.vertical = whole.left;
    whole.horizontal = whole.left;
    ElementFormat header = boldFormat();
    header.bottom = line(BorderStyle::Medium, accent(c));
    ElementFormat total = boldFormat();
    total.top = line(BorderStyle::Medium, accent(c));
    ElementFormat stripe;
    stripe.fill = accent(c, light(c, 0.6));
    s->setElement(TableElement::WholeTable, whole);
    s->setElement(TableElement::HeaderRow, header);
    s->setElement(TableElement::TotalRow, total);
    s->setElement(TableElement::FirstColumn, boldFormat());
    s->setElement(TableElement::LastColumn, boldFormat());
    s->setElement(TableElement::FirstRowStripe, stripe);
    s->setElement(TableElement::FirstColumnStripe, stripe);
}

void mediumLines(const Ctx &c, TableStyleDef *s)
{
    ElementFormat whole;
    whole.fontColor = black(c);
    whole.top = line(BorderStyle::Thin, accent(c));
    whole.bottom = whole.top;
    ElementFormat header = boldFormat();
    header.fontColor = white(c);
    header.fill = accent(c);
    ElementFormat total = boldFormat();
    total.fill = accent(c, light(c, 0.8));
    total.top = line(BorderStyle::Double, accent(c));
    ElementFormat stripe;
    stripe.fill = accent(c, light(c, 0.8));
    s->setElement(TableElement::WholeTable, whole);
    s->setElement(TableElement::HeaderRow, header);
    s->setElement(TableElement::TotalRow, total);
    s->setElement(TableElement::FirstColumn, boldFormat());
    s->setElement(TableElement::LastColumn, boldFormat());
    s->setElement(TableElement::FirstRowStripe, stripe);
    s->setElement(TableElement::FirstColumnStripe, stripe);
}

void darkBody(const Ctx &c, TableStyleDef *s)
{
    ElementFormat whole;
    whole.fontColor = white(c);
    whole.fill = c.plain ? themed(c, 1, 0.35) : accent(c, -0.5);
    ElementFormat header = boldFormat();
    header.fontColor = white(c);
    header.fill = black(c);
    header.bottom = line(BorderStyle::Medium, white(c));
    ElementFormat total = boldFormat();
    total.fontColor = white(c);
    total.fill = black(c);
    total.top = line(BorderStyle::Double, white(c));
    ElementFormat stripe;
    stripe.fill = c.plain ? themed(c, 1, 0.25) : accent(c, -0.25);
    ElementFormat edgeColumn = boldFormat();
    edgeColumn.fontColor = white(c);
    s->setElement(TableElement::WholeTable, whole);
    s->setElement(TableElement::HeaderRow, header);
    s->setElement(TableElement::TotalRow, total);
    s->setElement(TableElement::FirstColumn, edgeColumn);
    s->setElement(TableElement::LastColumn, edgeColumn);
    s->setElement(TableElement::FirstRowStripe, stripe);
    s->setElement(TableElement::FirstColumnStripe, stripe);
}

void darkPair(const Ctx &c, TableStyleDef *s)
{
    ElementFormat whole;
    whole.fontColor = black(c);
    whole.fill = accent(c, light(c, 0.8));
    ElementFormat header = boldFormat();
    header.fontColor = white(c);
    header.fill = accent(c);
    ElementFormat total = boldFormat();
    total.fontColor = white(c);
    total.fill = accent(c);
    total.top = line(BorderStyle::Double, white(c));
    ElementFormat edgeColumn = boldFormat();
    edgeColumn.fontColor = white(c);
    edgeColumn.fill = accent(c);
    ElementFormat stripe;
    stripe.fill = themed(c, c.slot2, light(c, 0.8));
    s->setElement(TableElement::WholeTable, whole);
    s->setElement(TableElement::HeaderRow, header);
    s->setElement(TableElement::TotalRow, total);
    s->setElement(TableElement::FirstColumn, edgeColumn);
    s->setElement(TableElement::LastColumn, edgeColumn);
    s->setElement(TableElement::FirstRowStripe, stripe);
    s->setElement(TableElement::FirstColumnStripe, stripe);
}

struct Entry {
    QString name;
    Builder build;
    int variant; // 0: none, 1 … 6: Accent n; Dark 8–11: the pair index
};

const QList<Entry> &entries()
{
    static const QList<Entry> list = [] {
        QList<Entry> out;
        const Builder lights[] = {lightLines, lightFilledHeader, lightGrid};
        for (int n = 1; n <= 21; ++n) {
            out.append({QStringLiteral("TableStyleLight%1").arg(n), lights[(n - 1) / 7], (n - 1) % 7});
        }
        const Builder mediums[] = {mediumWhiteRules, mediumAccentRules, mediumTintedGrid, mediumLines};
        for (int n = 1; n <= 28; ++n) {
            out.append({QStringLiteral("TableStyleMedium%1").arg(n), mediums[(n - 1) / 7], (n - 1) % 7});
        }
        for (int n = 1; n <= 7; ++n) {
            out.append({QStringLiteral("TableStyleDark%1").arg(n), darkBody, n - 1});
        }
        for (int n = 8; n <= 11; ++n) {
            out.append({QStringLiteral("TableStyleDark%1").arg(n), darkPair, n - 8});
        }
        return out;
    }();
    return list;
}

} // namespace

const QStringList &builtinTableStyleNames()
{
    static const QStringList names = [] {
        QStringList list;
        for (const Entry &entry : entries()) {
            list.append(entry.name);
        }
        return list;
    }();
    return names;
}

QString tableStyleDisplayName(const QString &name)
{
    // TableStyleMedium2 → Table Style Medium 2.
    static const QRegularExpression pattern(QStringLiteral("^TableStyle(Light|Medium|Dark)(\\d+)$"));
    const QRegularExpressionMatch match = pattern.match(name);
    if (!match.hasMatch()) {
        return name;
    }
    return QCoreApplication::translate("TableStyles", "Table Style %1 %2").arg(match.captured(1), match.captured(2));
}

QString tableStyleFamily(const QString &name)
{
    if (name.startsWith(QLatin1String("TableStyleLight"))) {
        return QCoreApplication::translate("TableStyles", "Light");
    }
    if (name.startsWith(QLatin1String("TableStyleMedium"))) {
        return QCoreApplication::translate("TableStyles", "Medium");
    }
    if (name.startsWith(QLatin1String("TableStyleDark"))) {
        return QCoreApplication::translate("TableStyles", "Dark");
    }
    return QCoreApplication::translate("TableStyles", "Custom");
}

std::optional<TableStyleDef> builtinTableStyle(const QString &name, const QVector<Rgb> &palette)
{
    for (const Entry &entry : entries()) {
        if (entry.name != name) {
            continue;
        }
        const bool pair = name.startsWith(QLatin1String("TableStyleDark")) && name.mid(14).toInt() >= 8;
        Ctx ctx{palette, entry.variant == 0 ? 1 : 3 + entry.variant, 1, entry.variant == 0};
        if (pair) {
            // Dark 8: black and black; 9: Accent 1 / 2; 10: Accent 3 / 4; 11: Accent 5 / 6.
            ctx.plain = entry.variant == 0;
            ctx.slot = ctx.plain ? 1 : 4 + (entry.variant - 1) * 2;
            ctx.slot2 = ctx.plain ? 1 : ctx.slot + 1;
        }
        TableStyleDef style;
        style.name = name;
        style.forTable = true;
        style.forPivot = false;
        entry.build(ctx, &style);
        return style;
    }
    return std::nullopt;
}

} // namespace QindaOffice::Calc
