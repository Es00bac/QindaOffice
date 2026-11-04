// SPDX-License-Identifier: GPL-3.0-or-later
// M99 (D-115): cell formatting fidelity through calc_io. An Excel-shaped
// styles part and shared strings built by hand (format_fixture.h) are read
// — every border style with a colour per side and the diagonals, every
// alignment with rotation, indent and shrink, the underline kinds and
// scripts, theme / indexed / literal colours, all nineteen fill patterns and
// the gradients, the named cell styles, runs, phonetic guides and tab
// colours —, saved, validated against the ECMA-376 schemas, read back equal,
// and the parts nobody touched come out equivalent. A format edited in one
// cell appends instead of rewriting the tables. tst_calc_io_format_made
// writes a workbook made in the model and has LibreOffice draw it.

#include "format_test_base.h"

#include <QGuiApplication>
#include <QRegularExpression>

using namespace QindaOffice::Calc;
using namespace QindaOffice::Test;

class CalcIoFormatTest : public FormatTestBase {
    Q_OBJECT
private slots:
    void initTestCase();
    void readsEveryBorderStyleColourAndDiagonal();
    void readsEveryAlignmentRotationIndentAndShrink();
    void readsFontKindsScriptsAndColours();
    void readsEveryPatternAndGradient();
    void readsNamedStyleCustomFormatAndProtection();
    void readsRunsInSharedAndInlineStringsAndPhoneticGuides();
    void readsTabColours();
    void savedPackageIsValidAndReadsBackEqual();
    void untouchedStylePartsComeOutEquivalent();
    void editingOneFormatAppendsInsteadOfRewriting();
};

void CalcIoFormatTest::initTestCase()
{
    initFixture();
}

void CalcIoFormatTest::readsEveryBorderStyleColourAndDiagonal()
{
    Workbook wb;
    QString error;
    QVERIFY2(openFixture(&wb, &error), qPrintable(error));
    const QList<BorderStyle> expected{BorderStyle::Thin,   BorderStyle::Medium,        BorderStyle::Dashed,
                                      BorderStyle::Dotted, BorderStyle::Thick,         BorderStyle::Double,
                                      BorderStyle::Hair,   BorderStyle::MediumDashed,  BorderStyle::DashDot,
                                      BorderStyle::MediumDashDot, BorderStyle::DashDotDot, BorderStyle::MediumDashDotDot,
                                      BorderStyle::SlantDashDot};
    QCOMPARE(expected.size(), Format::borderStyleNames().size());
    for (int i = 0; i < expected.size(); ++i) {
        const CellStyle *style = rowStyle(wb, m_built.rows.borderFirst + i);
        QVERIFY2(style != nullptr, qPrintable(Format::borderStyleNames().at(i)));
        const QByteArray name = Format::borderStyleNames().at(i).toLatin1();
        for (const BorderEdge *edge : {&style->borders.left, &style->borders.right, &style->borders.top, &style->borders.bottom}) {
            QVERIFY2(edge->style == expected.at(i), name.constData());
        }
        verifyCycleColor(style->borders.left.color, 0, name.constData());
        verifyCycleColor(style->borders.right.color, 1, name.constData());
        verifyCycleColor(style->borders.top.color, 2, name.constData());
        QVERIFY2(!style->borders.bottom.color.has_value(), name.constData()); // auto
        QVERIFY2(!style->borders.diagonal.visible() && !style->borders.diagonalUp && !style->borders.diagonalDown, name.constData());
    }
    // The diagonals: both directions with a style and colour, up alone, and a mix of sides.
    const CellStyle *both = rowStyle(wb, m_built.rows.diagonalBoth);
    QVERIFY(both != nullptr);
    QVERIFY(both->borders.diagonalUp && both->borders.diagonalDown);
    QCOMPARE(both->borders.diagonal.style, BorderStyle::Medium);
    verifyColor(both->borders.diagonal.color, StyleColor::Kind::Rgb, 0, 0.0, hex(0x00FF00), "diagonal colour");
    QVERIFY(!both->borders.left.visible());
    const CellStyle *up = rowStyle(wb, m_built.rows.diagonalUpThick);
    QVERIFY(up != nullptr);
    QVERIFY(up->borders.diagonalUp && !up->borders.diagonalDown);
    QCOMPARE(up->borders.diagonal.style, BorderStyle::Thick);
    const CellStyle *mixed = rowStyle(wb, m_built.rows.bordersMixed);
    QVERIFY(mixed != nullptr);
    QCOMPARE(mixed->borders.left.style, BorderStyle::Thin);
    QCOMPARE(mixed->borders.right.style, BorderStyle::Double);
    verifyColor(mixed->borders.right.color, StyleColor::Kind::Rgb, 0, 0.0, hex(0xFF0000), "mixed right");
    QCOMPARE(mixed->borders.top.style, BorderStyle::None);
    QCOMPARE(mixed->borders.bottom.style, BorderStyle::MediumDashDotDot);
    verifyColor(mixed->borders.bottom.color, StyleColor::Kind::Theme, 4, 0.0, hex(0x112233), "mixed bottom");
    QCOMPARE(mixed->borders.mask(), 0b1011);
}

void CalcIoFormatTest::readsEveryAlignmentRotationIndentAndShrink()
{
    Workbook wb;
    QString error;
    QVERIFY2(openFixture(&wb, &error), qPrintable(error));
    const QList<int> horizontal{kAlignGeneral, kAlignLeft, kAlignCenter, kAlignRight, kAlignFill, kAlignJustify,
                                kAlignCenterContinuous, kAlignDistributed};
    for (int i = 0; i < horizontal.size(); ++i) {
        const CellStyle *style = rowStyle(wb, m_built.rows.alignFirst + i);
        QVERIFY(style != nullptr || horizontal.at(i) == kAlignGeneral);
        if (style != nullptr) {
            QCOMPARE(style->alignment, horizontal.at(i));
        }
    }
    const QList<int> vertical{kVAlignTop, kVAlignCenter, kVAlignBottom, kVAlignJustify, kVAlignDistributed};
    for (int i = 0; i < vertical.size(); ++i) {
        const CellStyle *style = rowStyle(wb, m_built.rows.alignFirst + int(horizontal.size()) + i);
        QVERIFY(style != nullptr);
        QCOMPARE(style->vAlign, vertical.at(i));
    }
    const QList<int> turns{45, 90, 135, 180, kRotationStacked};
    for (int i = 0; i < turns.size(); ++i) {
        const CellStyle *style = rowStyle(wb, m_built.rows.rotationFirst + i);
        QVERIFY(style != nullptr);
        QCOMPARE(style->rotation, turns.at(i));
    }
    QCOMPARE(rowStyle(wb, m_built.rows.indented)->indent, 3);
    QCOMPARE(rowStyle(wb, m_built.rows.indented)->alignment, kAlignLeft);
    QVERIFY(rowStyle(wb, m_built.rows.shrink)->shrinkToFit);
    QVERIFY(rowStyle(wb, m_built.rows.wrapped)->wrap);
    QCOMPARE(rowStyle(wb, m_built.rows.wrapped)->vAlign, kVAlignTop);
    QCOMPARE(rowStyle(wb, m_built.rows.rtl)->readingOrder, 2);
    QVERIFY(rowStyle(wb, m_built.rows.justifyLast)->justifyLastLine);
    QCOMPARE(rowStyle(wb, m_built.rows.relative)->relativeIndent, -1);
    QCOMPARE(rowStyle(wb, m_built.rows.relative)->indent, 2);
}

void CalcIoFormatTest::readsFontKindsScriptsAndColours()
{
    Workbook wb;
    QString error;
    QVERIFY2(openFixture(&wb, &error), qPrintable(error));
    const int f = m_built.rows.fontFirst;
    const CellStyle *bold = rowStyle(wb, f);
    QVERIFY(bold->bold && bold->italic);
    QCOMPARE(bold->fontSize, 10.5); // a half point survives (QXlsx read it as 0)
    QCOMPARE(bold->fontFamily, QStringLiteral("Arial"));
    verifyColor(bold->fg, StyleColor::Kind::Rgb, 0, 0.0, hex(0xC00000), "font colour");
    QCOMPARE(bold->fontTraits.family, qint16(2));
    const CellStyle *twice = rowStyle(wb, f + 1);
    QCOMPARE(twice->underline.kind(), Underline::Double);
    QCOMPARE(twice->fontTraits.scheme, QStringLiteral("minor"));
    verifyColor(twice->fg, StyleColor::Kind::Theme, 4, 0.39997558519241921, tinted(hex(0x112233), 0.39997558519241921),
                "theme tint");
    QCOMPARE(rowStyle(wb, f + 2)->underline.kind(), Underline::SingleAccounting);
    QCOMPARE(rowStyle(wb, f + 3)->underline.kind(), Underline::DoubleAccounting);
    QCOMPARE(rowStyle(wb, f + 4)->script, FontScript::Superscript);
    QCOMPARE(rowStyle(wb, f + 5)->script, FontScript::Subscript);
    QVERIFY(rowStyle(wb, f + 5)->strikeout);
    const CellStyle *courier = rowStyle(wb, f + 6);
    QCOMPARE(courier->underline.kind(), Underline::Single);
    verifyColor(courier->fg, StyleColor::Kind::Indexed, 12, 0.0, hex(0x654321), "indexed font colour");
    QVERIFY(courier->fontTraits.outline && courier->fontTraits.shadow);
    QCOMPARE(courier->fontTraits.charset, qint16(1));
    QCOMPARE(courier->fontTraits.family, qint16(3));
}

void CalcIoFormatTest::readsEveryPatternAndGradient()
{
    Workbook wb;
    QString error;
    QVERIFY2(openFixture(&wb, &error), qPrintable(error));
    QList<FillPattern> expected{FillPattern::Solid,          FillPattern::MediumGray,     FillPattern::DarkGray,
                                FillPattern::LightGray,      FillPattern::DarkHorizontal, FillPattern::DarkVertical,
                                FillPattern::DarkDown,       FillPattern::DarkUp,         FillPattern::DarkGrid,
                                FillPattern::DarkTrellis,    FillPattern::LightHorizontal, FillPattern::LightVertical,
                                FillPattern::LightDown,      FillPattern::LightUp,        FillPattern::LightGrid,
                                FillPattern::LightTrellis,   FillPattern::Gray0625};
    QCOMPARE(expected.size(), Format::patternNames().size());
    for (int i = 0; i < expected.size(); ++i) {
        const CellStyle *style = rowStyle(wb, m_built.rows.fillFirst + i);
        const QByteArray name = Format::patternNames().at(i).toLatin1();
        QVERIFY2(style != nullptr, name.constData());
        QVERIFY2(style->pattern == expected.at(i), name.constData());
        QVERIFY2(!style->gradient.has_value(), name.constData());
        if (expected.at(i) == FillPattern::Solid) {
            verifyColor(style->bg, StyleColor::Kind::Theme, 5, -0.249977111117893, tinted(hex(0x445566), -0.249977111117893), "solid");
            verifyColor(style->patternBg, StyleColor::Kind::Indexed, 64, 0.0, hex(0x000000), "solid paper");
            QVERIFY(style->isSolidFill());
        } else {
            verifyCycleColor(style->bg, i, name.constData());
            verifyCycleColor(style->patternBg, i + 1, name.constData());
            QVERIFY2(style->hasFill() && !style->isSolidFill(), name.constData());
        }
    }
    const CellStyle *linear = rowStyle(wb, m_built.rows.gradientLinear);
    QVERIFY(linear != nullptr && linear->gradient.has_value());
    QVERIFY(!linear->gradient->path);
    QCOMPARE(linear->gradient->degree, 45.0);
    QCOMPARE(linear->gradient->stops.size(), 3);
    verifyColor(linear->gradient->stops.at(0).color, StyleColor::Kind::Rgb, 0, 0.0, hex(0xFF0000), "stop 0");
    QCOMPARE(linear->gradient->stops.at(1).position, 0.5);
    verifyColor(linear->gradient->stops.at(1).color, StyleColor::Kind::Theme, 4, 0.39997558519241921,
                tinted(hex(0x112233), 0.39997558519241921), "stop 1");
    verifyColor(linear->gradient->stops.at(2).color, StyleColor::Kind::Indexed, 12, 0.0, hex(0x654321), "stop 2");
    const CellStyle *path = rowStyle(wb, m_built.rows.gradientPath);
    QVERIFY(path != nullptr && path->gradient.has_value() && path->gradient->path);
    QCOMPARE(path->gradient->left, 0.5);
    QCOMPARE(path->gradient->right, 0.5);
    QCOMPARE(path->gradient->top, 0.5);
    QCOMPARE(path->gradient->bottom, 0.5);
    QCOMPARE(path->gradient->stops.size(), 2);
    const CellStyle *plain = rowStyle(wb, m_built.rows.gradientPlain);
    QVERIFY(plain != nullptr && plain->gradient.has_value() && !plain->gradient->path);
    QCOMPARE(plain->gradient->degree, 0.0);
}

void CalcIoFormatTest::readsNamedStyleCustomFormatAndProtection()
{
    Workbook wb;
    QString error;
    QVERIFY2(openFixture(&wb, &error), qPrintable(error));
    const CellStyle *unlocked = rowStyle(wb, m_built.rows.unlocked);
    QVERIFY(!unlocked->locked && unlocked->hiddenFormula);
    QVERIFY(rowStyle(wb, m_built.rows.quoted)->quotePrefix);
    QCOMPARE(rowStyle(wb, m_built.rows.named)->parentStyle, 1);
    QCOMPARE(rowStyle(wb, m_built.rows.customFormat)->numberFormat, QStringLiteral("#,##0.00\" units\""));
    // What a save gives back is kept: the named styles, the table style defaults, the palette, the number format ids.
    const StylesKept &kept = wb.source.styles;
    QCOMPARE(kept.fonts.size(), 9);
    QCOMPARE(kept.fills.size(), 2 + Format::patternNames().size() + 3);
    QCOMPARE(kept.borders.size(), 1 + Format::borderStyleNames().size() + 3);
    // M107 (D-124): the cell styles and the table style defaults are model state now, not kept text.
    QVERIFY(!wb.formats.namedStyles.isEmpty());
    bool heading9 = false;
    for (const NamedStyle &named : wb.formats.namedStyles) {
        heading9 = heading9 || named.name == QLatin1String("Heading 9");
    }
    QVERIFY(heading9);
    QCOMPARE(wb.formats.tableStyles.defaultTable, QStringLiteral("TableStyleMedium2"));
    QVERIFY(kept.colors.contains(QLatin1String("654321")));
    QCOMPARE(kept.numFmts.value(164), QStringLiteral("#,##0.00\" units\""));
}

void CalcIoFormatTest::readsRunsInSharedAndInlineStringsAndPhoneticGuides()
{
    Workbook wb;
    QString error;
    QVERIFY2(openFixture(&wb, &error), qPrintable(error));
    const int base = m_built.rows.last;
    const auto cell = [&](int offset) { return wb.sheetAt(0).cellAt({base + offset - 1, 0}); };
    // 1: bold red, then plain — two runs whose text joins to the cell's value.
    const Cell *runs = cell(1);
    QVERIFY(runs != nullptr && runs->rich != nullptr);
    QCOMPARE(toText(runs->value), QStringLiteral("Bold red and plain"));
    QCOMPARE(runs->rich->runs.size(), 2);
    QCOMPARE(runs->rich->runs.at(0).text, QStringLiteral("Bold red"));
    QCOMPARE(runs->rich->runs.at(0).font.bold, std::optional<bool>(true));
    verifyColor(runs->rich->runs.at(0).font.color, StyleColor::Kind::Rgb, 0, 0.0, hex(0xFF0000), "run colour");
    QCOMPARE(runs->rich->runs.at(1).text, QStringLiteral(" and plain"));
    verifyColor(runs->rich->runs.at(1).font.color, StyleColor::Kind::Theme, 1, 0.0, hex(0x000000), "run theme");
    QCOMPARE(runs->rich->runs.at(1).font.traits->scheme, QStringLiteral("minor"));
    // 2: double underline, superscript, subscript with a tint and strike, a half-point size.
    const Cell *kinds = cell(2);
    QVERIFY(kinds != nullptr && kinds->rich != nullptr);
    QCOMPARE(toText(kinds->value), QStringLiteral("x2i"));
    QCOMPARE(kinds->rich->runs.at(0).font.underline->kind(), Underline::Double);
    QCOMPARE(kinds->rich->runs.at(0).font.size, std::optional<double>(10.5));
    QCOMPARE(kinds->rich->runs.at(1).font.script, std::optional<FontScript>(FontScript::Superscript));
    QCOMPARE(kinds->rich->runs.at(2).font.script, std::optional<FontScript>(FontScript::Subscript));
    QCOMPARE(kinds->rich->runs.at(2).font.italic, std::optional<bool>(true));
    QCOMPARE(kinds->rich->runs.at(2).font.strikeout, std::optional<bool>(true));
    // 3: phonetic guides over a plain string (no runs).
    const Cell *guides = cell(3);
    QVERIFY(guides != nullptr && guides->rich != nullptr);
    QCOMPARE(toText(guides->value), QStringLiteral("漢字"));
    QVERIFY(guides->rich->runs.isEmpty());
    QCOMPARE(guides->rich->phonetic.size(), 2);
    QCOMPARE(guides->rich->phonetic.at(0).text, QStringLiteral("かん"));
    QCOMPARE(guides->rich->phonetic.at(1).start, 1);
    QCOMPARE(guides->rich->phoneticText(), QStringLiteral("かんじ"));
    QVERIFY(guides->rich->phoneticSettings.present);
    QCOMPARE(guides->rich->phoneticSettings.type, QStringLiteral("Hiragana"));
    QCOMPARE(guides->rich->phoneticSettings.alignment, QStringLiteral("left"));
    QCOMPARE(guides->rich->phoneticSettings.font->family, std::optional<QString>(QStringLiteral("MS Gothic")));
    // 4: a plain string is plain.
    QVERIFY(cell(4)->rich == nullptr);
    QCOMPARE(toText(cell(4)->value), QStringLiteral("plain"));
    // 5: an inline string with runs keeps them (QXlsx kept the last one only).
    const Cell *inlined = cell(5);
    QVERIFY(inlined != nullptr && inlined->rich != nullptr);
    QCOMPARE(toText(inlined->value), QStringLiteral("Italic"));
    QCOMPARE(inlined->rich->runs.size(), 2);
    QCOMPARE(inlined->rich->runs.at(0).font.italic, std::optional<bool>(true));
    QVERIFY(inlined->rich->runs.at(1).font.isEmpty());
    // 6: runs and a guide together.
    const Cell *both = cell(6);
    QVERIFY(both != nullptr && both->rich != nullptr);
    QCOMPARE(toText(both->value), QStringLiteral("東京 city"));
    QCOMPARE(both->rich->runs.size(), 2);
    QCOMPARE(both->rich->phoneticText(), QStringLiteral("とうきょう"));
}

void CalcIoFormatTest::readsTabColours()
{
    Workbook wb;
    QString error;
    QVERIFY2(openFixture(&wb, &error), qPrintable(error));
    verifyColor(wb.sheetAt(0).tabColor(), StyleColor::Kind::Rgb, 0, 0.0, hex(0xFF0000), "rgb tab");
    verifyColor(wb.sheetAt(1).tabColor(), StyleColor::Kind::Theme, 4, 0.39997558519241921, tinted(hex(0x112233), 0.39997558519241921),
                "theme tab");
    verifyColor(wb.sheetAt(2).tabColor(), StyleColor::Kind::Indexed, 12, 0.0, hex(0x654321), "indexed tab");
    QVERIFY(!wb.sheetAt(3).tabColor().has_value());
}

void CalcIoFormatTest::savedPackageIsValidAndReadsBackEqual()
{
    Workbook wb;
    QString error;
    QVERIFY2(openFixture(&wb, &error), qPrintable(error));
    const QString saved = path(QStringLiteral("saved.xlsx"));
    QVERIFY2(IO::writeXlsxFile(wb, saved, &error), qPrintable(error));
    QQO_VERIFY_XLSX_SCHEMA(saved);

    Workbook back;
    QVERIFY2(IO::readXlsxFile(saved, &back, &error), qPrintable(error));
    QCOMPARE(back.sheetCount(), wb.sheetCount());
    // Every cell's format is the one it was, and a different workbook has no more formats than the source.
    for (qint32 s = 0; s < wb.sheetCount(); ++s) {
        for (auto it = wb.sheetAt(s).styleIds().constBegin(); it != wb.sheetAt(s).styleIds().constEnd(); ++it) {
            const CellAddr addr{qint32(it.key() & 0xffffffffu), qint32(it.key() >> 32)};
            const CellStyle *before = wb.style(it.value());
            const CellStyle *after = back.style(back.sheetAt(s).styleIdAt(addr));
            QVERIFY2(before != nullptr && after != nullptr && *before == *after,
                     qPrintable(QStringLiteral("sheet %1 %2 changed").arg(s).arg(addrText(addr))));
        }
        QVERIFY(back.sheetAt(s).tabColor() == wb.sheetAt(s).tabColor());
    }
    QVERIFY(back.styleCount() <= wb.styleCount());
    // The runs and guides too, cell for cell.
    for (auto it = wb.sheetAt(0).cells().constBegin(); it != wb.sheetAt(0).cells().constEnd(); ++it) {
        const Cell *other = back.sheetAt(0).cellAt({qint32(it.key() & 0xffffffffu), qint32(it.key() >> 32)});
        QVERIFY(other != nullptr);
        QCOMPARE(toText(other->value), toText(it.value().value));
        QCOMPARE(other->rich != nullptr, it.value().rich != nullptr);
        if (it.value().rich != nullptr) {
            QVERIFY(*other->rich == *it.value().rich);
        }
    }
    // In the file: the styles are Excel's markup, the strings carry their runs and guides.
    const std::shared_ptr<const Ooxml::Package> package = Ooxml::Package::load(saved, &error);
    QVERIFY2(package != nullptr, qPrintable(error));
    const Ooxml::XmlElementPtr styles = package->xml(QStringLiteral("xl/styles.xml"));
    QVERIFY(styles != nullptr);
    const QString sml = QString::fromUtf16(Ooxml::Ns::S);
    // every border style appears by name, and a double / thick edge keeps its style
    QByteArray all = Ooxml::serializeDocument(*styles);
    for (const QString &name : Format::borderStyleNames()) {
        QVERIFY2(all.contains("style=\"" + name.toUtf8() + "\""), qPrintable(name));
    }
    for (const QString &name : Format::patternNames()) {
        QVERIFY2(all.contains("patternType=\"" + name.toUtf8() + "\""), qPrintable(name));
    }
    QVERIFY(all.contains("gradientFill"));
    QVERIFY(all.contains("type=\"path\""));
    QVERIFY(all.contains("diagonalUp=\"1\""));
    QVERIFY(all.contains("textRotation=\"255\""));
    QVERIFY(all.contains("vertical=\"distributed\""));
    QVERIFY(all.contains("horizontal=\"centerContinuous\""));
    QVERIFY(all.contains("val=\"doubleAccounting\""));
    QVERIFY(all.contains("val=\"superscript\""));
    QVERIFY(all.contains("tint=\"-0.249977111117893\"")); // the theme reference and its tint, not a flattened RGB
    QVERIFY(all.contains("sz val=\"10.5\""));
    const Ooxml::XmlElementPtr strings = package->xml(QStringLiteral("xl/sharedStrings.xml"));
    QVERIFY(strings != nullptr);
    const QByteArray stringsXml = Ooxml::serializeDocument(*strings);
    QVERIFY(stringsXml.contains("rPh "));
    QVERIFY(stringsXml.contains("phoneticPr "));
    QVERIFY(stringsXml.contains("rPr"));
    QVERIFY(stringsXml.contains("val=\"double\""));
    // The phonetic guide's font is a real font of the saved table (the ids were renumbered by nobody here).
    const Ooxml::XmlElement *fonts = styles->child(sml, u"fonts");
    QVERIFY(fonts != nullptr);
    const QList<const Ooxml::XmlElement *> fontList = fonts->elements(sml, u"font");
    const QRegularExpression fontId(QStringLiteral("phoneticPr fontId=\"(\\d+)\""));
    const QRegularExpressionMatch match = fontId.match(QString::fromUtf8(stringsXml));
    QVERIFY(match.hasMatch());
    const int id = match.captured(1).toInt();
    QVERIFY(id >= 0 && id < fontList.size());
    QVERIFY(Ooxml::serializeFragment(*fontList.at(id)).contains(QLatin1String("MS Gothic")));
    // And the tab colours.
    for (const char *part : {"xl/worksheets/sheet1.xml", "xl/worksheets/sheet2.xml", "xl/worksheets/sheet3.xml"}) {
        const QByteArray sheetXml = Ooxml::serializeDocument(*package->xml(QString::fromLatin1(part)));
        QVERIFY2(sheetXml.contains("tabColor"), part);
    }
}

void CalcIoFormatTest::untouchedStylePartsComeOutEquivalent()
{
    Workbook wb;
    QString error;
    QVERIFY2(openFixture(&wb, &error), qPrintable(error));
    const QString saved = path(QStringLiteral("untouched.xlsx"));
    QVERIFY2(IO::writeXlsxFile(wb, saved, &error), qPrintable(error));
    const std::shared_ptr<const Ooxml::Package> source = Ooxml::Package::load(path(QStringLiteral("fixture.xlsx")), &error);
    const std::shared_ptr<const Ooxml::Package> written = Ooxml::Package::load(saved, &error);
    QVERIFY(source != nullptr && written != nullptr);
    const QString sml = QString::fromUtf16(Ooxml::Ns::S);
    const Ooxml::XmlElementPtr before = source->xml(QStringLiteral("xl/styles.xml"));
    const Ooxml::XmlElementPtr after = written->xml(QStringLiteral("xl/styles.xml"));
    QVERIFY(before != nullptr && after != nullptr);
    // What no cell format carries comes out as it went in.
    for (const char16_t *name : {u"cellStyleXfs", u"cellStyles", u"dxfs", u"tableStyles", u"colors"}) {
        const Ooxml::XmlElement *a = before->child(sml, name);
        const Ooxml::XmlElement *b = after->child(sml, name);
        QVERIFY2(a != nullptr && b != nullptr, qPrintable(QString::fromUtf16(name)));
        // M107 (D-124): the cell styles are model state now (which groups a style includes), not kept
        // text, so a style xf's apply flag written as "1" and one left out — both "applied" — are the same.
        static const QRegularExpression applied(QStringLiteral(" apply[A-Za-z]+=\"1\""));
        QString expected = Ooxml::serializeFragment(*a);
        QString actual = Ooxml::serializeFragment(*b);
        expected.remove(applied);
        actual.remove(applied);
        QCOMPARE(actual, expected);
    }
    // The font, fill and border rows the source had keep their place (named styles index them).
    for (const char16_t *table : {u"fonts", u"fills", u"borders"}) {
        const Ooxml::XmlElement *a = before->child(sml, table);
        const Ooxml::XmlElement *b = after->child(sml, table);
        QVERIFY(a != nullptr && b != nullptr);
        QVERIFY2(b->elements().size() >= a->elements().size(), qPrintable(QString::fromUtf16(table)));
        for (qsizetype i = 0; i < a->elements().size(); ++i) {
            QCOMPARE(Ooxml::serializeFragment(*b->elements().at(i)), Ooxml::serializeFragment(*a->elements().at(i)));
        }
    }
    // Nothing was added for a workbook whose formats were all there already.
    QCOMPARE(after->child(sml, u"fonts")->elements().size(), before->child(sml, u"fonts")->elements().size());
    QCOMPARE(after->child(sml, u"fills")->elements().size(), before->child(sml, u"fills")->elements().size());
    QCOMPARE(after->child(sml, u"borders")->elements().size(), before->child(sml, u"borders")->elements().size());
    QCOMPARE(after->child(sml, u"numFmts")->elements().size(), before->child(sml, u"numFmts")->elements().size());
}

void CalcIoFormatTest::editingOneFormatAppendsInsteadOfRewriting()
{
    Workbook wb;
    QString error;
    QVERIFY2(openFixture(&wb, &error), qPrintable(error));
    // A cell gets a border the file never had; the rest of the workbook is untouched.
    CellStyle edited = *rowStyle(wb, 1);
    edited.borders.bottom.style = BorderStyle::Thick;
    edited.borders.bottom.color = StyleColor::theme(5, 0.0, hex(0x445566)); // accent2 of the fixture theme
    edited.bg = Rgb{0x12, 0xAB, 0xEF};
    wb.sheetAt(0).setStyleIdAt({0, 0}, wb.addStyle(edited));
    const QString saved = path(QStringLiteral("edited.xlsx"));
    QVERIFY2(IO::writeXlsxFile(wb, saved, &error), qPrintable(error));
    QQO_VERIFY_XLSX_SCHEMA(saved);
    const std::shared_ptr<const Ooxml::Package> source = Ooxml::Package::load(path(QStringLiteral("fixture.xlsx")), &error);
    const std::shared_ptr<const Ooxml::Package> written = Ooxml::Package::load(saved, &error);
    const QString sml = QString::fromUtf16(Ooxml::Ns::S);
    const Ooxml::XmlElementPtr before = source->xml(QStringLiteral("xl/styles.xml"));
    const Ooxml::XmlElementPtr after = written->xml(QStringLiteral("xl/styles.xml"));
    // One new fill and one new border were appended; the fonts and the number formats did not change.
    QCOMPARE(after->child(sml, u"fills")->elements().size(), before->child(sml, u"fills")->elements().size() + 1);
    QCOMPARE(after->child(sml, u"borders")->elements().size(), before->child(sml, u"borders")->elements().size() + 1);
    QCOMPARE(after->child(sml, u"fonts")->elements().size(), before->child(sml, u"fonts")->elements().size());
    for (qsizetype i = 0; i < before->child(sml, u"borders")->elements().size(); ++i) {
        QCOMPARE(Ooxml::serializeFragment(*after->child(sml, u"borders")->elements().at(i)),
                 Ooxml::serializeFragment(*before->child(sml, u"borders")->elements().at(i)));
    }
    Workbook back;
    QVERIFY2(IO::readXlsxFile(saved, &back, &error), qPrintable(error));
    const CellStyle *read = rowStyle(back, 1);
    QVERIFY(read != nullptr);
    QCOMPARE(read->borders.bottom.style, BorderStyle::Thick);
    QCOMPARE(read->borders.bottom.color->kind, StyleColor::Kind::Theme);
    QVERIFY(read->bg.has_value());
    QCOMPARE(int(read->bg->g), 0xAB);
    // The neighbours still say what they said.
    for (int row = 2; row <= m_built.rows.last; ++row) {
        const CellStyle *was = rowStyle(wb, row);
        const CellStyle *is = rowStyle(back, row);
        QVERIFY2(was != nullptr && is != nullptr && *was == *is, qPrintable(QStringLiteral("row %1").arg(row)));
    }
}

int main(int argc, char *argv[])
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QGuiApplication app(argc, argv);
    CalcIoFormatTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_calc_io_format.moc"
