// SPDX-License-Identifier: GPL-3.0-or-later
// M108 (D-125): <autoFilter> and <sortState> as Excel writes them. A package
// built by hand carries every kind of <filterColumn> child (filters with a
// blank and date groups, customFilters, top10, dynamicFilter, colorFilter on
// a dxf, iconFilter, a hidden button) and a sortState with a value, a colour
// and a custom-list condition; the model reads each one, the save writes
// them again schema-valid and reads back equal, a filtered list's hidden
// rows are the filter's, a table keeps its own criteria and sort state, and
// LibreOffice re-opens the result as a filtered database range.

#include "xlsx_bridge.h"

#include "calc_io_schema.h"
#include "excel_package.h"
#include "support/soffice_env.h"

#include "filter_apply.h"
#include "sheet.h"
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

// Styles with two dxfs: a yellow fill (0) and a red font (1), and a date xf.
QByteArray stylesWithDxfs()
{
    return QByteArrayLiteral(
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
        "<styleSheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\">"
        "<fonts count=\"1\"><font><sz val=\"11\"/><name val=\"Calibri\"/></font></fonts>"
        "<fills count=\"2\"><fill><patternFill patternType=\"none\"/></fill>"
        "<fill><patternFill patternType=\"gray125\"/></fill></fills>"
        "<borders count=\"1\"><border><left/><right/><top/><bottom/><diagonal/></border></borders>"
        "<cellStyleXfs count=\"1\"><xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\"/></cellStyleXfs>"
        "<cellXfs count=\"2\"><xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\" xfId=\"0\"/>"
        "<xf numFmtId=\"14\" fontId=\"0\" fillId=\"0\" borderId=\"0\" xfId=\"0\" applyNumberFormat=\"1\"/></cellXfs>"
        "<cellStyles count=\"1\"><cellStyle name=\"Normal\" xfId=\"0\" builtinId=\"0\"/></cellStyles>"
        "<dxfs count=\"2\">"
        "<dxf><fill><patternFill><bgColor rgb=\"FFFFFF00\"/></patternFill></fill></dxf>"
        "<dxf><font><color rgb=\"FFFF0000\"/></font></dxf>"
        "</dxfs>"
        "</styleSheet>");
}

// Nine columns A..I, a header and four data rows (Excel's own spelling).
QByteArray sheetRows(const QByteArray &rowAttributes = {})
{
    QByteArray rows = QByteArrayLiteral("<row r=\"1\">");
    for (int c = 0; c < 9; ++c) {
        rows += QByteArrayLiteral("<c r=\"") + QByteArray(1, char('A' + c)) + QByteArrayLiteral("1\" t=\"inlineStr\"><is><t>h")
            + QByteArray::number(c) + QByteArrayLiteral("</t></is></c>");
    }
    rows += QByteArrayLiteral("</row>");
    for (int r = 2; r <= 5; ++r) {
        rows += QByteArrayLiteral("<row r=\"") + QByteArray::number(r) + QByteArrayLiteral("\"") + rowAttributes + QByteArrayLiteral(">");
        for (int c = 0; c < 9; ++c) {
            rows += QByteArrayLiteral("<c r=\"") + QByteArray(1, char('A' + c)) + QByteArray::number(r)
                + QByteArrayLiteral("\"><v>") + QByteArray::number((r - 1) * 10 + c) + QByteArrayLiteral("</v></c>");
        }
        rows += QByteArrayLiteral("</row>");
    }
    return rows;
}

const QByteArray kEveryKind = QByteArrayLiteral(
    "<autoFilter ref=\"A1:I5\">"
    "<filterColumn colId=\"0\"><filters blank=\"1\"><filter val=\"10\"/><filter val=\"20\"/>"
    "<dateGroupItem year=\"2026\" month=\"3\" dateTimeGrouping=\"month\"/>"
    "<dateGroupItem year=\"2026\" month=\"4\" day=\"2\" dateTimeGrouping=\"day\"/></filters></filterColumn>"
    "<filterColumn colId=\"1\"><customFilters and=\"1\"><customFilter operator=\"greaterThanOrEqual\" val=\"20\"/>"
    "<customFilter operator=\"lessThanOrEqual\" val=\"60\"/></customFilters></filterColumn>"
    "<filterColumn colId=\"2\"><customFilters><customFilter val=\"a*\"/><customFilter operator=\"notEqual\" val=\"*z?\"/></customFilters></filterColumn>"
    "<filterColumn colId=\"3\"><top10 top=\"0\" percent=\"1\" val=\"25\" filterVal=\"13\"/></filterColumn>"
    "<filterColumn colId=\"4\"><dynamicFilter type=\"aboveAverage\" val=\"36.5\"/></filterColumn>"
    "<filterColumn colId=\"5\"><dynamicFilter type=\"thisWeek\" val=\"46327\" maxVal=\"46334\"/></filterColumn>"
    "<filterColumn colId=\"6\"><colorFilter dxfId=\"0\"/></filterColumn>"
    "<filterColumn colId=\"7\"><colorFilter dxfId=\"1\" cellColor=\"0\"/></filterColumn>"
    "<filterColumn colId=\"8\"><iconFilter iconSet=\"3Arrows\" iconId=\"2\"/></filterColumn>"
    "<sortState ref=\"A2:I5\" caseSensitive=\"1\"><sortCondition descending=\"1\" ref=\"B2:B5\"/>"
    "<sortCondition sortBy=\"cellColor\" ref=\"C2:C5\" dxfId=\"0\"/>"
    "<sortCondition ref=\"D2:D5\" customList=\"Sun,Mon,Tue\"/></sortState>"
    "</autoFilter>");

} // namespace

class CalcIoFilterTest : public QObject {
    Q_OBJECT
private slots:
    void everyKindOfCriterionReadsAndWritesBack();
    void hiddenRowsAreTheFiltersAndComeBack();
    void aTablesCriteriaAndSortState();
    void aWorksheetLevelSortStateIsKept();
    void madeHereFilterIsSchemaValidAndLibreOfficeFiltersIt();
    void noDxfIsLostOrRenumberedForUntouchedColours();
};

void CalcIoFilterTest::everyKindOfCriterionReadsAndWritesBack()
{
    ExcelWorkbook book;
    book.stylesXml = stylesWithDxfs();
    book.sheets.append(ExcelSheet(QStringLiteral("Data"), sheetRows(), kEveryKind));
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString source = dir.filePath(QStringLiteral("every.xlsx"));
    QFile file(source);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(book.build());
    file.close();
    Workbook wb;
    QString error;
    QVERIFY2(IO::readXlsxFile(source, &wb, &error), qPrintable(error));
    const AutoFilter &filter = wb.sheetAt(0).autoFilter();
    QVERIFY(filter.active);
    QCOMPARE(filter.range, (CellRange{{0, 0}, {4, 8}}));
    QCOMPARE(filter.columns.size(), 9);

    const FilterColumn &values = filter.columns.value(0);
    QCOMPARE(values.kind, FilterColumn::Kind::Values);
    QVERIFY(values.blank);
    QCOMPARE(values.values, (QStringList{QStringLiteral("10"), QStringLiteral("20")}));
    QCOMPARE(values.dates.size(), 2);
    QCOMPARE(values.dates.at(0).grouping, FilterDateItem::Grouping::Month);
    QCOMPARE(values.dates.at(1).day, 2);

    const FilterColumn &custom = filter.columns.value(1);
    QCOMPARE(custom.kind, FilterColumn::Kind::Custom);
    QVERIFY(custom.customAnd);
    QCOMPARE(custom.custom.at(0).op, FilterCustom::Op::GreaterThanOrEqual);
    QCOMPARE(custom.custom.at(1).value, QStringLiteral("60"));
    const FilterColumn &wildcard = filter.columns.value(2);
    QVERIFY(!wildcard.customAnd);
    QCOMPARE(wildcard.custom.at(0).op, FilterCustom::Op::Equal); // operator omitted: equal
    QCOMPARE(wildcard.custom.at(1).op, FilterCustom::Op::NotEqual);

    const FilterColumn &top = filter.columns.value(3);
    QCOMPARE(top.kind, FilterColumn::Kind::Top10);
    QVERIFY(!top.top);
    QVERIFY(top.percent);
    QCOMPARE(top.count, 25.0);
    QCOMPARE(top.cutoff, 13.0);
    QCOMPARE(filter.columns.value(4).dynamicType, QStringLiteral("aboveAverage"));
    QCOMPARE(filter.columns.value(5).dynamicType, QStringLiteral("thisWeek"));
    QCOMPARE(filter.columns.value(5).to, 46334.0);

    // Colour criteria are resolved through the package's dxfs.
    QCOMPARE(filter.columns.value(6).kind, FilterColumn::Kind::Color);
    QVERIFY(filter.columns.value(6).cellColor);
    QCOMPARE(filter.columns.value(6).color, std::optional<Rgb>(Rgb{255, 255, 0}));
    QVERIFY(!filter.columns.value(7).cellColor);
    QCOMPARE(filter.columns.value(7).color, std::optional<Rgb>(Rgb{255, 0, 0}));
    QCOMPARE(filter.columns.value(8).iconSet, QStringLiteral("3Arrows"));
    QCOMPARE(filter.columns.value(8).iconId, 2);

    QVERIFY(filter.sortState.has_value());
    const SortState &sort = *filter.sortState;
    QCOMPARE(sort.ref, (CellRange{{1, 0}, {4, 8}}));
    QVERIFY(sort.caseSensitive);
    QVERIFY(!sort.columnSort);
    QCOMPARE(sort.conditions.size(), 3);
    QVERIFY(sort.conditions.at(0).descending);
    QCOMPARE(sort.conditions.at(0).ref, (CellRange{{1, 1}, {4, 1}}));
    QCOMPARE(sort.conditions.at(1).by, SortCondition::By::CellColor);
    QCOMPARE(sort.conditions.at(1).color, std::optional<Rgb>(Rgb{255, 255, 0}));
    QCOMPARE(sort.conditions.at(2).customList, QStringLiteral("Sun,Mon,Tue"));

    // Saved: the same filter in Excel's markup, schema-valid, read back equal.
    const QString saved = dir.filePath(QStringLiteral("saved.xlsx"));
    QVERIFY2(IO::writeXlsxFile(wb, saved, &error), qPrintable(error));
    QQO_VERIFY_XLSX_SCHEMA(saved);
    const QString sheetXml = readPart(saved, QStringLiteral("xl/worksheets/sheet1.xml"));
    QVERIFY2(sheetXml.contains(QStringLiteral("<filters blank=\"1\">")), qPrintable(sheetXml));
    QVERIFY(sheetXml.contains(QStringLiteral("<dateGroupItem year=\"2026\" month=\"4\" day=\"2\" dateTimeGrouping=\"day\"/>")));
    QVERIFY(sheetXml.contains(QStringLiteral("<customFilters and=\"1\">")));
    QVERIFY(sheetXml.contains(QStringLiteral("operator=\"greaterThanOrEqual\" val=\"20\"")));
    QVERIFY(sheetXml.contains(QStringLiteral("<top10 top=\"0\" percent=\"1\" val=\"25\" filterVal=\"13\"/>")));
    QVERIFY(sheetXml.contains(QStringLiteral("<iconFilter iconSet=\"3Arrows\" iconId=\"2\"/>")));
    QVERIFY(sheetXml.contains(QStringLiteral("cellColor=\"0\"")));
    QVERIFY(sheetXml.contains(QStringLiteral("sortBy=\"cellColor\"")));
    QVERIFY(sheetXml.contains(QStringLiteral("customList=\"Sun,Mon,Tue\"")));
    // sortState sits inside the autoFilter, after the columns.
    QVERIFY(sheetXml.indexOf(QStringLiteral("<sortState")) > sheetXml.indexOf(QStringLiteral("<iconFilter")));
    QVERIFY(sheetXml.indexOf(QStringLiteral("</autoFilter>")) > sheetXml.indexOf(QStringLiteral("<sortState")));
    Workbook back;
    QVERIFY2(IO::readXlsxFile(saved, &back, &error), qPrintable(error));
    const AutoFilter &again = back.sheetAt(0).autoFilter();
    QCOMPARE(again.range, filter.range);
    QCOMPARE(again.columns.size(), filter.columns.size());
    for (auto it = filter.columns.constBegin(); it != filter.columns.constEnd(); ++it) {
        QVERIFY2(again.columns.value(it.key()) == it.value(), qPrintable(QStringLiteral("column %1").arg(it.key())));
    }
    QCOMPARE(again.sortState, filter.sortState);
}

void CalcIoFilterTest::hiddenRowsAreTheFiltersAndComeBack()
{
    // Rows 3 and 5 hidden under a filter that keeps the values 20 and 40 of column B
    // (the data rows hold 10·r + column: B2 = 11, B3 = 21 … by the fixture).
    ExcelWorkbook book;
    book.stylesXml = stylesWithDxfs();
    QByteArray rows = QByteArrayLiteral("<row r=\"1\"><c r=\"A1\" t=\"inlineStr\"><is><t>Status</t></is></c></row>");
    const QStringList statuses{QStringLiteral("Open"), QStringLiteral("Done"), QStringLiteral("Open"), QStringLiteral("Done")};
    for (int i = 0; i < statuses.size(); ++i) {
        rows += QByteArrayLiteral("<row r=\"") + QByteArray::number(i + 2) + QByteArrayLiteral("\"")
            + (statuses.at(i) == QLatin1String("Done") ? QByteArrayLiteral(" hidden=\"1\"") : QByteArray())
            + QByteArrayLiteral("><c r=\"A") + QByteArray::number(i + 2) + QByteArrayLiteral("\" t=\"inlineStr\"><is><t>")
            + statuses.at(i).toUtf8() + QByteArrayLiteral("</t></is></c></row>");
    }
    book.sheets.append(ExcelSheet(QStringLiteral("S"), rows,
                                  QByteArrayLiteral("<autoFilter ref=\"A1:A5\"><filterColumn colId=\"0\"><filters>"
                                                    "<filter val=\"Open\"/></filters></filterColumn></autoFilter>")));
    QTemporaryDir dir;
    const QString source = dir.filePath(QStringLiteral("hidden.xlsx"));
    QFile file(source);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(book.build());
    file.close();
    Workbook wb;
    QString error;
    QVERIFY2(IO::readXlsxFile(source, &wb, &error), qPrintable(error));
    // The hidden rows are the filter's: clearing the filter shows them.
    QCOMPARE(wb.sheetAt(0).filteredOutRows(), (QSet<qint32>{2, 4}));
    QVERIFY(wb.sheetAt(0).isRowHidden(2));
    // Saved while filtered: the same rows are hidden in the file, once each.
    const QString saved = dir.filePath(QStringLiteral("saved.xlsx"));
    QVERIFY2(IO::writeXlsxFile(wb, saved, &error), qPrintable(error));
    QQO_VERIFY_XLSX_SCHEMA(saved);
    const QString xml = readPart(saved, QStringLiteral("xl/worksheets/sheet1.xml"));
    QVERIFY2(xml.contains(QRegularExpression(QStringLiteral("<row r=\"3\"[^>]*hidden=\"1\""))), qPrintable(xml));
    QVERIFY(xml.contains(QRegularExpression(QStringLiteral("<row r=\"5\"[^>]*hidden=\"1\""))));
    QVERIFY(!xml.contains(QRegularExpression(QStringLiteral("<row r=\"2\"[^>]*hidden"))));
    // Filter cleared and saved: nothing is hidden any more.
    AutoFilter cleared = wb.sheetAt(0).autoFilter();
    cleared.columns.clear();
    wb.sheetAt(0).setAutoFilter(cleared);
    showFilteredRows(wb.sheetAt(0), *filterViewAtHeader(wb.sheetAt(0), {0, 0}));
    const QString open = dir.filePath(QStringLiteral("open.xlsx"));
    QVERIFY2(IO::writeXlsxFile(wb, open, &error), qPrintable(error));
    QVERIFY(!readPart(open, QStringLiteral("xl/worksheets/sheet1.xml")).contains(QStringLiteral("hidden=\"1\"")));
}

void CalcIoFilterTest::aTablesCriteriaAndSortState()
{
    ExcelWorkbook book;
    book.stylesXml = stylesWithDxfs();
    QByteArray rows = QByteArrayLiteral("<row r=\"1\"><c r=\"A1\" t=\"inlineStr\"><is><t>Item</t></is></c><c r=\"B1\" t=\"inlineStr\"><is><t>Qty</t></is></c></row>");
    for (int r = 2; r <= 5; ++r) {
        rows += QByteArrayLiteral("<row r=\"") + QByteArray::number(r) + QByteArrayLiteral("\"><c r=\"A") + QByteArray::number(r)
            + QByteArrayLiteral("\" t=\"inlineStr\"><is><t>x</t></is></c><c r=\"B") + QByteArray::number(r)
            + QByteArrayLiteral("\"><v>") + QByteArray::number(r * 10) + QByteArrayLiteral("</v></c></row>");
    }
    ExcelSheet sheet(QStringLiteral("T"), rows, QByteArrayLiteral("<tableParts count=\"1\"><tablePart r:id=\"rIdT\"/></tableParts>"));
    sheet.rels.append({QStringLiteral("rIdT"), officeRel("table"), QStringLiteral("xl/tables/table1.xml")});
    book.sheets.append(sheet);
    ExcelPart table;
    table.name = QStringLiteral("xl/tables/table1.xml");
    table.contentType = smlType("table+xml");
    table.data = QByteArrayLiteral(
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
        "<table xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" id=\"1\" name=\"Table1\" displayName=\"Table1\" ref=\"A1:B5\">"
        "<autoFilter ref=\"A1:B5\"><filterColumn colId=\"1\"><top10 val=\"2\" filterVal=\"40\"/></filterColumn>"
        "<sortState ref=\"A2:B5\"><sortCondition descending=\"1\" ref=\"B2:B5\"/></sortState></autoFilter>"
        "<tableColumns count=\"2\"><tableColumn id=\"1\" name=\"Item\"/><tableColumn id=\"2\" name=\"Qty\"/></tableColumns>"
        "<tableStyleInfo name=\"TableStyleMedium2\" showFirstColumn=\"0\" showLastColumn=\"0\" showRowStripes=\"1\" showColumnStripes=\"0\"/></table>");
    book.parts.append(table);
    QTemporaryDir dir;
    const QString source = dir.filePath(QStringLiteral("table.xlsx"));
    QFile file(source);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(book.build());
    file.close();
    Workbook wb;
    QString error;
    QVERIFY2(IO::readXlsxFile(source, &wb, &error), qPrintable(error));
    QCOMPARE(wb.sheetAt(0).tables().size(), 1);
    const TableSpec &read = wb.sheetAt(0).tables().first();
    QVERIFY(read.autoFilter);
    QCOMPARE(read.filter.columns.value(1).kind, FilterColumn::Kind::Top10);
    QCOMPARE(read.filter.columns.value(1).count, 2.0);
    QVERIFY(read.filter.sortState.has_value());
    QVERIFY(read.filter.sortState->conditions.first().descending);
    // No separate sheet-level filter: the table's is its own.
    QVERIFY(!wb.sheetAt(0).autoFilter().active);
    // Saved: the part keeps both inside its autoFilter.
    const QString saved = dir.filePath(QStringLiteral("saved.xlsx"));
    QVERIFY2(IO::writeXlsxFile(wb, saved, &error), qPrintable(error));
    QQO_VERIFY_XLSX_SCHEMA(saved);
    const QString part = readPart(saved, QStringLiteral("xl/tables/table1.xml"));
    QVERIFY2(part.contains(QStringLiteral("<top10 val=\"2\" filterVal=\"40\"/>")), qPrintable(part));
    QVERIFY(part.contains(QStringLiteral("<sortState ref=\"A2:B5\">")));
    QVERIFY(part.indexOf(QStringLiteral("</autoFilter>")) > part.indexOf(QStringLiteral("<sortState")));
    Workbook back;
    QVERIFY2(IO::readXlsxFile(saved, &back, &error), qPrintable(error));
    QCOMPARE(back.sheetAt(0).tables().first().filter, read.filter);
    // Reading applied nothing on its own: the file's rows are visible, the criteria stand.
    QCOMPARE(applyFilters(back, 0, QDate(2026, 11, 3)), 2); // Top 2 of 20 30 40 50 keeps 50 and 40
}

void CalcIoFilterTest::aWorksheetLevelSortStateIsKept()
{
    ExcelWorkbook book;
    book.sheets.append(ExcelSheet(QStringLiteral("S"), sheetRows(),
                                  QByteArrayLiteral("<sortState ref=\"A2:C5\"><sortCondition ref=\"B2:B5\"/></sortState>")));
    QTemporaryDir dir;
    const QString source = dir.filePath(QStringLiteral("sort.xlsx"));
    QFile file(source);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(book.build());
    file.close();
    Workbook wb;
    QString error;
    QVERIFY2(IO::readXlsxFile(source, &wb, &error), qPrintable(error));
    QVERIFY(!wb.sheetAt(0).autoFilter().active);
    QVERIFY(wb.sheetAt(0).autoFilter().sortState.has_value());
    const QString saved = dir.filePath(QStringLiteral("saved.xlsx"));
    QVERIFY2(IO::writeXlsxFile(wb, saved, &error), qPrintable(error));
    QQO_VERIFY_XLSX_SCHEMA(saved);
    const QString xml = readPart(saved, QStringLiteral("xl/worksheets/sheet1.xml"));
    QVERIFY2(xml.contains(QStringLiteral("<sortState ref=\"A2:C5\">")), qPrintable(xml));
    QVERIFY(!xml.contains(QStringLiteral("<autoFilter")));
}

void CalcIoFilterTest::madeHereFilterIsSchemaValidAndLibreOfficeFiltersIt()
{
    Workbook wb;
    Sheet &sheet = wb.addSheet(QStringLiteral("Orders"));
    wb.setCellInput(0, {0, 0}, QStringLiteral("Status"));
    wb.setCellInput(0, {0, 1}, QStringLiteral("Amount"));
    const QStringList statuses{QStringLiteral("Open"), QStringLiteral("Done"), QStringLiteral("Open"), QStringLiteral("Late"), QStringLiteral("Open")};
    for (int i = 0; i < statuses.size(); ++i) {
        wb.setCellInput(0, {i + 1, 0}, statuses.at(i));
        wb.setCellInput(0, {i + 1, 1}, QString::number((i + 1) * 15));
    }
    AutoFilter filter;
    filter.range = {{0, 0}, {5, 1}};
    filter.active = true;
    filter.columns.insert(0, valuesFilter({QStringLiteral("Open")}, false));
    filter.columns.insert(1, customFilter({FilterCustom::Op::GreaterThan, QStringLiteral("20")}));
    sheet.setAutoFilter(filter);
    QCOMPARE(applyFilters(wb, 0), 3);
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("made.xlsx"));
    QString error;
    QVERIFY2(IO::writeXlsxFile(wb, path, &error), qPrintable(error));
    QQO_VERIFY_XLSX_SCHEMA(path);
    const QString xml = readPart(path, QStringLiteral("xl/worksheets/sheet1.xml"));
    QVERIFY2(xml.contains(QStringLiteral("<filter val=\"Open\"/>")), qPrintable(xml));
    QVERIFY(xml.contains(QStringLiteral("<customFilter operator=\"greaterThan\" val=\"20\"/>")));
    Workbook back;
    QVERIFY2(IO::readXlsxFile(path, &back, &error), qPrintable(error));
    QCOMPARE(back.sheetAt(0).filteredOutRows(), wb.sheetAt(0).filteredOutRows());
    QCOMPARE(back.sheetAt(0).autoFilter().columns, wb.sheetAt(0).autoFilter().columns);

    // LibreOffice reads it as a filtered database range.
    QProcess probe;
    startSoffice(probe, {QStringLiteral("--headless"), QStringLiteral("--version")});
    if (!probe.waitForFinished(15000) || probe.exitCode() != 0) {
        QSKIP("LibreOffice unavailable in this environment");
    }
    QProcess soffice;
    startSoffice(soffice, {QStringLiteral("--headless"), QStringLiteral("--norestore"), QStringLiteral("--nologo"),
                           QStringLiteral("-env:UserInstallation=file://%1/profile").arg(dir.path()), QStringLiteral("--convert-to"),
                           QStringLiteral("fods"), QStringLiteral("--outdir"), dir.filePath(QStringLiteral("ods")), path});
    if (!soffice.waitForFinished(180000) || !QFile::exists(dir.filePath(QStringLiteral("ods/made.fods")))) {
        QSKIP("LibreOffice cannot convert in this environment");
    }
    QFile flat(dir.filePath(QStringLiteral("ods/made.fods")));
    QVERIFY(flat.open(QIODevice::ReadOnly));
    const QString ods = QString::fromUtf8(flat.readAll());
    const qsizetype rangesAt = ods.indexOf(QStringLiteral("database-range"));
    const QString ranges = rangesAt < 0 ? QStringLiteral("(no database range)") : ods.mid(rangesAt - 20, 900);
    QVERIFY2(ods.contains(QStringLiteral("table:display-filter-buttons=\"true\"")), qPrintable(ranges));
    QVERIFY(ods.contains(QStringLiteral("table:filter-condition")));
    QVERIFY(ods.contains(QStringLiteral("table:value=\"Open\"")));
    // The rows the filter hid are hidden in LibreOffice too.
    QVERIFY(ods.contains(QStringLiteral("table:visibility=\"filter\"")) || ods.contains(QStringLiteral("table:visibility=\"collapse\"")));
}

void CalcIoFilterTest::noDxfIsLostOrRenumberedForUntouchedColours()
{
    // The yellow fill a colour filter names stays dxf 0 and the red font dxf 1 when the
    // file is saved again; a colour made here gets the next id; "No Fill" gets its own dxf.
    ExcelWorkbook book;
    book.stylesXml = stylesWithDxfs();
    book.sheets.append(ExcelSheet(QStringLiteral("Data"), sheetRows(),
                                  QByteArrayLiteral("<autoFilter ref=\"A1:I5\"><filterColumn colId=\"0\"><colorFilter dxfId=\"0\"/></filterColumn>"
                                                    "<filterColumn colId=\"1\"><colorFilter dxfId=\"1\" cellColor=\"0\"/></filterColumn></autoFilter>")));
    QTemporaryDir dir;
    const QString source = dir.filePath(QStringLiteral("dxf.xlsx"));
    QFile file(source);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(book.build());
    file.close();
    Workbook wb;
    QString error;
    QVERIFY2(IO::readXlsxFile(source, &wb, &error), qPrintable(error));
    AutoFilter filter = wb.sheetAt(0).autoFilter();
    filter.columns.insert(2, colorFilter(true, Rgb{0, 128, 255}));
    filter.columns.insert(3, colorFilter(true, std::nullopt)); // No Fill
    wb.sheetAt(0).setAutoFilter(filter);
    const QString saved = dir.filePath(QStringLiteral("saved.xlsx"));
    QVERIFY2(IO::writeXlsxFile(wb, saved, &error), qPrintable(error));
    QQO_VERIFY_XLSX_SCHEMA(saved);
    const QString sheetXml = readPart(saved, QStringLiteral("xl/worksheets/sheet1.xml"));
    QVERIFY(sheetXml.contains(QStringLiteral("<filterColumn colId=\"0\"><colorFilter dxfId=\"0\"/>")));
    QVERIFY(sheetXml.contains(QStringLiteral("<colorFilter dxfId=\"1\" cellColor=\"0\"/>")));
    QVERIFY(sheetXml.contains(QStringLiteral("<colorFilter dxfId=\"2\"/>")));
    QVERIFY(sheetXml.contains(QStringLiteral("<colorFilter dxfId=\"3\"/>")));
    const QString styles = readPart(saved, QStringLiteral("xl/styles.xml"));
    QVERIFY(styles.contains(QStringLiteral("<dxfs count=\"4\">")));
    QVERIFY(styles.contains(QStringLiteral("0080FF")));
    QVERIFY(styles.contains(QStringLiteral("patternType=\"none\"")));
    Workbook back;
    QVERIFY2(IO::readXlsxFile(saved, &back, &error), qPrintable(error));
    const AutoFilter &again = back.sheetAt(0).autoFilter();
    QCOMPARE(again.columns.value(2).color, std::optional<Rgb>(Rgb{0, 128, 255}));
    QVERIFY(!again.columns.value(3).color.has_value());
    QCOMPARE(again.columns.value(0).color, std::optional<Rgb>(Rgb{255, 255, 0}));
}

QTEST_MAIN(CalcIoFilterTest)
#include "tst_calc_io_filter.moc"
