// SPDX-License-Identifier: GPL-3.0-or-later
// M108 (D-125): Data ▸ From Text/CSV in the engine — File Origin decoding
// and its detection (BOMs, valid UTF-8, Windows-1252, ISO 8859-2, Windows-
// 1251), the delimiter the lines agree on, splitting with a qualifier (an
// embedded delimiter, a doubled quote, a line break inside a field,
// consecutive delimiters, several delimiters, start row), the column types
// (numbers, percentages, ISO / M/D/YYYY / D/M/YYYY dates, date-times,
// booleans, identifiers with a leading zero kept as text, "=1+1" never a
// formula, the detection modes, the file's own field types), the table an
// import makes and the query behind it, Refresh (rows replaced, the table
// grown and shrunk, a renamed column kept, the refusals that change nothing)
// and Remove (the table and its data stay).

#include "functions/functions.h"
#include "sheet.h"
#include "table_design.h"
#include "table_edit.h"
#include "text_query.h"
#include "workbook.h"

#include <QtTest>

using namespace QindaOffice::Calc;

namespace {

CellAddr at(qint32 row, qint32 col)
{
    return {row, col};
}

TextFormat comma()
{
    return TextFormat();
}

QString text(const Workbook &book, qint32 row, qint32 col)
{
    return toText(book.cellValue(0, row, col));
}

double number(const Workbook &book, qint32 row, qint32 col)
{
    return toNumber(book.cellValue(0, row, col)).value_or(-99999.0);
}

} // namespace

class CalcTextQueryTest : public QObject {
    Q_OBJECT
private slots:
    void codePagesAndTheirDetection();
    void delimiterAndHeaderDetection();
    void splittingHonoursTheQualifier();
    void typesAreDetectedPerColumn();
    void aLaterRowThatDoesNotFitStaysText();
    void importMakesATableAndItsQuery();
    void importRefusesOccupiedCellsAndChangesNothing();
    void refreshReplacesTheRowsAndResizesTheTable();
    void refreshKeepsARenamedColumn();
    void refreshRefusalsChangeNothing();
    void aNarrowerOrWiderFileResizesTheColumns();
    void removeKeepsTheTableAndItsData();
};

void CalcTextQueryTest::codePagesAndTheirDetection()
{
    QCOMPARE(fileOrigins().first().codePage, 65001);
    QCOMPARE(detectCodePage(QByteArray("\xEF\xBB\xBF" "a,b\n")), 65001);
    QCOMPARE(decodeText(QByteArray("\xEF\xBB\xBF" "a,b\n"), 65001), QStringLiteral("a,b\n")); // the BOM is not text
    QCOMPARE(detectCodePage(QByteArray("\xFF\xFE" "a\0,\0b\0", 8)), 1200);
    QCOMPARE(decodeText(QByteArray("\xFF\xFE" "a\0,\0b\0", 8), 1200), QStringLiteral("a,b"));
    QCOMPARE(detectCodePage(QByteArray("\xFE\xFF\0a\0,\0b", 8)), 1201);
    QCOMPARE(decodeText(QByteArray("\xFE\xFF\0a\0,\0b", 8), 1201), QStringLiteral("a,b"));
    // Plain ASCII and valid UTF-8 are UTF-8; a lone Latin byte is not.
    QCOMPARE(detectCodePage(QByteArray("a,b\n1,2\n")), 65001);
    QCOMPARE(detectCodePage(QByteArray("caf\xC3\xA9")), 65001);
    QCOMPARE(decodeText(QByteArray("caf\xC3\xA9"), 65001), QStringLiteral("café"));
    QCOMPARE(detectCodePage(QByteArray("caf\xE9")), 1252);
    QCOMPARE(decodeText(QByteArray("caf\xE9"), 1252), QStringLiteral("café"));
    // The Windows and ISO code pages differ from Latin-1 where they should.
    QCOMPARE(decodeText(QByteArray("5 \x80"), 1252), QStringLiteral("5 €"));
    QCOMPARE(decodeText(QByteArray("\xB1"), 28592), QStringLiteral("ą"));  // ISO 8859-2: a with ogonek
    QCOMPARE(decodeText(QByteArray("\xE0"), 1251), QStringLiteral("а"));   // Windows-1251: Cyrillic a
    QCOMPARE(decodeText(QByteArray("abc"), 99999), QStringLiteral("abc"));      // an unknown page reads as Latin-1
}

void CalcTextQueryTest::delimiterAndHeaderDetection()
{
    TextFormat f = detectTextFormat(QStringLiteral("a,b,c\n1,2,3\n4,5,6\n"), 65001);
    QVERIFY(f.comma && !f.tab && !f.semicolon && !f.space && f.other.isEmpty());
    QVERIFY(f.header); // text over numbers
    f = detectTextFormat(QStringLiteral("1,2,3\n4,5,6\n"), 65001);
    QVERIFY(!f.header); // numbers in the first row
    f = detectTextFormat(QStringLiteral("a;b;c\n1,5;2,5;3\n"), 65001);
    QVERIFY(f.semicolon && !f.comma);
    f = detectTextFormat(QStringLiteral("a\tb\n1\t2\n"), 65001);
    QVERIFY(f.tab && !f.comma);
    f = detectTextFormat(QStringLiteral("a|b|c\n1|2|3\n"), 65001);
    QCOMPARE(f.other, QStringLiteral("|"));
    QVERIFY(!f.comma && !f.tab);
    f = detectTextFormat(QStringLiteral("a b c\n1 2 3\n"), 65001);
    QVERIFY(f.space && !f.comma);
    // Commas inside the qualifier do not count.
    f = detectTextFormat(QStringLiteral("name,notes\n\"Smith, J\",x\n\"Lee, M\",y\n"), 65001);
    QVERIFY(f.comma);
    QCOMPARE(splitDelimited(QStringLiteral("name,notes\n\"Smith, J\",x\n"), f).at(1).at(0), QStringLiteral("Smith, J"));
    // Nothing to go on: a comma.
    f = detectTextFormat(QStringLiteral("single\n"), 1252);
    QVERIFY(f.comma);
    QCOMPARE(f.codePage, 1252);
}

void CalcTextQueryTest::splittingHonoursTheQualifier()
{
    TextFormat f = comma();
    auto rows = splitDelimited(QStringLiteral("a,\"b,c\",\"d \"\"q\"\" e\"\n"), f);
    QCOMPARE(rows.size(), 1);
    QCOMPARE(rows.first(), (QStringList{QStringLiteral("a"), QStringLiteral("b,c"), QStringLiteral("d \"q\" e")}));
    // A line break inside a qualified field, CRLF between rows.
    rows = splitDelimited(QStringLiteral("\"x\ny\",z\r\n1,2\r\n"), f);
    QCOMPARE(rows.size(), 2);
    QCOMPARE(rows.at(0), (QStringList{QStringLiteral("x\ny"), QStringLiteral("z")}));
    QCOMPARE(rows.at(1), (QStringList{QStringLiteral("1"), QStringLiteral("2")}));
    // Consecutive delimiters as one, or as an empty field.
    QCOMPARE(splitDelimited(QStringLiteral("a,,b"), f).first(), (QStringList{QStringLiteral("a"), QString(), QStringLiteral("b")}));
    f.consecutive = true;
    QCOMPARE(splitDelimited(QStringLiteral("a,,b"), f).first(), (QStringList{QStringLiteral("a"), QStringLiteral("b")}));
    // Several delimiters at once.
    f = comma();
    f.semicolon = true;
    f.tab = true;
    QCOMPARE(splitDelimited(QStringLiteral("a,b;c\td"), f).first().size(), 4);
    // No qualifier: the quotes are text. A single quote as the qualifier.
    f = comma();
    f.qualifier.clear();
    QCOMPARE(splitDelimited(QStringLiteral("\"a,b\""), f).first(), (QStringList{QStringLiteral("\"a"), QStringLiteral("b\"")}));
    f.qualifier = QStringLiteral("'");
    QCOMPARE(splitDelimited(QStringLiteral("'a,b',c"), f).first(), (QStringList{QStringLiteral("a,b"), QStringLiteral("c")}));
    // Start import at row, ragged rows padded, trailing blank rows dropped, a row limit.
    f = comma();
    f.firstRow = 3;
    rows = splitDelimited(QStringLiteral("skip\nskip too\na,b,c\n1\n\n\n"), f);
    QCOMPARE(rows.size(), 2);
    QCOMPARE(rows.at(1), (QStringList{QStringLiteral("1"), QString(), QString()}));
    f = comma();
    QCOMPARE(splitDelimited(QStringLiteral("1\n2\n3\n4\n"), f, 2).size(), 2);
    // No final newline still ends the last row.
    QCOMPARE(splitDelimited(QStringLiteral("a,b\nc,d"), f).size(), 2);
}

void CalcTextQueryTest::typesAreDetectedPerColumn()
{
    const QString file = QStringLiteral(
        "id,when,amount,pct,flag,zip,text,stamp\n"
        "1,2026-03-01,1.5,10%,TRUE,01234,=1+1,2026-03-01 08:30\n"
        "2,2026-12-25,-2,25.5%,false,98765,hello,2026-03-02T17:45:30\n"
        "3,,,,,00501,,\n");
    const TextFormat f = comma();
    const TextTable t = typeTable(splitDelimited(file, f), f);
    QCOMPARE(t.columns.size(), 8);
    QCOMPARE(t.columns.at(0).kind, ColumnKind::Number);
    QCOMPARE(t.columns.at(1).kind, ColumnKind::Date);
    QCOMPARE(t.columns.at(1).formatCode, QStringLiteral("yyyy-mm-dd"));
    QCOMPARE(t.columns.at(2).kind, ColumnKind::Number);
    QCOMPARE(t.columns.at(3).kind, ColumnKind::Percent);
    QCOMPARE(t.columns.at(3).formatCode, QStringLiteral("0%"));
    QCOMPARE(t.columns.at(4).kind, ColumnKind::Boolean);
    QCOMPARE(t.columns.at(5).kind, ColumnKind::Text); // a leading zero: an identifier
    QCOMPARE(t.columns.at(6).kind, ColumnKind::Text);
    QCOMPARE(t.columns.at(7).kind, ColumnKind::DateTime);
    QCOMPARE(t.rows.size(), 3);
    QCOMPARE(t.rows.at(0).at(0), Value(1.0));
    QCOMPARE(t.rows.at(0).at(1), Value(serialFromDate(QDate(2026, 3, 1))));
    QCOMPARE(t.rows.at(1).at(1), Value(serialFromDate(QDate(2026, 12, 25))));
    QCOMPARE(t.rows.at(0).at(2), Value(1.5));
    QCOMPARE(t.rows.at(1).at(2), Value(-2.0));
    QVERIFY(qFuzzyCompare(toNumber(t.rows.at(0).at(3)).value(), 0.10));
    QVERIFY(qFuzzyCompare(toNumber(t.rows.at(1).at(3)).value(), 0.255));
    QCOMPARE(t.rows.at(0).at(4), Value(true));
    QCOMPARE(t.rows.at(1).at(4), Value(false));
    QCOMPARE(t.rows.at(0).at(5), Value(QStringLiteral("01234")));
    QCOMPARE(t.rows.at(0).at(6), Value(QStringLiteral("=1+1"))); // a CSV cell is never a formula
    QVERIFY(isBlank(t.rows.at(2).at(1)));
    QVERIFY(isBlank(t.rows.at(2).at(2)));
    QVERIFY(qFuzzyCompare(toNumber(t.rows.at(0).at(7)).value(), serialFromDate(QDate(2026, 3, 1)) + (8.5 / 24.0)));
    QVERIFY(qAbs(toNumber(t.rows.at(1).at(7)).value() - (serialFromDate(QDate(2026, 3, 2)) + (17.0 * 3600 + 45 * 60 + 30) / 86400.0)) < 1e-9);

    // M/D/YYYY, and D/M/YYYY once a first part is over 12.
    TextTable us = typeTable(splitDelimited(QStringLiteral("d\n3/15/2026\n1/2/2026\n"), f), f);
    QCOMPARE(us.columns.first().kind, ColumnKind::Date);
    QCOMPARE(us.columns.first().formatCode, QStringLiteral("m/d/yyyy"));
    QCOMPARE(us.rows.at(1).first(), Value(serialFromDate(QDate(2026, 1, 2))));
    TextTable eu = typeTable(splitDelimited(QStringLiteral("d\n15/3/2026\n2/3/2026\n"), f), f);
    QCOMPARE(eu.columns.first().formatCode, QStringLiteral("dd/mm/yyyy"));
    QCOMPARE(eu.rows.at(1).first(), Value(serialFromDate(QDate(2026, 3, 2))));
    // A column of numbers and words is text; a header that repeats is numbered.
    TextTable mixed = typeTable(splitDelimited(QStringLiteral("a,a,A\n1,x,1\n2,2,2\n"), f), f);
    QCOMPARE(mixed.columns.at(1).kind, ColumnKind::Text);
    QCOMPARE(mixed.rows.at(1).at(1), Value(QStringLiteral("2")));
    QCOMPARE(mixed.columns.at(0).name, QStringLiteral("a"));
    QCOMPARE(mixed.columns.at(1).name, QStringLiteral("a2"));
    QCOMPARE(mixed.columns.at(2).name, QStringLiteral("A3"));
    // Without a header the columns are named; with detection off everything is text.
    TextFormat bare = comma();
    bare.header = false;
    TextTable named = typeTable(splitDelimited(QStringLiteral("1,2\n3,4\n"), bare), bare);
    QCOMPARE(named.columns.at(0).name, QStringLiteral("Column1"));
    QCOMPARE(named.rows.size(), 2);
    TextFormat off = comma();
    off.detection = 0;
    TextTable plain = typeTable(splitDelimited(QStringLiteral("n\n1\n2\n"), off), off);
    QCOMPARE(plain.columns.first().kind, ColumnKind::Text);
    QCOMPARE(plain.rows.first().first(), Value(QStringLiteral("1")));
    // The file's own field types: text keeps the digits, skip leaves a column out.
    TextTable typed = typeTable(splitDelimited(QStringLiteral("a,b,c\n1,2,3\n"), f), f, {QStringLiteral("text"), QStringLiteral("skip")});
    QCOMPARE(typed.columns.at(0).kind, ColumnKind::Text);
    QVERIFY(typed.columns.at(1).skip);
    QCOMPARE(typed.columns.at(2).kind, ColumnKind::Number);
}

void CalcTextQueryTest::aLaterRowThatDoesNotFitStaysText()
{
    // Detection on the first 200 rows calls the column numbers; row 230 is a word and stays one.
    QString file = QStringLiteral("n\n");
    for (int i = 1; i <= 250; ++i) {
        file += i == 230 ? QStringLiteral("abc\n") : QStringLiteral("%1\n").arg(i);
    }
    TextFormat f = comma();
    TextTable table = typeTable(splitDelimited(file, f), f);
    QCOMPARE(table.columns.first().kind, ColumnKind::Number);
    QCOMPARE(table.rows.at(229).first(), Value(QStringLiteral("abc")));
    QCOMPARE(table.rows.at(228).first(), Value(229.0));
    // …while detection over the entire dataset sees it.
    f.detection = 2;
    table = typeTable(splitDelimited(file, f), f);
    QCOMPARE(table.columns.first().kind, ColumnKind::Text);
}

void CalcTextQueryTest::importMakesATableAndItsQuery()
{
    Workbook book;
    book.addSheet(QStringLiteral("S"));
    TextQuery query;
    query.name = QStringLiteral("my data");
    query.sourceFile = QStringLiteral("/tmp/my data.csv");
    const TextImportResult r = importTextQuery(book, 0, at(1, 2), QStringLiteral("name,qty,when\nAnn,3,2026-01-02\nBo,4,2026-01-03\n"), query);
    QVERIFY2(r.error.isEmpty(), qPrintable(r.error));
    QCOMPARE(r.range, (CellRange{at(1, 2), at(3, 4)}));
    QCOMPARE(r.tableName, QStringLiteral("my_data"));
    QCOMPARE(r.rowCount, 2);
    QCOMPARE(r.queryId, 1);
    QCOMPARE(book.sheetAt(0).tables().size(), 1);
    const TableSpec &table = book.sheetAt(0).tables().first();
    QCOMPARE(table.name, QStringLiteral("my_data"));
    QCOMPARE(table.range, r.range);
    QCOMPARE(table.queryId, 1);
    QCOMPARE(table.columnNames, (QStringList{QStringLiteral("name"), QStringLiteral("qty"), QStringLiteral("when")}));
    QCOMPARE(book.textQueries.size(), 1);
    QCOMPARE(book.textQueries.first().fieldCount, 3);
    QCOMPARE(book.textQueries.first().name, QStringLiteral("my data"));
    QCOMPARE(text(book, 1, 2), QStringLiteral("name"));
    QCOMPARE(text(book, 2, 2), QStringLiteral("Ann"));
    QCOMPARE(number(book, 2, 3), 3.0);
    QCOMPARE(number(book, 3, 4), serialFromDate(QDate(2026, 1, 3)));
    const CellStyle *style = book.style(book.sheetAt(0).styleIdAt(at(2, 4)));
    QVERIFY(style != nullptr);
    QCOMPARE(style->numberFormat, QStringLiteral("yyyy-mm-dd"));
    QVERIFY(findTextQuery(book, 1) != nullptr);
    const auto where = tableOfQuery(book, 1);
    QVERIFY(where.has_value());
    QCOMPARE(where->first, qint32(0));
    QCOMPARE(where->second, qsizetype(0));
    // A second import with the same name gets its own table name and the next id.
    const TextImportResult second = importTextQuery(book, 0, at(10, 2), QStringLiteral("a\n1\n"), query);
    QVERIFY2(second.error.isEmpty(), qPrintable(second.error));
    QCOMPARE(second.queryId, 2);
    QVERIFY(second.tableName != r.tableName);
    QVERIFY(tableNameProblem(book, second.tableName, second.tableName).isEmpty());
    // A header only: the table has one empty data row, as Insert Table makes.
    const TextImportResult headerOnly = importTextQuery(book, 0, at(20, 2), QStringLiteral("x,y\n"), query);
    QVERIFY2(headerOnly.error.isEmpty(), qPrintable(headerOnly.error));
    QCOMPARE(headerOnly.range, (CellRange{at(20, 2), at(21, 3)}));
    QCOMPARE(headerOnly.rowCount, 0);
}

void CalcTextQueryTest::importRefusesOccupiedCellsAndChangesNothing()
{
    Workbook book;
    book.addSheet(QStringLiteral("S"));
    book.setCellInput(0, at(2, 1), QStringLiteral("mine"));
    TextQuery query;
    query.name = QStringLiteral("q");
    const TextImportResult r = importTextQuery(book, 0, at(1, 0), QStringLiteral("a,b\n1,2\n3,4\n"), query);
    QVERIFY(r.error.contains(QStringLiteral("already hold data")));
    QCOMPARE(text(book, 2, 1), QStringLiteral("mine"));
    QVERIFY(book.sheetAt(0).tables().isEmpty());
    QVERIFY(book.textQueries.isEmpty());
    QVERIFY(book.sheetAt(0).cellAt(at(1, 0)) == nullptr || isBlank(book.cellValue(0, 1, 0)));
    // Off the sheet, empty files and every column left out.
    QVERIFY(!importTextQuery(book, 0, at(1048575, 0), QStringLiteral("a\n1\n"), query).error.isEmpty());
    QVERIFY(importTextQuery(book, 0, at(5, 0), QString(), query).error.contains(QStringLiteral("no data")));
    TextQuery skipAll = query;
    skipAll.fieldTypes = {QStringLiteral("skip")};
    QVERIFY(!importTextQuery(book, 0, at(5, 0), QStringLiteral("a\n1\n"), skipAll).error.isEmpty());
}

void CalcTextQueryTest::refreshReplacesTheRowsAndResizesTheTable()
{
    Workbook book;
    book.addSheet(QStringLiteral("S"));
    TextQuery query;
    query.name = QStringLiteral("data");
    QVERIFY(importTextQuery(book, 0, at(1, 2), QStringLiteral("name,qty,when\nAnn,3,2026-01-02\nBo,4,2026-01-03\n"), query).error.isEmpty());
    // The file grew by a row.
    TextImportResult r = refreshTextQuery(book, 1, QStringLiteral("name,qty,when\nAnn,3,2026-01-02\nBo,40,2026-01-03\nCy,5,2026-01-04\n"));
    QVERIFY2(r.error.isEmpty(), qPrintable(r.error));
    QCOMPARE(r.range, (CellRange{at(1, 2), at(4, 4)}));
    QCOMPARE(r.rowCount, 3);
    QCOMPARE(book.sheetAt(0).tables().first().range, r.range);
    QCOMPARE(number(book, 3, 3), 40.0);
    QCOMPARE(text(book, 4, 2), QStringLiteral("Cy"));
    QCOMPARE(book.sheetAt(0).tables().first().queryId, 1);
    QCOMPARE(book.textQueries.size(), 1);
    // …and shrank to one row: the cells below are emptied.
    r = refreshTextQuery(book, 1, QStringLiteral("name,qty,when\nZed,9,2026-02-01\n"));
    QVERIFY2(r.error.isEmpty(), qPrintable(r.error));
    QCOMPARE(r.range, (CellRange{at(1, 2), at(2, 4)}));
    QCOMPARE(text(book, 2, 2), QStringLiteral("Zed"));
    QVERIFY(isBlank(book.cellValue(0, 3, 2)));
    QVERIFY(isBlank(book.cellValue(0, 4, 4)));
    // The percent / date formats come back with the data.
    const CellStyle *style = book.style(book.sheetAt(0).styleIdAt(at(2, 4)));
    QVERIFY(style != nullptr);
    QCOMPARE(style->numberFormat, QStringLiteral("yyyy-mm-dd"));
}

void CalcTextQueryTest::refreshKeepsARenamedColumn()
{
    Workbook book;
    book.addSheet(QStringLiteral("S"));
    TextQuery query;
    query.name = QStringLiteral("data");
    QVERIFY(importTextQuery(book, 0, at(0, 0), QStringLiteral("name,qty\nAnn,3\nBo,4\n"), query).error.isEmpty());
    QVERIFY(setTableAwareInput(book, 0, at(0, 0), QStringLiteral("Person")));
    QCOMPARE(book.sheetAt(0).tables().first().columnNames.first(), QStringLiteral("Person"));
    const TextImportResult r = refreshTextQuery(book, 1, QStringLiteral("name,qty\nAnn,30\nBo,40\n"));
    QVERIFY2(r.error.isEmpty(), qPrintable(r.error));
    QCOMPARE(text(book, 0, 0), QStringLiteral("Person")); // the owner's name stays
    QCOMPARE(number(book, 1, 1), 30.0);
    QCOMPARE(book.sheetAt(0).tables().first().columnNames.first(), QStringLiteral("Person"));
}

void CalcTextQueryTest::refreshRefusalsChangeNothing()
{
    Workbook book;
    book.addSheet(QStringLiteral("S"));
    TextQuery query;
    query.name = QStringLiteral("data");
    QVERIFY(importTextQuery(book, 0, at(0, 0), QStringLiteral("a,b\n1,2\n3,4\n"), query).error.isEmpty());
    book.setCellInput(0, at(3, 0), QStringLiteral("below")); // under the table: a third row would cover it
    const CellRange before = book.sheetAt(0).tables().first().range;
    TextImportResult r = refreshTextQuery(book, 1, QStringLiteral("a,b\n1,2\n3,4\n5,6\n"));
    QVERIFY(r.error.contains(QStringLiteral("more rows than fit")));
    QCOMPARE(book.sheetAt(0).tables().first().range, before);
    QCOMPARE(number(book, 2, 1), 4.0);
    QCOMPARE(text(book, 3, 0), QStringLiteral("below"));
    // A connection with no table, an unknown one, an empty file.
    QVERIFY(!refreshTextQuery(book, 99, QStringLiteral("a\n1\n")).error.isEmpty());
    QVERIFY(refreshTextQuery(book, 1, QString()).error.contains(QStringLiteral("no data")));
    QCOMPARE(number(book, 1, 0), 1.0);
    // The table has a column of its own to the right: a different column count is refused.
    Workbook other;
    other.addSheet(QStringLiteral("S"));
    QVERIFY(importTextQuery(other, 0, at(0, 0), QStringLiteral("a,b\n1,2\n"), query).error.isEmpty());
    QString error;
    QVERIFY(resizeTable(other, 0, 0, CellRange{at(0, 0), at(1, 2)}, &error));
    other.setCellInput(0, at(0, 2), QStringLiteral("mine"));
    other.setCellInput(0, at(1, 2), QStringLiteral("x"));
    r = refreshTextQuery(other, 1, QStringLiteral("a\n1\n"));
    QVERIFY(r.error.contains(QStringLiteral("more of its own")));
    QCOMPARE(text(other, 1, 2), QStringLiteral("x"));
    // The same column count refreshes and leaves the owner's column alone.
    r = refreshTextQuery(other, 1, QStringLiteral("a,b\n7,8\n"));
    QVERIFY2(r.error.isEmpty(), qPrintable(r.error));
    QCOMPARE(number(other, 1, 0), 7.0);
    QCOMPARE(text(other, 1, 2), QStringLiteral("x"));
}

void CalcTextQueryTest::aNarrowerOrWiderFileResizesTheColumns()
{
    Workbook book;
    book.addSheet(QStringLiteral("S"));
    TextQuery query;
    query.name = QStringLiteral("data");
    QVERIFY(importTextQuery(book, 0, at(0, 0), QStringLiteral("a,b,c\n1,2,3\n"), query).error.isEmpty());
    TextImportResult r = refreshTextQuery(book, 1, QStringLiteral("a,b\n1,2\n"));
    QVERIFY2(r.error.isEmpty(), qPrintable(r.error));
    QCOMPARE(r.range, (CellRange{at(0, 0), at(1, 1)}));
    QVERIFY(isBlank(book.cellValue(0, 0, 2)));
    QVERIFY(isBlank(book.cellValue(0, 1, 2)));
    QCOMPARE(book.textQueries.first().fieldCount, 2);
    r = refreshTextQuery(book, 1, QStringLiteral("a,b,c,d\n1,2,3,4\n"));
    QVERIFY2(r.error.isEmpty(), qPrintable(r.error));
    QCOMPARE(r.range, (CellRange{at(0, 0), at(1, 3)}));
    QCOMPARE(number(book, 1, 3), 4.0);
    QCOMPARE(text(book, 0, 3), QStringLiteral("d"));
    QCOMPARE(book.textQueries.first().fieldCount, 4);
}

void CalcTextQueryTest::removeKeepsTheTableAndItsData()
{
    Workbook book;
    book.addSheet(QStringLiteral("S"));
    TextQuery query;
    query.name = QStringLiteral("data");
    QVERIFY(importTextQuery(book, 0, at(0, 0), QStringLiteral("a\n1\n"), query).error.isEmpty());
    QVERIFY(removeTextQuery(book, 1));
    QVERIFY(book.textQueries.isEmpty());
    QCOMPARE(book.sheetAt(0).tables().size(), 1);
    QCOMPARE(book.sheetAt(0).tables().first().queryId, 0);
    QCOMPARE(number(book, 1, 0), 1.0);
    QVERIFY(!removeTextQuery(book, 1));
    QVERIFY(!refreshTextQuery(book, 1, QStringLiteral("a\n2\n")).error.isEmpty());
}

QTEST_MAIN(CalcTextQueryTest)
#include "tst_calc_text_query.moc"
