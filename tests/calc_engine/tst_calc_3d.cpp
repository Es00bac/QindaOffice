// SPDX-License-Identifier: GPL-3.0-or-later
// 3-D references (M103, D-119): Sheet1:Sheet3!A1 and its quoted, absolute,
// range and whole-column forms — parsed, printed as Excel prints them,
// evaluated in the functions Excel allows them in and refused (#VALUE!)
// everywhere else, dependency-tracked across every sheet of the span, kept in
// step with sheet inserts, moves, deletions and renames, and used in names.
// Every expectation is worked by hand.

#include "parser.h"
#include "sheet.h"
#include "structure.h"
#include "workbook.h"

#include <QtTest>

#include <cmath>

using namespace QindaOffice::Calc;

namespace {

CellAddr at(qint32 row, qint32 col)
{
    return {row, col};
}

Value valueOf(Workbook &book, qint32 sheet, const QString &a1)
{
    const ParseResult parsed = parseFormula(a1);
    const CellAddr addr = parsed.root->ref.range.topLeft;
    return book.cellValue(sheet, addr.row, addr.col);
}

QString formulaOf(Workbook &book, qint32 sheet, const QString &a1)
{
    const ParseResult parsed = parseFormula(a1);
    const Cell *cell = book.sheetAt(sheet).cellAt(parsed.root->ref.range.topLeft);
    return cell != nullptr ? cell->formula : QString();
}

double number(Workbook &book, qint32 sheet, const QString &a1)
{
    return toNumber(valueOf(book, sheet, a1)).value_or(-12345);
}

// Four sheets: Sheet1..Sheet3 hold data and Summary reads them.
//   A1:  1 / 2 / 3                       (Sheet1 / Sheet2 / Sheet3; A2 blank)
//   B1:B2: 10,20 / 30,40 / 50,60
//   C1:C2: 1,"x" / 2,TRUE / 3,blank      (for the *A functions)
void fill(Workbook &book)
{
    book.addSheet(QStringLiteral("Sheet1"));
    book.addSheet(QStringLiteral("Sheet2"));
    book.addSheet(QStringLiteral("Sheet3"));
    book.addSheet(QStringLiteral("Summary"));
    for (qint32 sheet = 0; sheet < 3; ++sheet) {
        book.setCellInput(sheet, at(0, 0), QString::number(sheet + 1));
        book.setCellInput(sheet, at(0, 1), QString::number(10 + sheet * 20));
        book.setCellInput(sheet, at(1, 1), QString::number(20 + sheet * 20));
    }
    book.setCellInput(0, at(0, 2), QStringLiteral("1"));
    book.setCellInput(0, at(1, 2), QStringLiteral("x"));
    book.setCellInput(1, at(0, 2), QStringLiteral("2"));
    book.setCellInput(1, at(1, 2), QStringLiteral("TRUE"));
    book.setCellInput(2, at(0, 2), QStringLiteral("3"));
}

void put(Workbook &book, const QString &a1, const QString &input)
{
    const ParseResult parsed = parseFormula(a1);
    book.setCellInput(3, parsed.root->ref.range.topLeft, input);
}

} // namespace

class Calc3dTest : public QObject {
    Q_OBJECT
private slots:
    void parsesAndPrintsEveryForm();
    void sameSheetEndsAreOneSheet();
    void allowedFunctionsAggregateAcrossTheSpan();
    void otherFunctionsAndBareReferencesAreValueErrors();
    void missingEndSheetIsRef();
    void aSpanAcrossManySheetsAndQuotedNames();
    void dependenciesCoverEverySheetOfTheSpan();
    void insertingBetweenTheEndsAddsTheSheet();
    void movingSheetsChangesTheSpan();
    void movingAnEndSheetPastTheOtherPutsFirstFirst();
    void deletingEndSheetsShrinksTheSpan();
    void deletingAllOfASpanIsRef();
    void renamingAnEndSheetUpdatesTheText();
    void rowAndColumnEditsLeaveSpansAlone();
    void fillingShiftsRelativeAxesOnly();
    void namesCanBeSpans();
    void aSpanThatReachesItsOwnCellIsCircular();
    void hiddenSheetsAreInTheSpan();
};

void Calc3dTest::parsesAndPrintsEveryForm()
{
    const QStringList forms{
        QStringLiteral("SUM(Sheet1:Sheet3!A1)"),
        QStringLiteral("SUM(Sheet1:Sheet3!$A$1:B5)"),
        QStringLiteral("SUM('Jan 2026:Dec 2026'!B2)"),
        QStringLiteral("SUM('Sheet1:My Sheet'!A1:A9)"),
        QStringLiteral("SUM(Sheet1:Sheet3!A:A)"),
        QStringLiteral("SUM(Sheet1:Sheet3!2:3)"),
        QStringLiteral("AVERAGE(Sheet1:Sheet3!A1,Sheet1:Sheet3!B1,4)"),
        QStringLiteral("SUM('2019:2021'!A1)"),
    };
    for (const QString &form : forms) {
        const ParseResult parsed = parseFormula(form);
        QVERIFY2(parsed.error.isEmpty() && parsed.root, qPrintable(form));
        QCOMPARE(nodeText(parsed.root), form);
    }
    // The reference node itself: both ends, plain and unquoted.
    const ParseResult quoted = parseFormula(QStringLiteral("'Jan 2026:Dec 2026'!B2"));
    QVERIFY(quoted.root && quoted.root->kind == Node::Kind::Ref);
    QCOMPARE(quoted.root->ref.sheet, QStringLiteral("Jan 2026"));
    QCOMPARE(quoted.root->ref.sheetEnd, QStringLiteral("Dec 2026"));
    QVERIFY(quoted.root->ref.isSpan());
    // Quotes are written once, round both names, when either needs them.
    const ParseResult mixed = parseFormula(QStringLiteral("Sheet1:'My Sheet'!A1"));
    QVERIFY2(mixed.error.isEmpty(), "a quoted end after an unquoted one");
    const ParseResult apostrophe = parseFormula(QStringLiteral("'Bob''s:Sheet3'!A1"));
    QVERIFY(apostrophe.root);
    QCOMPARE(apostrophe.root->ref.sheet, QStringLiteral("Bob's"));
    QCOMPARE(nodeText(apostrophe.root), QStringLiteral("'Bob''s:Sheet3'!A1"));
    // A cell range before the colon is still a range, never a span.
    const ParseResult range = parseFormula(QStringLiteral("SUM(A1:B2)"));
    QVERIFY(range.root && !range.root->args.first()->ref.isSpan());
}

void Calc3dTest::sameSheetEndsAreOneSheet()
{
    const ParseResult parsed = parseFormula(QStringLiteral("Sheet1:sheet1!A1"));
    QVERIFY(parsed.root && !parsed.root->ref.isSpan());
    QCOMPARE(nodeText(parsed.root), QStringLiteral("Sheet1!A1"));
}

void Calc3dTest::allowedFunctionsAggregateAcrossTheSpan()
{
    Workbook book;
    fill(book);
    // Values 1, 2, 3 (numbers) in A1 of the three sheets.
    const QList<QPair<QString, double>> numeric{
        {QStringLiteral("SUM(Sheet1:Sheet3!A1)"), 6},
        {QStringLiteral("AVERAGE(Sheet1:Sheet3!A1)"), 2},
        {QStringLiteral("COUNT(Sheet1:Sheet3!A1)"), 3},
        {QStringLiteral("COUNTA(Sheet1:Sheet3!A1)"), 3},
        {QStringLiteral("MAX(Sheet1:Sheet3!A1)"), 3},
        {QStringLiteral("MIN(Sheet1:Sheet3!A1)"), 1},
        {QStringLiteral("PRODUCT(Sheet1:Sheet3!A1)"), 6},
        {QStringLiteral("STDEV(Sheet1:Sheet3!A1)"), 1},
        {QStringLiteral("STDEV.S(Sheet1:Sheet3!A1)"), 1},
        {QStringLiteral("STDEVP(Sheet1:Sheet3!A1)"), std::sqrt(2.0 / 3.0)},
        {QStringLiteral("STDEV.P(Sheet1:Sheet3!A1)"), std::sqrt(2.0 / 3.0)},
        {QStringLiteral("VAR(Sheet1:Sheet3!A1)"), 1},
        {QStringLiteral("VAR.S(Sheet1:Sheet3!A1)"), 1},
        {QStringLiteral("VARP(Sheet1:Sheet3!A1)"), 2.0 / 3.0},
        {QStringLiteral("VAR.P(Sheet1:Sheet3!A1)"), 2.0 / 3.0},
        // A range on every sheet, and the sheet's own neighbours mixed in.
        {QStringLiteral("SUM(Sheet1:Sheet3!B1:B2)"), 210},
        {QStringLiteral("AVERAGE(Sheet1:Sheet3!B1:B2)"), 35},
        {QStringLiteral("COUNT(Sheet1:Sheet3!B1:B2)"), 6},
        {QStringLiteral("MAX(Sheet1:Sheet3!B1:B2)"), 60},
        {QStringLiteral("MIN(Sheet1:Sheet3!B1:B2)"), 10},
        {QStringLiteral("PRODUCT(Sheet1:Sheet3!A1:A2)"), 6},
        {QStringLiteral("SUM(Sheet1:Sheet3!A1,10)"), 16},
        {QStringLiteral("SUM(Sheet1:Sheet3!A1,Sheet2:Sheet3!A1)"), 11},
        // The *A functions count text as 0 and TRUE as 1 in references:
        // C1:C2 on the three sheets is 1, "x", 2, TRUE, 3 → 1, 0, 2, 1, 3.
        {QStringLiteral("COUNTA(Sheet1:Sheet3!C1:C2)"), 5},
        {QStringLiteral("AVERAGEA(Sheet1:Sheet3!C1:C2)"), 7.0 / 5.0},
        {QStringLiteral("MAXA(Sheet1:Sheet3!C1:C2)"), 3},
        {QStringLiteral("MINA(Sheet1:Sheet3!C1:C2)"), 0},
        {QStringLiteral("VARA(Sheet1:Sheet3!C1:C2)"), 1.3},
        {QStringLiteral("STDEVA(Sheet1:Sheet3!C1:C2)"), std::sqrt(1.3)},
        {QStringLiteral("VARPA(Sheet1:Sheet3!C1:C2)"), 1.04},
        {QStringLiteral("STDEVPA(Sheet1:Sheet3!C1:C2)"), std::sqrt(1.04)},
    };
    qint32 row = 0;
    for (const auto &[formula, expected] : numeric) {
        book.setCellInput(3, at(row, 3), QLatin1Char('=') + formula);
        const Value value = book.cellValue(3, row, 3);
        QVERIFY2(isNumber(value), qPrintable(formula + QStringLiteral(" gave ") + toText(value)));
        QVERIFY2(std::abs(std::get<double>(value) - expected) < 1e-9,
                 qPrintable(formula + QStringLiteral(" gave ") + toText(value)));
        ++row;
    }
}

void Calc3dTest::otherFunctionsAndBareReferencesAreValueErrors()
{
    Workbook book;
    fill(book);
    const QStringList refused{
        QStringLiteral("=Sheet1:Sheet3!A1"),
        QStringLiteral("=Sheet1:Sheet3!A1+1"),
        QStringLiteral("=-Sheet1:Sheet3!A1"),
        QStringLiteral("=ROUND(Sheet1:Sheet3!A1,0)"),
        QStringLiteral("=COUNTIF(Sheet1:Sheet3!A1:A2,\"x\")"),
        QStringLiteral("=SUMIF(Sheet1:Sheet3!A1:A2,\">1\")"),
        QStringLiteral("=VLOOKUP(2,Sheet1:Sheet3!A1:B2,1,FALSE)"),
        QStringLiteral("=INDEX(Sheet1:Sheet3!A1:A2,1)"),
        QStringLiteral("=ROWS(Sheet1:Sheet3!A1:A2)"),
        QStringLiteral("=MEDIAN(Sheet1:Sheet3!A1)"),
        QStringLiteral("=SUBTOTAL(9,Sheet1:Sheet3!A1)"),
        QStringLiteral("=SUMPRODUCT(Sheet1:Sheet3!A1:A2)"),
        QStringLiteral("=INDIRECT(\"Sheet1:Sheet3!A1\")"),
    };
    qint32 row = 0;
    for (const QString &formula : refused) {
        book.setCellInput(3, at(row, 0), formula);
        const Value value = book.cellValue(3, row, 0);
        const Err expected = formula.startsWith(QLatin1String("=INDIRECT")) ? Err::Ref : Err::Value;
        QVERIFY2(std::holds_alternative<Err>(value) && std::get<Err>(value) == expected,
                 qPrintable(formula + QStringLiteral(" gave ") + toText(value)));
        ++row;
    }
    // The error travels through an outer function like any other.
    book.setCellInput(3, at(20, 0), QStringLiteral("=IFERROR(ROUND(Sheet1:Sheet3!A1,0),\"refused\")"));
    QCOMPARE(valueOf(book, 3, QStringLiteral("A21")), Value(QStringLiteral("refused")));
}

void Calc3dTest::missingEndSheetIsRef()
{
    Workbook book;
    fill(book);
    book.setCellInput(3, at(0, 0), QStringLiteral("=SUM(Sheet1:Nowhere!A1)"));
    QVERIFY(std::holds_alternative<Err>(book.cellValue(3, 0, 0)));
    QCOMPARE(std::get<Err>(book.cellValue(3, 0, 0)), Err::Ref);
}

void Calc3dTest::aSpanAcrossManySheetsAndQuotedNames()
{
    Workbook book;
    const QStringList months{QStringLiteral("Jan 2026"), QStringLiteral("Feb 2026"), QStringLiteral("Mar 2026"),
                             QStringLiteral("Apr 2026")};
    for (qint32 i = 0; i < months.size(); ++i) {
        book.addSheet(months.at(i));
        book.setCellInput(i, at(1, 1), QString::number((i + 1) * 100));
    }
    book.addSheet(QStringLiteral("Year"));
    book.setCellInput(4, at(0, 0), QStringLiteral("=SUM('Jan 2026:Apr 2026'!B2)"));
    QCOMPARE(number(book, 4, QStringLiteral("A1")), 1000.0);
    book.setCellInput(4, at(1, 0), QStringLiteral("=SUM('Feb 2026:Mar 2026'!B2)"));
    QCOMPARE(number(book, 4, QStringLiteral("A2")), 500.0);
    QCOMPARE(formulaOf(book, 4, QStringLiteral("A2")), QStringLiteral("SUM('Feb 2026:Mar 2026'!B2)"));
}

void Calc3dTest::dependenciesCoverEverySheetOfTheSpan()
{
    Workbook book;
    fill(book);
    put(book, QStringLiteral("A1"), QStringLiteral("=SUM(Sheet1:Sheet3!A1)"));
    QCOMPARE(number(book, 3, QStringLiteral("A1")), 6.0);
    // The middle sheet changes: the sum follows without any reindex.
    book.setCellInput(1, at(0, 0), QStringLiteral("20"));
    QCOMPARE(number(book, 3, QStringLiteral("A1")), 24.0);
    // So do the end sheets, and a formula there that feeds the sum.
    book.setCellInput(2, at(0, 0), QStringLiteral("=Sheet1!A1*100"));
    QCOMPARE(number(book, 3, QStringLiteral("A1")), 121.0);
    book.setCellInput(0, at(0, 0), QStringLiteral("2"));
    QCOMPARE(number(book, 3, QStringLiteral("A1")), 222.0);
    // A sheet outside the span does not feed it.
    book.setCellInput(3, at(5, 5), QStringLiteral("500"));
    QCOMPARE(number(book, 3, QStringLiteral("A1")), 222.0);
}

void Calc3dTest::insertingBetweenTheEndsAddsTheSheet()
{
    Workbook book;
    fill(book);
    put(book, QStringLiteral("A1"), QStringLiteral("=SUM(Sheet1:Sheet3!A1)"));
    QCOMPARE(number(book, 3, QStringLiteral("A1")), 6.0);
    // A new sheet between Sheet2 and Sheet3 is in the span.
    QVERIFY(insertSheetAt(book, 2, QStringLiteral("Extra")));
    QCOMPARE(book.sheetName(2), QStringLiteral("Extra"));
    book.setCellInput(2, at(0, 0), QStringLiteral("100"));
    const qint32 summary = book.sheetIndex(QStringLiteral("Summary"));
    QCOMPARE(number(book, summary, QStringLiteral("A1")), 106.0);
    QCOMPARE(formulaOf(book, summary, QStringLiteral("A1")), QStringLiteral("SUM(Sheet1:Sheet3!A1)"));
    // Before the first end sheet and after the last one: outside it.
    QVERIFY(insertSheetAt(book, 0, QStringLiteral("Before")));
    QVERIFY(insertSheetAt(book, book.sheetIndex(QStringLiteral("Sheet3")) + 1, QStringLiteral("After")));
    book.setCellInput(0, at(0, 0), QStringLiteral("1000"));
    book.setCellInput(book.sheetIndex(QStringLiteral("After")), at(0, 0), QStringLiteral("1000"));
    QCOMPARE(number(book, book.sheetIndex(QStringLiteral("Summary")), QStringLiteral("A1")), 106.0);
    // A taken name is refused.
    QVERIFY(!insertSheetAt(book, 1, QStringLiteral("Sheet2")));
}

void Calc3dTest::movingSheetsChangesTheSpan()
{
    Workbook book;
    fill(book);
    put(book, QStringLiteral("A1"), QStringLiteral("=SUM(Sheet1:Sheet3!A1)"));
    // The middle sheet leaves for after Summary: out of the span.
    QVERIFY(moveSheet(book, 1, 3));
    QCOMPARE(book.sheetName(3), QStringLiteral("Sheet2"));
    const qint32 summary = book.sheetIndex(QStringLiteral("Summary"));
    QCOMPARE(number(book, summary, QStringLiteral("A1")), 4.0);
    // ... and back between the ends: in again.
    QVERIFY(moveSheet(book, 3, 1));
    QCOMPARE(number(book, book.sheetIndex(QStringLiteral("Summary")), QStringLiteral("A1")), 6.0);
    // The sheet after the last end moved in between: the span takes it.
    QVERIFY(moveSheet(book, book.sheetIndex(QStringLiteral("Summary")), 1));
    // Summary (holding the formula) now lies inside the span: a cycle.
    const qint32 where = book.sheetIndex(QStringLiteral("Summary"));
    QCOMPARE(std::get<Err>(book.cellValue(where, 0, 0)), Err::Circular);
}

void Calc3dTest::movingAnEndSheetPastTheOtherPutsFirstFirst()
{
    Workbook book;
    fill(book);
    put(book, QStringLiteral("A1"), QStringLiteral("=SUM(Sheet1:Sheet3!A1)"));
    // Sheet1, the first end, moves past Summary: the span is now Sheet3
    // (position 1) to Sheet1 (position 3) — Sheet3, Summary, Sheet1.
    QVERIFY(moveSheet(book, 0, 3));
    const qint32 summary = book.sheetIndex(QStringLiteral("Summary"));
    QCOMPARE(formulaOf(book, summary, QStringLiteral("A1")), QStringLiteral("SUM(Sheet3:Sheet1!A1)"));
    // Summary lies between them now, so the sum reaches its own cell.
    QCOMPARE(std::get<Err>(book.cellValue(summary, 0, 0)), Err::Circular);
    // The first end moving to just before the second keeps a two-sheet span.
    Workbook other;
    fill(other);
    put(other, QStringLiteral("A1"), QStringLiteral("=SUM(Sheet1:Sheet3!A1)"));
    QVERIFY(moveSheet(other, 0, 1)); // Sheet2, Sheet1, Sheet3, Summary: Sheet2 is out
    QCOMPARE(number(other, 3, QStringLiteral("A1")), 4.0);
    QVERIFY(moveSheet(other, 1, 2)); // Sheet2, Sheet3, Sheet1, Summary
    QCOMPARE(formulaOf(other, 3, QStringLiteral("A1")), QStringLiteral("SUM(Sheet3:Sheet1!A1)"));
    QCOMPARE(number(other, 3, QStringLiteral("A1")), 4.0);
}

void Calc3dTest::deletingEndSheetsShrinksTheSpan()
{
    Workbook book;
    fill(book);
    put(book, QStringLiteral("A1"), QStringLiteral("=SUM(Sheet1:Sheet3!A1)"));
    put(book, QStringLiteral("A2"), QStringLiteral("=SUM(Sheet2:Sheet3!A1)"));
    // A middle sheet leaves without touching the text.
    {
        Workbook middle;
        fill(middle);
        middle.setCellInput(3, at(0, 0), QStringLiteral("=SUM(Sheet1:Sheet3!A1)"));
        QVERIFY(removeSheet(middle, 1));
        QCOMPARE(formulaOf(middle, 2, QStringLiteral("A1")), QStringLiteral("SUM(Sheet1:Sheet3!A1)"));
        QCOMPARE(number(middle, 2, QStringLiteral("A1")), 4.0);
    }
    // The first end sheet goes: the span starts one sheet further in.
    QVERIFY(removeSheet(book, 0));
    qint32 summary = book.sheetIndex(QStringLiteral("Summary"));
    QCOMPARE(formulaOf(book, summary, QStringLiteral("A1")), QStringLiteral("SUM(Sheet2:Sheet3!A1)"));
    QCOMPARE(number(book, summary, QStringLiteral("A1")), 5.0);
    // The last end sheet goes: it ends one sheet earlier, and a span left on
    // a single sheet is that sheet's ordinary reference.
    QVERIFY(removeSheet(book, book.sheetIndex(QStringLiteral("Sheet3"))));
    summary = book.sheetIndex(QStringLiteral("Summary"));
    QCOMPARE(formulaOf(book, summary, QStringLiteral("A1")), QStringLiteral("SUM(Sheet2!A1)"));
    QCOMPARE(number(book, summary, QStringLiteral("A1")), 2.0);
    QCOMPARE(formulaOf(book, summary, QStringLiteral("A2")), QStringLiteral("SUM(Sheet2!A1)"));
}

void Calc3dTest::deletingAllOfASpanIsRef()
{
    Workbook book;
    fill(book);
    put(book, QStringLiteral("A1"), QStringLiteral("=SUM(Sheet1:Sheet3!A1)"));
    QVERIFY(removeSheet(book, 0));
    QVERIFY(removeSheet(book, 0));
    QVERIFY(removeSheet(book, 0)); // Sheet3, the last of the span
    QCOMPARE(book.sheetCount(), 1);
    const Value value = book.cellValue(0, 0, 0);
    QVERIFY(std::holds_alternative<Err>(value));
    QCOMPARE(std::get<Err>(value), Err::Ref);
    QCOMPARE(formulaOf(book, 0, QStringLiteral("A1")), QStringLiteral("SUM(#REF!)"));
}

void Calc3dTest::renamingAnEndSheetUpdatesTheText()
{
    Workbook book;
    fill(book);
    put(book, QStringLiteral("A1"), QStringLiteral("=SUM(Sheet1:Sheet3!A1)"));
    QVERIFY(renameSheet(book, 0, QStringLiteral("Q1 Data")));
    QCOMPARE(formulaOf(book, 3, QStringLiteral("A1")), QStringLiteral("SUM('Q1 Data:Sheet3'!A1)"));
    QCOMPARE(number(book, 3, QStringLiteral("A1")), 6.0);
    QVERIFY(renameSheet(book, 2, QStringLiteral("Last")));
    QCOMPARE(formulaOf(book, 3, QStringLiteral("A1")), QStringLiteral("SUM('Q1 Data:Last'!A1)"));
    QVERIFY(renameSheet(book, 0, QStringLiteral("First")));
    QVERIFY(renameSheet(book, 2, QStringLiteral("Third")));
    QCOMPARE(formulaOf(book, 3, QStringLiteral("A1")), QStringLiteral("SUM(First:Third!A1)"));
    // A middle sheet's rename leaves the text alone.
    QVERIFY(renameSheet(book, 1, QStringLiteral("Middle")));
    QCOMPARE(formulaOf(book, 3, QStringLiteral("A1")), QStringLiteral("SUM(First:Third!A1)"));
    QCOMPARE(number(book, 3, QStringLiteral("A1")), 6.0);
}

void Calc3dTest::rowAndColumnEditsLeaveSpansAlone()
{
    Workbook book;
    fill(book);
    put(book, QStringLiteral("A1"), QStringLiteral("=SUM(Sheet1:Sheet3!A1)"));
    // Rows inserted above A1 on a sheet of the span, and on the first end
    // sheet: the reference names the same cells on every sheet it reaches.
    applyStructureEdit(book, {StructureOp::InsertRows, 1, 0, 2});
    applyStructureEdit(book, {StructureOp::InsertRows, 0, 0, 1});
    applyStructureEdit(book, {StructureOp::InsertColumns, 3, 0, 1});
    const qint32 summary = book.sheetIndex(QStringLiteral("Summary"));
    QCOMPARE(formulaOf(book, summary, QStringLiteral("B1")), QStringLiteral("SUM(Sheet1:Sheet3!A1)"));
}

void Calc3dTest::fillingShiftsRelativeAxesOnly()
{
    const ParseResult parsed = parseFormula(QStringLiteral("SUM(Sheet1:Sheet3!A1,Sheet1:Sheet3!$B$2,Sheet1:Sheet3!C$3)"));
    QCOMPARE(nodeText(shiftNode(parsed.root, 2, 1)),
             QStringLiteral("SUM(Sheet1:Sheet3!B3,Sheet1:Sheet3!$B$2,Sheet1:Sheet3!D$3)"));
}

void Calc3dTest::namesCanBeSpans()
{
    Workbook book;
    fill(book);
    RangeRef target;
    target.sheet = QStringLiteral("Sheet1");
    target.sheetEnd = QStringLiteral("Sheet3");
    target.range = {at(0, 0), at(0, 0)};
    target.absRow0 = target.absCol0 = target.absRow1 = target.absCol1 = true;
    book.defineName(QStringLiteral("FirstCells"), target);
    QCOMPARE(rangeRefText(target), QStringLiteral("Sheet1:Sheet3!$A$1"));
    put(book, QStringLiteral("A1"), QStringLiteral("=SUM(FirstCells)"));
    QCOMPARE(number(book, 3, QStringLiteral("A1")), 6.0);
    // The name feeds the dependency index across the span too.
    book.setCellInput(1, at(0, 0), QStringLiteral("50"));
    QCOMPARE(number(book, 3, QStringLiteral("A1")), 54.0);
    // Used where no function takes it, the name is #VALUE!.
    put(book, QStringLiteral("A2"), QStringLiteral("=FirstCells"));
    QCOMPARE(std::get<Err>(valueOf(book, 3, QStringLiteral("A2"))), Err::Value);
    // A formula name whose body is a span works the same way.
    QList<DefinedName> defined;
    defined.append({QStringLiteral("Cells"), -1, QStringLiteral("Sheet1:Sheet3!$A$1"), nullptr, false, QString()});
    book.setDefinedNames(defined);
    put(book, QStringLiteral("A3"), QStringLiteral("=MAX(Cells)"));
    QCOMPARE(number(book, 3, QStringLiteral("A3")), 50.0);
    // Renaming an end sheet renames it in the name.
    QVERIFY(renameSheet(book, 0, QStringLiteral("North")));
    QCOMPARE(rangeRefText(*book.namedRange(QStringLiteral("FIRSTCELLS"))), QStringLiteral("North:Sheet3!$A$1"));
    QCOMPARE(book.definedNames().first().formula, QStringLiteral("North:Sheet3!$A$1"));
    QCOMPARE(number(book, 3, QStringLiteral("A3")), 50.0);
}

void Calc3dTest::aSpanThatReachesItsOwnCellIsCircular()
{
    Workbook book;
    fill(book);
    book.setCellInput(1, at(0, 0), QStringLiteral("=SUM(Sheet1:Sheet3!A1)")); // Sheet2!A1 is in the span
    QCOMPARE(book.cellValue(1, 0, 0), Value(Err::Circular));
    book.setCellInput(1, at(0, 0), QStringLiteral("=SUM(Sheet1:Sheet3!D1)"));
    QCOMPARE(number(book, 1, QStringLiteral("A1")), 0.0);
}

void Calc3dTest::hiddenSheetsAreInTheSpan()
{
    Workbook book;
    fill(book);
    book.sheetAt(1).setHidden(true);
    put(book, QStringLiteral("A1"), QStringLiteral("=SUM(Sheet1:Sheet3!A1)"));
    QCOMPARE(number(book, 3, QStringLiteral("A1")), 6.0);
}

QTEST_GUILESS_MAIN(Calc3dTest)
#include "tst_calc_3d.moc"
