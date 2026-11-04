// SPDX-License-Identifier: GPL-3.0-or-later
// M108 (D-125): the legacy text query as Excel stores it — a connection with
// a textPr in xl/connections.xml and a queryTable part hanging from the
// table. A query made here is written schema-valid and reads back equal; a
// package built by hand the way Excel writes one (a text connection beside a
// Power Query one) reads into the model, saves with the text connection
// rewritten and the other byte for byte, and a query removed here is gone
// from the file; LibreOffice re-opens the table with its data.

#include "xlsx_bridge.h"

#include "calc_io_schema.h"
#include "excel_package.h"
#include "support/soffice_env.h"

#include "sheet.h"
#include "text_query.h"
#include "workbook.h"

#include <QFile>
#include <QProcess>
#include <QTemporaryDir>

#include <KArchiveFile>
#include <KZip>

#include <QtTest>

using namespace QindaOffice::Calc;
using namespace QindaOffice::Test;

namespace {

QString readPart(const QString &path, const QString &part)
{
    KZip zip(path);
    if (!zip.open(QIODevice::ReadOnly)) {
        return {};
    }
    const KArchiveFile *file = zip.directory()->file(part);
    return file != nullptr ? QString::fromUtf8(file->data()) : QString();
}

bool hasPart(const QString &path, const QString &part)
{
    KZip zip(path);
    return zip.open(QIODevice::ReadOnly) && zip.directory()->file(part) != nullptr;
}

const QString kMain = QStringLiteral("http://schemas.openxmlformats.org/spreadsheetml/2006/main");

// The Power Query connection of a real workbook: kept verbatim.
const QByteArray kMashupConnection = QByteArrayLiteral(
    "<connection id=\"5\" keepAlive=\"1\" name=\"Query - Orders\" description=\"Connection to the 'Orders' query in the workbook.\" "
    "type=\"5\" refreshedVersion=\"6\" background=\"1\" saveData=\"1\"><dbPr connection=\"Provider=Microsoft.Mashup.OleDb.1;"
    "Data Source=$Workbook$;Location=Orders;Extended Properties=&quot;&quot;\" command=\"SELECT * FROM [Orders]\"/></connection>");

// A table over A1:C3 with a query table naming connection 3; the connections part holds a text connection (3) and the Power Query one (5).
ExcelWorkbook excelTextQueryWorkbook(bool withMashup)
{
    ExcelWorkbook book;
    QByteArray rows = QByteArrayLiteral(
        "<row r=\"1\"><c r=\"A1\" t=\"inlineStr\"><is><t>name</t></is></c><c r=\"B1\" t=\"inlineStr\"><is><t>qty</t></is></c>"
        "<c r=\"C1\" t=\"inlineStr\"><is><t>note</t></is></c></row>"
        "<row r=\"2\"><c r=\"A2\" t=\"inlineStr\"><is><t>Ann</t></is></c><c r=\"B2\"><v>3</v></c><c r=\"C2\" t=\"inlineStr\"><is><t>x</t></is></c></row>"
        "<row r=\"3\"><c r=\"A3\" t=\"inlineStr\"><is><t>Bo</t></is></c><c r=\"B3\"><v>4</v></c><c r=\"C3\" t=\"inlineStr\"><is><t>y</t></is></c></row>");
    ExcelSheet sheet(QStringLiteral("Data"), rows, QByteArrayLiteral("<tableParts count=\"1\"><tablePart r:id=\"rIdTable1\"/></tableParts>"));
    sheet.rels.append({QStringLiteral("rIdTable1"), officeRel("table"), QStringLiteral("xl/tables/table1.xml")});
    book.sheets.append(sheet);

    ExcelPart table;
    table.name = QStringLiteral("xl/tables/table1.xml");
    table.contentType = smlType("table+xml");
    table.data = QByteArrayLiteral(
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
        "<table xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" id=\"1\" name=\"orders_csv\" displayName=\"orders_csv\" "
        "ref=\"A1:C3\" tableType=\"queryTable\" connectionId=\"3\" totalsRowShown=\"0\"><autoFilter ref=\"A1:C3\"/>"
        "<tableColumns count=\"3\"><tableColumn id=\"1\" uniqueName=\"name\" name=\"name\" queryTableFieldId=\"1\"/>"
        "<tableColumn id=\"2\" uniqueName=\"qty\" name=\"qty\" queryTableFieldId=\"2\"/>"
        "<tableColumn id=\"3\" uniqueName=\"note\" name=\"note\" queryTableFieldId=\"3\"/></tableColumns>"
        "<tableStyleInfo name=\"TableStyleMedium2\" showFirstColumn=\"0\" showLastColumn=\"0\" showRowStripes=\"1\" showColumnStripes=\"0\"/></table>");
    table.rels.append({QStringLiteral("rId1"), officeRel("queryTable"), QStringLiteral("xl/queryTables/queryTable1.xml")});
    book.parts.append(table);

    ExcelPart queryTable;
    queryTable.name = QStringLiteral("xl/queryTables/queryTable1.xml");
    queryTable.contentType = smlType("queryTable+xml");
    queryTable.data = QByteArrayLiteral(
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
        "<queryTable xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" name=\"orders\" connectionId=\"3\" autoFormatId=\"16\" "
        "applyNumberFormats=\"0\" applyBorderFormats=\"0\" applyFontFormats=\"0\" applyPatternFormats=\"0\" applyAlignmentFormats=\"0\" "
        "applyWidthHeightFormats=\"0\"><queryTableRefresh nextId=\"4\"><queryTableFields count=\"3\">"
        "<queryTableField id=\"1\" name=\"name\" tableColumnId=\"1\"/><queryTableField id=\"2\" name=\"qty\" tableColumnId=\"2\"/>"
        "<queryTableField id=\"3\" name=\"note\" tableColumnId=\"3\"/></queryTableFields></queryTableRefresh></queryTable>");
    book.parts.append(queryTable);

    QByteArray connections = QByteArrayLiteral(
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
        "<connections xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\">"
        "<connection id=\"3\" name=\"orders\" description=\"CSV of orders\" type=\"6\" refreshedVersion=\"6\" background=\"1\" saveData=\"1\" "
        "refreshOnLoad=\"1\" interval=\"10\"><textPr prompt=\"0\" codePage=\"1252\" sourceFile=\"orders.csv\" firstRow=\"2\" tab=\"0\" "
        "comma=\"0\" semicolon=\"1\" consecutive=\"1\" qualifier=\"singleQuote\" delimiter=\"|\"><textFields count=\"3\"><textField/>"
        "<textField type=\"text\"/><textField type=\"skip\"/></textFields></textPr></connection>");
    if (withMashup) {
        connections += kMashupConnection;
    }
    connections += QByteArrayLiteral("</connections>");
    ExcelPart connectionsPart;
    connectionsPart.name = QStringLiteral("xl/connections.xml");
    connectionsPart.contentType = smlType("connections+xml");
    connectionsPart.data = connections;
    book.parts.append(connectionsPart);
    book.workbookRels.append({QStringLiteral("rIdConn"), officeRel("connections"), QStringLiteral("xl/connections.xml")});
    return book;
}

QString writeBook(const QTemporaryDir &dir, const QString &name, const ExcelWorkbook &book)
{
    const QString path = dir.filePath(name);
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        return {};
    }
    file.write(book.build());
    return path;
}

} // namespace

class CalcIoQueriesTest : public QObject {
    Q_OBJECT
private slots:
    void aQueryMadeHereIsWrittenSchemaValidAndReadsBack();
    void anExcelWrittenTextQueryIsReadIntoTheModel();
    void saveRewritesTheTextConnectionAndKeepsTheOtherByteForByte();
    void aRemovedQueryLeavesTheFile();
    void aTextQueryAloneRemovedTakesTheConnectionsPartWithIt();
    void libreOfficeOpensTheTableWithItsData();
};

void CalcIoQueriesTest::aQueryMadeHereIsWrittenSchemaValidAndReadsBack()
{
    Workbook wb;
    wb.addSheet(QStringLiteral("Imported"));
    TextQuery query;
    query.name = QStringLiteral("sales");
    query.description = QStringLiteral("Quarterly sales");
    query.sourceFile = QStringLiteral("/data/sales & more.csv");
    query.format.comma = false;
    query.format.semicolon = true;
    query.format.other = QStringLiteral("|");
    query.format.codePage = 1252;
    query.format.consecutive = true;
    query.format.qualifier = QStringLiteral("'");
    query.refreshOnOpen = true;
    query.refreshMinutes = 15;
    const TextImportResult made = importTextQuery(wb, 0, {0, 0}, QStringLiteral("region;units;when\nEast;5;2026-02-03\nWest;7;2026-02-04\n"), query);
    QVERIFY2(made.error.isEmpty(), qPrintable(made.error));

    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("made.xlsx"));
    QString error;
    QVERIFY2(IO::writeXlsxFile(wb, path, &error), qPrintable(error));
    QQO_VERIFY_XLSX_SCHEMA(path);

    const QString connections = readPart(path, QStringLiteral("xl/connections.xml"));
    QVERIFY2(connections.contains(QStringLiteral("<connection id=\"1\" name=\"sales\"")), qPrintable(connections));
    QVERIFY(connections.contains(QStringLiteral("description=\"Quarterly sales\"")));
    QVERIFY(connections.contains(QStringLiteral("type=\"6\"")));
    QVERIFY(connections.contains(QStringLiteral("refreshOnLoad=\"1\"")));
    QVERIFY(connections.contains(QStringLiteral("interval=\"15\"")));
    QVERIFY(connections.contains(QStringLiteral("codePage=\"1252\"")));
    QVERIFY(connections.contains(QStringLiteral("sourceFile=\"/data/sales &amp; more.csv\"")));
    QVERIFY(connections.contains(QStringLiteral("semicolon=\"1\"")));
    QVERIFY(connections.contains(QStringLiteral("comma=\"0\"")));
    QVERIFY(connections.contains(QStringLiteral("consecutive=\"1\"")));
    QVERIFY(connections.contains(QStringLiteral("qualifier=\"singleQuote\"")));
    QVERIFY(connections.contains(QStringLiteral("delimiter=\"|\"")));
    QVERIFY(connections.contains(QStringLiteral("<textFields count=\"3\">")));

    const QString table = readPart(path, QStringLiteral("xl/tables/table1.xml"));
    QVERIFY2(table.contains(QStringLiteral("tableType=\"queryTable\"")), qPrintable(table));
    QVERIFY(table.contains(QStringLiteral("connectionId=\"1\"")));
    QVERIFY(table.contains(QStringLiteral("queryTableFieldId=\"3\"")));
    const QString queryTable = readPart(path, QStringLiteral("xl/queryTables/queryTable1.xml"));
    QVERIFY2(queryTable.contains(QStringLiteral("connectionId=\"1\"")), qPrintable(queryTable));
    QVERIFY(queryTable.contains(QStringLiteral("<queryTableField id=\"2\" name=\"units\" tableColumnId=\"2\"/>")));
    QVERIFY(readPart(path, QStringLiteral("xl/tables/_rels/table1.xml.rels")).contains(QStringLiteral("../queryTables/queryTable1.xml")));
    QVERIFY(readPart(path, QStringLiteral("xl/_rels/workbook.xml.rels")).contains(QStringLiteral("connections.xml")));
    const QString types = readPart(path, QStringLiteral("[Content_Types].xml"));
    QVERIFY(types.contains(QStringLiteral("spreadsheetml.connections+xml")));
    QVERIFY(types.contains(QStringLiteral("spreadsheetml.queryTable+xml")));

    Workbook back;
    QVERIFY2(IO::readXlsxFile(path, &back, &error), qPrintable(error));
    QCOMPARE(back.textQueries.size(), 1);
    const TextQuery &read = back.textQueries.first();
    QCOMPARE(read.name, query.name);
    QCOMPARE(read.description, query.description);
    QCOMPARE(read.sourceFile, query.sourceFile);
    QCOMPARE(read.format.codePage, 1252);
    QVERIFY(read.format.semicolon && !read.format.comma && !read.format.tab && !read.format.space);
    QCOMPARE(read.format.other, QStringLiteral("|"));
    QVERIFY(read.format.consecutive);
    QCOMPARE(read.format.qualifier, QStringLiteral("'"));
    QCOMPARE(read.format.firstRow, 1);
    QVERIFY(read.format.header);
    QVERIFY(read.refreshOnOpen);
    QCOMPARE(read.refreshMinutes, 15);
    QCOMPARE(read.fieldCount, 3);
    QCOMPARE(back.sheetAt(0).tables().size(), 1);
    QCOMPARE(back.sheetAt(0).tables().first().queryId, read.id);
    QCOMPARE(back.source.textConnections, QList<qint32>{read.id});
    QCOMPARE(toText(back.cellValue(0, 1, 0)), QStringLiteral("East"));

    // Saved again with nothing changed: the same parts (no second connection, no second query table).
    const QString again = dir.filePath(QStringLiteral("again.xlsx"));
    QVERIFY2(IO::writeXlsxFile(back, again, &error), qPrintable(error));
    QQO_VERIFY_XLSX_SCHEMA(again);
    QCOMPARE(readPart(again, QStringLiteral("xl/connections.xml")).count(QStringLiteral("<connection ")), 1);
    QVERIFY(!hasPart(again, QStringLiteral("xl/queryTables/queryTable2.xml")));
    Workbook third;
    QVERIFY2(IO::readXlsxFile(again, &third, &error), qPrintable(error));
    QCOMPARE(third.textQueries.size(), 1);
    QCOMPARE(third.textQueries.first(), back.textQueries.first());
}

void CalcIoQueriesTest::anExcelWrittenTextQueryIsReadIntoTheModel()
{
    QTemporaryDir dir;
    const QString path = writeBook(dir, QStringLiteral("excel.xlsx"), excelTextQueryWorkbook(true));
    QVERIFY(!path.isEmpty());
    Workbook wb;
    QString error;
    QVERIFY2(IO::readXlsxFile(path, &wb, &error), qPrintable(error));
    QCOMPARE(wb.textQueries.size(), 1); // the Power Query connection is not a text query
    const TextQuery &q = wb.textQueries.first();
    QCOMPARE(q.id, 3);
    QCOMPARE(q.name, QStringLiteral("orders"));
    QCOMPARE(q.description, QStringLiteral("CSV of orders"));
    QCOMPARE(q.sourceFile, QStringLiteral("orders.csv"));
    QCOMPARE(q.format.codePage, 1252);
    QCOMPARE(q.format.firstRow, 2);
    QVERIFY(q.format.semicolon && !q.format.tab && !q.format.comma);
    QCOMPARE(q.format.other, QStringLiteral("|"));
    QVERIFY(q.format.consecutive);
    QCOMPARE(q.format.qualifier, QStringLiteral("'"));
    QVERIFY(q.refreshOnOpen);
    QCOMPARE(q.refreshMinutes, 10);
    QCOMPARE(q.fieldTypes, (QStringList{QStringLiteral("general"), QStringLiteral("text"), QStringLiteral("skip")}));
    QCOMPARE(q.fieldCount, 3);
    QCOMPARE(wb.sheetAt(0).tables().first().queryId, 3);
    QCOMPARE(wb.source.textConnections, QList<qint32>{3});
}

void CalcIoQueriesTest::saveRewritesTheTextConnectionAndKeepsTheOtherByteForByte()
{
    QTemporaryDir dir;
    const QString path = writeBook(dir, QStringLiteral("excel.xlsx"), excelTextQueryWorkbook(true));
    Workbook wb;
    QString error;
    QVERIFY2(IO::readXlsxFile(path, &wb, &error), qPrintable(error));
    wb.textQueries[0].refreshMinutes = 30; // a change made here
    wb.textQueries[0].name = QStringLiteral("orders (renamed)");
    const QString out = dir.filePath(QStringLiteral("saved.xlsx"));
    QVERIFY2(IO::writeXlsxFile(wb, out, &error), qPrintable(error));
    QQO_VERIFY_XLSX_SCHEMA(out);
    const QString connections = readPart(out, QStringLiteral("xl/connections.xml"));
    // The Power Query connection is exactly what the file had.
    QVERIFY2(connections.contains(QString::fromUtf8(kMashupConnection)), qPrintable(connections));
    // The text connection is the model's, numbered after the one that stayed.
    QCOMPARE(connections.count(QStringLiteral("<connection ")), 2);
    QVERIFY(connections.contains(QStringLiteral("<connection id=\"6\" name=\"orders (renamed)\"")));
    QVERIFY(connections.contains(QStringLiteral("interval=\"30\"")));
    QVERIFY(!connections.contains(QStringLiteral("<connection id=\"3\"")));
    // The table names the new number, and exactly one query table hangs from it.
    const QString table = readPart(out, QStringLiteral("xl/tables/table1.xml"));
    QVERIFY2(table.contains(QStringLiteral("connectionId=\"6\"")), qPrintable(table));
    QVERIFY(table.contains(QStringLiteral("tableType=\"queryTable\"")));
    int queryTables = 0;
    for (int i = 1; i <= 4; ++i) {
        if (hasPart(out, QStringLiteral("xl/queryTables/queryTable%1.xml").arg(i))) {
            ++queryTables;
            QVERIFY(readPart(out, QStringLiteral("xl/queryTables/queryTable%1.xml").arg(i)).contains(QStringLiteral("connectionId=\"6\"")));
        }
    }
    QCOMPARE(queryTables, 1);
    Workbook back;
    QVERIFY2(IO::readXlsxFile(out, &back, &error), qPrintable(error));
    QCOMPARE(back.textQueries.size(), 1);
    QCOMPARE(back.textQueries.first().name, QStringLiteral("orders (renamed)"));
    QCOMPARE(back.textQueries.first().refreshMinutes, 30);
    QCOMPARE(back.textQueries.first().format.firstRow, 2);
    QCOMPARE(back.textQueries.first().fieldTypes, wb.textQueries.first().fieldTypes);
    QCOMPARE(toText(back.cellValue(0, 2, 0)), QStringLiteral("Bo"));
}

void CalcIoQueriesTest::aRemovedQueryLeavesTheFile()
{
    QTemporaryDir dir;
    const QString path = writeBook(dir, QStringLiteral("excel.xlsx"), excelTextQueryWorkbook(true));
    Workbook wb;
    QString error;
    QVERIFY2(IO::readXlsxFile(path, &wb, &error), qPrintable(error));
    QVERIFY(removeTextQuery(wb, 3));
    const QString out = dir.filePath(QStringLiteral("removed.xlsx"));
    QVERIFY2(IO::writeXlsxFile(wb, out, &error), qPrintable(error));
    QQO_VERIFY_XLSX_SCHEMA(out);
    const QString connections = readPart(out, QStringLiteral("xl/connections.xml"));
    QVERIFY(!connections.contains(QStringLiteral("textPr")));
    QVERIFY(connections.contains(QString::fromUtf8(kMashupConnection)));
    QVERIFY(!readPart(out, QStringLiteral("xl/tables/table1.xml")).contains(QStringLiteral("queryTable")));
    for (int i = 1; i <= 3; ++i) {
        QVERIFY(!hasPart(out, QStringLiteral("xl/queryTables/queryTable%1.xml").arg(i)));
    }
    Workbook back;
    QVERIFY2(IO::readXlsxFile(out, &back, &error), qPrintable(error));
    QVERIFY(back.textQueries.isEmpty());
    QCOMPARE(back.sheetAt(0).tables().size(), 1);
    QCOMPARE(toText(back.cellValue(0, 1, 0)), QStringLiteral("Ann"));
}

void CalcIoQueriesTest::aTextQueryAloneRemovedTakesTheConnectionsPartWithIt()
{
    QTemporaryDir dir;
    const QString path = writeBook(dir, QStringLiteral("alone.xlsx"), excelTextQueryWorkbook(false));
    Workbook wb;
    QString error;
    QVERIFY2(IO::readXlsxFile(path, &wb, &error), qPrintable(error));
    QCOMPARE(wb.textQueries.size(), 1);
    // Untouched, it comes back as the one connection, renumbered from 1.
    const QString same = dir.filePath(QStringLiteral("same.xlsx"));
    QVERIFY2(IO::writeXlsxFile(wb, same, &error), qPrintable(error));
    QQO_VERIFY_XLSX_SCHEMA(same);
    QVERIFY(readPart(same, QStringLiteral("xl/connections.xml")).contains(QStringLiteral("<connection id=\"1\" name=\"orders\"")));
    // Removed, no connections part is left (an empty <connections/> is not valid).
    QVERIFY(removeTextQuery(wb, 3));
    const QString out = dir.filePath(QStringLiteral("none.xlsx"));
    QVERIFY2(IO::writeXlsxFile(wb, out, &error), qPrintable(error));
    QQO_VERIFY_XLSX_SCHEMA(out);
    QVERIFY(!hasPart(out, QStringLiteral("xl/connections.xml")));
    QVERIFY(!readPart(out, QStringLiteral("xl/_rels/workbook.xml.rels")).contains(QStringLiteral("connections")));
    QVERIFY(!readPart(out, QStringLiteral("[Content_Types].xml")).contains(QStringLiteral("connections")));
}

void CalcIoQueriesTest::libreOfficeOpensTheTableWithItsData()
{
    Workbook wb;
    wb.addSheet(QStringLiteral("Imported"));
    TextQuery query;
    query.name = QStringLiteral("sales");
    query.sourceFile = QStringLiteral("/data/sales.csv");
    QVERIFY(importTextQuery(wb, 0, {0, 0}, QStringLiteral("region,units\nEast,5\nWest,7\n"), query).error.isEmpty());
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("lo.xlsx"));
    QString error;
    QVERIFY2(IO::writeXlsxFile(wb, path, &error), qPrintable(error));
    QProcess probe;
    startSoffice(probe, {QStringLiteral("--headless"), QStringLiteral("--version")});
    if (!probe.waitForFinished(15000) || probe.exitCode() != 0) {
        QSKIP("LibreOffice unavailable in this environment");
    }
    QProcess soffice;
    startSoffice(soffice, {QStringLiteral("--headless"), QStringLiteral("--norestore"), QStringLiteral("--nologo"),
                           QStringLiteral("-env:UserInstallation=file://%1/profile").arg(dir.path()), QStringLiteral("--convert-to"),
                           QStringLiteral("csv"), QStringLiteral("--outdir"), dir.filePath(QStringLiteral("csv")), path});
    if (!soffice.waitForFinished(180000) || !QFile::exists(dir.filePath(QStringLiteral("csv/lo.csv")))) {
        QSKIP("LibreOffice cannot convert in this environment");
    }
    QFile csv(dir.filePath(QStringLiteral("csv/lo.csv")));
    QVERIFY(csv.open(QIODevice::ReadOnly));
    const QString text = QString::fromUtf8(csv.readAll());
    QVERIFY2(text.contains(QStringLiteral("East,5")) && text.contains(QStringLiteral("West,7")), qPrintable(text));
}

QTEST_MAIN(CalcIoQueriesTest)
#include "tst_calc_io_queries.moc"
