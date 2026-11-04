// SPDX-License-Identifier: GPL-3.0-or-later
// Excel's built-in cell styles with the definitions Excel gives them
// (named_styles.h, M107, D-124; ECMA-376 Part 1 §18.8.7 and the presets of
// presetCellStyles.xml): Normal; Good, Bad, Neutral; Calculation, Check Cell,
// Explanatory Text, Input, Linked Cell, Note, Output, Warning Text; Heading
// 1–4, Title, Total; 20 % / 40 % / 60 % – Accent 1…6 and Accent 1…6; Comma,
// Comma [0], Currency, Currency [0], Percent; and the two hyperlink styles
// (not in the gallery). Colours that Excel names by theme slot stay theme
// references, so the styles follow the workbook's theme.

#include "named_styles.h"

#include "number_format.h"
#include "theme_colors.h"

#include <QCoreApplication>

namespace QindaOffice::Calc {

namespace {

QString tr(const char *text)
{
    return QCoreApplication::translate("CellStyles", text);
}

StyleColor literal(quint32 rgb)
{
    return StyleColor(Rgb{quint8((rgb >> 16) & 0xff), quint8((rgb >> 8) & 0xff), quint8(rgb & 0xff)});
}

StyleColor themed(const QVector<Rgb> &palette, int slot, double tint = 0.0)
{
    return StyleColor::theme(slot, tint, themeColor(palette, slot, tint, Rgb{0, 0, 0}));
}

BorderEdge edge(BorderStyle style, const StyleColor &colour)
{
    return BorderEdge{style, colour};
}

void allSides(CellStyle *s, const BorderEdge &line)
{
    s->borders.left = line;
    s->borders.right = line;
    s->borders.top = line;
    s->borders.bottom = line;
}

constexpr StyleGroups kNumber = 1u << unsigned(StyleGroup::Number);
constexpr StyleGroups kFont = 1u << unsigned(StyleGroup::Font);
constexpr StyleGroups kBorder = 1u << unsigned(StyleGroup::Border);
constexpr StyleGroups kFill = 1u << unsigned(StyleGroup::Fill);

BuiltinStyle make(const QString &section, const QString &name, int builtinId, StyleGroups includes, const CellStyle &format)
{
    BuiltinStyle entry;
    entry.section = section;
    entry.style.name = name;
    entry.style.builtinId = builtinId;
    entry.style.includes = includes;
    entry.style.format = format;
    // Excel's styles are bottom-aligned (the file's default, which is not written); the
    // application's own default for a cell with no format of its own is the legacy centre.
    entry.style.format.vAlign = kVAlignBottom;
    return entry;
}

CellStyle solid(const StyleColor &fill)
{
    CellStyle s;
    s.bg = fill;
    return s;
}

} // namespace

QList<BuiltinStyle> builtinNamedStyles(const QVector<Rgb> &palette)
{
    const QString goodBadNeutral = tr("Good, Bad and Neutral");
    const QString dataModel = tr("Data and Model");
    const QString titles = tr("Titles and Headings");
    const QString themed_ = tr("Themed Cell Styles");
    const QString numbers = tr("Number Format");
    QList<BuiltinStyle> styles;

    styles.append(make(goodBadNeutral, QStringLiteral("Normal"), 0, kAllStyleGroups, CellStyle{}));
    {
        CellStyle s = solid(literal(0xFFC7CE));
        s.fg = literal(0x9C0006);
        styles.append(make(goodBadNeutral, QStringLiteral("Bad"), 27, kFont | kFill, s));
    }
    {
        CellStyle s = solid(literal(0xC6EFCE));
        s.fg = literal(0x006100);
        styles.append(make(goodBadNeutral, QStringLiteral("Good"), 26, kFont | kFill, s));
    }
    {
        CellStyle s = solid(literal(0xFFEB9C));
        s.fg = literal(0x9C6500);
        styles.append(make(goodBadNeutral, QStringLiteral("Neutral"), 28, kFont | kFill, s));
    }

    {
        CellStyle s = solid(literal(0xF2F2F2));
        s.bold = true;
        s.fg = literal(0xFA7D00);
        allSides(&s, edge(BorderStyle::Thin, literal(0x7F7F7F)));
        styles.append(make(dataModel, QStringLiteral("Calculation"), 22, kFont | kBorder | kFill, s));
    }
    {
        CellStyle s = solid(literal(0xA5A5A5));
        s.bold = true;
        s.fg = themed(palette, 0);
        allSides(&s, edge(BorderStyle::Double, literal(0x3F3F3F)));
        styles.append(make(dataModel, QStringLiteral("Check Cell"), 23, kFont | kBorder | kFill, s));
    }
    {
        CellStyle s;
        s.italic = true;
        s.fg = literal(0x7F7F7F);
        styles.append(make(dataModel, QStringLiteral("Explanatory Text"), 53, kFont, s));
    }
    {
        CellStyle s = solid(literal(0xFFCC99));
        s.fg = literal(0x3F3F76);
        allSides(&s, edge(BorderStyle::Thin, literal(0x7F7F7F)));
        styles.append(make(dataModel, QStringLiteral("Input"), 20, kFont | kBorder | kFill, s));
    }
    {
        CellStyle s;
        s.fg = literal(0xFA7D00);
        s.borders.bottom = edge(BorderStyle::Double, literal(0xFF8001));
        styles.append(make(dataModel, QStringLiteral("Linked Cell"), 24, kFont | kBorder, s));
    }
    {
        CellStyle s = solid(literal(0xFFFFCC));
        allSides(&s, edge(BorderStyle::Thin, literal(0xB2B2B2)));
        styles.append(make(dataModel, QStringLiteral("Note"), 10, kBorder | kFill, s));
    }
    {
        CellStyle s = solid(literal(0xF2F2F2));
        s.bold = true;
        s.fg = literal(0x3F3F3F);
        allSides(&s, edge(BorderStyle::Thin, literal(0x3F3F3F)));
        styles.append(make(dataModel, QStringLiteral("Output"), 21, kFont | kBorder | kFill, s));
    }
    {
        CellStyle s;
        s.fg = literal(0xFF0000);
        styles.append(make(dataModel, QStringLiteral("Warning Text"), 11, kFont, s));
    }

    const double lighter = 0.3999755851924192;
    {
        CellStyle s;
        s.bold = true;
        s.fontSize = 15;
        s.fg = themed(palette, 3);
        s.borders.bottom = edge(BorderStyle::Thick, themed(palette, 4));
        styles.append(make(titles, QStringLiteral("Heading 1"), 16, kFont | kBorder, s));
    }
    {
        CellStyle s;
        s.bold = true;
        s.fontSize = 13;
        s.fg = themed(palette, 3);
        s.borders.bottom = edge(BorderStyle::Thick, themed(palette, 4, lighter));
        styles.append(make(titles, QStringLiteral("Heading 2"), 17, kFont | kBorder, s));
    }
    {
        CellStyle s;
        s.bold = true;
        s.fontSize = 11;
        s.fg = themed(palette, 3);
        s.borders.bottom = edge(BorderStyle::Medium, themed(palette, 4, lighter));
        styles.append(make(titles, QStringLiteral("Heading 3"), 18, kFont | kBorder, s));
    }
    {
        CellStyle s;
        s.bold = true;
        s.fontSize = 11;
        s.fg = themed(palette, 3);
        styles.append(make(titles, QStringLiteral("Heading 4"), 19, kFont, s));
    }
    {
        CellStyle s;
        s.fontSize = 18;
        s.fg = themed(palette, 3);
        s.fontTraits.scheme = QStringLiteral("major");
        s.fontTraits.family = 2;
        styles.append(make(titles, QStringLiteral("Title"), 15, kFont, s));
    }
    {
        CellStyle s;
        s.bold = true;
        s.borders.top = edge(BorderStyle::Thin, themed(palette, 4));
        s.borders.bottom = edge(BorderStyle::Double, themed(palette, 4));
        styles.append(make(titles, QStringLiteral("Total"), 25, kFont | kBorder, s));
    }

    // 20 % / 40 % / 60 % – Accent n and Accent n: builtinIds 29 … 52 in fours.
    for (int accent = 1; accent <= 6; ++accent) {
        const int slot = 3 + accent;
        const int first = 29 + (accent - 1) * 4; // Accent n, then 20 %, 40 %, 60 %
        const struct {
            const char *label;
            int id;
            double tint;
            int text; // theme slot of the text
        } variants[] = {{"20% - Accent%1", first + 1, 0.79998168889431442, 1},
                        {"40% - Accent%1", first + 2, 0.59999389629810485, 1},
                        {"60% - Accent%1", first + 3, 0.39997558519241921, 0}};
        for (const auto &variant : variants) {
            CellStyle s = solid(themed(palette, slot, variant.tint));
            s.fg = themed(palette, variant.text);
            styles.append(make(themed_, QString::fromLatin1(variant.label).arg(accent), variant.id, kFont | kFill, s));
        }
        CellStyle s = solid(themed(palette, slot));
        s.fg = themed(palette, 0);
        styles.append(make(themed_, QStringLiteral("Accent%1").arg(accent), first, kFont | kFill, s));
    }

    const struct {
        const char *name;
        int id;
        int numFmt;
    } formats[] = {{"Comma", 3, 43}, {"Comma [0]", 6, 41}, {"Currency", 4, 44}, {"Currency [0]", 7, 42}, {"Percent", 5, 9}};
    for (const auto &format : formats) {
        CellStyle s;
        s.numberFormat = NumberFormat::builtinCode(format.numFmt);
        styles.append(make(numbers, QString::fromLatin1(format.name), format.id, kNumber, s));
    }

    // The hyperlink styles are Excel's but not in its gallery.
    {
        CellStyle s;
        s.fg = themed(palette, 10);
        s.underline = Underline(Underline::Single);
        styles.append(make(QString(), QStringLiteral("Hyperlink"), 8, kFont, s));
        CellStyle followed = s;
        followed.fg = themed(palette, 11);
        styles.append(make(QString(), QStringLiteral("Followed Hyperlink"), 9, kFont, followed));
    }
    return styles;
}

} // namespace QindaOffice::Calc
