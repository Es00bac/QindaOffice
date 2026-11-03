// SPDX-License-Identifier: GPL-3.0-or-later
// M102 (D-118): the reference operators beyond ':' — the union
// (A1:B2,C3) as a reference of several areas (and AREAS, INDEX's area_num,
// the aggregations that take one), the intersection written as a space, and
// the trim references A1:.E10 / A1.:E10 / A1.:.E10 with TRIMRANGE. Expected
// values are worked by hand; the data is A1:C3 = 1..9 row by row and a
// column K with gaps.

#include "m102_support.h"

using namespace QindaOffice::Calc;
using namespace M102;

class CalcRefOpsTest : public QObject {
    Q_OBJECT
private slots:
    void unionIsAReferenceOfAreas();
    void aggregationsReadEveryArea();
    void everyAcceptingFunctionReadsEveryArea();
    void otherFunctionsRefuseAUnion();
    void intersectionIsTheSharedCells();
    void intersectionOfNames();
    void trimOperators();
    void trimRangeFunction();
    void trimmedRangesFollowTheirData();
    void operatorsMoveWithFills();
};

namespace {

Workbook dataBook()
{
    Workbook book;
    fillBlock(book);
    // K: values in K3:K5 with blanks around; M3:N4 a block in a larger field.
    book.setCellValue(0, {2, 10}, 10.0);
    book.setCellValue(0, {3, 10}, 20.0);
    book.setCellValue(0, {4, 10}, 30.0);
    book.setCellValue(0, {2, 12}, 1.0);
    book.setCellValue(0, {2, 13}, 2.0);
    book.setCellValue(0, {3, 12}, 3.0);
    book.setCellValue(0, {3, 13}, 4.0);
    return book;
}

} // namespace

void CalcRefOpsTest::unionIsAReferenceOfAreas()
{
    Workbook book = dataBook();
    M102_CHECK(book, "AREAS(A1:B2)", "1");
    M102_CHECK(book, "AREAS((A1:B2,C3))", "2");
    M102_CHECK(book, "AREAS((A1,B2,C3))", "3");
    M102_CHECK(book, "AREAS(A1)", "1");
    M102_CHECK(book, "AREAS(5)", "#VALUE!");
    M102_CHECK(book, "AREAS(\"x\")", "#VALUE!");
    M102_CHECK(book, "AREAS(1/0)", "#DIV/0!");
    M102_CHECK(book, "AREAS(Sheet9!A1)", "#REF!");
    M102_CHECK(book, "AREAS((A1,Sheet9!A1))", "#REF!");
    M102_CHECK(book, "INDEX((A1:A2,C1:C2),2,1,2)", "6");        // C2
    M102_CHECK(book, "INDEX((A1:A2,C1:C2),1,1,1)", "1");
    M102_CHECK(book, "INDEX((A1:A2,C1:C2),1,1,3)", "#REF!");    // no third area
    M102_CHECK(book, "INDEX((A1:A2,C1:C2),1,1,0)", "#REF!");
    M102_CHECK(book, "SUM(INDEX((A1:A2,C1:C2),0,1,2))", "9");   // the whole of area 2: C1:C2
    M102_CHECK(book, "LET(u,(A1,C3),AREAS(u))", "2");
    // A name holding a union, as Excel writes one (no brackets).
    QList<DefinedName> names;
    DefinedName pick;
    pick.name = QStringLiteral("PICK");
    pick.formula = QStringLiteral("Sheet1!$A$1,Sheet1!$C$3");
    names.append(pick);
    book.setDefinedNames(names);
    book.reindexAll();
    M102_CHECK(book, "AREAS(PICK)", "2");
    M102_CHECK(book, "SUM(PICK)", "10");
    QCOMPARE(nodeText(parseFormula(QStringLiteral("(A1:A2,C1:C2)")).root), QStringLiteral("(A1:A2,C1:C2)"));
    QCOMPARE(nameBodyText(parseFormula(pick.formula).root), pick.formula);
}

void CalcRefOpsTest::aggregationsReadEveryArea()
{
    Workbook book = dataBook();
    // The old bounding-box reading summed A1:C2 (21), middle column included.
    M102_CHECK(book, "SUM((A1:A2,C1:C2))", "14");
    M102_CHECK(book, "COUNT((A1:A2,C1:C2))", "4");
    M102_CHECK(book, "COUNTA((A1:A2,E1))", "3");
    M102_CHECK(book, "MAX((A1,C3))", "9");
    M102_CHECK(book, "MIN((B2,C3,A1))", "1");
    M102_CHECK(book, "AVERAGE((A1:A2,C1:C2))", "3.5");
    M102_CHECK(book, "PRODUCT((A1,B1,C1))", "6");
    M102_CHECK(book, "MEDIAN((A1:A2,C1:C2))", "3.5");           // 1,3,4,6
    M102_CHECK(book, "SUMSQ((A1,B1))", "5");
    M102_CHECK(book, "SUM((A1:A2,C1:C2),100)", "114");
    M102_CHECK(book, "SUM((A1:A2,C1:C2),(B1:B2,E1))", "21");    // 14 + 2 + 5 + text ignored
    M102_CHECK(book, "SUBTOTAL(9,(A1:A2,C1:C2))", "#VALUE!");   // reads one area: refused, not wrong
    M102_CHECK(book, "STDEV.P((A1,A3))", "3");                   // 1 and 7
}

// The list of functions that take a union is only right if each of them reads
// all of it: the same cells as one range and as two areas must agree.
void CalcRefOpsTest::everyAcceptingFunctionReadsEveryArea()
{
    Workbook book = dataBook();
    QStringList failures;
    for (const char *name : {"SUM", "COUNT", "COUNTA", "AVERAGE", "AVERAGEA", "MAX", "MAXA", "MIN", "MINA", "PRODUCT",
                             "MEDIAN", "SUMSQ", "STDEV", "STDEV.S", "STDEV.P", "STDEVP", "STDEVA", "STDEVPA", "VAR",
                             "VAR.S", "VAR.P", "VARP", "VARA", "VARPA", "GEOMEAN", "HARMEAN", "AVEDEV"}) {
        const Value whole = eval(book, QStringLiteral("%1(A1:C2)").arg(QString::fromLatin1(name)));
        const Value areas = eval(book, QStringLiteral("%1((A1:A2,B1:C2))").arg(QString::fromLatin1(name)));
        const Value reordered = eval(book, QStringLiteral("%1((B1:C2,A1:A2))").arg(QString::fromLatin1(name)));
        if (!sameValue(areas, whole) || !sameValue(reordered, whole)) {
            failures.append(QStringLiteral("%1: %2 / %3 vs %4").arg(QString::fromLatin1(name), show(areas), show(reordered), show(whole)));
        }
    }
    QCOMPARE(failures, QStringList());
}

void CalcRefOpsTest::otherFunctionsRefuseAUnion()
{
    Workbook book = dataBook();
    M102_CHECK(book, "ABS((A1,B1))", "#VALUE!");
    M102_CHECK(book, "DEVSQ((A1,B1))", "#VALUE!");                  // reads one rectangle: refused, not wrong
    M102_CHECK(book, "SKEW((A1:A3,B1:B3))", "#VALUE!");
    M102_CHECK(book, "ROWS((A1:A2,C1:C2))", "#VALUE!");
    M102_CHECK(book, "SUMPRODUCT((A1:A2,C1:C2))", "#VALUE!");
    M102_CHECK(book, "VLOOKUP(1,(A1:B2,C1:D2),2,FALSE)", "#VALUE!");
    M102_CHECK(book, "(A1,B1)", "#VALUE!");                      // not one value
    M102_CHECK(book, "(A1,B1)+1", "#VALUE!");
    M102_CHECK(book, "MAP((A1,B1),LAMBDA(x,x))", "#VALUE!");
}

void CalcRefOpsTest::intersectionIsTheSharedCells()
{
    Workbook book = dataBook();
    M102_CHECK(book, "SUM(A1:C3 B2:D4)", "28");                  // B2:C3 = 5+6+8+9
    M102_CHECK(book, "SUM(A1:B3 B1:C3)", "15");                  // B1:B3
    M102_CHECK(book, "SUM(A1:C3 B2)", "5");
    M102_CHECK(book, "SUM(A1:C3 E1:E3)", "#NULL!");              // nothing in common
    M102_CHECK(book, "A1:C3 E1:E3", "#NULL!");
    M102_CHECK(book, "SUM(A:A 2:2)", "4");                       // column A meets row 2
    M102_CHECK(book, "SUM(A1:C3 B2:D4)*2", "56");
    M102_CHECK(book, "SUM(A1:C3   B2:D4)", "28");                // any run of spaces
    M102_CHECK(book, "SUM((A1:A3,C1:C3) B1:C2)", "9");           // a union meets a range: C1:C2 = 3+6
    M102_CHECK(book, "ROWS(A1:C3 B2:D4)", "2");
    M102_CHECK(book, "COLUMNS(A1:C3 B2:D4)", "2");
    M102_CHECK(book, "SUM(A1:C3 B2:D4 C3:E5)", "9");             // left to right: B2:C3 meets C3:E5 = C3
    // One value where one is wanted, as a range always is: the cell in the
    // formula's own row or column in a legacy formula; the first in a dynamic one.
    M102_CHECK(book, "A2:C2 B1:B3", "5");
}

void CalcRefOpsTest::intersectionOfNames()
{
    Workbook book = dataBook();
    book.defineName(QStringLiteral("RowTwo"), parseFormula(QStringLiteral("Sheet1!$2:$2")).root->ref);
    book.defineName(QStringLiteral("ColB"), parseFormula(QStringLiteral("Sheet1!$B:$B")).root->ref);
    M102_CHECK(book, "RowTwo ColB", "5");                        // the classic row/column lookup
    M102_CHECK(book, "SUM(RowTwo ColB)", "5");
    M102_CHECK(book, "ColB RowTwo", "5");
    QCOMPARE(nodeText(parseFormula(QStringLiteral("RowTwo   ColB")).root), QStringLiteral("RowTwo ColB"));
    // The value is found through the dependency graph: editing B2 reaches it.
    QVERIFY(book.setCellInput(0, {20, 0}, QStringLiteral("=SUM(RowTwo ColB)")));
    QCOMPARE(book.cellValue(0, 20, 0), Value(5.0));
    book.setCellValue(0, {1, 1}, 50.0);
    QCOMPARE(book.cellValue(0, 20, 0), Value(50.0));
}

void CalcRefOpsTest::trimOperators()
{
    Workbook book = dataBook(); // K3:K5 = 10, 20, 30
    M102_CHECK(book, "ROWS(K1:K10)", "10");
    M102_CHECK(book, "ROWS(K1:.K10)", "5");                      // trailing blanks go: K1:K5
    M102_CHECK(book, "ROWS(K1.:K10)", "8");                      // leading blanks go: K3:K10
    M102_CHECK(book, "ROWS(K1.:.K10)", "3");                     // both: K3:K5
    M102_CHECK(book, "SUM(K1.:.K10)", "60");
    M102_CHECK(book, "ROWS(K:.K)", "5");                          // a whole column ends at its data
    M102_CHECK(book, "SUM(K:.K)", "60");
    M102_CHECK(book, "COUNT(K.:.K)", "3");
    M102_CHECK(book, "ROWS(K.:.K)", "3");
    M102_CHECK(book, "COLUMNS(L1.:.P6)", "2");                    // M3:N4 in a larger field
    M102_CHECK(book, "ROWS(L1.:.P6)", "2");
    M102_CHECK(book, "SUM(L1.:.P6)", "10");
    M102_CHECK(book, "SUM(L1:.P6)", "10");                        // trailing: L1:N4 still holds it all
    M102_CHECK(book, "COLUMNS(L1:.P6)", "3");                     // L..N
    M102_CHECK(book, "COLUMNS(L1.:P6)", "4");                     // M..P
    M102_CHECK(book, "ISREF(K1:.K10)", "TRUE");                   // still a reference
    M102_CHECK(book, "SUM(K1:.K10)+1", "61");
    M102_CHECK(book, "SUM(-K1.:.K10)", "-60");
    M102_CHECK(book, "SUM(S1:.S5)", "#CALC!");                    // nothing to keep
    M102_CHECK(book, "ROWS(A1:.C3)", "3");                        // no blanks: unchanged
}

void CalcRefOpsTest::trimRangeFunction()
{
    Workbook book = dataBook();
    M102_CHECK(book, "ROWS(TRIMRANGE(K1:K10))", "3");             // both, the default
    M102_CHECK(book, "ROWS(TRIMRANGE(K1:K10,1))", "8");           // leading only (columns default to both)
    M102_CHECK(book, "ROWS(TRIMRANGE(K1:K10,2))", "5");
    M102_CHECK(book, "ROWS(TRIMRANGE(K1:K10,0))", "10");
    M102_CHECK(book, "ROWS(TRIMRANGE(K1:K10,3,0))", "3");
    M102_CHECK(book, "COLUMNS(TRIMRANGE(L1:P6))", "2");
    M102_CHECK(book, "COLUMNS(TRIMRANGE(L1:P6,3,0))", "5");       // columns left alone
    M102_CHECK(book, "COLUMNS(TRIMRANGE(L1:P6,0,1))", "4");       // leading columns only: M..P
    M102_CHECK(book, "ROWS(TRIMRANGE(L1:P6,0,3))", "6");
    M102_CHECK(book, "SUM(TRIMRANGE(K:K))", "60");
    M102_CHECK(book, "TRIMRANGE(K1:K10,4)", "#VALUE!");
    M102_CHECK(book, "TRIMRANGE(K1:K10,-1)", "#VALUE!");
    M102_CHECK(book, "TRIMRANGE(K1:K10,\"a\")", "#VALUE!");
    M102_CHECK(book, "TRIMRANGE(S1:S5)", "#CALC!");
    M102_CHECK(book, "TRIMRANGE(5)", "5");
    M102_CHECK(book, "TRIMRANGE(1/0)", "#DIV/0!");
    // An array trims too — an empty text is blank there.
    M102_CHECK(book, "TRIMRANGE({\"\";\"a\";\"b\";\"\"})", "a;b");
    M102_CHECK(book, "TRIMRANGE({0,0,1,2,0})", "0,0,1,2,0");       // zero is not blank
    M102_CHECK(book, "TRIMRANGE(IF(K1:K6>15,K1:K6,\"\"))", "20;30");
    M102_CHECK(book, "TRIMRANGE(IF(K1:K6>15,K1:K6,\"\"),1)", "20;30;");
}

void CalcRefOpsTest::trimmedRangesFollowTheirData()
{
    Workbook book = dataBook();
    book.addSheet(QStringLiteral("Data"));
    book.setCellValue(1, {0, 0}, 1.0);
    book.setCellValue(1, {1, 0}, 2.0);
    QVERIFY(book.setCellInput(0, {20, 3}, QStringLiteral("=SUM(K:.K)")));
    QVERIFY(book.setCellInput(0, {21, 3}, QStringLiteral("=ROWS(K:.K)")));
    QVERIFY(book.setCellInput(0, {22, 3}, QStringLiteral("=SUM(Data!A1:.A9)")));
    QCOMPARE(book.cellValue(0, 20, 3), Value(60.0));
    QCOMPARE(book.cellValue(0, 21, 3), Value(5.0));
    QCOMPARE(book.cellValue(0, 22, 3), Value(3.0));
    book.setCellValue(0, {8, 10}, 5.0); // K9: the data grows
    QCOMPARE(book.cellValue(0, 20, 3), Value(65.0));
    QCOMPARE(book.cellValue(0, 21, 3), Value(9.0));
    book.setCellValue(1, {4, 0}, 4.0); // Data!A5
    QCOMPARE(book.cellValue(0, 22, 3), Value(7.0));
    // The formula keeps its dots through the cell and a structural edit.
    QCOMPARE(book.cellFormula(0, 20, 3), QStringLiteral("SUM(K:.K)"));
}

void CalcRefOpsTest::operatorsMoveWithFills()
{
    const NodePtr root = parseFormula(QStringLiteral("SUM(A1.:.E10)+SUM(A1:C3 B2:D4)")).root;
    QCOMPARE(nodeText(shiftNode(root, 2, 1)), QStringLiteral("SUM(B3.:.F12)+SUM(B3:D5 C4:E6)"));
    // Anchored axes stay.
    QCOMPARE(nodeText(shiftNode(parseFormula(QStringLiteral("SUM($A$1:.E10)")).root, 1, 1)), QStringLiteral("SUM($A$1:.F11)"));
    // The parse is the internal call, which is also the file's form.
    const NodePtr trimmed = parseFormula(QStringLiteral("A1:.E10")).root;
    QCOMPARE(trimmed->kind, Node::Kind::Call);
    QCOMPARE(trimmed->text, QStringLiteral("_TRO_TRAILING"));
    QCOMPARE(parseFormula(QStringLiteral("A1.:E10")).root->text, QStringLiteral("_TRO_LEADING"));
    QCOMPARE(parseFormula(QStringLiteral("A1.:.E10")).root->text, QStringLiteral("_TRO_ALL"));
}

QTEST_APPLESS_MAIN(CalcRefOpsTest)
#include "tst_calc_refops.moc"
