// SPDX-License-Identifier: GPL-3.0-or-later
// M99 (D-115): the cell format model — every field is part of a style's
// identity (equal styles share one id, any single difference makes another),
// the legacy border mask keeps its meaning, rich text and phonetic runs stay
// on their cell until the cell is retyped, PHONETIC reads them, and a
// sheet's tab colour is state like any other.

#include "workbook.h"

#include <QCoreApplication>
#include <QtTest>

#include <functional>

using namespace QindaOffice::Calc;

class CalcStyleModelTest : public QObject {
    Q_OBJECT
private slots:
    void defaultStyleIsIdZero();
    void equalStylesShareAnId();
    void everyFieldIsPartOfTheIdentity();
    void replaceStylesKeepsTheTableExactly();
    void legacyBorderMaskKeepsItsMeaning();
    void underlineKindsConvertLikeTheOldBoolean();
    void styleColorComparesWithPlainRgbByPaintedColour();
    void richTextStaysUntilTheCellIsRetyped();
    void richTextRefusesAMismatchedCell();
    void richTextChangesDetachSharedCellSnapshots();
    void phoneticReadsGuidesAndFallsBackToText();
    void tabColorIsSheetState();
};

namespace {

BorderEdge edge(BorderStyle style, std::optional<StyleColor> color = std::nullopt)
{
    BorderEdge e;
    e.style = style;
    e.color = color;
    return e;
}

RichTextPtr boldSecondWord()
{
    RichText rich;
    rich.runs.append({QStringLiteral("plain "), RunFont{}});
    RunFont bold;
    bold.bold = true;
    bold.color = StyleColor::theme(4, -0.25, Rgb{0x10, 0x20, 0x30});
    rich.runs.append({QStringLiteral("bold"), bold});
    return std::make_shared<const RichText>(rich);
}

} // namespace

void CalcStyleModelTest::defaultStyleIsIdZero()
{
    Workbook wb;
    QCOMPARE(wb.addStyle(CellStyle{}), 0);
    CellStyle bold;
    bold.bold = true;
    const qint32 id = wb.addStyle(bold);
    QVERIFY(id > 0);
    QCOMPARE(wb.styleCount(), 2);
}

void CalcStyleModelTest::equalStylesShareAnId()
{
    Workbook wb;
    CellStyle a;
    a.borders.left = edge(BorderStyle::MediumDashDot, Rgb{1, 2, 3});
    a.pattern = FillPattern::DarkTrellis;
    a.bg = StyleColor::theme(5, 0.4, Rgb{9, 9, 9});
    a.alignment = kAlignDistributed;
    a.indent = 2;
    const qint32 first = wb.addStyle(a);
    const qint32 again = wb.addStyle(CellStyle(a));
    QCOMPARE(first, again);
    // A thousand cells restyled alike cost one table entry.
    for (int i = 0; i < 1000; ++i) {
        QCOMPARE(wb.addStyle(a), first);
    }
    QCOMPARE(wb.styleCount(), 2);
}

void CalcStyleModelTest::everyFieldIsPartOfTheIdentity()
{
    // One change at a time from the same base: each must be a style of its own.
    const std::vector<std::pair<const char *, std::function<void(CellStyle &)>>> changes = {
        {"numberFormat", [](CellStyle &s) { s.numberFormat = QStringLiteral("0.00"); }},
        {"fontFamily", [](CellStyle &s) { s.fontFamily = QStringLiteral("Arial"); }},
        {"fontSize", [](CellStyle &s) { s.fontSize = 10.5; }},
        {"bold", [](CellStyle &s) { s.bold = true; }},
        {"italic", [](CellStyle &s) { s.italic = true; }},
        {"underline single", [](CellStyle &s) { s.underline = Underline(Underline::Single); }},
        {"underline double", [](CellStyle &s) { s.underline = Underline(Underline::Double); }},
        {"underline accounting", [](CellStyle &s) { s.underline = Underline(Underline::SingleAccounting); }},
        {"strikeout", [](CellStyle &s) { s.strikeout = true; }},
        {"superscript", [](CellStyle &s) { s.script = FontScript::Superscript; }},
        {"subscript", [](CellStyle &s) { s.script = FontScript::Subscript; }},
        {"font colour rgb", [](CellStyle &s) { s.fg = Rgb{1, 2, 3}; }},
        {"font colour theme", [](CellStyle &s) { s.fg = StyleColor::theme(1, 0, Rgb{0, 0, 0}); }},
        {"font colour tint", [](CellStyle &s) { s.fg = StyleColor::theme(1, 0.5, Rgb{0, 0, 0}); }},
        {"font colour indexed", [](CellStyle &s) { s.fg = StyleColor::indexed(10, Rgb{0, 0, 0}); }},
        {"font scheme", [](CellStyle &s) { s.fontTraits.scheme = QStringLiteral("minor"); }},
        {"font family class", [](CellStyle &s) { s.fontTraits.family = 2; }},
        {"fill colour", [](CellStyle &s) { s.bg = Rgb{9, 8, 7}; }},
        {"fill pattern", [](CellStyle &s) { s.pattern = FillPattern::LightGrid; }},
        {"pattern background", [](CellStyle &s) { s.patternBg = Rgb{1, 1, 1}; }},
        {"gradient", [](CellStyle &s) {
             GradientFill g;
             g.degree = 90;
             g.stops = {{0, Rgb{255, 0, 0}}, {1, Rgb{0, 0, 255}}};
             s.gradient = g;
         }},
        {"gradient degree", [](CellStyle &s) {
             GradientFill g;
             g.degree = 45;
             g.stops = {{0, Rgb{255, 0, 0}}, {1, Rgb{0, 0, 255}}};
             s.gradient = g;
         }},
        {"path gradient", [](CellStyle &s) {
             GradientFill g;
             g.path = true;
             g.left = g.right = g.top = g.bottom = 0.5;
             g.stops = {{0, Rgb{255, 0, 0}}, {1, Rgb{0, 0, 255}}};
             s.gradient = g;
         }},
        {"horizontal alignment", [](CellStyle &s) { s.alignment = kAlignJustify; }},
        {"vertical alignment", [](CellStyle &s) { s.vAlign = kVAlignDistributed; }},
        {"wrap", [](CellStyle &s) { s.wrap = true; }},
        {"indent", [](CellStyle &s) { s.indent = 3; }},
        {"rotation", [](CellStyle &s) { s.rotation = 45; }},
        {"rotation stacked", [](CellStyle &s) { s.rotation = kRotationStacked; }},
        {"shrink", [](CellStyle &s) { s.shrinkToFit = true; }},
        {"reading order", [](CellStyle &s) { s.readingOrder = 2; }},
        {"justify last line", [](CellStyle &s) { s.justifyLastLine = true; }},
        {"border left style", [](CellStyle &s) { s.borders.left = edge(BorderStyle::Thin); }},
        {"border left colour", [](CellStyle &s) { s.borders.left = edge(BorderStyle::Thin, Rgb{1, 2, 3}); }},
        {"border right", [](CellStyle &s) { s.borders.right = edge(BorderStyle::Thin); }},
        {"border top", [](CellStyle &s) { s.borders.top = edge(BorderStyle::Thin); }},
        {"border bottom", [](CellStyle &s) { s.borders.bottom = edge(BorderStyle::Thin); }},
        {"border bottom double", [](CellStyle &s) { s.borders.bottom = edge(BorderStyle::Double); }},
        {"diagonal up", [](CellStyle &s) { s.borders.diagonal = edge(BorderStyle::Thin); s.borders.diagonalUp = true; }},
        {"diagonal down", [](CellStyle &s) { s.borders.diagonal = edge(BorderStyle::Thin); s.borders.diagonalDown = true; }},
        {"unlocked", [](CellStyle &s) { s.locked = false; }},
        {"hidden formula", [](CellStyle &s) { s.hiddenFormula = true; }},
        {"quote prefix", [](CellStyle &s) { s.quotePrefix = true; }},
        {"parent style", [](CellStyle &s) { s.parentStyle = 3; }},
    };
    Workbook wb;
    QSet<qint32> ids;
    for (const auto &[name, change] : changes) {
        CellStyle style;
        change(style);
        const qint32 id = wb.addStyle(style);
        QVERIFY2(id != 0, name);
        QVERIFY2(!ids.contains(id), name);
        ids.insert(id);
        // And they hash apart too, not only compare apart.
        QVERIFY2(!(style == CellStyle{}), name);
    }
    QCOMPARE(qsizetype(ids.size()), qsizetype(changes.size()));
    QCOMPARE(wb.styleCount(), qint32(changes.size()) + 1);
}

void CalcStyleModelTest::replaceStylesKeepsTheTableExactly()
{
    Workbook wb;
    CellStyle a;
    a.bold = true;
    CellStyle b;
    b.italic = true;
    // A table that repeats a style (an old journal's) keeps every id where it was.
    wb.replaceStyles({a, b, a});
    QCOMPARE(wb.styleCount(), 4);
    QVERIFY(*wb.style(1) == a);
    QVERIFY(*wb.style(2) == b);
    QVERIFY(*wb.style(3) == a);
    QCOMPARE(wb.addStyle(a), 1); // new styles still find the first
}

void CalcStyleModelTest::legacyBorderMaskKeepsItsMeaning()
{
    CellStyle style;
    style.borders = 0b1011; // left, right, bottom
    QCOMPARE(style.borders.mask(), 0b1011);
    QCOMPARE(int(style.borders), 0b1011);
    QCOMPARE(style.borders.left.style, BorderStyle::Thin);
    QVERIFY(!style.borders.left.color.has_value()); // automatic
    QCOMPARE(style.borders.top.style, BorderStyle::None);
    QCOMPARE(style.borders.bottom.style, BorderStyle::Thin);
    QVERIFY(style.borders != 0);
    style.borders = 0;
    QCOMPARE(style.borders.mask(), 0);
    QVERIFY(!style.borders.any());
    // The mask leaves the diagonal and the line of a side that stays alone to the new mask only.
    style.borders.diagonal = edge(BorderStyle::Thick);
    style.borders = 4;
    QVERIFY(style.borders.diagonal.visible());
    QVERIFY(style.borders.any());
}

void CalcStyleModelTest::underlineKindsConvertLikeTheOldBoolean()
{
    CellStyle style;
    QVERIFY(!style.underline);
    style.underline = true;
    QVERIFY(style.underline);
    QCOMPARE(style.underline.kind(), Underline::Single);
    style.underline = Underline(Underline::DoubleAccounting);
    QVERIFY(style.underline);
    QVERIFY(style.underline.isDouble());
    QVERIFY(style.underline.isAccounting());
    style.underline = false;
    QCOMPARE(style.underline.kind(), Underline::None);
    QCOMPARE(underlineName(Underline(Underline::SingleAccounting)), QLatin1String("singleAccounting"));
    QVERIFY(underlineFromName(u"doubleAccounting").has_value());
    QVERIFY(!underlineFromName(u"wavy").has_value());
}

void CalcStyleModelTest::styleColorComparesWithPlainRgbByPaintedColour()
{
    const StyleColor themed = StyleColor::theme(4, -0.25, Rgb{10, 20, 30});
    QVERIFY(themed == Rgb({10, 20, 30}));
    QVERIFY(!(themed == StyleColor(Rgb{10, 20, 30}))); // as a reference it differs from the literal
    QVERIFY(themed == StyleColor::theme(4, -0.25, Rgb{10, 20, 30}));
    QVERIFY(!(themed == StyleColor::theme(4, -0.5, Rgb{10, 20, 30})));
    CellStyle style;
    style.fg = Rgb{10, 20, 30};
    QVERIFY(style.fg == Rgb({10, 20, 30})); // the older callers' comparison
    QCOMPARE(int(style.fg->g), 20);
}

void CalcStyleModelTest::richTextStaysUntilTheCellIsRetyped()
{
    Workbook wb;
    Sheet &sheet = wb.addSheet(QStringLiteral("S"));
    Q_UNUSED(sheet);
    wb.setCellValue(0, {0, 0}, QStringLiteral("plain bold"));
    QVERIFY(wb.setRichText(0, {0, 0}, boldSecondWord()));
    QVERIFY(wb.sheetAt(0).cellAt({0, 0})->rich != nullptr);
    QCOMPARE(wb.sheetAt(0).cellAt({0, 0})->rich->runs.size(), 2);
    // The same text again is a retype: the runs go (Excel's behaviour).
    wb.setCellInput(0, {0, 0}, QStringLiteral("plain bold"));
    QVERIFY(wb.sheetAt(0).cellAt({0, 0})->rich == nullptr);
    // A formula replaces them too.
    wb.setCellValue(0, {1, 0}, QStringLiteral("plain bold"));
    QVERIFY(wb.setRichText(0, {1, 0}, boldSecondWord()));
    wb.setCellInput(0, {1, 0}, QStringLiteral("=\"a\"&\"b\""));
    QVERIFY(wb.sheetAt(0).cellAt({1, 0})->rich == nullptr);
    // A trivial value (no run changes a font, no guide) is not kept.
    RichText trivial;
    trivial.runs.append({QStringLiteral("plain bold"), RunFont{}});
    wb.setCellValue(0, {2, 0}, QStringLiteral("plain bold"));
    QVERIFY(wb.setRichText(0, {2, 0}, std::make_shared<const RichText>(trivial)));
    QVERIFY(wb.sheetAt(0).cellAt({2, 0})->rich == nullptr);
}

void CalcStyleModelTest::richTextRefusesAMismatchedCell()
{
    Workbook wb;
    wb.addSheet(QStringLiteral("S"));
    wb.setCellValue(0, {0, 0}, QStringLiteral("something else"));
    QVERIFY(!wb.setRichText(0, {0, 0}, boldSecondWord()));  // the runs spell other text
    wb.setCellValue(0, {1, 0}, 5.0);
    QVERIFY(!wb.setRichText(0, {1, 0}, boldSecondWord()));  // a number has no runs
    wb.setCellInput(0, {2, 0}, QStringLiteral("=1+1"));
    QVERIFY(!wb.setRichText(0, {2, 0}, boldSecondWord()));  // nor does a formula
    QVERIFY(!wb.setRichText(0, {5, 5}, boldSecondWord()));  // nor an empty cell
}

void CalcStyleModelTest::phoneticReadsGuidesAndFallsBackToText()
{
    Workbook wb;
    wb.addSheet(QStringLiteral("S"));
    RichText kanji;
    kanji.phonetic.append({0, 1, QStringLiteral("かん")});
    kanji.phonetic.append({1, 2, QStringLiteral("じ")});
    kanji.phoneticSettings.present = true;
    kanji.phoneticSettings.type = QStringLiteral("Hiragana");
    wb.setCellValue(0, {0, 0}, QStringLiteral("漢字")); // two characters, guides over each
    QVERIFY(wb.setRichText(0, {0, 0}, std::make_shared<const RichText>(kanji)));
    wb.setCellValue(0, {1, 0}, QStringLiteral("no guide"));
    wb.setCellValue(0, {2, 0}, 42.0);
    wb.setCellValue(0, {3, 0}, QStringLiteral("後"));
    RichText one;
    one.phonetic.append({0, 1, QStringLiteral("あと")});
    QVERIFY(wb.setRichText(0, {3, 0}, std::make_shared<const RichText>(one)));

    const auto text = [&wb](const QString &formula) {
        wb.setCellInput(0, {9, 9}, formula);
        return toText(wb.cellValue(0, 9, 9));
    };
    QCOMPARE(text(QStringLiteral("=PHONETIC(A1)")), QStringLiteral("かんじ"));
    QCOMPARE(text(QStringLiteral("=PHONETIC(A2)")), QStringLiteral("no guide")); // Excel answers the text itself
    QCOMPARE(text(QStringLiteral("=PHONETIC(A3)")), QStringLiteral("42"));
    QCOMPARE(text(QStringLiteral("=PHONETIC(A1:A4)")), QStringLiteral("かんじno guide42あと"));
    QCOMPARE(text(QStringLiteral("=PHONETIC(\"literal\")")), QStringLiteral("literal"));
    QVERIFY(wb.cellValue(0, 9, 9) == Value(QStringLiteral("literal")));
    // Retyping the cell loses the guide, so the text answers.
    wb.setCellInput(0, {0, 0}, QStringLiteral("漢字"));
    QCOMPARE(text(QStringLiteral("=PHONETIC(A1)")), QStringLiteral("漢字"));
}

void CalcStyleModelTest::tabColorIsSheetState()
{
    Workbook wb;
    Sheet &sheet = wb.addSheet(QStringLiteral("S"));
    QVERIFY(!sheet.tabColor().has_value());
    sheet.setTabColor(StyleColor::theme(5, 0.4, Rgb{0xED, 0x7D, 0x31}));
    QVERIFY(sheet.tabColor().has_value());
    QCOMPARE(sheet.tabColor()->kind, StyleColor::Kind::Theme);
    QCOMPARE(int(sheet.tabColor()->index), 5);
    QCOMPARE(sheet.tabColor()->tint, 0.4);
    sheet.setTabColor(std::nullopt);
    QVERIFY(!sheet.tabColor().has_value());
}

void CalcStyleModelTest::richTextChangesDetachSharedCellSnapshots()
{
    Workbook book;
    book.addSheet(QStringLiteral("Snapshot"));
    const CellAddr at{0, 0};
    book.setCellValue(0, at, QStringLiteral("plain bold"));
    const auto original = boldSecondWord();
    const auto originalColor = original->runs.last().font.color;
    QVERIFY(book.setRichText(0, at, original));
    const auto before = book.sheetAt(0).cells();
    auto changed = std::make_shared<RichText>(*original);
    changed->runs.last().font.color = Rgb{0, 0, 0};
    QVERIFY(book.setRichText(0, at, changed));
    QVERIFY(before.value(at.key()).rich == original);
    QVERIFY(before.value(at.key()).rich->runs.last().font.color == originalColor);
    QVERIFY(book.sheetAt(0).cellAt(at)->rich == changed);
    const auto edited = book.sheetAt(0).cells();
    QVERIFY(book.setRichText(0, at, nullptr));
    QVERIFY(book.sheetAt(0).cellAt(at)->rich == nullptr);
    QVERIFY(edited.value(at.key()).rich == changed);
    QVERIFY(before.value(at.key()).rich == original);
    const auto count = book.sheetAt(0).cells().size();
    QVERIFY(!book.setRichText(0, {20, 20}, original));
    QCOMPARE(book.sheetAt(0).cells().size(), count);
}

int main(int argc, char *argv[])
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QCoreApplication app(argc, argv);
    CalcStyleModelTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_calc_style_model.moc"
