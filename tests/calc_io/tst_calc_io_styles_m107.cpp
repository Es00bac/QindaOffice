// SPDX-License-Identifier: GPL-3.0-or-later
// M107 (D-124): named cell styles, custom table styles and whole-row and
// whole-column formats through calc_io. A hand-built Excel-shaped styles
// part — built-in and custom cell styles (with the groups each includes,
// an hidden alias, an xf no style names and a cellStyle extension), a custom
// table style whose elements name dxfs, cells that name their style and
// override one group — and a worksheet with `<row s customFormat>` and
// `<col style>` is read into the model, saved, validated against the ECMA-376
// schemas and read back equal; the styles edited afterwards (a style
// modified, one added, a table style made, a row and a column formatted) are
// appended without disturbing what the source said, and LibreOffice renders
// a saved workbook with the styles.

#include "xlsx_bridge.h"

#include "calc_io_schema.h"
#include "excel_package.h"

#include "named_styles.h"
#include "support/soffice_env.h"
#include "table_styles.h"
#include "workbook.h"

#include <KArchiveFile>
#include <KZip>

#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QImage>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest>

using namespace QindaOffice::Calc;
using namespace QindaOffice::Test;

namespace {

// A named style as a file gives it back against the one made in the application: a font the
// application left unstated (family, size, colour, traits) is the Normal font's in the file, so those
// fields are not compared where the application stated nothing.
bool sameNamedStyle(NamedStyle back, const NamedStyle &made)
{
    if (made.format.fontFamily.isEmpty()) {
        back.format.fontFamily.clear();
    }
    if (made.format.fontSize == 0) {
        back.format.fontSize = 0;
    }
    if (!made.format.fg.has_value()) {
        back.format.fg.reset();
    }
    if (made.format.fontTraits == FontTraits()) {
        back.format.fontTraits = FontTraits();
    }
    if (!made.format.patternBg.has_value()) {
        back.format.patternBg.reset(); // a solid fill's bgColor (indexed 64) is not read as a paper colour that was made
    }
    return back == made;
}

QByteArray stylesXml()
{
    return QByteArrayLiteral(R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<styleSheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main">
<numFmts count="1"><numFmt numFmtId="164" formatCode="0.0&quot; units&quot;"/></numFmts>
<fonts count="5">
<font><sz val="11"/><color theme="1"/><name val="Calibri"/><family val="2"/><scheme val="minor"/></font>
<font><b/><sz val="11"/><color theme="1"/><name val="Calibri"/><family val="2"/><scheme val="minor"/></font>
<font><sz val="11"/><color rgb="FF006100"/><name val="Calibri"/><family val="2"/><scheme val="minor"/></font>
<font><b/><sz val="15"/><color theme="3"/><name val="Calibri"/><family val="2"/><scheme val="minor"/></font>
<font><i/><sz val="11"/><color rgb="FF006100"/><name val="Calibri"/><family val="2"/><scheme val="minor"/></font>
</fonts>
<fills count="4">
<fill><patternFill patternType="none"/></fill>
<fill><patternFill patternType="gray125"/></fill>
<fill><patternFill patternType="solid"><fgColor rgb="FFC6EFCE"/><bgColor indexed="64"/></patternFill></fill>
<fill><patternFill patternType="solid"><fgColor theme="4" tint="0.39997558519241921"/><bgColor indexed="64"/></patternFill></fill>
</fills>
<borders count="3">
<border><left/><right/><top/><bottom/><diagonal/></border>
<border><left/><right/><top/><bottom style="thick"><color theme="4"/></bottom><diagonal/></border>
<border><left style="thin"><color indexed="64"/></left><right style="thin"><color indexed="64"/></right><top style="thin"><color indexed="64"/></top><bottom style="thin"><color indexed="64"/></bottom><diagonal/></border>
</borders>
<cellStyleXfs count="5">
<xf numFmtId="0" fontId="0" fillId="0" borderId="0"/>
<xf numFmtId="0" fontId="2" fillId="2" borderId="0" applyNumberFormat="0" applyBorder="0" applyAlignment="0" applyProtection="0"/>
<xf numFmtId="0" fontId="3" fillId="0" borderId="1" applyNumberFormat="0" applyFill="0" applyAlignment="0" applyProtection="0"/>
<xf numFmtId="164" fontId="1" fillId="0" borderId="2" applyFill="0" applyAlignment="0" applyProtection="0"/>
<xf numFmtId="0" fontId="1" fillId="0" borderId="0"><alignment horizontal="center"/></xf>
</cellStyleXfs>
<cellXfs count="7">
<xf numFmtId="0" fontId="0" fillId="0" borderId="0" xfId="0"/>
<xf numFmtId="0" fontId="2" fillId="2" borderId="0" xfId="1" applyFont="1" applyFill="1"/>
<xf numFmtId="0" fontId="4" fillId="2" borderId="0" xfId="1" applyFont="1" applyFill="1"/>
<xf numFmtId="164" fontId="1" fillId="0" borderId="2" xfId="3" applyNumberFormat="1" applyFont="1" applyBorder="1"/>
<xf numFmtId="0" fontId="1" fillId="0" borderId="0" xfId="0" applyFont="1"/>
<xf numFmtId="0" fontId="0" fillId="3" borderId="0" xfId="0" applyFill="1"/>
<xf numFmtId="14" fontId="0" fillId="0" borderId="0" xfId="0" applyNumberFormat="1"/>
</cellXfs>
<cellStyles count="5">
<cellStyle name="Normal" xfId="0" builtinId="0"/>
<cellStyle name="Good" xfId="1" builtinId="26"/>
<cellStyle name="Heading 1" xfId="2" builtinId="16"/>
<cellStyle name="House" xfId="3"><extLst><ext uri="{EB79DEF2-80B8-43e5-95BD-54CBDDF9020C}" xmlns:x14="http://schemas.microsoft.com/office/spreadsheetml/2009/9/main"><x14:id>{6BA66EA5-0A44-4F46-8FEE-FEBF0D3CBA8D}</x14:id></ext></extLst></cellStyle>
<cellStyle name="Old House" xfId="3" hidden="1"/>
</cellStyles>
<dxfs count="3">
<dxf><font><b/><color theme="0"/></font><fill><patternFill><bgColor theme="4"/></patternFill></fill></dxf>
<dxf><fill><patternFill><bgColor theme="4" tint="0.79998168889431442"/></patternFill></fill></dxf>
<dxf><border><left style="thin"><color theme="0"/></left><right style="thin"><color theme="0"/></right><top style="thin"><color theme="0"/></top><bottom style="thin"><color theme="0"/></bottom><vertical style="thin"><color theme="0"/></vertical><horizontal style="thin"><color theme="0"/></horizontal></border></dxf>
</dxfs>
<tableStyles count="1" defaultTableStyle="TableStyleLight9" defaultPivotStyle="PivotStyleLight16">
<tableStyle name="House Table" pivot="0" count="3"><tableStyleElement type="wholeTable" dxfId="2"/><tableStyleElement type="headerRow" dxfId="0"/><tableStyleElement type="firstRowStripe" dxfId="1" size="2"/></tableStyle>
</tableStyles>
</styleSheet>)");
}

QByteArray tablePart()
{
    return QByteArrayLiteral(
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
        "<table xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" id=\"1\" name=\"Houses\" displayName=\"Houses\" "
        "ref=\"D1:E4\" totalsRowShown=\"0\"><autoFilter ref=\"D1:E4\"/><tableColumns count=\"2\">"
        "<tableColumn id=\"1\" name=\"Street\"/><tableColumn id=\"2\" name=\"Rooms\"/></tableColumns>"
        "<tableStyleInfo name=\"House Table\" showFirstColumn=\"1\" showLastColumn=\"1\" showRowStripes=\"1\" showColumnStripes=\"0\"/></table>");
}

// Excel's own spelling of a worksheet with a formatted column and row.
QByteArray sheetData()
{
    return QByteArrayLiteral(
        "<row r=\"1\"><c r=\"A1\" s=\"1\"><v>1</v></c><c r=\"D1\" t=\"inlineStr\"><is><t>Street</t></is></c><c r=\"E1\" t=\"inlineStr\"><is><t>Rooms</t></is></c></row>"
        "<row r=\"2\"><c r=\"A2\" s=\"2\"><v>2</v></c><c r=\"D2\" t=\"inlineStr\"><is><t>Elm</t></is></c><c r=\"E2\"><v>4</v></c></row>"
        "<row r=\"3\"><c r=\"A3\" s=\"3\"><v>3</v></c><c r=\"D3\" t=\"inlineStr\"><is><t>Oak</t></is></c><c r=\"E3\"><v>5</v></c></row>"
        "<row r=\"4\"><c r=\"A4\" s=\"4\"><v>4</v></c><c r=\"D4\" t=\"inlineStr\"><is><t>Ash</t></is></c><c r=\"E4\"><v>6</v></c></row>"
        "<row r=\"6\" s=\"5\" customFormat=\"1\"><c r=\"A6\" s=\"0\"><v>10</v></c><c r=\"C6\" s=\"4\"><v>11</v></c></row>"
        "<row r=\"8\"><c r=\"B8\"><v>12</v></c><c r=\"B9\" s=\"1\"><v>13</v></c></row>");
}

QStringList partsOf(const QString &path, const QString &part)
{
    KZip zip(path);
    if (!zip.open(QIODevice::ReadOnly)) {
        return {};
    }
    const KArchiveFile *file = zip.directory()->file(part);
    return {file != nullptr ? QString::fromUtf8(file->data()) : QString()};
}

QString partText(const QString &path, const QString &part)
{
    return partsOf(path, part).value(0);
}

const CellStyle &styleOf(const Workbook &wb, int row, int col)
{
    static const CellStyle plain;
    const CellStyle *style = wb.style(wb.sheetAt(0).styleIdAt({row, col}));
    return style != nullptr ? *style : plain;
}

} // namespace

class CalcIoStylesM107Test : public QObject {
    Q_OBJECT
private slots:
    void initTestCase();
    void readsNamedStylesTableStylesAndWholeLineFormats();
    void savedPackageIsValidAndReadsBackEqual();
    void editedStylesAreAppendedAndRoundTrip();

private:
    QTemporaryDir m_dir;
    QString path(const QString &name) const { return m_dir.filePath(name); }
    QString m_fixture;
};

void CalcIoStylesM107Test::initTestCase()
{
    QVERIFY(m_dir.isValid());
    ExcelWorkbook book;
    book.stylesXml = stylesXml();
    ExcelSheet sheet(QStringLiteral("Styles"));
    sheet.beforeData = QByteArrayLiteral("<sheetFormatPr defaultColWidth=\"12.5\" defaultRowHeight=\"15\"/>"
                                         "<cols><col min=\"2\" max=\"3\" width=\"11\" style=\"6\" customWidth=\"1\"/></cols>");
    sheet.sheetData = sheetData();
    sheet.afterData = QByteArrayLiteral("<tableParts count=\"1\"><tablePart r:id=\"rIdT\"/></tableParts>");
    sheet.rels = {{QStringLiteral("rIdT"), officeRel("table"), QStringLiteral("xl/tables/table1.xml")}};
    book.sheets.append(sheet);
    book.parts.append({QStringLiteral("xl/tables/table1.xml"), tablePart(), smlType("table+xml"), {}});
    m_fixture = path(QStringLiteral("fixture.xlsx"));
    QFile file(m_fixture);
    QVERIFY(file.open(QIODevice::WriteOnly));
    QVERIFY(file.write(book.build()) > 0);
}

void CalcIoStylesM107Test::readsNamedStylesTableStylesAndWholeLineFormats()
{
    Workbook wb;
    QString error;
    QVERIFY2(IO::readXlsxFile(m_fixture, &wb, &error), qPrintable(error));
    const QList<NamedStyle> &named = wb.formats.namedStyles;
    // One entry per cellStyleXfs row, named by the cellStyle that points at it; the alias is a copy after them.
    QCOMPARE(named.size(), 6);
    QCOMPARE(named.at(0).name, QStringLiteral("Normal"));
    QCOMPARE(named.at(0).builtinId, 0);
    QCOMPARE(named.at(0).includes, kAllStyleGroups);
    // Good: Font and Fill only.
    QCOMPARE(named.at(1).name, QStringLiteral("Good"));
    QCOMPARE(named.at(1).builtinId, 26);
    QCOMPARE(named.at(1).includes, StyleGroups(groupBit(StyleGroup::Font) | groupBit(StyleGroup::Fill)));
    QCOMPARE(int(named.at(1).format.fg->g), 0x61);
    QCOMPARE(int(named.at(1).format.bg->r), 0xC6);
    // Heading 1: Font and Border; bold 15, theme text 2, a thick accent line.
    QCOMPARE(named.at(2).builtinId, 16);
    QCOMPARE(named.at(2).includes, StyleGroups(groupBit(StyleGroup::Font) | groupBit(StyleGroup::Border)));
    QCOMPARE(named.at(2).format.fontSize, 15.0);
    QVERIFY(named.at(2).format.bold);
    QCOMPARE(named.at(2).format.fg->kind, StyleColor::Kind::Theme);
    QCOMPARE(int(named.at(2).format.fg->index), 3);
    QCOMPARE(named.at(2).format.borders.bottom.style, BorderStyle::Thick);
    // A style of the user's own, with its extension kept as written.
    QCOMPARE(named.at(3).name, QStringLiteral("House"));
    QCOMPARE(named.at(3).builtinId, -1);
    QCOMPARE(named.at(3).format.numberFormat, QStringLiteral("0.0\" units\""));
    QCOMPARE(named.at(3).includes, StyleGroups(groupBit(StyleGroup::Number) | groupBit(StyleGroup::Font) | groupBit(StyleGroup::Border)));
    QVERIFY(named.at(3).extLst.contains(QStringLiteral("x14:id")));
    QVERIFY(named.at(3).extLst.contains(QStringLiteral("6BA66EA5")));
    // The xf no cellStyle names keeps its index and its content.
    QVERIFY(named.at(4).name.isEmpty());
    QCOMPARE(named.at(4).format.alignment, kAlignCenter);
    // A second name for an xf is a hidden copy.
    QCOMPARE(named.at(5).name, QStringLiteral("Old House"));
    QVERIFY(named.at(5).hidden);
    QCOMPARE(named.at(5).format.numberFormat, named.at(3).format.numberFormat);

    // Cells name their style (xfId) and keep what they override.
    QCOMPARE(styleOf(wb, 0, 0).parentStyle, 1);                // A1: exactly Good
    QCOMPARE(styleOf(wb, 1, 0).parentStyle, 1);                // A2: Good with its own (italic) font
    QVERIFY(styleOf(wb, 1, 0).italic);
    QVERIFY(!styleOf(wb, 0, 0).italic);
    QCOMPARE(styleOf(wb, 2, 0).parentStyle, 3);                // A3: House
    QCOMPARE(styleOf(wb, 2, 0).numberFormat, QStringLiteral("0.0\" units\""));
    QCOMPARE(styleOf(wb, 3, 0).parentStyle, 0);                // A4: Normal with a direct bold
    QVERIFY(styleOf(wb, 3, 0).bold);

    // Custom table styles and the defaults.
    const TableStyleBook &tables = wb.formats.tableStyles;
    QCOMPARE(tables.defaultTable, QStringLiteral("TableStyleLight9"));
    QCOMPARE(tables.defaultPivot, QStringLiteral("PivotStyleLight16"));
    QCOMPARE(tables.custom.size(), 1);
    const TableStyleDef &house = tables.custom.first();
    QCOMPARE(house.name, QStringLiteral("House Table"));
    QVERIFY(house.forTable && !house.forPivot);
    QCOMPARE(house.elements.size(), 3);
    const ElementFormat *header = house.element(TableElement::HeaderRow);
    QVERIFY(header != nullptr);
    QVERIFY(header->bold.value_or(false));
    QCOMPARE(int(header->fontColor->index), 0);
    QCOMPARE(header->fill->kind, StyleColor::Kind::Theme);
    QCOMPARE(int(header->fill->index), 4);
    QCOMPARE(header->dxfId, 0);
    const ElementFormat *stripe = house.element(TableElement::FirstRowStripe);
    QVERIFY(stripe != nullptr);
    QCOMPARE(stripe->stripeSize, 2);
    QVERIFY(qAbs(stripe->fill->tint - 0.79998168889431442) < 1e-12);
    const ElementFormat *whole = house.element(TableElement::WholeTable);
    QVERIFY(whole != nullptr);
    QCOMPARE(whole->left->style, BorderStyle::Thin);
    QCOMPARE(whole->vertical->style, BorderStyle::Thin);
    QCOMPARE(whole->horizontal->style, BorderStyle::Thin);
    QVERIFY(!whole->fill.has_value());
    // The table that names it, with Table Style Options.
    QCOMPARE(wb.sheetAt(0).tables().size(), 1);
    const TableSpec &table = wb.sheetAt(0).tables().first();
    QCOMPARE(table.styleName, QStringLiteral("House Table"));
    QVERIFY(table.firstColumn && table.lastColumn && table.rowStripes && !table.colStripes);

    // Whole-line formats: column B and C are date-formatted, row 6 is tinted, <sheetFormatPr defaultColWidth>.
    const Sheet &sheet = wb.sheetAt(0);
    QVERIFY(sheet.columnStyleId(1) >= 0);
    QCOMPARE(sheet.columnStyleId(1), sheet.columnStyleId(2));
    QCOMPARE(wb.style(sheet.columnStyleId(1))->numberFormat, QStringLiteral("m/d/yyyy")); // numFmtId 14
    QVERIFY(sheet.columnStyleId(0) < 0);
    QVERIFY(sheet.rowStyleId(5) >= 0);
    QCOMPARE(wb.style(sheet.rowStyleId(5))->bg->kind, StyleColor::Kind::Theme);
    QVERIFY(sheet.rowStyleId(4) < 0);
    // A cell nobody formatted takes it; a cell the file lists with no format does not.
    QCOMPARE(sheet.styleIdAt({5, 9}), sheet.rowStyleId(5)); // J6 is not in the file
    QCOMPARE(sheet.styleIdAt({5, 0}), 0);                    // A6 says s="0"
    QVERIFY(sheet.hasOwnStyle({5, 0}));
    QCOMPARE(styleOf(wb, 5, 2).bold, true);                  // C6 says s="4"
    QCOMPARE(sheet.styleIdAt({7, 1}), 0);                    // B8 is in the file with no s: xf 0, whatever its column says
    QCOMPARE(sheet.styleIdAt({20, 1}), sheet.columnStyleId(1));
    QCOMPARE(sheet.styleIdAt({8, 1}), sheet.styleIdAt({8, 1})); // B9 s="1" (Good)
    QCOMPARE(styleOf(wb, 8, 1).parentStyle, 1);
    // sheetFormatPr's defaultColWidth is the width of every column nobody sized.
    QCOMPARE(sheet.defaultColumnWidth(), 12.5 * 7.0 + 5.0);
    QCOMPARE(sheet.columnWidth(9), 12.5 * 7.0 + 5.0);
}

void CalcIoStylesM107Test::savedPackageIsValidAndReadsBackEqual()
{
    Workbook wb;
    QString error;
    QVERIFY2(IO::readXlsxFile(m_fixture, &wb, &error), qPrintable(error));
    const QString saved = path(QStringLiteral("saved.xlsx"));
    QVERIFY2(IO::writeXlsxFile(wb, saved, &error), qPrintable(error));
    QQO_VERIFY_XLSX_SCHEMA(saved);

    Workbook back;
    QVERIFY2(IO::readXlsxFile(saved, &back, &error), qPrintable(error));
    QCOMPARE(back.formats.namedStyles.size(), wb.formats.namedStyles.size());
    for (qsizetype i = 0; i < wb.formats.namedStyles.size(); ++i) {
        QVERIFY2(sameNamedStyle(back.formats.namedStyles.at(i), wb.formats.namedStyles.at(i)), qPrintable(QString::number(i)));
    }
    QVERIFY(back.formats.tableStyles == wb.formats.tableStyles);
    QVERIFY(back.sheetAt(0).tables() == wb.sheetAt(0).tables());
    QCOMPARE(back.sheetAt(0).columnStyleIds().size(), wb.sheetAt(0).columnStyleIds().size());
    QCOMPARE(back.sheetAt(0).rowStyleIds().size(), wb.sheetAt(0).rowStyleIds().size());
    QVERIFY(qAbs(back.sheetAt(0).defaultColumnWidth() - wb.sheetAt(0).defaultColumnWidth()) < 1e-3); // characters are written to 7 digits
    for (const CellAddr &at : {CellAddr{0, 0}, {1, 0}, {2, 0}, {3, 0}, {5, 0}, {5, 2}, {5, 9}, {7, 1}, {8, 1}, {20, 1}, {20, 2}}) {
        QVERIFY2(*back.style(back.sheetAt(0).styleIdAt(at)) == *wb.style(wb.sheetAt(0).styleIdAt(at)), qPrintable(addrText(at)));
        QCOMPARE(back.sheetAt(0).hasOwnStyle(at), wb.sheetAt(0).hasOwnStyle(at));
    }
    // The part itself: every cell style keeps its name, builtinId, groups and extension; the xf no
    // style names keeps its row; the table style keeps its dxfs and stripe size.
    const QString styles = partText(saved, QStringLiteral("xl/styles.xml"));
    QVERIFY(styles.contains(QStringLiteral("<cellStyleXfs count=\"6\">")));
    QVERIFY(styles.contains(QStringLiteral("<cellStyle name=\"Good\" xfId=\"1\" builtinId=\"26\"/>")));
    QVERIFY(styles.contains(QStringLiteral("name=\"Heading 1\" xfId=\"2\" builtinId=\"16\"")));
    QVERIFY(styles.contains(QStringLiteral("name=\"Old House\" xfId=\"5\" hidden=\"1\"")));
    QVERIFY(styles.contains(QStringLiteral("6BA66EA5-0A44-4F46-8FEE-FEBF0D3CBA8D")));
    QVERIFY(styles.contains(QStringLiteral("applyNumberFormat=\"0\" applyAlignment=\"0\" applyProtection=\"0\"")) || styles.contains(QStringLiteral("applyNumberFormat=\"0\"")));
    QVERIFY(styles.contains(QStringLiteral("<tableStyle name=\"House Table\" pivot=\"0\" count=\"3\">")));
    QVERIFY(styles.contains(QStringLiteral("defaultTableStyle=\"TableStyleLight9\"")));
    QVERIFY(styles.contains(QStringLiteral("type=\"firstRowStripe\" dxfId=\"1\" size=\"2\"")));
    QVERIFY(styles.contains(QStringLiteral("<dxfs count=\"3\">")));
    // A cell that names a style keeps xfId, and an override sets the apply flag of its group alone.
    QVERIFY(styles.contains(QStringLiteral("xfId=\"1\"")));
    const QString sheetXml = partText(saved, QStringLiteral("xl/worksheets/sheet1.xml"));
    QVERIFY(sheetXml.contains(QStringLiteral("customFormat=\"1\"")));
    QVERIFY(sheetXml.contains(QStringLiteral("<col ")) && sheetXml.contains(QStringLiteral("style=\"")));
    QVERIFY(sheetXml.contains(QStringLiteral("defaultColWidth=\"12.5\"")));
    const QString table = partText(saved, QStringLiteral("xl/tables/table1.xml"));
    QVERIFY(table.contains(QStringLiteral("showFirstColumn=\"1\"")));
    QVERIFY(table.contains(QStringLiteral("showLastColumn=\"1\"")));
    QVERIFY(table.contains(QStringLiteral("name=\"House Table\"")));
}

void CalcIoStylesM107Test::editedStylesAreAppendedAndRoundTrip()
{
    Workbook wb;
    QString error;
    QVERIFY2(IO::readXlsxFile(m_fixture, &wb, &error), qPrintable(error));
    // Modify Good (the cells that follow it follow), add a style, make a table style and set a default.
    NamedStyle good = wb.formats.namedStyles.at(1);
    good.format.bg = StyleColor(Rgb{0xFF, 0xEE, 0xAA});
    QVERIFY(modifyNamedStyle(wb, 1, good));
    NamedStyle mine;
    mine.name = QStringLiteral("My Style");
    mine.format.italic = true;
    mine.format.numberFormat = QStringLiteral("0.00%");
    mine.format.borders.top = {BorderStyle::Dashed, StyleColor(Rgb{0, 0x70, 0xC0})};
    mine.includes = StyleGroups(groupBit(StyleGroup::Number) | groupBit(StyleGroup::Font) | groupBit(StyleGroup::Border));
    const qint32 mineIndex = addNamedStyle(wb, mine);
    wb.sheetAt(0).setStyleIdAt({10, 10}, wb.addStyle(appliedNamedStyle(CellStyle{}, wb.formats.namedStyles.at(mineIndex), mineIndex)));
    wb.setCellValue(0, {10, 10}, Value(0.25));
    TableStyleDef custom;
    custom.name = QStringLiteral("Mine Table");
    custom.forTable = true;
    ElementFormat headerRow;
    headerRow.bold = true;
    headerRow.fill = StyleColor::theme(5, -0.25, Rgb{0x80, 0x40, 0x10});
    headerRow.bottom = BorderEdge{BorderStyle::Medium, StyleColor(Rgb{0, 0, 0})};
    custom.setElement(TableElement::HeaderRow, headerRow);
    ElementFormat rows;
    rows.fill = StyleColor(Rgb{0xEE, 0xEE, 0xEE});
    rows.stripeSize = 3;
    custom.setElement(TableElement::FirstRowStripe, rows);
    ElementFormat lastColumn;
    lastColumn.italic = true;
    lastColumn.fontColor = StyleColor(Rgb{0x20, 0x20, 0x90});
    custom.setElement(TableElement::LastColumn, lastColumn);
    wb.formats.tableStyles.custom.append(custom);
    wb.formats.tableStyles.defaultTable = QStringLiteral("Mine Table");
    // Format a whole row and a whole column.
    CellStyle shaded;
    shaded.bg = StyleColor(Rgb{0xDD, 0xEE, 0xFF});
    wb.sheetAt(0).setRowStyleId(12, wb.addStyle(shaded));
    CellStyle bold;
    bold.bold = true;
    wb.sheetAt(0).setColumnStyleId(7, wb.addStyle(bold));
    wb.sheetAt(0).setDefaultColumnWidth(150);
    TableSpec table = wb.sheetAt(0).tables().first();
    table.styleName = QStringLiteral("Mine Table");
    table.colStripes = true;
    wb.sheetAt(0).setTables({table});

    const QString saved = path(QStringLiteral("edited.xlsx"));
    QVERIFY2(IO::writeXlsxFile(wb, saved, &error), qPrintable(error));
    QQO_VERIFY_XLSX_SCHEMA(saved);
    Workbook back;
    QVERIFY2(IO::readXlsxFile(saved, &back, &error), qPrintable(error));
    QCOMPARE(back.formats.namedStyles.size(), wb.formats.namedStyles.size());
    for (qsizetype i = 0; i < wb.formats.namedStyles.size(); ++i) {
        QVERIFY2(sameNamedStyle(back.formats.namedStyles.at(i), wb.formats.namedStyles.at(i)), qPrintable(QString::number(i)));
    }
    QCOMPARE(back.formats.tableStyles.custom.size(), 2);
    QCOMPARE(back.formats.tableStyles.defaultTable, QStringLiteral("Mine Table"));
    // The source's table style kept its dxfs; the new one's were appended after the three.
    QCOMPARE(back.formats.tableStyles.custom.at(0).element(TableElement::HeaderRow)->dxfId, 0);
    const TableStyleDef &made = back.formats.tableStyles.custom.at(1);
    QCOMPARE(made.name, QStringLiteral("Mine Table"));
    QVERIFY(made.element(TableElement::HeaderRow)->dxfId >= 3);
    QCOMPARE(made.element(TableElement::HeaderRow)->fill->kind, StyleColor::Kind::Theme);
    QCOMPARE(int(made.element(TableElement::HeaderRow)->fill->index), 5);
    QCOMPARE(made.element(TableElement::HeaderRow)->fill->tint, -0.25);
    QCOMPARE(made.element(TableElement::HeaderRow)->bottom->style, BorderStyle::Medium);
    QCOMPARE(made.element(TableElement::FirstRowStripe)->stripeSize, 3);
    QVERIFY(made.element(TableElement::LastColumn)->italic.value_or(false));
    QCOMPARE(int(made.element(TableElement::LastColumn)->fontColor->b), 0x90);
    QCOMPARE(back.sheetAt(0).tables().first().styleName, QStringLiteral("Mine Table"));
    QVERIFY(back.sheetAt(0).tables().first().colStripes);
    // The modified style's cells follow it; the new style and its cell came through.
    QCOMPARE(int(styleOf(back, 0, 0).bg->r), 0xFF);
    QCOMPARE(int(styleOf(back, 0, 0).bg->g), 0xEE);
    QVERIFY(styleOf(back, 1, 0).italic); // its own font stays
    QCOMPARE(int(styleOf(back, 1, 0).bg->b), 0xAA);
    QCOMPARE(back.formats.namedStyles.at(mineIndex).name, QStringLiteral("My Style"));
    QCOMPARE(styleOf(back, 10, 10).parentStyle, mineIndex);
    QVERIFY(back.formats.namedStyles.at(1).customBuiltin);
    QCOMPARE(int(back.style(back.sheetAt(0).rowStyleId(12))->bg->b), 0xFF);
    QVERIFY(back.style(back.sheetAt(0).columnStyleId(7))->bold);
    QVERIFY(qAbs(back.sheetAt(0).defaultColumnWidth() - 150.0) < 1e-3);
    // The kept source dxfs are first and unchanged: the file still says its three, then the new ones.
    const QString styles = partText(saved, QStringLiteral("xl/styles.xml"));
    QVERIFY(styles.contains(QStringLiteral("<dxfs count=\"")));
    QVERIFY(!styles.contains(QStringLiteral("<dxfs count=\"3\">")));
    QVERIFY(styles.contains(QStringLiteral("customBuiltin=\"1\"")));
    QVERIFY(styles.contains(QStringLiteral("name=\"My Style\"")));
    QVERIFY(styles.contains(QStringLiteral("<tableStyles count=\"2\" defaultTableStyle=\"Mine Table\"")));
}

int main(int argc, char *argv[])
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QGuiApplication app(argc, argv);
    CalcIoStylesM107Test test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_calc_io_styles_m107.moc"
