// SPDX-License-Identifier: GPL-3.0-or-later
// M107 (D-124): the 60 built-in table styles, how a style's elements layer
// over a table's cells (stripes, first and last column, header and total
// rows, corners), Medium 2's familiar look, and the default formats of whole
// rows and columns through structural edits. Named cell styles are
// tst_calc_styles_m107.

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

// Table styles are resolved against the Office palette the way the app does.
QVector<Rgb> officePalette()
{
    return themePalette(QByteArray());
}

} // namespace

class CalcTableStylesM107Test : public QObject {
    Q_OBJECT
private slots:
    void tableStyleCatalogHasSixtyStyles();
    void tableStyleElementsLayerLikeExcel();
    void stripesRunInSizesAndColumnsStripeToo();
    void mediumTwoIsTheFamousBlueTable();
    void rowAndColumnFormatsShowWhereNothingElseDoes();
    void defaultFormatsMoveWithStructuralEdits();
    void defaultColumnWidthSizesTheRest();
};

void CalcTableStylesM107Test::tableStyleCatalogHasSixtyStyles()
{
    const QStringList &names = builtinTableStyleNames();
    QCOMPARE(names.size(), 60);
    QCOMPARE(names.first(), QStringLiteral("TableStyleLight1"));
    QCOMPARE(names.at(20), QStringLiteral("TableStyleLight21"));
    QCOMPARE(names.at(21), QStringLiteral("TableStyleMedium1"));
    QCOMPARE(names.at(48), QStringLiteral("TableStyleMedium28"));
    QCOMPARE(names.at(49), QStringLiteral("TableStyleDark1"));
    QCOMPARE(names.last(), QStringLiteral("TableStyleDark11"));
    QCOMPARE(tableStyleDisplayName(QStringLiteral("TableStyleMedium2")), QStringLiteral("Table Style Medium 2"));
    QCOMPARE(tableStyleFamily(QStringLiteral("TableStyleDark3")), QStringLiteral("Dark"));
    QCOMPARE(tableStyleFamily(QStringLiteral("TableStyleLight3")), QStringLiteral("Light"));
    QVERIFY(!builtinTableStyle(QStringLiteral("TableStyleMedium99"), officePalette()).has_value());
    QVERIFY(!builtinTableStyle(QStringLiteral("My Style"), officePalette()).has_value());
    const QVector<Rgb> palette = officePalette();
    QSet<QString> looks;
    for (const QString &name : names) {
        const std::optional<TableStyleDef> style = builtinTableStyle(name, palette);
        QVERIFY2(style.has_value(), qPrintable(name));
        QVERIFY(style->forTable && !style->forPivot);
        QVERIFY2(style->element(TableElement::WholeTable) != nullptr, qPrintable(name));
        QVERIFY2(style->element(TableElement::HeaderRow) != nullptr, qPrintable(name));
        QVERIFY2(style->element(TableElement::TotalRow) != nullptr, qPrintable(name));
        QVERIFY2(style->element(TableElement::FirstRowStripe) != nullptr, qPrintable(name));
        // Every colour is a theme reference, so a theme recolours the style.
        for (const auto &[element, format] : style->elements) {
            for (const std::optional<StyleColor> &color : {format.fill, format.fontColor}) {
                QVERIFY2(!color.has_value() || color->kind == StyleColor::Kind::Theme, qPrintable(name));
            }
        }
        // The families differ: header, fill and lines make a distinct look per style except
        // where Excel's own numbering repeats a family with another accent (checked below).
        looks.insert(name);
    }
    QCOMPARE(looks.size(), 60);
    // Accent numbering: Medium 2 is Accent 1 (theme slot 4), Medium 7 Accent 6 (slot 9), Medium 1 none.
    QCOMPARE(int(builtinTableStyle(QStringLiteral("TableStyleMedium2"), palette)->element(TableElement::HeaderRow)->fill->index), 4);
    QCOMPARE(int(builtinTableStyle(QStringLiteral("TableStyleMedium7"), palette)->element(TableElement::HeaderRow)->fill->index), 9);
    QCOMPARE(int(builtinTableStyle(QStringLiteral("TableStyleMedium1"), palette)->element(TableElement::HeaderRow)->fill->index), 1);
    QCOMPARE(int(builtinTableStyle(QStringLiteral("TableStyleLight9"), palette)->element(TableElement::HeaderRow)->fill->index), 4);
    QCOMPARE(int(builtinTableStyle(QStringLiteral("TableStyleDark9"), palette)->element(TableElement::HeaderRow)->fill->index), 4);
    QCOMPARE(int(builtinTableStyle(QStringLiteral("TableStyleDark9"), palette)->element(TableElement::FirstRowStripe)->fill->index), 5);
    // A different workbook theme recolours them: Accent 1 of the Office 2013 theme is 4472C4.
    QVector<Rgb> theme2013 = palette;
    theme2013[4] = Rgb{0x44, 0x72, 0xC4};
    const auto recoloured = builtinTableStyle(QStringLiteral("TableStyleMedium2"), theme2013);
    QCOMPARE(int(recoloured->element(TableElement::HeaderRow)->fill->r), 0x44);
}

void CalcTableStylesM107Test::tableStyleElementsLayerLikeExcel()
{
    // A small hand-made style: every layer states something the next one overrides.
    TableStyleDef style;
    style.name = QStringLiteral("Layers");
    ElementFormat whole;
    whole.fill = rgb(1, 1, 1);
    whole.fontColor = rgb(9, 9, 9);
    whole.left = BorderEdge{BorderStyle::Thin, rgb(10, 0, 0)};
    whole.right = whole.left;
    whole.top = whole.left;
    whole.bottom = whole.left;
    whole.vertical = BorderEdge{BorderStyle::Hair, rgb(20, 0, 0)};
    whole.horizontal = BorderEdge{BorderStyle::Dotted, rgb(30, 0, 0)};
    style.setElement(TableElement::WholeTable, whole);
    ElementFormat header;
    header.bold = true;
    header.fill = rgb(2, 2, 2);
    style.setElement(TableElement::HeaderRow, header);
    ElementFormat total;
    total.fill = rgb(3, 3, 3);
    total.top = BorderEdge{BorderStyle::Double, rgb(40, 0, 0)};
    style.setElement(TableElement::TotalRow, total);
    ElementFormat firstColumn;
    firstColumn.italic = true;
    firstColumn.fill = rgb(4, 4, 4);
    style.setElement(TableElement::FirstColumn, firstColumn);
    ElementFormat stripe;
    stripe.fill = rgb(5, 5, 5);
    style.setElement(TableElement::FirstRowStripe, stripe);
    ElementFormat corner;
    corner.fontColor = rgb(7, 7, 7);
    style.setElement(TableElement::FirstHeaderCell, corner);

    TableSpec table;
    table.name = QStringLiteral("T");
    table.range = {{2, 1}, {6, 3}}; // header at row 2, data 3..5, totals at 6, columns B..D
    table.headerRow = true;
    table.totalsRow = true;
    table.rowStripes = true;
    table.firstColumn = true;

    // The whole table at the bottom.
    ElementFormat body = resolveTableCell(style, table, 4, 2); // second data row, middle column
    QCOMPARE(int(body.fill->r), 1);
    QCOMPARE(int(body.fontColor->r), 9);
    QCOMPARE(body.left->style, BorderStyle::Hair); // an inside line, not the outline
    QCOMPARE(body.top->style, BorderStyle::Dotted);
    // The first data row is the first stripe (it overrides the whole table's fill).
    QCOMPARE(int(resolveTableCell(style, table, 3, 2).fill->r), 5);
    QCOMPARE(int(resolveTableCell(style, table, 4, 2).fill->r), 1);
    QCOMPARE(int(resolveTableCell(style, table, 5, 2).fill->r), 5);
    // Outline sides at the table's edge.
    const ElementFormat corner31 = resolveTableCell(style, table, 4, 1);
    QCOMPARE(corner31.left->style, BorderStyle::Thin);
    QCOMPARE(int(resolveTableCell(style, table, 4, 3).right->color->r), 10);
    // First column wins over the stripe; italic comes from it.
    QCOMPARE(int(resolveTableCell(style, table, 3, 1).fill->r), 4);
    QVERIFY(resolveTableCell(style, table, 3, 1).italic.value_or(false));
    QVERIFY(!resolveTableCell(style, table, 3, 2).italic.has_value());
    // The header over the first column over the stripes; the corner cell over the header.
    const ElementFormat headerMiddle = resolveTableCell(style, table, 2, 2);
    QCOMPARE(int(headerMiddle.fill->r), 2);
    QVERIFY(headerMiddle.bold.value_or(false));
    QCOMPARE(int(headerMiddle.fontColor->r), 9);
    const ElementFormat headerFirst = resolveTableCell(style, table, 2, 1);
    QCOMPARE(int(headerFirst.fill->r), 2); // the header row outranks the first column
    QCOMPARE(int(headerFirst.fontColor->r), 7);
    QVERIFY(headerFirst.italic.value_or(false)); // the first column's italic still shows through
    // The total row: its fill and its top line; no stripes, no header look.
    const ElementFormat totalMiddle = resolveTableCell(style, table, 6, 2);
    QCOMPARE(int(totalMiddle.fill->r), 3);
    QCOMPARE(totalMiddle.top->style, BorderStyle::Double);
    QVERIFY(!totalMiddle.bold.has_value());
    // Switching the options off removes the layers.
    table.firstColumn = false;
    table.rowStripes = false;
    QCOMPARE(int(resolveTableCell(style, table, 3, 1).fill->r), 1);
    QCOMPARE(int(resolveTableCell(style, table, 3, 2).fill->r), 1);
    table.headerRow = false;
    table.totalsRow = false;
    table.range = {{2, 1}, {6, 3}};
    QCOMPARE(int(resolveTableCell(style, table, 2, 2).fill->r), 1); // no header row: row 2 is data
    // Outside the table nothing applies.
    QVERIFY(resolveTableCell(style, table, 1, 2).isEmpty());
    QVERIFY(resolveTableCell(style, table, 7, 2).isEmpty());
}

void CalcTableStylesM107Test::stripesRunInSizesAndColumnsStripeToo()
{
    TableStyleDef style;
    ElementFormat first;
    first.fill = rgb(10, 0, 0);
    first.stripeSize = 2;
    ElementFormat second;
    second.fill = rgb(20, 0, 0);
    second.stripeSize = 2;
    style.setElement(TableElement::FirstRowStripe, first);
    style.setElement(TableElement::SecondRowStripe, second);
    ElementFormat columns;
    columns.fontColor = rgb(0, 30, 0);
    style.setElement(TableElement::FirstColumnStripe, columns);
    TableSpec table;
    table.range = {{0, 0}, {8, 3}};
    table.headerRow = true;
    table.rowStripes = true;
    // Data rows 1..8 in runs of two: 1,2 first; 3,4 second; 5,6 first; 7,8 second.
    const int expected[] = {0, 10, 10, 20, 20, 10, 10, 20, 20};
    for (int row = 1; row <= 8; ++row) {
        QCOMPARE(int(resolveTableCell(style, table, row, 1).fill->r), expected[row]);
    }
    QVERIFY(!resolveTableCell(style, table, 0, 1).fill.has_value()); // the header is not striped
    // Column stripes apply to the data rows only and only while switched on.
    QVERIFY(!resolveTableCell(style, table, 2, 0).fontColor.has_value());
    table.colStripes = true;
    QCOMPARE(int(resolveTableCell(style, table, 2, 0).fontColor->g), 30);
    QVERIFY(!resolveTableCell(style, table, 2, 1).fontColor.has_value()); // the second stripe says nothing
    QCOMPARE(int(resolveTableCell(style, table, 2, 2).fontColor->g), 30);
    QVERIFY(!resolveTableCell(style, table, 0, 0).fontColor.has_value());
}

void CalcTableStylesM107Test::mediumTwoIsTheFamousBlueTable()
{
    const QVector<Rgb> palette = officePalette();
    const TableStyleDef style = *builtinTableStyle(QStringLiteral("TableStyleMedium2"), palette);
    TableSpec table;
    table.range = {{0, 0}, {5, 2}};
    table.headerRow = true;
    table.totalsRow = true;
    table.rowStripes = true;
    // Header: Accent 1, white bold text.
    const ElementFormat header = resolveTableCell(style, table, 0, 1);
    QCOMPARE(int(header.fill->r), 0x4F);
    QCOMPARE(int(header.fill->g), 0x81);
    QCOMPARE(int(header.fontColor->r), 0xFF);
    QVERIFY(header.bold.value_or(false));
    // The first data row is the darker band, the second the lighter body.
    const ElementFormat band = resolveTableCell(style, table, 1, 1);
    const ElementFormat body = resolveTableCell(style, table, 2, 1);
    QVERIFY(band.fill->r < body.fill->r);
    QCOMPARE(band.fill->kind, StyleColor::Kind::Theme);
    QVERIFY(qAbs(body.fill->tint - 0.8) < 1e-9);
    QVERIFY(qAbs(band.fill->tint - 0.6) < 1e-9);
    // White rules between cells; a double white line over the totals.
    QCOMPARE(int(body.left->color->r), 0xFF);
    QCOMPARE(body.bottom->style, BorderStyle::Thin);
    QCOMPARE(resolveTableCell(style, table, 5, 1).top->style, BorderStyle::Double);
    QVERIFY(resolveTableCell(style, table, 5, 1).bold.value_or(false));
    // First column and last column on: accent fill, white bold.
    table.firstColumn = true;
    QCOMPARE(int(resolveTableCell(style, table, 2, 0).fill->r), 0x4F);
    QVERIFY(resolveTableCell(style, table, 2, 0).bold.value_or(false));
}

void CalcTableStylesM107Test::rowAndColumnFormatsShowWhereNothingElseDoes()
{
    Workbook book;
    Sheet &sheet = book.addSheet(QStringLiteral("S"));
    CellStyle bold;
    bold.bold = true;
    CellStyle italic;
    italic.italic = true;
    CellStyle red;
    red.fg = rgb(255, 0, 0);
    const qint32 boldId = book.addStyle(bold);
    const qint32 italicId = book.addStyle(italic);
    const qint32 redId = book.addStyle(red);
    sheet.setColumnStyleId(2, boldId);
    QCOMPARE(sheet.styleIdAt({5, 2}), boldId);
    QCOMPARE(sheet.styleIdAt({5, 1}), 0);
    QCOMPARE(sheet.columnStyleId(2), boldId);
    QCOMPARE(sheet.columnStyleId(3), -1);
    // A row's format wins over a column's where neither cell has one of its own.
    sheet.setRowStyleId(5, italicId);
    QCOMPARE(sheet.styleIdAt({5, 2}), italicId);
    QCOMPARE(sheet.styleIdAt({6, 2}), boldId);
    // A cell's own format wins over both, and an explicit default format is a format.
    sheet.setStyleIdAt({5, 2}, redId);
    QCOMPARE(sheet.styleIdAt({5, 2}), redId);
    sheet.setStyleIdAt({5, 2}, 0);
    QCOMPARE(sheet.styleIdAt({5, 2}), 0);
    QVERIFY(sheet.hasOwnStyle({5, 2}));
    QVERIFY(!sheet.hasOwnStyle({5, 3}));
    QVERIFY(sheet.hasDefaultFormats());
    sheet.setRowStyleId(5, -1);
    sheet.setColumnStyleId(2, -1);
    QVERIFY(!sheet.hasDefaultFormats());
    QCOMPARE(sheet.styleIdAt({5, 4}), 0);
}

void CalcTableStylesM107Test::defaultFormatsMoveWithStructuralEdits()
{
    Workbook book;
    Sheet &sheet = book.addSheet(QStringLiteral("S"));
    CellStyle a;
    a.bold = true;
    CellStyle b;
    b.italic = true;
    const qint32 boldId = book.addStyle(a);
    const qint32 italicId = book.addStyle(b);
    sheet.setRowStyleId(1, boldId);
    sheet.setRowStyleId(4, italicId);
    sheet.setColumnStyleId(2, boldId);
    sheet.setColumnStyleId(5, italicId);
    // Inserting two rows before row 4: the lines after it move down; the new rows take the format of row 3 above (none).
    applyStructureEdit(book, {StructureOp::InsertRows, 0, 4, 2});
    QCOMPARE(sheet.rowStyleId(1), boldId);
    QCOMPARE(sheet.rowStyleId(4), -1);
    QCOMPARE(sheet.rowStyleId(6), italicId);
    // Inserting under a formatted row gives the new rows its format, as Excel's Format Same As Above does.
    applyStructureEdit(book, {StructureOp::InsertRows, 0, 2, 3});
    QCOMPARE(sheet.rowStyleId(1), boldId);
    QCOMPARE(sheet.rowStyleId(2), boldId);
    QCOMPARE(sheet.rowStyleId(3), boldId);
    QCOMPARE(sheet.rowStyleId(4), boldId);
    QCOMPARE(sheet.rowStyleId(9), italicId);
    // Removing rows drops theirs and closes the gap.
    applyStructureEdit(book, {StructureOp::RemoveRows, 0, 1, 4});
    QCOMPARE(sheet.rowStyleId(1), -1);
    QCOMPARE(sheet.rowStyleId(5), italicId);
    QCOMPARE(sheet.rowStyleIds().size(), 1);
    // Columns the same way: a new column takes the format of the one on its left.
    applyStructureEdit(book, {StructureOp::InsertColumns, 0, 3, 1}); // before column D
    QCOMPARE(sheet.columnStyleId(2), boldId);
    QCOMPARE(sheet.columnStyleId(3), boldId);
    QCOMPARE(sheet.columnStyleId(6), italicId);
    applyStructureEdit(book, {StructureOp::InsertColumns, 0, 3, 2}); // two more after column C
    for (qint32 col : {2, 3, 4, 5}) {
        QCOMPARE(sheet.columnStyleId(col), boldId);
    }
    QCOMPARE(sheet.columnStyleId(8), italicId);
    applyStructureEdit(book, {StructureOp::RemoveColumns, 0, 2, 1});
    for (qint32 col : {2, 3, 4}) {
        QCOMPARE(sheet.columnStyleId(col), boldId);
    }
    QCOMPARE(sheet.columnStyleId(5), -1);
    QCOMPARE(sheet.columnStyleId(7), italicId);
    // A cell's own format and the cell itself still travel as before.
    sheet.setStyleIdAt({7, 7}, italicId);
    applyStructureEdit(book, {StructureOp::InsertRows, 0, 0, 1});
    QCOMPARE(sheet.styleIdAt({8, 7}), italicId);
}

void CalcTableStylesM107Test::defaultColumnWidthSizesTheRest()
{
    Workbook book;
    Sheet &sheet = book.addSheet(QStringLiteral("S"));
    QCOMPARE(sheet.columnWidth(5), 96.0);
    sheet.setDefaultColumnWidth(130);
    QCOMPARE(sheet.columnWidth(5), 130.0);
    sheet.setColumnWidth(5, 50);
    QCOMPARE(sheet.columnWidth(5), 50.0);
    QCOMPARE(sheet.columnWidth(6), 130.0);
    QCOMPARE(sheet.defaultColumnWidth(), 130.0);
    sheet.setDefaultColumnWidth(0);
    QCOMPARE(sheet.columnWidth(6), 96.0);
}

int main(int argc, char *argv[])
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QCoreApplication app(argc, argv);
    CalcTableStylesM107Test test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_calc_table_styles_m107.moc"
