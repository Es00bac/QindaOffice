// SPDX-License-Identifier: GPL-3.0-or-later
// M103 (D-119): 3-D references and external workbook links through the xlsx
// bridge, over packages built by hand the way Excel writes them.
//   * 3-D formulas and defined names read, evaluate and are written back in
//     Excel's spelling ('Jan 2026:Mar 2026'!B2, _xlfn.STDEV.S over a span);
//   * an externalLink part (relationship to Book2.xlsx, sheetNames,
//     definedNames, sheetDataSet) evaluates from its cache, an absent cache
//     is #REF!, and an untouched part is saved byte for byte;
//   * a refreshed cache is rewritten as Excel writes it (schema-valid), a
//     link pointed at another file or made here gets a valid part whose
//     relationships resolve, and a broken link leaves no part behind;
// Every saved package is checked against the ECMA-376 schemas; LibreOffice
// re-opening the outputs is tst_calc_io_extlinks_libre.

#include "xlsx_bridge.h"

#include "calc_io_schema.h"
#include "carry_inspect.h"
#include "extlink_fixtures.h"

#include "external_links.h"
#include "structure.h"
#include "workbook.h"

#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>

#include <QtTest>

using namespace QindaOffice::Calc;
using namespace QindaOffice::Test;
using namespace QindaOffice::Test::ExtLink;
using QindaOffice::Ooxml::Package;
using QindaOffice::Ooxml::XmlElement;

class CalcIoExtLinksTest : public QObject {
    Q_OBJECT
private slots:
    void threeDFormulasAndNamesRoundTrip();
    void threeDSheetEditsStayInExcelsSpelling();
    void externalLinkEvaluatesFromItsCache();
    void anUntouchedLinkIsSavedByteForByte();
    void aRefreshedCacheIsRewrittenAsExcelWritesIt();
    void linksNamesAndSpanNamesTogetherStayInSchemaOrder();
    void aDdeLinkIsKeptAsTheFileHadIt();
    void refreshErrorStaysAndMakesMissingCellsRef();
    void changeSourceRewritesTheRelationship();
    void aNewExternalReferenceMakesAValidPart();
    void breakLinkLeavesNoPartAndRenumbers();

private:
    QTemporaryDir m_dir;
    QString path(const QString &name) const { return m_dir.filePath(name); }
    bool open(const ExcelWorkbook &book, const QString &name, Workbook *wb)
    {
        QFile file(path(name));
        if (!file.open(QIODevice::WriteOnly)) {
            return false;
        }
        file.write(book.build());
        file.close();
        const QString schema = xlsxSchemaErrors(path(name));
        if (!schema.isEmpty()) {
            qWarning("fixture %s is not schema-valid: %s", qPrintable(name), qPrintable(schema));
            return false;
        }
        QString error;
        if (!IO::readXlsxFile(path(name), wb, &error)) {
            qWarning("read failed: %s", qPrintable(error));
            return false;
        }
        return true;
    }
    std::shared_ptr<const Package> save(const Workbook &wb, const QString &name)
    {
        QString error;
        if (!IO::writeXlsxFile(wb, path(name), &error)) {
            qWarning("write failed: %s", qPrintable(error));
            return nullptr;
        }
        const QString schema = xlsxSchemaErrors(path(name));
        if (!schema.isEmpty()) {
            qWarning("saved package is not schema-valid: %s", qPrintable(schema));
            return nullptr;
        }
        keepForInspection(path(name));
        auto package = Package::load(path(name), &error);
        if (package) {
            const QStringList broken = brokenWiring(*package);
            if (!broken.isEmpty()) {
                qWarning("broken wiring: %s", qPrintable(broken.join(QLatin1String("; "))));
                return nullptr;
            }
        }
        return package;
    }
    // The externalLink parts of a saved package in <externalReferences> order.
    static QStringList linkParts(const Package &package)
    {
        QStringList out;
        const auto root = package.xml(kWorkbook);
        const XmlElement *references = root ? root->child(sml(), u"externalReferences") : nullptr;
        for (const XmlElement *reference : references != nullptr ? references->elements(sml(), u"externalReference")
                                                                 : QList<const XmlElement *>()) {
            out.append(partForId(package, kWorkbook,
                                 reference->attribute(QString::fromUtf16(QindaOffice::Ooxml::Ns::R), u"id")));
        }
        return out;
    }
    static QString linkTarget(const Package &package, const QString &part)
    {
        for (const auto &rel : package.relationships(part)) {
            if (rel.external) {
                return rel.target;
            }
        }
        return {};
    }
};

void CalcIoExtLinksTest::threeDFormulasAndNamesRoundTrip()
{
    Workbook wb;
    QVERIFY(open(spanBook(), QStringLiteral("spans.xlsx"), &wb));
    const qint32 summary = wb.sheetIndex(QStringLiteral("Summary"));
    QCOMPARE(wb.cellValue(summary, 0, 0), Value(600.0));
    QCOMPARE(wb.cellValue(summary, 1, 0), Value(101.0));
    QCOMPARE(wb.cellValue(summary, 2, 0), Value(600.0));
    QCOMPARE(wb.cellValue(summary, 3, 0), Value(606.0));
    QCOMPARE(wb.cellValue(summary, 4, 0), Value(100.0));
    QCOMPARE(wb.cellValue(summary, 5, 0), Value(6.0));
    QCOMPARE(wb.cellValue(summary, 6, 0), Value(6.0));
    // The span name is a reference to every sheet of the span.
    const std::optional<RangeRef> name = wb.namedRange(QStringLiteral("Q1TOTAL"));
    QVERIFY(name.has_value() && name->isSpan());
    // The engine edits the workbook; the save keeps every span as written.
    QVERIFY(wb.setCellInput(summary, {8, 0}, QStringLiteral("=MAX('Jan 2026:Mar 2026'!B2:B3)")));
    QCOMPARE(wb.cellValue(summary, 8, 0), Value(300.0));
    const auto package = save(wb, QStringLiteral("spans-saved.xlsx"));
    QVERIFY(package);
    const QHash<QString, SavedCell> cells = savedCells(*package, savedSheetPart(*package, QStringLiteral("Summary")));
    QCOMPARE(cells.value(QStringLiteral("A1")).formula, QStringLiteral("SUM('Jan 2026:Mar 2026'!B2)"));
    QCOMPARE(cells.value(QStringLiteral("A2")).formula, QStringLiteral("AVERAGE('Jan 2026:Mar 2026'!B2:B3)"));
    QCOMPARE(cells.value(QStringLiteral("A3")).formula, QStringLiteral("SUM(Q1Total)"));
    QCOMPARE(cells.value(QStringLiteral("A5")).formula, QStringLiteral("_xlfn.STDEV.S('Jan 2026:Mar 2026'!B2)"));
    QCOMPARE(cells.value(QStringLiteral("A6")).formula, QStringLiteral("SUM(North:East!A1)"));
    QCOMPARE(cells.value(QStringLiteral("A7")).formula, QStringLiteral("COUNT('Jan 2026:Mar 2026'!$B$2:$B$3)"));
    QCOMPARE(cells.value(QStringLiteral("A9")).formula, QStringLiteral("MAX('Jan 2026:Mar 2026'!B2:B3)"));
    QCOMPARE(cells.value(QStringLiteral("A1")).value, QStringLiteral("600")); // the cached value
    QCOMPARE(cells.value(QStringLiteral("A9")).value, QStringLiteral("300"));
    const QList<SavedName> names = savedDefinedNames(*package);
    QCOMPARE(names.size(), 2);
    for (const SavedName &saved : names) {
        QCOMPARE(saved.body, saved.name == QLatin1String("Q1Total") ? QStringLiteral("'Jan 2026:Mar 2026'!$B$2")
                                                                    : QStringLiteral("SUM('Jan 2026:Mar 2026'!$B$2:$B$3)"));
    }
    // Reading the saved file back gives the same numbers.
    Workbook again;
    QString error;
    QVERIFY2(IO::readXlsxFile(path(QStringLiteral("spans-saved.xlsx")), &again, &error), qPrintable(error));
    const qint32 summaryAgain = again.sheetIndex(QStringLiteral("Summary"));
    QCOMPARE(again.cellValue(summaryAgain, 0, 0), Value(600.0));
    QCOMPARE(again.cellValue(summaryAgain, 3, 0), Value(606.0));
    QCOMPARE(again.cellValue(summaryAgain, 8, 0), Value(300.0));
}

void CalcIoExtLinksTest::threeDSheetEditsStayInExcelsSpelling()
{
    Workbook wb;
    QVERIFY(open(spanBook(), QStringLiteral("spans-edit.xlsx"), &wb));
    // Rename an end sheet, then delete the other: the text follows.
    QVERIFY(renameSheet(wb, wb.sheetIndex(QStringLiteral("Jan 2026")), QStringLiteral("Q1 Jan")));
    QVERIFY(removeSheet(wb, wb.sheetIndex(QStringLiteral("Mar 2026"))));
    const auto package = save(wb, QStringLiteral("spans-edit-saved.xlsx"));
    QVERIFY(package);
    const QHash<QString, SavedCell> cells = savedCells(*package, savedSheetPart(*package, QStringLiteral("Summary")));
    QCOMPARE(cells.value(QStringLiteral("A1")).formula, QStringLiteral("SUM('Q1 Jan:Feb 2026'!B2)"));
    const qint32 summary = wb.sheetIndex(QStringLiteral("Summary"));
    QCOMPARE(wb.cellValue(summary, 0, 0), Value(300.0));
    for (const SavedName &saved : savedDefinedNames(*package)) {
        QVERIFY2(saved.body.contains(QLatin1String("'Q1 Jan:Feb 2026'!")), qPrintable(saved.body));
    }
}

void CalcIoExtLinksTest::externalLinkEvaluatesFromItsCache()
{
    Workbook wb;
    QVERIFY(open(linkBook(), QStringLiteral("link.xlsx"), &wb));
    QCOMPARE(wb.externalLinks.size(), 1);
    const ExternalLink &link = wb.externalLinks.at(0);
    QCOMPARE(link.target, QStringLiteral("Book2.xlsx"));
    QCOMPARE(link.sheetNames, (QStringList{QStringLiteral("Sheet1"), QStringLiteral("Sheet2")}));
    QCOMPARE(link.names.size(), 1);
    QCOMPARE(link.names.at(0).refersTo, QStringLiteral("=Sheet1!$A$1"));
    QCOMPARE(link.sourcePart, QStringLiteral("xl/externalLinks/externalLink1.xml"));
    QVERIFY(!link.modified);
    QCOMPARE(wb.cellValue(0, 0, 0), Value(20.0));
    QCOMPARE(wb.cellValue(0, 1, 0), Value(60.0));
    QCOMPARE(wb.cellValue(0, 2, 0), Value(QStringLiteral("hello")));
    QCOMPARE(wb.cellValue(0, 3, 0), Value(10.0));
    // Sheet2 has no sheetData: the reference is #REF!, as in Excel.
    QCOMPARE(wb.cellValue(0, 4, 0), Value(Err::Ref));
    QCOMPARE(formulaOf(wb, 0, {0, 0}), QStringLiteral("[1]Sheet1!A1*2"));
    QCOMPARE(externalFormulaForDisplay(wb, formulaOf(wb, 0, {0, 0})), QStringLiteral("[Book2.xlsx]Sheet1!A1*2"));
}

void CalcIoExtLinksTest::anUntouchedLinkIsSavedByteForByte()
{
    Workbook wb;
    QVERIFY(open(linkBook(), QStringLiteral("link-untouched.xlsx"), &wb));
    QVERIFY(wb.setCellInput(0, {9, 0}, QStringLiteral("edited")));
    const auto package = save(wb, QStringLiteral("link-untouched-saved.xlsx"));
    QVERIFY(package);
    const QStringList parts = linkParts(*package);
    QCOMPARE(parts.size(), 1);
    QCOMPARE(package->data(parts.first()), externalLinkPart());
    QCOMPARE(linkTarget(*package, parts.first()), QStringLiteral("Book2.xlsx"));
    const QHash<QString, SavedCell> cells = savedCells(*package, savedSheetPart(*package, QStringLiteral("Calc")));
    QCOMPARE(cells.value(QStringLiteral("A1")).formula, QStringLiteral("[1]Sheet1!A1*2"));
    QCOMPARE(cells.value(QStringLiteral("A4")).formula, QStringLiteral("[1]!Total"));
    QCOMPARE(cells.value(QStringLiteral("A5")).type, QStringLiteral("e"));
    QCOMPARE(cells.value(QStringLiteral("A5")).value, QStringLiteral("#REF!"));
    // The externalReferences element sits right after <sheets>, before any name.
    const QByteArray workbook = package->data(kWorkbook);
    QVERIFY(workbook.indexOf("</sheets><externalReferences>") >= 0);
}

void CalcIoExtLinksTest::aRefreshedCacheIsRewrittenAsExcelWritesIt()
{
    Workbook wb;
    QVERIFY(open(linkBook(), QStringLiteral("link-refresh.xlsx"), &wb));
    // The source workbook as the Edit Links dialog would have read it.
    Workbook source;
    source.addSheet(QStringLiteral("Sheet1"));
    source.addSheet(QStringLiteral("Sheet2"));
    source.addSheet(QStringLiteral("Sheet3"));
    source.setCellInput(0, {0, 0}, QStringLiteral("100"));
    source.setCellInput(0, {0, 1}, QStringLiteral("a & <b>"));
    source.setCellInput(0, {1, 0}, QStringLiteral("200"));
    source.setCellInput(0, {2, 0}, QStringLiteral("300"));
    source.setCellInput(0, {0, 2}, QStringLiteral("=1/0"));
    source.setCellInput(0, {0, 5}, QStringLiteral("TRUE")); // nobody reads F1
    source.setCellInput(1, {0, 0}, QStringLiteral("5"));
    RangeRef total;
    total.sheet = QStringLiteral("Sheet1");
    total.range = {{0, 0}, {0, 0}};
    total.absRow0 = total.absCol0 = total.absRow1 = total.absCol1 = true;
    source.defineName(QStringLiteral("Total"), total);
    wb.setCellInput(0, {5, 0}, QStringLiteral("=[1]Sheet1!C1"));
    wb.setCellInput(0, {6, 0}, QStringLiteral("=[1]Sheet2!A1+1"));

    refreshExternalLink(wb, 0, source);
    QCOMPARE(wb.externalLinks.at(0).status, ExternalLink::Status::Ok);
    QCOMPARE(wb.cellValue(0, 0, 0), Value(200.0));
    QCOMPARE(wb.cellValue(0, 1, 0), Value(600.0));
    QCOMPARE(wb.cellValue(0, 5, 0), Value(Err::Div0));
    QCOMPARE(wb.cellValue(0, 6, 0), Value(6.0));
    const auto package = save(wb, QStringLiteral("link-refresh-saved.xlsx"));
    QVERIFY(package);
    const QStringList parts = linkParts(*package);
    QCOMPARE(parts.size(), 1);
    QCOMPARE(linkTarget(*package, parts.first()), QStringLiteral("Book2.xlsx"));
    const auto xml = package->xml(parts.first());
    const XmlElement *book = xml->child(sml(), u"externalBook");
    QVERIFY(book != nullptr);
    QCOMPARE(book->child(sml(), u"sheetNames")->elements(sml(), u"sheetName").size(), 3);
    const XmlElement *names = book->child(sml(), u"definedNames");
    QVERIFY(names != nullptr);
    QCOMPARE(names->child(sml(), u"definedName")->attr(u"refersTo"), QStringLiteral("=Sheet1!$A$1"));
    // Excel's sheetDataSet: only what the formulas read, in order, typed.
    const XmlElement *set = book->child(sml(), u"sheetDataSet");
    QVERIFY(set != nullptr);
    const QList<const XmlElement *> sheets = set->elements(sml(), u"sheetData");
    QCOMPARE(sheets.size(), 2);
    QCOMPARE(sheets.at(0)->attr(u"sheetId"), QStringLiteral("0"));
    QCOMPARE(sheets.at(1)->attr(u"sheetId"), QStringLiteral("1"));
    QHash<QString, QPair<QString, QString>> first; // r → (t, v)
    for (const XmlElement *row : sheets.at(0)->elements(sml(), u"row")) {
        for (const XmlElement *cell : row->elements(sml(), u"cell")) {
            first.insert(cell->attr(u"r"), {cell->attr(u"t"), cell->child(sml(), u"v")->text()});
        }
    }
    QCOMPARE(first.value(QStringLiteral("A1")), qMakePair(QString(), QStringLiteral("100")));
    QCOMPARE(first.value(QStringLiteral("B1")), qMakePair(QStringLiteral("str"), QStringLiteral("a & <b>")));
    QCOMPARE(first.value(QStringLiteral("A2")), qMakePair(QString(), QStringLiteral("200")));
    QCOMPARE(first.value(QStringLiteral("C1")), qMakePair(QStringLiteral("e"), QStringLiteral("#DIV/0!")));
    QVERIFY(!first.contains(QStringLiteral("F1")));
    QCOMPARE(first.size(), 5); // A1, B1, A2, C1 and A3 (the span A1:A3)
    // The cached values of the formula cells are the refreshed ones.
    const QHash<QString, SavedCell> cells = savedCells(*package, savedSheetPart(*package, QStringLiteral("Calc")));
    QCOMPARE(cells.value(QStringLiteral("A1")).value, QStringLiteral("200"));
    QCOMPARE(cells.value(QStringLiteral("A6")).type, QStringLiteral("e"));
    // Reading it back gives the refreshed numbers again.
    Workbook again;
    QString error;
    QVERIFY2(IO::readXlsxFile(path(QStringLiteral("link-refresh-saved.xlsx")), &again, &error), qPrintable(error));
    QCOMPARE(again.cellValue(0, 0, 0), Value(200.0));
    QCOMPARE(again.cellValue(0, 6, 0), Value(6.0));
}

void CalcIoExtLinksTest::linksNamesAndSpanNamesTogetherStayInSchemaOrder()
{
    // externalReferences, then definedNames, in the workbook element: a name
    // for a cell of the other workbook and the other workbook's own name.
    ExcelWorkbook book = linkBook();
    book.definedNames = QByteArrayLiteral("<definedName name=\"Linked\">[1]Sheet1!$A$2</definedName>"
                                          "<definedName name=\"LinkedTotal\">[1]!Total</definedName>");
    book.sheets[0].sheetData += "<row r=\"6\">" + formulaCell("A6", "Linked*2", "40") + "</row>"
        "<row r=\"7\">" + formulaCell("A7", "LinkedTotal+1", "11") + "</row>";
    Workbook wb;
    QVERIFY(open(book, QStringLiteral("link-names.xlsx"), &wb));
    QCOMPARE(wb.cellValue(0, 5, 0), Value(40.0));
    QCOMPARE(wb.cellValue(0, 6, 0), Value(11.0));
    const std::optional<RangeRef> linked = wb.namedRange(QStringLiteral("LINKED"));
    QVERIFY(linked.has_value() && linked->book == 1);
    const auto package = save(wb, QStringLiteral("link-names-saved.xlsx"));
    QVERIFY(package);
    const QByteArray workbook = package->data(kWorkbook);
    const qsizetype references = workbook.indexOf("<externalReferences>");
    const qsizetype names = workbook.indexOf("<definedNames>");
    QVERIFY(references > 0 && names > references);
    QVERIFY(workbook.indexOf("</sheets>") < references);
    QCOMPARE(linkParts(*package).size(), 1);
    QStringList bodies;
    for (const SavedName &saved : savedDefinedNames(*package)) {
        bodies.append(saved.name + QLatin1Char('=') + saved.body);
    }
    bodies.sort();
    QCOMPARE(bodies, (QStringList{QStringLiteral("Linked=[1]Sheet1!$A$2"), QStringLiteral("LinkedTotal=[1]!Total")}));
}

void CalcIoExtLinksTest::aDdeLinkIsKeptAsTheFileHadIt()
{
    // A link that is no workbook (DDE here, OLE alike): listed, never read or
    // updated, and saved byte for byte — beside a workbook link, in order.
    const QByteArray dde = xmlHead() + "<externalLink " + smlRoot()
        + "><ddeLink ddeService=\"excel\" ddeTopic=\"Book9.xlsx\"><ddeItems>"
          "<ddeItem name=\"R1C1\" advise=\"1\"/></ddeItems></ddeLink></externalLink>";
    ExcelWorkbook book = linkBook();
    book.parts.append({QStringLiteral("xl/externalLinks/externalLink2.xml"), dde, smlType("externalLink+xml"), {}});
    book.workbookRels.append({QStringLiteral("rIdExt2"), officeRel("externalLink"), QStringLiteral("xl/externalLinks/externalLink2.xml")});
    book.afterSheets = QByteArrayLiteral("<externalReferences><externalReference r:id=\"rIdExt1\"/>"
                                         "<externalReference r:id=\"rIdExt2\"/></externalReferences>");
    Workbook wb;
    QVERIFY(open(book, QStringLiteral("dde.xlsx"), &wb));
    QCOMPARE(wb.externalLinks.size(), 2);
    QCOMPARE(wb.externalLinks.at(0).kind, ExternalLink::Kind::Workbook);
    QCOMPARE(wb.externalLinks.at(1).kind, ExternalLink::Kind::Dde);
    QVERIFY(wb.externalLinks.at(1).target.isEmpty());
    QVERIFY(!breakExternalLink(wb, 1)); // nothing to break into values
    Workbook source;
    source.addSheet(QStringLiteral("Sheet1"));
    refreshExternalLink(wb, 1, source); // nor to update from
    QCOMPARE(wb.externalLinks.at(1).status, ExternalLink::Status::NotUpdated);
    QVERIFY(!wb.externalLinks.at(1).modified);
    const auto package = save(wb, QStringLiteral("dde-saved.xlsx"));
    QVERIFY(package);
    const QStringList parts = linkParts(*package);
    QCOMPARE(parts.size(), 2);
    QCOMPARE(package->data(parts.at(0)), externalLinkPart());
    QCOMPARE(package->data(parts.at(1)), dde);
    QVERIFY(package->relationships(parts.at(1)).isEmpty());
    // Breaking the workbook link renumbers nothing it should not: the DDE
    // link moves up to [1] and is still written as it was.
    QVERIFY(breakExternalLink(wb, 0));
    const auto after = save(wb, QStringLiteral("dde-after-break.xlsx"));
    QVERIFY(after);
    QCOMPARE(linkParts(*after).size(), 1);
    QCOMPARE(after->data(linkParts(*after).first()), dde);
}

void CalcIoExtLinksTest::refreshErrorStaysAndMakesMissingCellsRef()
{
    // <sheetData refreshError="1">: the last refresh failed, so a cell the
    // cache lacks is #REF! rather than blank — read, evaluated and written back.
    const QByteArray part = xmlHead() + "<externalLink " + smlRoot()
        + "><externalBook r:id=\"rId1\"><sheetNames><sheetName val=\"Sheet1\"/></sheetNames><sheetDataSet>"
          "<sheetData sheetId=\"0\" refreshError=\"1\"><row r=\"1\"><cell r=\"A1\"><v>10</v></cell></row></sheetData>"
          "</sheetDataSet></externalBook></externalLink>";
    ExcelWorkbook book;
    book.sheets = {ExcelSheet(QStringLiteral("Calc"),
                              "<row r=\"1\">" + formulaCell("A1", "[1]Sheet1!A1", "10") + "</row>"
                              "<row r=\"2\"><c r=\"A2\" t=\"e\"><f>[1]Sheet1!B5</f><v>#REF!</v></c></row>")};
    addExternalLink(&book, 1, QStringLiteral("Book2.xlsx"), part);
    book.afterSheets = QByteArrayLiteral("<externalReferences><externalReference r:id=\"rIdExt1\"/></externalReferences>");
    Workbook wb;
    QVERIFY(open(book, QStringLiteral("refresh-error.xlsx"), &wb));
    QVERIFY(wb.externalLinks.at(0).caches.at(0).refreshError);
    QCOMPARE(wb.cellValue(0, 0, 0), Value(10.0));
    QCOMPARE(wb.cellValue(0, 1, 0), Value(Err::Ref));
    // Pointed at another file, the part is written from the model: the flag stays.
    setExternalLinkTarget(wb, 0, QStringLiteral("Book7.xlsx"));
    const auto package = save(wb, QStringLiteral("refresh-error-saved.xlsx"));
    QVERIFY(package);
    const QStringList parts = linkParts(*package);
    QCOMPARE(parts.size(), 1);
    QVERIFY(package->data(parts.first()).contains("<sheetData sheetId=\"0\" refreshError=\"1\">"));
    QCOMPARE(linkTarget(*package, parts.first()), QStringLiteral("Book7.xlsx"));
    Workbook again;
    QString error;
    QVERIFY2(IO::readXlsxFile(path(QStringLiteral("refresh-error-saved.xlsx")), &again, &error), qPrintable(error));
    QVERIFY(again.externalLinks.at(0).caches.at(0).refreshError);
    QCOMPARE(again.cellValue(0, 1, 0), Value(Err::Ref));
}

void CalcIoExtLinksTest::changeSourceRewritesTheRelationship()
{
    Workbook wb;
    QVERIFY(open(linkBook(), QStringLiteral("link-source.xlsx"), &wb));
    setExternalLinkTarget(wb, 0, externalTargetForPath(QStringLiteral("/data/My Prices.xlsx")));
    const auto package = save(wb, QStringLiteral("link-source-saved.xlsx"));
    QVERIFY(package);
    const QStringList parts = linkParts(*package);
    QCOMPARE(parts.size(), 1);
    QCOMPARE(linkTarget(*package, parts.first()), QStringLiteral("file:///data/My%20Prices.xlsx"));
    // The cache travels with the new target; the formulas are the same.
    QVERIFY(package->data(parts.first()).contains("<sheetName val=\"Sheet2\"/>"));
    Workbook again;
    QString error;
    QVERIFY2(IO::readXlsxFile(path(QStringLiteral("link-source-saved.xlsx")), &again, &error), qPrintable(error));
    QCOMPARE(again.externalLinks.at(0).target, QStringLiteral("file:///data/My%20Prices.xlsx"));
    QCOMPARE(externalLinkPath(again.externalLinks.at(0)), QStringLiteral("/data/My Prices.xlsx"));
    QCOMPARE(again.cellValue(0, 0, 0), Value(20.0));
}

void CalcIoExtLinksTest::aNewExternalReferenceMakesAValidPart()
{
    Workbook wb;
    wb.addSheet(QStringLiteral("Sheet1"));
    wb.setCellInput(0, {0, 0}, QStringLiteral("=[Book3.xlsx]Data!B2*2"));
    wb.setCellInput(0, {1, 0}, QStringLiteral("=SUM('/srv/files/[Book3.xlsx]Data'!B2:B4)"));
    wb.setCellInput(0, {2, 0}, QStringLiteral("='/elsewhere/[Other.xlsx]Data'!A1"));
    QCOMPARE(wb.externalLinks.size(), 3); // Book3, /srv/files/Book3 and /elsewhere/Other: three workbooks
    QCOMPARE(wb.cellValue(0, 0, 0), Value(Err::Ref)); // no cache yet
    // The Edit Links dialog reads the source and refreshes.
    Workbook source;
    source.addSheet(QStringLiteral("Data"));
    source.setCellInput(0, {1, 1}, QStringLiteral("21"));
    refreshExternalLink(wb, 0, source);
    QCOMPARE(wb.cellValue(0, 0, 0), Value(42.0));
    const auto package = save(wb, QStringLiteral("link-new.xlsx"));
    QVERIFY(package);
    const QStringList parts = linkParts(*package);
    QCOMPARE(parts.size(), 3);
    QCOMPARE(linkTarget(*package, parts.at(0)), QStringLiteral("Book3.xlsx"));
    QCOMPARE(linkTarget(*package, parts.at(1)), QStringLiteral("file:///srv/files/Book3.xlsx"));
    QCOMPARE(linkTarget(*package, parts.at(2)), QStringLiteral("file:///elsewhere/Other.xlsx"));
    QCOMPARE(package->contentType(parts.at(0)), smlType("externalLink+xml"));
    QVERIFY(package->data(parts.at(0)).contains("<sheetName val=\"Data\"/>"));
    // The two links nothing was read for are valid and cache-less.
    QVERIFY(!package->data(parts.at(1)).contains("sheetDataSet"));
    const QHash<QString, SavedCell> cells = savedCells(*package, savedSheetPart(*package, QStringLiteral("Sheet1")));
    QCOMPARE(cells.value(QStringLiteral("A1")).formula, QStringLiteral("[1]Data!B2*2"));
    QCOMPARE(cells.value(QStringLiteral("A2")).formula, QStringLiteral("SUM([2]Data!B2:B4)"));
    QCOMPARE(cells.value(QStringLiteral("A3")).formula, QStringLiteral("[3]Data!A1"));
    QCOMPARE(cells.value(QStringLiteral("A1")).value, QStringLiteral("42"));
    Workbook again;
    QString error;
    QVERIFY2(IO::readXlsxFile(path(QStringLiteral("link-new.xlsx")), &again, &error), qPrintable(error));
    QCOMPARE(again.externalLinks.size(), 3);
    QCOMPARE(again.cellValue(0, 0, 0), Value(42.0));
    QCOMPARE(externalFormulaForDisplay(again, formulaOf(again, 0, {1, 0})), QStringLiteral("SUM('/srv/files/[Book3.xlsx]Data'!B2:B4)"));
}

void CalcIoExtLinksTest::breakLinkLeavesNoPartAndRenumbers()
{
    // Two links: Book2 (the cached one) and Book5.
    ExcelWorkbook book = linkBook();
    const QByteArray second = xmlHead() + "<externalLink " + smlRoot()
        + "><externalBook r:id=\"rId1\"><sheetNames><sheetName val=\"Prices\"/></sheetNames><sheetDataSet>"
          "<sheetData sheetId=\"0\"><row r=\"1\"><cell r=\"A1\"><v>7</v></cell></row></sheetData></sheetDataSet>"
          "</externalBook></externalLink>";
    addExternalLink(&book, 2, QStringLiteral("Book5.xlsx"), second);
    book.afterSheets = QByteArrayLiteral("<externalReferences><externalReference r:id=\"rIdExt1\"/>"
                                         "<externalReference r:id=\"rIdExt2\"/></externalReferences>");
    book.sheets[0].sheetData += "<row r=\"6\">" + formulaCell("A6", "[2]Prices!A1+1", "8") + "</row>";
    Workbook wb;
    QVERIFY(open(book, QStringLiteral("two-links.xlsx"), &wb));
    QCOMPARE(wb.externalLinks.size(), 2);
    QCOMPARE(wb.cellValue(0, 5, 0), Value(8.0));
    QVERIFY(breakExternalLink(wb, 0));
    const auto package = save(wb, QStringLiteral("two-links-broken.xlsx"));
    QVERIFY(package);
    const QStringList parts = linkParts(*package);
    QCOMPARE(parts.size(), 1);
    QCOMPARE(package->data(parts.first()), second); // untouched: its bytes
    QCOMPARE(linkTarget(*package, parts.first()), QStringLiteral("Book5.xlsx"));
    const QHash<QString, SavedCell> cells = savedCells(*package, savedSheetPart(*package, QStringLiteral("Calc")));
    QVERIFY(!cells.value(QStringLiteral("A1")).hasFormula);
    QCOMPARE(cells.value(QStringLiteral("A1")).value, QStringLiteral("20"));
    QCOMPARE(cells.value(QStringLiteral("A6")).formula, QStringLiteral("[1]Prices!A1+1"));
    // No stale part: nothing under xl/externalLinks but the one link.
    int count = 0;
    for (const QString &name : package->partNames()) {
        count += name.startsWith(QLatin1String("xl/externalLinks/")) && name.endsWith(QLatin1String(".xml")) && !name.contains(QLatin1String("_rels"));
    }
    QCOMPARE(count, 1);
    // Breaking the last link removes the element and the parts.
    QVERIFY(breakExternalLink(wb, 0));
    const auto bare = save(wb, QStringLiteral("no-links.xlsx"));
    QVERIFY(bare);
    QVERIFY(linkParts(*bare).isEmpty());
    QVERIFY(bare->data(kWorkbook).indexOf("externalReference") < 0);
    for (const QString &name : bare->partNames()) {
        QVERIFY2(!name.contains(QLatin1String("externalLink")), qPrintable(name));
    }
}


QTEST_GUILESS_MAIN(CalcIoExtLinksTest)
#include "tst_calc_io_extlinks.moc"
