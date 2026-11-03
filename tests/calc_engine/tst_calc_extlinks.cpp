// SPDX-License-Identifier: GPL-3.0-or-later
// External workbook references (M103, D-119): [1]Sheet1!A1 and the spellings
// people type, evaluated from the cache a file carries (an absent cache is
// #REF!), refreshed from a source workbook, re-pointed (Change Source) and
// broken into values. Every expectation is worked by hand.

#include "external_links.h"
#include "parser.h"
#include "sheet.h"
#include "structure.h"
#include "workbook.h"

#include <QtTest>

using namespace QindaOffice::Calc;

namespace {

CellAddr at(qint32 row, qint32 col)
{
    return {row, col};
}

quint64 keyOf(qint32 row, qint32 col)
{
    return CellAddr{row, col}.key();
}

// This workbook has one sheet, "Local"; link 1 is Book2.xlsx, whose
// "Sheet1" cache holds A1=10, A2=20, B1="text", C1=TRUE, D1=#N/A and whose
// "Q1 Sales" cache holds A1=5. "Sheet2" (a sheet of the book) has no cache.
ExternalLink book2()
{
    ExternalLink link;
    link.target = QStringLiteral("Book2.xlsx");
    link.sheetNames = {QStringLiteral("Sheet1"), QStringLiteral("Sheet2"), QStringLiteral("Q1 Sales")};
    ExternalSheetCache first;
    first.sheetId = 0;
    first.cells = {{keyOf(0, 0), 10.0}, {keyOf(1, 0), 20.0}, {keyOf(0, 1), QStringLiteral("text")},
                   {keyOf(0, 2), true}, {keyOf(0, 3), Err::NA}};
    ExternalSheetCache sales;
    sales.sheetId = 2;
    sales.cells = {{keyOf(0, 0), 5.0}};
    link.caches = {first, sales};
    return link;
}

Value put(Workbook &book, qint32 row, const QString &input)
{
    book.setCellInput(0, at(row, 0), input);
    return book.cellValue(0, row, 0);
}

QString formulaAt(Workbook &book, qint32 row)
{
    const Cell *cell = book.sheetAt(0).cellAt(at(row, 0));
    return cell != nullptr ? cell->formula : QString();
}

bool isErr(const Value &value, Err err)
{
    return std::holds_alternative<Err>(value) && std::get<Err>(value) == err;
}

} // namespace

class CalcExtLinksTest : public QObject {
    Q_OBJECT
private slots:
    void fileSpellingsRoundTrip();
    void screenSpellingsRoundTrip();
    void readsTheCache();
    void anAbsentCacheIsRef();
    void typedSpellingsResolveToTheLink();
    void aLinkWithADirectoryShowsItOnScreen();
    void externalNamesComeFromTheCache();
    void spansOfAnotherWorkbook();
    void sheetNamesOfThisWorkbookAreNotTheirs();
    void refreshReadsTheCellsFormulasUse();
    void refreshWhenASheetIsMissingSaysSo();
    void changeSourceKeepsTheCacheUntilRefreshed();
    void breakLinkTurnsFormulasIntoValues();
    void breakLinkRenumbersTheLaterLinks();
    void breakLinkKeepsArraysAndSpillsAsValues();
};

void CalcExtLinksTest::fileSpellingsRoundTrip()
{
    const QStringList forms{
        QStringLiteral("[1]Sheet1!A1"),
        QStringLiteral("[1]Sheet1!$A$1:B2"),
        QStringLiteral("'[1]Q1 Sales'!A1"),
        QStringLiteral("[1]Sheet1:Sheet2!A1"),
        QStringLiteral("'[1]Q1 Sales:Sheet2'!A1:A3"),
        QStringLiteral("[2]Sheet1!A:A"),
        QStringLiteral("SUM([1]Sheet1!A1:A2)+[1]!Total"),
        QStringLiteral("[1]Sheet1!Local*2"),
        QStringLiteral("'[1]Q1 Sales'!Local"),
    };
    for (const QString &form : forms) {
        const ParseResult parsed = parseFormula(form);
        QVERIFY2(parsed.error.isEmpty() && parsed.root, qPrintable(form));
        QCOMPARE(nodeText(parsed.root), form);
    }
    const ParseResult ref = parseFormula(QStringLiteral("'[1]Q1 Sales:Sheet2'!A1"));
    QCOMPARE(ref.root->ref.book, 1);
    QCOMPARE(ref.root->ref.sheet, QStringLiteral("Q1 Sales"));
    QCOMPARE(ref.root->ref.sheetEnd, QStringLiteral("Sheet2"));
    QVERIFY(ref.root->ref.isExternal() && ref.root->ref.bookFile.isEmpty());
}

void CalcExtLinksTest::screenSpellingsRoundTrip()
{
    const QStringList forms{
        QStringLiteral("[Book2.xlsx]Sheet1!A1"),
        QStringLiteral("'/home/me/data/[Book2.xlsx]Sheet1'!A1:B2"),
        QStringLiteral("'C:\\Users\\me\\[Book2.xlsx]Q1 Sales'!A1"),
        QStringLiteral("'[My Book.xlsx]Sheet1'!A1"),
        QStringLiteral("[Book2.xlsx]!Total"),
        QStringLiteral("'/home/me/data/[Book2.xlsx]'!Total"),
        QStringLiteral("[Book2.xlsx]Sheet1:Sheet3!A1"),
    };
    for (const QString &form : forms) {
        const ParseResult parsed = parseFormula(form);
        QVERIFY2(parsed.error.isEmpty() && parsed.root, qPrintable(form));
        QCOMPARE(nodeText(parsed.root), form);
    }
    const ParseResult ref = parseFormula(QStringLiteral("'/home/me/data/[Book2.xlsx]Sheet1'!A1"));
    QCOMPARE(ref.root->ref.bookFile, QStringLiteral("/home/me/data/Book2.xlsx"));
    QCOMPARE(ref.root->ref.book, 0);
    // A sheet whose name merely holds brackets is a sheet of this workbook.
    const ParseResult local = parseFormula(QStringLiteral("'Data [1]'!A1"));
    QVERIFY(local.root && !local.root->ref.isExternal());
    QCOMPARE(local.root->ref.sheet, QStringLiteral("'Data [1]'"));
}

void CalcExtLinksTest::readsTheCache()
{
    Workbook book;
    book.addSheet(QStringLiteral("Local"));
    book.externalLinks.append(book2());
    QCOMPARE(put(book, 0, QStringLiteral("=[1]Sheet1!A1*2")), Value(20.0));
    QCOMPARE(put(book, 1, QStringLiteral("=SUM([1]Sheet1!A1:A2)")), Value(30.0));
    QCOMPARE(put(book, 2, QStringLiteral("=[1]Sheet1!B1&\"!\"")), Value(QStringLiteral("text!")));
    QCOMPARE(put(book, 3, QStringLiteral("=[1]Sheet1!C1")), Value(true));
    QVERIFY(isErr(put(book, 4, QStringLiteral("=[1]Sheet1!D1")), Err::NA));
    QCOMPARE(put(book, 5, QStringLiteral("=[1]Sheet1!Z9+1")), Value(1.0)); // a cell the cache lacks is blank
    QCOMPARE(put(book, 6, QStringLiteral("='[1]Q1 Sales'!A1")), Value(5.0));
    QCOMPARE(put(book, 7, QStringLiteral("=VLOOKUP(20,[1]Sheet1!A1:B2,1,FALSE)")), Value(20.0));
    QCOMPARE(formulaAt(book, 0), QStringLiteral("[1]Sheet1!A1*2"));
    QCOMPARE(formulaAt(book, 6), QStringLiteral("'[1]Q1 Sales'!A1"));
    // An external cell is not a dependency of this workbook: nothing to
    // reindex, nothing to cycle.
    QCOMPARE(put(book, 8, QStringLiteral("=SUM(A1:A2,A6:A8)")), Value(20.0 + 30.0 + 1.0 + 5.0 + 20.0));
}

void CalcExtLinksTest::anAbsentCacheIsRef()
{
    Workbook book;
    book.addSheet(QStringLiteral("Local"));
    book.externalLinks.append(book2());
    QVERIFY(isErr(put(book, 0, QStringLiteral("=[1]Sheet2!A1")), Err::Ref)); // a sheet of the book, no cache
    QVERIFY(isErr(put(book, 1, QStringLiteral("=[1]Nope!A1")), Err::Ref));   // not a sheet of the book
    QVERIFY(isErr(put(book, 2, QStringLiteral("=[2]Sheet1!A1")), Err::Ref)); // no such link
    QVERIFY(isErr(put(book, 3, QStringLiteral("=SUM([1]Sheet2!A1:A5)")), Err::Ref));
    // A sheet whose last refresh failed still answers with the cells it has
    // and is #REF! for the ones it lacks.
    ExternalLink failed = book2();
    failed.caches[0].refreshError = true;
    book.externalLinks[0] = failed;
    QCOMPARE(put(book, 4, QStringLiteral("=[1]Sheet1!A1")), Value(10.0));
    QVERIFY(isErr(put(book, 5, QStringLiteral("=[1]Sheet1!Z9")), Err::Ref));
}

void CalcExtLinksTest::typedSpellingsResolveToTheLink()
{
    Workbook book;
    book.addSheet(QStringLiteral("Local"));
    book.externalLinks.append(book2());
    QCOMPARE(put(book, 0, QStringLiteral("=[Book2.xlsx]Sheet1!A2")), Value(20.0));
    QCOMPARE(formulaAt(book, 0), QStringLiteral("[1]Sheet1!A2"));
    QCOMPARE(put(book, 1, QStringLiteral("=[book2.XLSX]Sheet1!A1+'[BOOK2.xlsx]Q1 Sales'!A1")), Value(15.0));
    QCOMPARE(book.externalLinks.size(), 1);
    // A workbook nothing links to yet gets a link of its own, without a cache.
    QVERIFY(isErr(put(book, 2, QStringLiteral("=[Book3.xlsx]Sheet1!A1")), Err::Ref));
    QCOMPARE(book.externalLinks.size(), 2);
    QCOMPARE(formulaAt(book, 2), QStringLiteral("[2]Sheet1!A1"));
    QCOMPARE(book.externalLinks.at(1).target, QStringLiteral("Book3.xlsx"));
    QVERIFY(book.externalLinks.at(1).modified);
    QVERIFY(book.externalLinks.at(1).sheetNames.isEmpty());
    // The same file typed again is the same link.
    put(book, 3, QStringLiteral("=[Book3.xlsx]Sheet1!B2"));
    QCOMPARE(book.externalLinks.size(), 2);
    // The screen shows the file's name.
    QCOMPARE(externalFormulaForDisplay(book, QStringLiteral("[2]Sheet1!A1+SUM([1]Sheet1!A1:A2)")),
             QStringLiteral("[Book3.xlsx]Sheet1!A1+SUM([Book2.xlsx]Sheet1!A1:A2)"));
    QCOMPARE(externalFormulaForDisplay(book, QStringLiteral("'[1]Q1 Sales'!A1")),
             QStringLiteral("'[Book2.xlsx]Q1 Sales'!A1"));
    QCOMPARE(book.cellFormula(0, 0, 0), QStringLiteral("[Book2.xlsx]Sheet1!A2")); // FORMULATEXT
    // A reference typed into a range name keeps the link's number too.
    RangeRef target = parseFormula(QStringLiteral("[Book2.xlsx]Sheet1!$A$1")).root->ref;
    book.defineName(QStringLiteral("Price"), target);
    QCOMPARE(rangeRefText(*book.namedRange(QStringLiteral("PRICE"))), QStringLiteral("[1]Sheet1!$A$1"));
    QCOMPARE(put(book, 4, QStringLiteral("=Price*3")), Value(30.0));
}

void CalcExtLinksTest::aLinkWithADirectoryShowsItOnScreen()
{
    Workbook book;
    book.addSheet(QStringLiteral("Local"));
    ExternalLink link = book2();
    link.target = QStringLiteral("file:///home/me/My%20Data/Book2.xlsx");
    book.externalLinks.append(link);
    QCOMPARE(externalLinkPath(link), QStringLiteral("/home/me/My Data/Book2.xlsx"));
    QCOMPARE(externalLinkDirectory(link), QStringLiteral("/home/me/My Data/"));
    QCOMPARE(externalLinkFileName(link), QStringLiteral("Book2.xlsx"));
    QCOMPARE(externalFormulaForDisplay(book, QStringLiteral("[1]Sheet1!A1")),
             QStringLiteral("'/home/me/My Data/[Book2.xlsx]Sheet1'!A1"));
    // Typed as shown, it is link 1; another directory is another workbook.
    QCOMPARE(put(book, 0, QStringLiteral("='/home/me/My Data/[Book2.xlsx]Sheet1'!A1")), Value(10.0));
    QCOMPARE(book.externalLinks.size(), 1);
    QVERIFY(isErr(put(book, 1, QStringLiteral("='/elsewhere/[Book2.xlsx]Sheet1'!A1")), Err::Ref));
    QCOMPARE(book.externalLinks.size(), 2);
    QCOMPARE(book.externalLinks.at(1).target, QStringLiteral("file:///elsewhere/Book2.xlsx"));
    QCOMPARE(externalTargetForPath(QStringLiteral("../data/My Book.xlsx")), QStringLiteral("../data/My%20Book.xlsx"));
    QCOMPARE(externalTargetForPath(QStringLiteral("C:\\Data\\Book2.xlsx")), QStringLiteral("file:///C:\\Data\\Book2.xlsx"));
    ExternalLink windows;
    windows.target = QStringLiteral("file:///C:\\Data\\Book2.xlsx");
    QCOMPARE(externalLinkPath(windows), QStringLiteral("C:\\Data\\Book2.xlsx"));
    QCOMPARE(externalLinkFileName(windows), QStringLiteral("Book2.xlsx"));
}

void CalcExtLinksTest::externalNamesComeFromTheCache()
{
    Workbook book;
    book.addSheet(QStringLiteral("Local"));
    ExternalLink link = book2();
    link.names = {{QStringLiteral("Total"), QStringLiteral("=Sheet1!$A$1"), -1},
                  {QStringLiteral("Second"), QStringLiteral("=Sheet1!$A$2"), 0},
                  {QStringLiteral("Rate"), QStringLiteral("=0.2"), -1}};
    book.externalLinks.append(link);
    QCOMPARE(put(book, 0, QStringLiteral("=[1]!Total*3")), Value(30.0));
    QCOMPARE(put(book, 1, QStringLiteral("=[1]Sheet1!Second")), Value(20.0));
    QCOMPARE(put(book, 2, QStringLiteral("=SUM([1]!total)")), Value(10.0));
    QVERIFY(isErr(put(book, 3, QStringLiteral("=[1]!Missing")), Err::Name));
    QVERIFY(isErr(put(book, 4, QStringLiteral("=[1]!Rate")), Err::Name)); // a constant is no reference here
    QCOMPARE(put(book, 5, QStringLiteral("=[Book2.xlsx]!Total")), Value(10.0));
    QCOMPARE(formulaAt(book, 5), QStringLiteral("[1]!Total"));
    QCOMPARE(externalFormulaForDisplay(book, QStringLiteral("[1]!Total")), QStringLiteral("[Book2.xlsx]!Total"));
}

void CalcExtLinksTest::spansOfAnotherWorkbook()
{
    Workbook book;
    book.addSheet(QStringLiteral("Local"));
    ExternalLink link = book2();
    ExternalSheetCache second;
    second.sheetId = 1;
    second.cells = {{keyOf(0, 0), 1000.0}};
    link.caches.insert(1, second);
    book.externalLinks.append(link);
    QCOMPARE(put(book, 0, QStringLiteral("=SUM([1]Sheet1:Sheet2!A1)")), Value(1010.0));
    QCOMPARE(put(book, 1, QStringLiteral("=SUM('[1]Sheet1:Q1 Sales'!A1)")), Value(1015.0));
    QCOMPARE(formulaAt(book, 1), QStringLiteral("SUM('[1]Sheet1:Q1 Sales'!A1)"));
    // Typed in the opposite order, it is written first sheet first.
    put(book, 2, QStringLiteral("=SUM([Book2.xlsx]Sheet2:Sheet1!A1)"));
    QCOMPARE(formulaAt(book, 2), QStringLiteral("SUM([1]Sheet1:Sheet2!A1)"));
    // Outside a function that takes 3-D references: #VALUE!.
    QVERIFY(isErr(put(book, 3, QStringLiteral("=[1]Sheet1:Sheet2!A1")), Err::Value));
}

void CalcExtLinksTest::sheetNamesOfThisWorkbookAreNotTheirs()
{
    Workbook book;
    book.addSheet(QStringLiteral("Sheet1"));
    book.addSheet(QStringLiteral("Other"));
    book.externalLinks.append(book2());
    book.setCellInput(0, at(0, 0), QStringLiteral("=[1]Sheet1!A1"));
    book.setCellInput(0, at(1, 0), QStringLiteral("=Sheet1!A1"));
    QVERIFY(renameSheet(book, 0, QStringLiteral("Renamed")));
    QCOMPARE(book.sheetAt(0).cellAt(at(0, 0))->formula, QStringLiteral("[1]Sheet1!A1"));
    QCOMPARE(book.sheetAt(0).cellAt(at(1, 0))->formula, QStringLiteral("Renamed!A1"));
    // Rows inserted on a sheet called the same do not move the other book's cells.
    book.setCellInput(1, at(0, 0), QStringLiteral("=[1]Renamed!A1"));
    applyStructureEdit(book, {StructureOp::InsertRows, 0, 0, 2});
    QCOMPARE(book.sheetAt(0).cellAt(at(2, 0))->formula, QStringLiteral("[1]Sheet1!A1"));
    QCOMPARE(std::get<double>(book.cellValue(0, 2, 0)), 10.0);
    QVERIFY(removeSheet(book, 0));
    QCOMPARE(book.sheetAt(0).cellAt(at(0, 0))->formula, QStringLiteral("[1]Renamed!A1"));
}

void CalcExtLinksTest::refreshReadsTheCellsFormulasUse()
{
    Workbook book;
    book.addSheet(QStringLiteral("Local"));
    book.externalLinks.append(book2());
    put(book, 0, QStringLiteral("=[1]Sheet1!A1"));
    put(book, 1, QStringLiteral("=SUM([1]Sheet1!A1:A2)"));
    put(book, 2, QStringLiteral("=[1]Sheet1!B1"));
    put(book, 3, QStringLiteral("=SUM([1]Sheet1:Sheet2!C3)"));
    put(book, 4, QStringLiteral("=[1]!Total+[1]Sheet2!Mine"));
    // The source: what the formulas read has changed.
    Workbook source;
    source.addSheet(QStringLiteral("Sheet1"));
    source.addSheet(QStringLiteral("Sheet2"));
    source.addSheet(QStringLiteral("Unused"));
    source.setCellInput(0, at(0, 0), QStringLiteral("100"));
    source.setCellInput(0, at(1, 0), QStringLiteral("200"));
    source.setCellInput(0, at(0, 1), QStringLiteral("changed"));
    source.setCellInput(0, at(5, 5), QStringLiteral("999")); // nobody reads F6
    source.setCellInput(0, at(2, 2), QStringLiteral("7"));
    source.setCellInput(1, at(2, 2), QStringLiteral("=Sheet1!C3*2"));
    source.setCellInput(1, at(0, 0), QStringLiteral("30"));
    source.setCellInput(2, at(0, 0), QStringLiteral("1"));
    RangeRef total;
    total.sheet = QStringLiteral("Sheet1");
    total.range = {at(0, 0), at(0, 0)};
    total.absRow0 = total.absCol0 = total.absRow1 = total.absCol1 = true;
    source.defineName(QStringLiteral("Total"), total);
    QList<DefinedName> scoped;
    scoped.append({QStringLiteral("Mine"), 1, QStringLiteral("Sheet2!$A$1"), nullptr, false, QString()});
    source.setDefinedNames(scoped);

    refreshExternalLink(book, 0, source);
    const ExternalLink &link = book.externalLinks.at(0);
    QCOMPARE(link.status, ExternalLink::Status::Ok);
    QVERIFY(link.modified);
    QCOMPARE(link.sheetNames, (QStringList{QStringLiteral("Sheet1"), QStringLiteral("Sheet2"), QStringLiteral("Unused")}));
    QCOMPARE(book.cellValue(0, 0, 0), Value(100.0));
    QCOMPARE(book.cellValue(0, 1, 0), Value(300.0));
    QCOMPARE(book.cellValue(0, 2, 0), Value(QStringLiteral("changed")));
    QCOMPARE(book.cellValue(0, 3, 0), Value(21.0)); // C3 of Sheet1 (7) and of Sheet2 (=C3*2 → 14)
    QCOMPARE(book.cellValue(0, 4, 0), Value(130.0)); // [1]!Total (100) + [1]Sheet2!Mine (30)
    // Only the cells the formulas refer to are cached, as Excel does.
    const ExternalSheetCache *first = link.cacheFor(0);
    QVERIFY(first != nullptr);
    QVERIFY(first->cells.contains(keyOf(0, 0)) && first->cells.contains(keyOf(1, 0)) && first->cells.contains(keyOf(0, 1)));
    QVERIFY(!first->cells.contains(keyOf(5, 5)));
    QVERIFY(link.cacheFor(2) == nullptr);
    QCOMPARE(link.names.size(), 2);
    QCOMPARE(link.names.at(0).name, QStringLiteral("Total"));
    QCOMPARE(link.names.at(0).refersTo, QStringLiteral("=Sheet1!$A$1"));
    QCOMPARE(link.names.at(1).sheetId, 1);
}

void CalcExtLinksTest::refreshWhenASheetIsMissingSaysSo()
{
    Workbook book;
    book.addSheet(QStringLiteral("Local"));
    book.externalLinks.append(book2());
    put(book, 0, QStringLiteral("=[1]Sheet1!A1"));
    put(book, 1, QStringLiteral("='[1]Q1 Sales'!A1"));
    Workbook source;
    source.addSheet(QStringLiteral("Sheet1"));
    source.setCellInput(0, at(0, 0), QStringLiteral("1"));
    refreshExternalLink(book, 0, source);
    QCOMPARE(book.externalLinks.at(0).status, ExternalLink::Status::SheetNotFound);
    QCOMPARE(book.cellValue(0, 0, 0), Value(1.0));
    QVERIFY(isErr(book.cellValue(0, 1, 0), Err::Ref));
    markExternalLinkMissing(book, 0);
    QCOMPARE(book.externalLinks.at(0).status, ExternalLink::Status::SourceNotFound);
}

void CalcExtLinksTest::changeSourceKeepsTheCacheUntilRefreshed()
{
    Workbook book;
    book.addSheet(QStringLiteral("Local"));
    book.externalLinks.append(book2());
    put(book, 0, QStringLiteral("=[1]Sheet1!A1"));
    setExternalLinkTarget(book, 0, QStringLiteral("file:///data/Book9.xlsx"));
    QCOMPARE(book.externalLinks.at(0).target, QStringLiteral("file:///data/Book9.xlsx"));
    QVERIFY(book.externalLinks.at(0).modified);
    QCOMPARE(book.externalLinks.at(0).status, ExternalLink::Status::NotUpdated);
    QCOMPARE(book.cellValue(0, 0, 0), Value(10.0));
    QCOMPARE(book.cellFormula(0, 0, 0), QStringLiteral("'/data/[Book9.xlsx]Sheet1'!A1"));
}

void CalcExtLinksTest::breakLinkTurnsFormulasIntoValues()
{
    Workbook book;
    book.addSheet(QStringLiteral("Local"));
    ExternalLink link = book2();
    link.names = {{QStringLiteral("Total"), QStringLiteral("=Sheet1!$A$1"), -1}};
    book.externalLinks.append(link);
    put(book, 0, QStringLiteral("=[1]Sheet1!A1*2"));
    put(book, 1, QStringLiteral("=A1+SUM([1]Sheet1!A1:A2)"));
    put(book, 2, QStringLiteral("=[1]!Total+1"));
    put(book, 3, QStringLiteral("=SUM(A1:A2)")); // reads cells, not the link
    put(book, 4, QStringLiteral("=1+1"));
    RangeRef target = parseFormula(QStringLiteral("[1]Sheet1!$A$1")).root->ref;
    book.defineName(QStringLiteral("External"), target);
    put(book, 5, QStringLiteral("=External*2"));
    QCOMPARE(book.cellValue(0, 5, 0), Value(20.0));

    QVERIFY(breakExternalLink(book, 0));
    QVERIFY(book.externalLinks.isEmpty());
    QCOMPARE(book.cellValue(0, 0, 0), Value(20.0));
    QCOMPARE(book.cellValue(0, 1, 0), Value(50.0));
    QCOMPARE(book.cellValue(0, 2, 0), Value(11.0));
    QCOMPARE(book.cellValue(0, 5, 0), Value(20.0)); // used the link through a name: its value stays
    for (const qint32 row : {0, 1, 2, 5}) {
        QVERIFY2(formulaAt(book, row).isEmpty(), qPrintable(QString::number(row)));
    }
    QCOMPARE(formulaAt(book, 3), QStringLiteral("SUM(A1:A2)"));
    QCOMPARE(formulaAt(book, 4), QStringLiteral("1+1"));
    // The name no longer points anywhere.
    QVERIFY(!book.namedRange(QStringLiteral("EXTERNAL")).has_value());
    QVERIFY(isErr(put(book, 6, QStringLiteral("=External")), Err::Ref));
    QVERIFY(!breakExternalLink(book, 0));
}

void CalcExtLinksTest::breakLinkRenumbersTheLaterLinks()
{
    Workbook book;
    book.addSheet(QStringLiteral("Local"));
    book.externalLinks.append(book2());
    ExternalLink other = book2();
    other.target = QStringLiteral("Book3.xlsx");
    other.caches[0].cells[keyOf(0, 0)] = 77.0;
    ExternalLink third = book2();
    third.target = QStringLiteral("Book4.xlsx");
    third.caches[0].cells[keyOf(0, 0)] = 88.0;
    third.names = {{QStringLiteral("Total"), QStringLiteral("=Sheet1!$A$1"), -1}};
    book.externalLinks.append(other);
    book.externalLinks.append(third);
    put(book, 0, QStringLiteral("=[1]Sheet1!A1"));
    put(book, 1, QStringLiteral("=[2]Sheet1!A1"));
    put(book, 2, QStringLiteral("=[3]Sheet1!A1+[3]!Total"));
    RangeRef target = parseFormula(QStringLiteral("[3]Sheet1!$A$1")).root->ref;
    book.defineName(QStringLiteral("Last"), target);

    QVERIFY(breakExternalLink(book, 0));
    QCOMPARE(book.externalLinks.size(), 2);
    QCOMPARE(book.externalLinks.at(0).target, QStringLiteral("Book3.xlsx"));
    QCOMPARE(book.externalLinks.at(1).target, QStringLiteral("Book4.xlsx"));
    QVERIFY(formulaAt(book, 0).isEmpty());
    QCOMPARE(formulaAt(book, 1), QStringLiteral("[1]Sheet1!A1"));
    QCOMPARE(formulaAt(book, 2), QStringLiteral("[2]Sheet1!A1+[2]!Total"));
    QCOMPARE(book.cellValue(0, 0, 0), Value(10.0));
    QCOMPARE(book.cellValue(0, 1, 0), Value(77.0));
    QCOMPARE(book.cellValue(0, 2, 0), Value(176.0));
    QCOMPARE(rangeRefText(*book.namedRange(QStringLiteral("LAST"))), QStringLiteral("[2]Sheet1!$A$1"));
}

void CalcExtLinksTest::breakLinkKeepsArraysAndSpillsAsValues()
{
    Workbook book;
    book.addSheet(QStringLiteral("Local"));
    ExternalLink link = book2();
    link.caches[0].cells[keyOf(2, 0)] = 30.0;
    book.externalLinks.append(link);
    // A spilling formula over three cells of the cache.
    book.setCellInput(0, at(0, 2), QStringLiteral("=[1]Sheet1!A1:A3*2"));
    QCOMPARE(book.cellValue(0, 0, 2), Value(20.0));
    QCOMPARE(book.cellValue(0, 1, 2), Value(40.0));
    QCOMPARE(book.cellValue(0, 2, 2), Value(60.0));
    // A Ctrl+Shift+Enter block.
    book.installArrayFormula(0, {at(0, 4), at(2, 4)}, parseFormula(QStringLiteral("[1]Sheet1!A1:A3+1")).root,
                             QStringLiteral("[1]Sheet1!A1:A3+1"));
    QCOMPARE(book.cellValue(0, 2, 4), Value(31.0));
    QVERIFY(breakExternalLink(book, 0));
    for (qint32 row = 0; row < 3; ++row) {
        QVERIFY2(book.sheetAt(0).cellAt(at(row, 2)) != nullptr && book.sheetAt(0).cellAt(at(row, 2))->formula.isEmpty(),
                 qPrintable(QString::number(row)));
        QVERIFY(book.sheetAt(0).cellAt(at(row, 4)) != nullptr && book.sheetAt(0).cellAt(at(row, 4))->formula.isEmpty());
    }
    QCOMPARE(book.cellValue(0, 0, 2), Value(20.0));
    QCOMPARE(book.cellValue(0, 1, 2), Value(40.0));
    QCOMPARE(book.cellValue(0, 2, 2), Value(60.0));
    QCOMPARE(book.cellValue(0, 0, 4), Value(11.0));
    QCOMPARE(book.cellValue(0, 1, 4), Value(21.0));
    QCOMPARE(book.cellValue(0, 2, 4), Value(31.0));
    QVERIFY(!book.arrayBlockAt(0, at(0, 4)).has_value());
}

QTEST_GUILESS_MAIN(CalcExtLinksTest)
#include "tst_calc_extlinks.moc"
