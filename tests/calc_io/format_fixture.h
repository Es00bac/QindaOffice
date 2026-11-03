// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// The M99 (D-115) cell format fixture: an Excel-shaped styles part and shared
// strings built by hand — every border style in a colour per side, the
// diagonals, every alignment, rotation, indent and shrink, the underline
// kinds, superscript and subscript, theme, indexed and literal colours, all
// nineteen fill patterns and the gradients, the named cell styles, a custom
// number format, a dxf, runs and phonetic guides. The cells hold one number
// each, row r (1-based) using xf `xf[r]`, so a test reads the style of row r.
// Nothing here is a real workbook's content.

#include "excel_package.h"

#include <QByteArray>
#include <QHash>
#include <QList>

namespace QindaOffice::Test::Format {

// The stock theme (QXlsx's, schema-valid) with accent1 recoloured 0x112233
// and accent2 0x445566, so a theme reference resolves to a known colour.
inline QByteArray recolouredTheme(QByteArray stock)
{
    stock.replace("4F81BD", "112233");
    stock.replace("C0504D", "445566");
    return stock;
}

inline const QStringList &borderStyleNames()
{
    static const QStringList names{QStringLiteral("thin"),         QStringLiteral("medium"),     QStringLiteral("dashed"),
                                   QStringLiteral("dotted"),       QStringLiteral("thick"),      QStringLiteral("double"),
                                   QStringLiteral("hair"),         QStringLiteral("mediumDashed"), QStringLiteral("dashDot"),
                                   QStringLiteral("mediumDashDot"), QStringLiteral("dashDotDot"), QStringLiteral("mediumDashDotDot"),
                                   QStringLiteral("slantDashDot")};
    return names;
}

inline const QStringList &patternNames()
{
    // solid and the sixteen patterns after gray125 (fills 2…18); none and gray125 are fills 0 and 1.
    static const QStringList names{QStringLiteral("solid"),        QStringLiteral("mediumGray"),   QStringLiteral("darkGray"),
                                   QStringLiteral("lightGray"),    QStringLiteral("darkHorizontal"), QStringLiteral("darkVertical"),
                                   QStringLiteral("darkDown"),     QStringLiteral("darkUp"),       QStringLiteral("darkGrid"),
                                   QStringLiteral("darkTrellis"),  QStringLiteral("lightHorizontal"), QStringLiteral("lightVertical"),
                                   QStringLiteral("lightDown"),    QStringLiteral("lightUp"),      QStringLiteral("lightGrid"),
                                   QStringLiteral("lightTrellis"), QStringLiteral("gray0625")};
    return names;
}

// Which xf (hence which row, 1-based) each feature sits on.
struct Rows {
    int borderFirst = 0;        // 13 rows, one per style
    int diagonalBoth = 0;
    int diagonalUpThick = 0;
    int bordersMixed = 0;
    int fillFirst = 0;          // patternNames().size() rows, in order
    int gradientLinear = 0;
    int gradientPath = 0;
    int gradientPlain = 0;
    int fontFirst = 0;          // fonts 1…8
    int alignFirst = 0;         // see alignments()
    int rotationFirst = 0;      // 45, 90, 135, 180, 255
    int indented = 0;
    int shrink = 0;
    int wrapped = 0;
    int rtl = 0;
    int justifyLast = 0;
    int relative = 0;
    int unlocked = 0;
    int quoted = 0;
    int named = 0;              // xfId = 1
    int customFormat = 0;
    int last = 0;
};

inline const QList<QPair<QString, QString>> &alignments()
{
    // horizontal=…, vertical=… (empty: not stated), one xf each.
    static const QList<QPair<QString, QString>> list{
        {QStringLiteral("general"), {}},         {QStringLiteral("left"), {}},     {QStringLiteral("center"), {}},
        {QStringLiteral("right"), {}},           {QStringLiteral("fill"), {}},     {QStringLiteral("justify"), {}},
        {QStringLiteral("centerContinuous"), {}}, {QStringLiteral("distributed"), {}}, {{}, QStringLiteral("top")},
        {{}, QStringLiteral("center")},          {{}, QStringLiteral("bottom")},   {{}, QStringLiteral("justify")},
        {{}, QStringLiteral("distributed")},
    };
    return list;
}

struct Built {
    QByteArray styles;
    Rows rows;
    int xfCount = 0;
};

inline QByteArray colorAttr(const QString &kind, int n)
{
    // Eight colours cycle: rgb, theme, theme+tint, indexed, rgb … so every kind appears on every style.
    switch (n % 4) {
    case 0:
        return QByteArrayLiteral(" rgb=\"FF") + QByteArray::number(0x100000 + n * 0x0A0B0C, 16).right(6).toUpper() + '"';
    case 1:
        return QByteArrayLiteral(" theme=\"4\"");
    case 2:
        return QByteArrayLiteral(" theme=\"5\" tint=\"-0.249977111117893\"");
    default:
        return QByteArrayLiteral(" indexed=\"10\"");
    }
    Q_UNUSED(kind);
}

inline Built buildStyles()
{
    Built out;
    QByteArray fonts;
    const QList<QByteArray> fontList{
        "<font><sz val=\"11\"/><color theme=\"1\"/><name val=\"Calibri\"/><family val=\"2\"/><scheme val=\"minor\"/></font>",
        "<font><b/><i/><sz val=\"10.5\"/><color rgb=\"FFC00000\"/><name val=\"Arial\"/><family val=\"2\"/></font>",
        "<font><u val=\"double\"/><sz val=\"11\"/><color theme=\"4\" tint=\"0.39997558519241921\"/><name val=\"Calibri\"/>"
        "<family val=\"2\"/><scheme val=\"minor\"/></font>",
        "<font><u val=\"singleAccounting\"/><sz val=\"11\"/><name val=\"Calibri\"/></font>",
        "<font><u val=\"doubleAccounting\"/><sz val=\"11\"/><name val=\"Calibri\"/></font>",
        "<font><vertAlign val=\"superscript\"/><sz val=\"11\"/><name val=\"Calibri\"/></font>",
        "<font><strike/><vertAlign val=\"subscript\"/><sz val=\"11\"/><name val=\"Calibri\"/></font>",
        "<font><u/><sz val=\"9\"/><color indexed=\"12\"/><name val=\"Courier New\"/><family val=\"3\"/><charset val=\"1\"/>"
        "<outline/><shadow/></font>",
        "<font><sz val=\"8\"/><name val=\"MS Gothic\"/><family val=\"3\"/><charset val=\"128\"/></font>",
    };
    for (const QByteArray &font : fontList) {
        fonts += font;
    }
    QByteArray fills = QByteArrayLiteral("<fill><patternFill patternType=\"none\"/></fill>"
                                         "<fill><patternFill patternType=\"gray125\"/></fill>");
    int n = 0;
    for (const QString &pattern : patternNames()) {
        if (pattern == QLatin1String("solid")) {
            fills += QByteArrayLiteral("<fill><patternFill patternType=\"solid\"><fgColor theme=\"5\" tint=\"-0.249977111117893\"/>"
                                       "<bgColor indexed=\"64\"/></patternFill></fill>");
        } else {
            fills += QByteArrayLiteral("<fill><patternFill patternType=\"") + pattern.toLatin1() + QByteArrayLiteral("\"><fgColor")
                + colorAttr({}, n) + QByteArrayLiteral("/><bgColor") + colorAttr({}, n + 1) + QByteArrayLiteral("/></patternFill></fill>");
        }
        ++n;
    }
    const int gradientFirst = 2 + int(patternNames().size());
    fills += QByteArrayLiteral("<fill><gradientFill degree=\"45\"><stop position=\"0\"><color rgb=\"FFFF0000\"/></stop>"
                               "<stop position=\"0.5\"><color theme=\"4\" tint=\"0.39997558519241921\"/></stop>"
                               "<stop position=\"1\"><color indexed=\"12\"/></stop></gradientFill></fill>"
                               "<fill><gradientFill type=\"path\" left=\"0.5\" right=\"0.5\" top=\"0.5\" bottom=\"0.5\">"
                               "<stop position=\"0\"><color rgb=\"FFFFFFFF\"/></stop><stop position=\"1\"><color rgb=\"FF0000FF\"/></stop>"
                               "</gradientFill></fill>"
                               "<fill><gradientFill><stop position=\"0\"><color rgb=\"FF00FF00\"/></stop>"
                               "<stop position=\"1\"><color rgb=\"FF000000\"/></stop></gradientFill></fill>");
    QByteArray borders = QByteArrayLiteral("<border><left/><right/><top/><bottom/><diagonal/></border>");
    n = 0;
    for (const QString &style : borderStyleNames()) {
        const QByteArray s = style.toLatin1();
        borders += QByteArrayLiteral("<border><left style=\"") + s + QByteArrayLiteral("\"><color") + colorAttr({}, 0)
            + QByteArrayLiteral("/></left><right style=\"") + s + QByteArrayLiteral("\"><color") + colorAttr({}, 1)
            + QByteArrayLiteral("/></right><top style=\"") + s + QByteArrayLiteral("\"><color") + colorAttr({}, 2)
            + QByteArrayLiteral("/></top><bottom style=\"") + s + QByteArrayLiteral("\"><color auto=\"1\"/></bottom><diagonal/></border>");
        ++n;
    }
    const int borderBoth = 1 + int(borderStyleNames().size());
    borders += QByteArrayLiteral("<border diagonalUp=\"1\" diagonalDown=\"1\"><left/><right/><top/><bottom/>"
                                 "<diagonal style=\"medium\"><color rgb=\"FF00FF00\"/></diagonal></border>"
                                 "<border diagonalUp=\"1\"><left/><right/><top/><bottom/><diagonal style=\"thick\"><color auto=\"1\"/></diagonal></border>"
                                 "<border><left style=\"thin\"><color auto=\"1\"/></left><right style=\"double\"><color rgb=\"FFFF0000\"/></right>"
                                 "<top/><bottom style=\"mediumDashDotDot\"><color theme=\"4\"/></bottom><diagonal/></border>");
    // The xfs: xf 0 is the Normal style's; row r of the sheet uses xf r.
    QList<QByteArray> xfs;
    xfs.append("<xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\" xfId=\"0\"/>");
    const auto add = [&xfs](const QByteArray &attrs, const QByteArray &children = {}) {
        xfs.append(QByteArrayLiteral("<xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\" xfId=\"0\"") + attrs
                   + (children.isEmpty() ? QByteArrayLiteral("/>") : '>' + children + QByteArrayLiteral("</xf>")));
        return int(xfs.size()) - 1;
    };
    const auto set = [&xfs](int index, const QByteArray &attr, const QByteArray &value) {
        xfs[index].replace(' ' + attr + QByteArrayLiteral("=\"0\""), ' ' + attr + QByteArrayLiteral("=\"") + value + '"');
    };
    Rows &r = out.rows;
    r.borderFirst = int(xfs.size());
    for (int i = 0; i < borderStyleNames().size(); ++i) {
        set(add(" applyBorder=\"1\""), "borderId", QByteArray::number(1 + i));
    }
    r.diagonalBoth = add(" applyBorder=\"1\"");
    set(r.diagonalBoth, "borderId", QByteArray::number(borderBoth));
    r.diagonalUpThick = add(" applyBorder=\"1\"");
    set(r.diagonalUpThick, "borderId", QByteArray::number(borderBoth + 1));
    r.bordersMixed = add(" applyBorder=\"1\"");
    set(r.bordersMixed, "borderId", QByteArray::number(borderBoth + 2));
    r.fillFirst = int(xfs.size());
    for (int i = 0; i < patternNames().size(); ++i) {
        set(add(" applyFill=\"1\""), "fillId", QByteArray::number(2 + i));
    }
    r.gradientLinear = add(" applyFill=\"1\"");
    set(r.gradientLinear, "fillId", QByteArray::number(gradientFirst));
    r.gradientPath = add(" applyFill=\"1\"");
    set(r.gradientPath, "fillId", QByteArray::number(gradientFirst + 1));
    r.gradientPlain = add(" applyFill=\"1\"");
    set(r.gradientPlain, "fillId", QByteArray::number(gradientFirst + 2));
    r.fontFirst = int(xfs.size());
    for (int i = 1; i < fontList.size(); ++i) {
        set(add(" applyFont=\"1\""), "fontId", QByteArray::number(i));
    }
    r.alignFirst = int(xfs.size());
    for (const auto &[horizontal, vertical] : alignments()) {
        add(" applyAlignment=\"1\"", QByteArrayLiteral("<alignment")
                + (horizontal.isEmpty() ? QByteArray() : QByteArrayLiteral(" horizontal=\"") + horizontal.toLatin1() + '"')
                + (vertical.isEmpty() ? QByteArray() : QByteArrayLiteral(" vertical=\"") + vertical.toLatin1() + '"')
                + QByteArrayLiteral("/>"));
    }
    r.rotationFirst = int(xfs.size());
    for (const int degrees : {45, 90, 135, 180, 255}) {
        add(" applyAlignment=\"1\"", QByteArrayLiteral("<alignment textRotation=\"") + QByteArray::number(degrees) + QByteArrayLiteral("\"/>"));
    }
    r.indented = add(" applyAlignment=\"1\"", "<alignment horizontal=\"left\" indent=\"3\"/>");
    r.shrink = add(" applyAlignment=\"1\"", "<alignment shrinkToFit=\"1\"/>");
    r.wrapped = add(" applyAlignment=\"1\"", "<alignment vertical=\"top\" wrapText=\"1\"/>");
    r.rtl = add(" applyAlignment=\"1\"", "<alignment readingOrder=\"2\"/>");
    r.justifyLast = add(" applyAlignment=\"1\"", "<alignment horizontal=\"justify\" justifyLastLine=\"1\"/>");
    r.relative = add(" applyAlignment=\"1\"", "<alignment horizontal=\"left\" indent=\"2\" relativeIndent=\"-1\"/>");
    r.unlocked = add(" applyProtection=\"1\"", "<protection locked=\"0\" hidden=\"1\"/>");
    r.quoted = add(" quotePrefix=\"1\"");
    r.named = add(" applyFont=\"1\"");
    set(r.named, "xfId", "1");
    set(r.named, "fontId", "1");
    r.customFormat = add(" applyNumberFormat=\"1\"");
    set(r.customFormat, "numFmtId", "164");
    r.last = int(xfs.size()) - 1;
    out.xfCount = int(xfs.size());

    QByteArray cellXfs;
    for (const QByteArray &xf : xfs) {
        cellXfs += xf;
    }
    out.styles = QByteArrayLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
                                   "<styleSheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\">"
                                   "<numFmts count=\"1\"><numFmt numFmtId=\"164\" formatCode=\"#,##0.00&quot; units&quot;\"/></numFmts>")
        + "<fonts count=\"" + QByteArray::number(fontList.size()) + "\">" + fonts + "</fonts>"
        + "<fills count=\"" + QByteArray::number(2 + patternNames().size() + 3) + "\">" + fills + "</fills>"
        + "<borders count=\"" + QByteArray::number(borderBoth + 3) + "\">" + borders + "</borders>"
        + "<cellStyleXfs count=\"2\"><xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\"/>"
          "<xf numFmtId=\"0\" fontId=\"1\" fillId=\"0\" borderId=\"1\" applyFont=\"1\" applyBorder=\"1\"/></cellStyleXfs>"
        + "<cellXfs count=\"" + QByteArray::number(xfs.size()) + "\">" + cellXfs + "</cellXfs>"
        + "<cellStyles count=\"2\"><cellStyle name=\"Normal\" xfId=\"0\" builtinId=\"0\"/>"
          "<cellStyle name=\"Heading 9\" xfId=\"1\"/></cellStyles>"
          "<dxfs count=\"1\"><dxf><font><b/><color rgb=\"FF9C0006\"/></font><fill><patternFill><bgColor rgb=\"FFFFC7CE\"/></patternFill></fill></dxf></dxfs>"
          "<tableStyles count=\"0\" defaultTableStyle=\"TableStyleMedium2\" defaultPivotStyle=\"PivotStyleLight16\"/>"
          "<colors><indexedColors><rgbColor rgb=\"FF000000\"/><rgbColor rgb=\"FFFFFFFF\"/><rgbColor rgb=\"FFFF0000\"/>"
          "<rgbColor rgb=\"FF00FF00\"/><rgbColor rgb=\"FF0000FF\"/><rgbColor rgb=\"FFFFFF00\"/><rgbColor rgb=\"FFFF00FF\"/>"
          "<rgbColor rgb=\"FF00FFFF\"/><rgbColor rgb=\"FF000000\"/><rgbColor rgb=\"FFFFFFFF\"/><rgbColor rgb=\"FF123456\"/>"
          "<rgbColor rgb=\"FF00FF00\"/><rgbColor rgb=\"FF654321\"/></indexedColors></colors>"
          "</styleSheet>";
    return out;
}

} // namespace QindaOffice::Test::Format
