// SPDX-License-Identifier: GPL-3.0-or-later
// M107 (D-124): named cell styles — Excel's built-ins with their definitions,
// the gallery, applying (the included groups only), modify propagation into
// the cells that follow a style, delete falling back to Normal, name checks,
// duplicate and merge. Table styles and the default formats of whole rows and
// columns are tst_calc_table_styles_m107.

#include "named_styles.h"
#include "structure.h"
#include "table_styles.h"
#include "theme_colors.h"
#include "workbook.h"

#include <QCoreApplication>
#include <QtTest>

using namespace QindaOffice::Calc;

namespace {

StyleColor rgb(quint8 r, quint8 g, quint8 b)
{
    return StyleColor(Rgb{r, g, b});
}

qint32 setStyle(Workbook &book, const CellAddr &at, const CellStyle &style)
{
    const qint32 id = book.addStyle(style);
    book.sheetAt(0).setStyleIdAt(at, id);
    return id;
}

const CellStyle &styleOfCell(const Workbook &book, const CellAddr &at)
{
    return *book.style(book.sheetAt(0).styleIdAt(at));
}

// Table styles are resolved against the Office palette the way the app does.
QVector<Rgb> officePalette()
{
    return themePalette(QByteArray());
}

} // namespace

class CalcStylesM107Test : public QObject {
    Q_OBJECT
private slots:
    void builtinCellStylesAreExcels();
    void galleryListsCustomFirstThenSections();
    void applyingCopiesTheIncludedGroupsOnly();
    void modifyingCarriesIntoTheGroupsACellFollows();
    void deletingSendsCellsBackToNormal();
    void namesAreValidatedAndDuplicatesCopy();
    void mergeBringsStylesAndReresolvesTheirColours();
};

void CalcStylesM107Test::builtinCellStylesAreExcels()
{
    const QList<BuiltinStyle> styles = builtinNamedStyles(officePalette());
    QHash<QString, BuiltinStyle> byName;
    for (const BuiltinStyle &s : styles) {
        byName.insert(s.style.name, s);
    }
    QCOMPARE(styles.size(), 49); // 47 in the gallery and the two hyperlink styles
    // Exact definitions and builtinIds (ECMA-376 §18.8.7).
    const BuiltinStyle good = byName.value(QStringLiteral("Good"));
    QCOMPARE(good.style.builtinId, 26);
    QCOMPARE(int(good.style.format.fg->r), 0x00);
    QCOMPARE(int(good.style.format.fg->g), 0x61);
    QCOMPARE(int(good.style.format.bg->r), 0xC6);
    QCOMPARE(int(good.style.format.bg->g), 0xEF);
    QCOMPARE(good.style.includes, StyleGroups(groupBit(StyleGroup::Font) | groupBit(StyleGroup::Fill)));
    QCOMPARE(byName.value(QStringLiteral("Bad")).style.builtinId, 27);
    QCOMPARE(byName.value(QStringLiteral("Neutral")).style.builtinId, 28);
    QCOMPARE(byName.value(QStringLiteral("Calculation")).style.builtinId, 22);
    QVERIFY(byName.value(QStringLiteral("Calculation")).style.format.bold);
    QCOMPARE(byName.value(QStringLiteral("Calculation")).style.format.borders.left.style, BorderStyle::Thin);
    QCOMPARE(byName.value(QStringLiteral("Check Cell")).style.format.borders.top.style, BorderStyle::Double);
    QCOMPARE(byName.value(QStringLiteral("Check Cell")).style.builtinId, 23);
    QVERIFY(byName.value(QStringLiteral("Explanatory Text")).style.format.italic);
    QCOMPARE(byName.value(QStringLiteral("Input")).style.builtinId, 20);
    QCOMPARE(byName.value(QStringLiteral("Linked Cell")).style.format.borders.bottom.style, BorderStyle::Double);
    QCOMPARE(byName.value(QStringLiteral("Note")).style.builtinId, 10);
    QCOMPARE(byName.value(QStringLiteral("Output")).style.builtinId, 21);
    QCOMPARE(byName.value(QStringLiteral("Warning Text")).style.builtinId, 11);
    // Headings: bold dark-2 text with the accent line, sized 15 / 13 / 11 / 11.
    const CellStyle h1 = byName.value(QStringLiteral("Heading 1")).style.format;
    QCOMPARE(byName.value(QStringLiteral("Heading 1")).style.builtinId, 16);
    QCOMPARE(h1.fontSize, 15.0);
    QCOMPARE(h1.fg->kind, StyleColor::Kind::Theme);
    QCOMPARE(int(h1.fg->index), 3);
    QCOMPARE(h1.borders.bottom.style, BorderStyle::Thick);
    QCOMPARE(int(h1.borders.bottom.color->index), 4);
    QCOMPARE(byName.value(QStringLiteral("Heading 2")).style.format.fontSize, 13.0);
    QCOMPARE(byName.value(QStringLiteral("Heading 3")).style.format.borders.bottom.style, BorderStyle::Medium);
    QCOMPARE(byName.value(QStringLiteral("Heading 4")).style.builtinId, 19);
    QCOMPARE(byName.value(QStringLiteral("Title")).style.format.fontSize, 18.0);
    QCOMPARE(byName.value(QStringLiteral("Title")).style.builtinId, 15);
    QCOMPARE(byName.value(QStringLiteral("Total")).style.format.borders.bottom.style, BorderStyle::Double);
    QCOMPARE(byName.value(QStringLiteral("Total")).style.builtinId, 25);
    // 20 % / 40 % / 60 % – Accent n and Accent n.
    QCOMPARE(byName.value(QStringLiteral("Accent1")).style.builtinId, 29);
    QCOMPARE(byName.value(QStringLiteral("20% - Accent1")).style.builtinId, 30);
    QCOMPARE(byName.value(QStringLiteral("40% - Accent1")).style.builtinId, 31);
    QCOMPARE(byName.value(QStringLiteral("60% - Accent1")).style.builtinId, 32);
    QCOMPARE(byName.value(QStringLiteral("Accent6")).style.builtinId, 49);
    QCOMPARE(byName.value(QStringLiteral("60% - Accent6")).style.builtinId, 52);
    const CellStyle twenty = byName.value(QStringLiteral("20% - Accent3")).style.format;
    QCOMPARE(twenty.bg->kind, StyleColor::Kind::Theme);
    QCOMPARE(int(twenty.bg->index), 6);
    QVERIFY(qAbs(twenty.bg->tint - 0.79998168889431442) < 1e-12);
    // The theme colours resolve against the palette: Accent1 is 4F81BD in the 2007 theme.
    const CellStyle accent1 = byName.value(QStringLiteral("Accent1")).style.format;
    QCOMPARE(int(accent1.bg->r), 0x4F);
    QCOMPARE(int(accent1.bg->g), 0x81);
    QCOMPARE(int(accent1.fg->r), 0xFF);
    // Number formats.
    QCOMPARE(byName.value(QStringLiteral("Comma")).style.builtinId, 3);
    QCOMPARE(byName.value(QStringLiteral("Comma")).style.format.numberFormat, QStringLiteral("_(* #,##0.00_);_(* \\(#,##0.00\\);_(* \"-\"??_);_(@_)"));
    QCOMPARE(byName.value(QStringLiteral("Comma [0]")).style.builtinId, 6);
    QCOMPARE(byName.value(QStringLiteral("Currency")).style.builtinId, 4);
    QCOMPARE(byName.value(QStringLiteral("Currency [0]")).style.builtinId, 7);
    QCOMPARE(byName.value(QStringLiteral("Percent")).style.format.numberFormat, QStringLiteral("0%"));
    QCOMPARE(byName.value(QStringLiteral("Percent")).style.builtinId, 5);
    QCOMPARE(byName.value(QStringLiteral("Normal")).style.builtinId, 0);
    QCOMPARE(byName.value(QStringLiteral("Hyperlink")).style.builtinId, 8);
    QCOMPARE(byName.value(QStringLiteral("Followed Hyperlink")).style.builtinId, 9);
}

void CalcStylesM107Test::galleryListsCustomFirstThenSections()
{
    Workbook book;
    book.addSheet(QStringLiteral("S"));
    QList<StyleGalleryEntry> gallery = styleGallery(book);
    QCOMPARE(gallery.size(), 47);
    QCOMPARE(gallery.first().section, QStringLiteral("Good, Bad and Neutral"));
    QCOMPARE(gallery.first().style.name, QStringLiteral("Normal"));
    for (const StyleGalleryEntry &entry : gallery) {
        QCOMPARE(entry.index, -1); // nothing is stored until it is used
    }
    NamedStyle mine;
    mine.name = QStringLiteral("Mine");
    mine.format.bold = true;
    const qint32 index = addNamedStyle(book, mine);
    QCOMPARE(index, 1); // Normal first
    gallery = styleGallery(book);
    QCOMPARE(gallery.size(), 48);
    QCOMPARE(gallery.first().section, QStringLiteral("Custom"));
    QCOMPARE(gallery.first().style.name, QStringLiteral("Mine"));
    QCOMPARE(gallery.first().index, 1);
}

void CalcStylesM107Test::applyingCopiesTheIncludedGroupsOnly()
{
    Workbook book;
    book.addSheet(QStringLiteral("S"));
    CellStyle cell;
    cell.bold = true;
    cell.numberFormat = QStringLiteral("0.00");
    cell.borders.top = {BorderStyle::Thin, std::nullopt};
    cell.locked = false;
    const qint32 good = ensureNamedStyle(book, QStringLiteral("Good"));
    QCOMPARE(good, 1); // Normal was added first
    QCOMPARE(book.formats.namedStyles.at(0).name, QStringLiteral("Normal"));
    const CellStyle applied = appliedNamedStyle(cell, book.formats.namedStyles.at(good), good);
    // Good includes Font and Fill only: the bold goes (a font of the style's), the fill arrives,
    // the number format, border and protection stay.
    QVERIFY(!applied.bold);
    QCOMPARE(int(applied.bg->g), 0xEF);
    QCOMPARE(int(applied.fg->g), 0x61);
    QCOMPARE(applied.numberFormat, QStringLiteral("0.00"));
    QCOMPARE(applied.borders.top.style, BorderStyle::Thin);
    QVERIFY(!applied.locked);
    QCOMPARE(applied.parentStyle, good);
    // Asking again finds it; a name the workbook lacks that is not a built-in is -1.
    QCOMPARE(ensureNamedStyle(book, QStringLiteral("good")), good);
    QCOMPARE(ensureNamedStyle(book, QStringLiteral("No Such Style")), -1);
    QCOMPARE(namedStyleIndex(book, QStringLiteral("GOOD")), good);
}

void CalcStylesM107Test::modifyingCarriesIntoTheGroupsACellFollows()
{
    Workbook book;
    book.addSheet(QStringLiteral("S"));
    const qint32 good = ensureNamedStyle(book, QStringLiteral("Good"));
    const NamedStyle original = book.formats.namedStyles.at(good);
    // A: exactly Good. B: Good, then italic (its own font). C: Good with its own fill.
    const CellStyle plainGood = appliedNamedStyle(CellStyle{}, original, good);
    setStyle(book, {0, 0}, plainGood);
    CellStyle italic = plainGood;
    italic.italic = true;
    setStyle(book, {1, 0}, italic);
    CellStyle ownFill = plainGood;
    ownFill.bg = rgb(1, 2, 3);
    setStyle(book, {2, 0}, ownFill);
    // Another style's cell is left alone.
    CellStyle other;
    other.bold = true;
    setStyle(book, {3, 0}, other);

    NamedStyle changed = original;
    changed.format.bg = rgb(0xAA, 0xBB, 0xCC);
    changed.format.fg = rgb(0x11, 0x22, 0x33);
    changed.format.bold = true;
    QVERIFY(modifyNamedStyle(book, good, changed));
    // A follows in every group.
    QCOMPARE(int(styleOfCell(book, {0, 0}).bg->r), 0xAA);
    QCOMPARE(int(styleOfCell(book, {0, 0}).fg->r), 0x11);
    QVERIFY(styleOfCell(book, {0, 0}).bold);
    QCOMPARE(styleOfCell(book, {0, 0}).parentStyle, good);
    // B kept its own font group (italic differs from Good's), took the new fill.
    QVERIFY(styleOfCell(book, {1, 0}).italic);
    QVERIFY(!styleOfCell(book, {1, 0}).bold);
    QCOMPARE(int(styleOfCell(book, {1, 0}).fg->g), 0x61);
    QCOMPARE(int(styleOfCell(book, {1, 0}).bg->r), 0xAA);
    // C kept its own fill, took the new font.
    QCOMPARE(int(styleOfCell(book, {2, 0}).bg->r), 1);
    QCOMPARE(int(styleOfCell(book, {2, 0}).fg->r), 0x11);
    // The unrelated cell did not move.
    QVERIFY(styleOfCell(book, {3, 0}).bold);
    QVERIFY(!styleOfCell(book, {3, 0}).bg.has_value());
    // The style records that a built-in was changed.
    QVERIFY(book.formats.namedStyles.at(good).customBuiltin);
    QCOMPARE(book.formats.namedStyles.at(good).builtinId, 26);
    // Style ids never moved: the same four cells still hold four styles.
    QCOMPARE(book.sheetAt(0).styleIdAt({0, 0}) != book.sheetAt(0).styleIdAt({1, 0}), true);
    QVERIFY(!modifyNamedStyle(book, 99, changed));
}

void CalcStylesM107Test::deletingSendsCellsBackToNormal()
{
    Workbook book;
    book.addSheet(QStringLiteral("S"));
    NamedStyle red;
    red.name = QStringLiteral("Red Alert");
    red.format.bg = rgb(0xFF, 0, 0);
    red.format.bold = true;
    const qint32 redIndex = addNamedStyle(book, red);
    NamedStyle blue;
    blue.name = QStringLiteral("Blue");
    blue.format.bg = rgb(0, 0, 0xFF);
    const qint32 blueIndex = addNamedStyle(book, blue);
    QCOMPARE(redIndex, 1);
    QCOMPARE(blueIndex, 2);
    setStyle(book, {0, 0}, appliedNamedStyle(CellStyle{}, book.formats.namedStyles.at(redIndex), redIndex));
    CellStyle underlined = appliedNamedStyle(CellStyle{}, book.formats.namedStyles.at(redIndex), redIndex);
    underlined.underline = Underline(Underline::Single);
    setStyle(book, {1, 0}, underlined);
    setStyle(book, {2, 0}, appliedNamedStyle(CellStyle{}, book.formats.namedStyles.at(blueIndex), blueIndex));
    QVERIFY(!deleteNamedStyle(book, 0)); // Normal stays
    QVERIFY(deleteNamedStyle(book, redIndex));
    QCOMPARE(book.formats.namedStyles.size(), 2);
    QCOMPARE(namedStyleIndex(book, QStringLiteral("Red Alert")), -1);
    // The cells that followed the style are Normal now; direct formatting stays.
    QVERIFY(!styleOfCell(book, {0, 0}).bg.has_value());
    QVERIFY(!styleOfCell(book, {0, 0}).bold);
    QCOMPARE(styleOfCell(book, {0, 0}).parentStyle, 0);
    QVERIFY(!styleOfCell(book, {1, 0}).bg.has_value());
    QVERIFY(styleOfCell(book, {1, 0}).underline);
    // The next style's index moved down and its cell with it.
    QCOMPARE(namedStyleIndex(book, QStringLiteral("Blue")), 1);
    QCOMPARE(styleOfCell(book, {2, 0}).parentStyle, 1);
    QCOMPARE(int(styleOfCell(book, {2, 0}).bg->b), 0xFF);
}

void CalcStylesM107Test::namesAreValidatedAndDuplicatesCopy()
{
    Workbook book;
    book.addSheet(QStringLiteral("S"));
    NamedStyle mine;
    mine.name = QStringLiteral("Mine");
    mine.format.italic = true;
    const qint32 index = addNamedStyle(book, mine);
    QVERIFY(!namedStyleNameProblem(book, QString()).isEmpty());
    QVERIFY(!namedStyleNameProblem(book, QStringLiteral("  ")).isEmpty());
    QVERIFY(!namedStyleNameProblem(book, QStringLiteral("MINE")).isEmpty());
    QVERIFY(!namedStyleNameProblem(book, QStringLiteral("good")).isEmpty()); // a built-in's name
    QVERIFY(!namedStyleNameProblem(book, QString(256, QLatin1Char('x'))).isEmpty());
    QVERIFY(namedStyleNameProblem(book, QStringLiteral("Fresh")).isEmpty());
    QVERIFY(namedStyleNameProblem(book, QStringLiteral("Mine"), index).isEmpty()); // renaming it to itself
    const qint32 copy = duplicateNamedStyle(book, index, QStringLiteral("Mine 2"));
    QCOMPARE(copy, index + 1);
    QVERIFY(book.formats.namedStyles.at(copy).format.italic);
    QCOMPARE(book.formats.namedStyles.at(copy).builtinId, -1);
    QCOMPARE(duplicateNamedStyle(book, 99, QStringLiteral("x")), -1);
    // A copy of a built-in is the user's own.
    const qint32 good = ensureNamedStyle(book, QStringLiteral("Good"));
    const qint32 goodCopy = duplicateNamedStyle(book, good, QStringLiteral("Good 2"));
    QCOMPARE(book.formats.namedStyles.at(goodCopy).builtinId, -1);
}

void CalcStylesM107Test::mergeBringsStylesAndReresolvesTheirColours()
{
    Workbook from;
    from.addSheet(QStringLiteral("F"));
    NamedStyle fancy;
    fancy.name = QStringLiteral("Fancy");
    fancy.format.bg = StyleColor::theme(4, 0.0, Rgb{1, 2, 3}); // resolved against another theme
    fancy.format.bold = true;
    addNamedStyle(from, fancy);
    NamedStyle shared;
    shared.name = QStringLiteral("Shared");
    shared.format.italic = true;
    addNamedStyle(from, shared);

    Workbook into;
    into.addSheet(QStringLiteral("I"));
    NamedStyle existing;
    existing.name = QStringLiteral("shared"); // names match without regard to case
    existing.format.bold = true;
    const qint32 existingIndex = addNamedStyle(into, existing);
    setStyle(into, {0, 0}, appliedNamedStyle(CellStyle{}, into.formats.namedStyles.at(existingIndex), existingIndex));

    // Without replacing: the new style arrives, the same-named one stays.
    QCOMPARE(mergeNamedStyles(into, from, false), 1);
    const qint32 fancyIndex = namedStyleIndex(into, QStringLiteral("Fancy"));
    QVERIFY(fancyIndex > 0);
    QCOMPARE(int(into.formats.namedStyles.at(fancyIndex).format.bg->r), 0x4F); // Accent 1 of this (2007) theme
    QCOMPARE(into.formats.namedStyles.at(fancyIndex).format.bg->kind, StyleColor::Kind::Theme);
    QVERIFY(!into.formats.namedStyles.at(existingIndex).format.italic);
    // Replacing: the same-named style takes the incoming definition, its cells follow.
    QCOMPARE(mergeNamedStyles(into, from, true), 1);
    QVERIFY(into.formats.namedStyles.at(existingIndex).format.italic);
    QVERIFY(styleOfCell(into, {0, 0}).italic);
    QVERIFY(!styleOfCell(into, {0, 0}).bold);
    QCOMPARE(mergeNamedStyles(into, from, true), 0); // nothing left to change
}

int main(int argc, char *argv[])
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QCoreApplication app(argc, argv);
    CalcStylesM107Test test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_calc_styles_m107.moc"
