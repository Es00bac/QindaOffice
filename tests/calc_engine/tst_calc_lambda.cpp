// SPDX-License-Identifier: GPL-3.0-or-later
// M102 (D-118): LAMBDA and the helpers around it. Immediate application,
// optional parameters and ISOMITTED, closures over LET names, defined names
// bound to a LAMBDA (with recursion and its depth limit), eta-reduced
// function names, MAP / REDUCE / SCAN / BYROW / BYCOL / MAKEARRAY, the
// reference operators the milestone added (union, intersection, trim), and
// recalculation / structural edits through a LAMBDA's body. Expected values
// are worked by hand from Microsoft's documentation of each function; the
// data is A1:C3 = 1..9 (row by row) and E1:E3 = ant, bee, cat.

#include "m102_support.h"

#include "formula_completion.h"
#include "structure.h"

#include <QThread>

using namespace QindaOffice::Calc;
using namespace M102;

class CalcLambdaTest : public QObject {
    Q_OBJECT
private slots:
    void parsesAndPrints();
    void immediateApplication();
    void uncalledLambdaIsCalc();
    void optionalParameters();
    void letNamesAndClosures();
    void wrongArgumentCounts();
    void helperFunctions();
    void helperErrors();
    void etaReducedNames();
    void definedNameLambdas();
    void recursionStopsAtTheLimit();
    void namedLambdaDependencies();
    void structuralEditsReachLambdaBodies();
    void spillsFollowTheirInputs();
    void completionOffersLambdaNames();
    void deepRecursionOnASmallStack();
    void recoveryAndUndoKeepLambdas();
};

namespace {

void define(Workbook &book, const QList<QPair<QString, QString>> &names)
{
    QList<DefinedName> list;
    for (const auto &[name, body] : names) {
        DefinedName entry;
        entry.name = name;
        entry.formula = body;
        list.append(entry);
    }
    book.setDefinedNames(list);
    book.reindexAll();
}

} // namespace

void CalcLambdaTest::parsesAndPrints()
{
    for (const char *text :
         {"LAMBDA(x,x+1)(3)", "LAMBDA(x,[y],IF(ISOMITTED(y),x,x+y))", "LAMBDA(x,LAMBDA(y,x+y))(1)(2)",
          "LET(f,LAMBDA(x,x+1),f(2))", "MyFn(2,3)", "LAMBDA(x,x)(1)", "IF(TRUE,LAMBDA(x,x),LAMBDA(x,-x))(4)",
          "MAP(A1:A3,LAMBDA(x,x*2))", "BYROW(A1:C3,SUM)", "SUM(A1:C3 B2:D4)", "SUM(A1:B2 C3)", "SUM((A1:A2,C1:C2))",
          "SUM(A1:.E10)", "SUM(A1.:E10)", "SUM(A1.:.E10)", "SUM(A:.A)", "SUM(Sheet2!A1:.E10)"}) {
        const ParseResult parsed = parseFormula(QString::fromLatin1(text));
        QVERIFY2(parsed.error.isEmpty() && parsed.root, text);
        QCOMPARE(nodeText(parsed.root), QString::fromLatin1(text));
    }
    // An optional parameter is a name flagged optional, not a column.
    const ParseResult optional = parseFormula(QStringLiteral("LAMBDA(a,[b],a)"));
    QVERIFY(optional.root && optional.root->args.size() == 3);
    QCOMPARE(optional.root->args.at(1)->kind, Node::Kind::Name);
    QVERIFY(optional.root->args.at(1)->boolean);
    QVERIFY(!optional.root->args.at(0)->boolean);
    // A bracketed name as the LAMBDA's last argument is its calculation (a
    // column of the table the formula sits in), not a parameter.
    const ParseResult column = parseFormula(QStringLiteral("LAMBDA(x,[Sales])"));
    QVERIFY(column.root && column.root->args.size() == 2);
    QCOMPARE(column.root->args.at(1)->kind, Node::Kind::StructRef);
    // A space beside an operator is not an intersection.
    QCOMPARE(nodeText(parseFormula(QStringLiteral("A1 + B1 * ( C1 )")).root), QStringLiteral("A1+B1*C1"));
    QCOMPARE(nodeText(parseFormula(QStringLiteral("IF( A1 , 1 , 2 )")).root), QStringLiteral("IF(A1,1,2)"));
    // The spelling of a defined name's call survives.
    QCOMPARE(parseFormula(QStringLiteral("MyFn(2)")).root->text, QStringLiteral("MyFn"));
    QCOMPARE(parseFormula(QStringLiteral("sum(1)")).root->text, QStringLiteral("SUM"));
}

void CalcLambdaTest::immediateApplication()
{
    Workbook book;
    fillBlock(book);
    M102_CHECK(book, "LAMBDA(x,x+1)(3)", "4");
    M102_CHECK(book, "LAMBDA(x,y,x*y)(3,4)", "12");
    M102_CHECK(book, "LAMBDA(x,LAMBDA(y,x+y))(1)(2)", "3");      // currying
    M102_CHECK(book, "(LAMBDA(x,x*x))(7)", "49");
    M102_CHECK(book, "LAMBDA(5)()", "5");                        // no parameters
    M102_CHECK(book, "IF(TRUE,LAMBDA(x,x),LAMBDA(x,-x))(4)", "4");     // IF hands a function on
    M102_CHECK(book, "IF(FALSE,LAMBDA(x,x),LAMBDA(x,-x))(4)", "-4");
    M102_CHECK(book, "CHOOSE(2,LAMBDA(x,x),LAMBDA(x,x*3))(4)", "12");
    M102_CHECK(book, "LAMBDA(r,SUM(r))(A1:C3)", "45");           // a range stays a reference
    M102_CHECK(book, "LAMBDA(r,ROWS(r))(A1:C3)", "3");
    M102_CHECK(book, "LAMBDA(r,ISREF(r))(A1)", "TRUE");
    M102_CHECK(book, "LAMBDA(s,s&\"!\")(E1)", "ant!");
    // A parameter hides a cell-style name and an outer parameter.
    M102_CHECK(book, "LAMBDA(x,LAMBDA(x,x*10)(x+1))(1)", "20");
    // The body sees only its own names: an outer LET name is captured at
    // the LAMBDA, not looked up where it is applied.
    M102_CHECK(book, "LET(k,5,f,LAMBDA(x,x+k),LET(k,100,f(1)))", "6");
}

void CalcLambdaTest::uncalledLambdaIsCalc()
{
    Workbook book;
    fillBlock(book);
    M102_CHECK(book, "LAMBDA(x,x+1)", "#CALC!");
    M102_CHECK(book, "1+LAMBDA(x,x)", "#CALC!");
    M102_CHECK(book, "LET(f,LAMBDA(x,x),f)", "#CALC!");
    M102_CHECK(book, "ABS(LAMBDA(x,x))", "#CALC!");
    M102_CHECK(book, "SUM(LAMBDA(x,x))", "#CALC!");
    // A bare function name is not a value either: =SUM is #NAME? in Excel.
    M102_CHECK(book, "SUM", "#NAME?");
    // A legacy (no dynamic-array mark) formula says the same.
    const ParseResult parsed = parseFormula(QStringLiteral("LAMBDA(x,x)"));
    book.installFormula(0, {kRow + 5, kCol}, parsed.root, QStringLiteral("LAMBDA(x,x)"), false);
    QCOMPARE(book.cellValue(0, kRow + 5, kCol), Value(Err::Calc));
}

void CalcLambdaTest::optionalParameters()
{
    Workbook book;
    fillBlock(book);
    const QString f = QStringLiteral("LAMBDA(x,[y],IF(ISOMITTED(y),x,x+y))");
    QVERIFY(check(book, f + QStringLiteral("(5)"), QStringLiteral("5")));
    QVERIFY(check(book, f + QStringLiteral("(5,2)"), QStringLiteral("7")));
    QVERIFY(check(book, f + QStringLiteral("(5,)"), QStringLiteral("5")));      // an empty argument is omitted
    QVERIFY(check(book, f + QStringLiteral("(5,A9)"), QStringLiteral("5")));    // a blank cell is given, not omitted
    M102_CHECK(book, "LAMBDA(x,[y],ISOMITTED(y))(1,A9)", "FALSE");
    M102_CHECK(book, "LAMBDA(x,[y],ISOMITTED(y))(1)", "TRUE");
    M102_CHECK(book, "LAMBDA(x,[y],ISOMITTED(x))(1)", "FALSE");
    M102_CHECK(book, "LAMBDA(x,[y],x+y)(5)", "5");                               // an omitted parameter reads as blank
    M102_CHECK(book, "LAMBDA(x,[y],[z],ISOMITTED(z))(1,2)", "TRUE");
    M102_CHECK(book, "LAMBDA(x,[y],[z],IF(ISOMITTED(y),0,y)+IF(ISOMITTED(z),0,z))(1,2,3)", "5");
    // Not a parameter: not omitted.
    M102_CHECK(book, "ISOMITTED(A1)", "FALSE");
    // A LET name of the same spelling is not the omitted parameter.
    M102_CHECK(book, "LAMBDA([y],LET(y,3,ISOMITTED(y)))()", "FALSE");
    // Optional parameters come last.
    M102_CHECK(book, "LAMBDA([y],x,x)(1,2)", "#VALUE!");
    // Passed on through a nested lambda the flag follows the name.
    M102_CHECK(book, "LAMBDA([y],LAMBDA(ISOMITTED(y)))()()", "TRUE");
}

void CalcLambdaTest::letNamesAndClosures()
{
    Workbook book;
    fillBlock(book);
    M102_CHECK(book, "LET(k,10,f,LAMBDA(x,x+k),f(1))", "11");
    M102_CHECK(book, "LET(f,LAMBDA(x,x*2),g,LAMBDA(x,f(x)+1),g(5))", "11");
    M102_CHECK(book, "LET(add,LAMBDA(a,b,a+b),add(add(1,2),add(3,4)))", "10");
    M102_CHECK(book, "LET(sq,LAMBDA(x,x^2),SUM(sq(2),sq(3)))", "13");
    M102_CHECK(book, "LET(SUM,LAMBDA(x,x*100),SUM(2))", "200");                   // a LET name beats a function
    M102_CHECK(book, "LET(f,LAMBDA(x,x+1),MAP(A1:A3,f))", "2;5;8");
    M102_CHECK(book, "LET(f,LAMBDA(x,x+1),MAP(A1:A3,LAMBDA(v,f(f(v)))))", "3;6;9");
    M102_CHECK(book, "LET(n,3,MAKEARRAY(n,n,LAMBDA(r,c,IF(r=c,1,0))))", "1,0,0;0,1,0;0,0,1");
    M102_CHECK(book, "LET(twice,LAMBDA(f,x,f(f(x))),twice(LAMBDA(v,v*3),2))", "18");
    M102_CHECK(book, "LET(compose,LAMBDA(f,g,LAMBDA(x,f(g(x)))),inc,LAMBDA(x,x+1),dbl,LAMBDA(x,x*2),compose(inc,dbl)(5))",
               "11");
    // The calling LET names are not visible inside a function written elsewhere.
    M102_CHECK(book, "LET(a,5,LAMBDA(x,a)(0))", "5");
}

void CalcLambdaTest::wrongArgumentCounts()
{
    Workbook book;
    fillBlock(book);
    M102_CHECK(book, "LAMBDA(x,x)(1,2)", "#VALUE!");
    M102_CHECK(book, "LAMBDA(x,y,x)(1)", "#VALUE!");
    M102_CHECK(book, "LAMBDA(x,x)()", "#VALUE!");
    M102_CHECK(book, "LAMBDA(x,x,x)(1,2)", "#VALUE!");                             // a repeated name
    M102_CHECK(book, "LAMBDA(1+1,2)(1)", "#VALUE!");                               // a parameter is a name
    M102_CHECK(book, "(1+1)(2)", "#VALUE!");
    M102_CHECK(book, "MAP(A1:A3,LAMBDA(x,y,x))", "#VALUE!");                       // two parameters, one array
    M102_CHECK(book, "BYROW(A1:C3,LAMBDA(a,b,a))", "#VALUE!");
    M102_CHECK(book, "REDUCE(0,A1:C3,LAMBDA(a,a))", "#VALUE!");
}

void CalcLambdaTest::helperFunctions()
{
    Workbook book;
    fillBlock(book); // A1:C1 = 1,2,3; A2:C2 = 4,5,6; A3:C3 = 7,8,9
    M102_CHECK(book, "MAP(A1:A3,LAMBDA(x,x*2))", "2;8;14");
    M102_CHECK(book, "MAP(A1:C1,A2:C2,LAMBDA(a,b,a+b))", "5,7,9");
    M102_CHECK(book, "MAP(A1:B2,LAMBDA(x,x*x))", "1,4;16,25");
    M102_CHECK(book, "MAP({1,2,3},LAMBDA(x,x+0.5))", "1.5,2.5,3.5");
    M102_CHECK(book, "MAP(A1:A2,5,LAMBDA(a,b,a*b))", "5;20");                      // a single value stretches
    M102_CHECK(book, "MAP(A1:A2,A1:B1,LAMBDA(a,b,a))", "#VALUE!");                 // shapes differ
    M102_CHECK(book, "MAP(A1:A2,LAMBDA(x,{1,2}))", "#CALC!;#CALC!");               // arrays do not nest
    M102_CHECK(book, "MAP(E1:E3,LAMBDA(s,s&s))", "antant;beebee;catcat");
    M102_CHECK(book, "MAP(A1:A3,LAMBDA(x,IF(x>4,\"big\",\"small\")))", "small;small;big");
    M102_CHECK(book, "SUM(MAP(A1:C3,LAMBDA(x,x*x)))", "285");

    M102_CHECK(book, "REDUCE(0,A1:C3,LAMBDA(a,v,a+v))", "45");
    M102_CHECK(book, "REDUCE(A1:C3,LAMBDA(a,v,a+v))", "45");                       // no initial value
    M102_CHECK(book, "REDUCE(1,{2,3,4},LAMBDA(a,v,a*v))", "24");
    M102_CHECK(book, "REDUCE(\"\",E1:E3,LAMBDA(a,v,a&v))", "antbeecat");
    M102_CHECK(book, "REDUCE(100,A1:A3,LAMBDA(a,v,a-v))", "88");                   // 100-1-4-7
    M102_CHECK(book, "REDUCE(\"\",E1:E3,LAMBDA(a,v,VSTACK(a,v)))", ";ant;bee;cat"); // an array accumulator ("" first)
    M102_CHECK(book, "REDUCE(0,A1:A3,LAMBDA(a,v,MAX(a,v)))", "7");
    M102_CHECK(book, "REDUCE(5,E1:E3,LAMBDA(a,v,a))", "5");

    M102_CHECK(book, "SCAN(0,{1,2,3},LAMBDA(a,v,a+v))", "1,3,6");
    M102_CHECK(book, "SCAN({1,2,3,4},LAMBDA(a,v,a*v))", "1,2,6,24");               // the first element starts it
    M102_CHECK(book, "SCAN(0,A1:B2,LAMBDA(a,v,a+v))", "1,3;7,12");                 // row by row, shaped like the input
    M102_CHECK(book, "SCAN(\"\",E1:E3,LAMBDA(a,v,a&LEFT(v)))", "a;ab;abc");

    M102_CHECK(book, "BYROW(A1:C3,LAMBDA(r,SUM(r)))", "6;15;24");
    M102_CHECK(book, "BYCOL(A1:C3,LAMBDA(c,SUM(c)))", "12,15,18");
    M102_CHECK(book, "BYROW(A1:C3,LAMBDA(r,MAX(r)))", "3;6;9");
    M102_CHECK(book, "BYCOL(A1:C3,LAMBDA(c,MIN(c)))", "1,2,3");
    M102_CHECK(book, "BYROW(A1:C3,LAMBDA(r,COLUMNS(r)))", "3;3;3");
    M102_CHECK(book, "BYCOL(A1:C3,LAMBDA(c,ROWS(c)))", "3,3,3");
    M102_CHECK(book, "BYROW(A1:C3,LAMBDA(r,r))", "#CALC!;#CALC!;#CALC!");           // a row is not one value

    M102_CHECK(book, "MAKEARRAY(2,3,LAMBDA(r,c,r*10+c))", "11,12,13;21,22,23");
    M102_CHECK(book, "MAKEARRAY(1,1,LAMBDA(r,c,7))", "7");
    M102_CHECK(book, "MAKEARRAY(3,1,LAMBDA(r,c,r^2))", "1;4;9");
    M102_CHECK(book, "MAKEARRAY(0,2,LAMBDA(r,c,1))", "#VALUE!");
    M102_CHECK(book, "MAKEARRAY(2,2,LAMBDA(r,c,{1,2}))", "#CALC!,#CALC!;#CALC!,#CALC!");
    // Helpers compose: the sum of squares of each row.
    M102_CHECK(book, "BYROW(A1:C3,LAMBDA(r,SUM(MAP(r,LAMBDA(v,v*v)))))", "14;77;194");
}

void CalcLambdaTest::helperErrors()
{
    Workbook book;
    fillBlock(book);
    // An error from the function is that element's value; the walk goes on.
    M102_CHECK(book, "MAP(A1:A3,LAMBDA(x,IF(x=4,1/0,x)))", "1;#DIV/0!;7");
    M102_CHECK(book, "REDUCE(0,A1:A3,LAMBDA(a,v,IF(v=4,NA(),a+v)))", "#N/A");
    M102_CHECK(book, "SCAN(0,A1:A3,LAMBDA(a,v,a+v))", "1;5;12");
    // The function argument must be one.
    M102_CHECK(book, "MAP(A1:A3,5)", "#VALUE!");
    M102_CHECK(book, "BYROW(A1:C3,\"x\")", "#VALUE!");
    M102_CHECK(book, "MAKEARRAY(2,2,3)", "#VALUE!");
    M102_CHECK(book, "REDUCE(0,A1:A3,0)", "#VALUE!");
    // An error array argument is the result.
    M102_CHECK(book, "MAP(1/0,LAMBDA(x,x))", "#DIV/0!");
}

void CalcLambdaTest::etaReducedNames()
{
    Workbook book;
    fillBlock(book);
    M102_CHECK(book, "BYROW(A1:C3,SUM)", "6;15;24");
    M102_CHECK(book, "BYCOL(A1:C3,AVERAGE)", "4,5,6");
    M102_CHECK(book, "BYROW(A1:C3,MAX)", "3;6;9");
    M102_CHECK(book, "MAP(E1:E3,UPPER)", "ANT;BEE;CAT");
    M102_CHECK(book, "MAP(E1:E3,LEN)", "3;3;3");
    M102_CHECK(book, "MAP(A1:C1,A2:C2,MAX)", "4,5,6");
    M102_CHECK(book, "REDUCE(0,A1:A3,SUM)", "12");
    M102_CHECK(book, "REDUCE(A1:C3,MAX)", "9");
    M102_CHECK(book, "SCAN(0,{1,2,3},SUM)", "1,3,6");
    M102_CHECK(book, "MAKEARRAY(2,2,PRODUCT)", "1,2;2,4");
    M102_CHECK(book, "MAKEARRAY(2,2,LAMBDA(r,c,SUM))", "#NAME?,#NAME?;#NAME?,#NAME?"); // a function is not a value
    M102_CHECK(book, "MAP(A1:A3,NOSUCHFUNCTION)", "#NAME?");
    M102_CHECK(book, "LET(f,SUM,f(1,2,3))", "6");                                       // an eta name held in LET
    // A defined name or a LET name beats the worksheet function of that spelling.
    M102_CHECK(book, "LET(UPPER,LAMBDA(s,\"x\"),MAP(E1:E2,UPPER))", "x;x");
}

void CalcLambdaTest::definedNameLambdas()
{
    Workbook book;
    fillBlock(book);
    define(book, {{QStringLiteral("ADDK"), QStringLiteral("LAMBDA(x,x+$A$1)")},
                  {QStringLiteral("MAKEADDER"), QStringLiteral("LAMBDA(n,LAMBDA(x,x+n))")},
                  {QStringLiteral("TWICE"), QStringLiteral("LAMBDA(f,x,f(f(x)))")},
                  {QStringLiteral("SUMTO"), QStringLiteral("LAMBDA(n,IF(n<=0,0,n+SUMTO(n-1)))")},
                  {QStringLiteral("FIB"), QStringLiteral("LAMBDA(n,IF(n<2,n,FIB(n-1)+FIB(n-2)))")},
                  {QStringLiteral("OPT"), QStringLiteral("LAMBDA(x,[y],IF(ISOMITTED(y),x,x*y))")},
                  {QStringLiteral("KEPT"), QStringLiteral("LET(k,3,LAMBDA(x,x*k))")},
                  {QStringLiteral("SIX"), QStringLiteral("6")}});
    M102_CHECK(book, "ADDK(10)", "11");                                           // A1 = 1
    M102_CHECK(book, "addk(10)", "11");                                           // names ignore case
    M102_CHECK(book, "MAKEADDER(3)(4)", "7");
    M102_CHECK(book, "TWICE(LAMBDA(v,v+1),5)", "7");
    M102_CHECK(book, "TWICE(ADDK,5)", "7");                                       // a name is a function value too
    M102_CHECK(book, "SUMTO(100)", "5050");
    M102_CHECK(book, "FIB(12)", "144");
    M102_CHECK(book, "OPT(4)", "4");
    M102_CHECK(book, "OPT(4,5)", "20");
    M102_CHECK(book, "KEPT(5)", "15");
    M102_CHECK(book, "MAP(A1:A3,ADDK)", "2;5;8");
    M102_CHECK(book, "BYROW(A1:C3,LAMBDA(r,ADDK(SUM(r))))", "7;16;25");
    M102_CHECK(book, "NOSUCH(1)", "#NAME?");
    M102_CHECK(book, "SIX(1)", "#VALUE!");                                        // a name that is not a function
    // A name calling a name; the argument is worked out where it is written.
    define(book, {{QStringLiteral("ADDK"), QStringLiteral("LAMBDA(x,x+$A$1)")},
                  {QStringLiteral("ADDK2"), QStringLiteral("LAMBDA(x,ADDK(ADDK(x)))")}});
    M102_CHECK(book, "ADDK2(10)", "12");
    // The name scoped to a sheet beats the workbook's.
    QList<DefinedName> scoped = book.definedNames();
    DefinedName local;
    local.name = QStringLiteral("ADDK");
    local.sheet = 0;
    local.formula = QStringLiteral("LAMBDA(x,x*1000)");
    scoped.append(local);
    book.setDefinedNames(scoped);
    book.reindexAll();
    M102_CHECK(book, "ADDK(2)", "2000");
}

void CalcLambdaTest::recursionStopsAtTheLimit()
{
    Workbook book;
    fillBlock(book);
    define(book, {{QStringLiteral("SUMTO"), QStringLiteral("LAMBDA(n,IF(n<=0,0,n+SUMTO(n-1)))")},
                  {QStringLiteral("FOREVER"), QStringLiteral("LAMBDA(n,FOREVER(n+1))")},
                  {QStringLiteral("LOOPA"), QStringLiteral("LOOPB(1)")},
                  {QStringLiteral("LOOPB"), QStringLiteral("LOOPA(1)")}});
    M102_CHECK(book, "SUMTO(500)", "125250");
    M102_CHECK(book, "SUMTO(1000)", "500500");                    // Excel's limit is of this order
    M102_CHECK(book, "SUMTO(100000)", "#NUM!");                    // stops cleanly instead of overflowing the stack
    M102_CHECK(book, "FOREVER(1)", "#NUM!");
    // Names that only call each other without a LAMBDA hit the name-depth guard.
    M102_CHECK(book, "LOOPA(1)", "#NAME?");
    // The same through helpers and a LET-held function.
    M102_CHECK(book, "MAP({1,2},LAMBDA(x,SUMTO(x)))", "1,3");
}

void CalcLambdaTest::namedLambdaDependencies()
{
    Workbook book;
    fillBlock(book);
    define(book, {{QStringLiteral("ADDK"), QStringLiteral("LAMBDA(x,x+$A$1)")}});
    QVERIFY(book.setCellInput(0, {10, 5}, QStringLiteral("=ADDK(10)")));
    QCOMPARE(book.cellValue(0, 10, 5), Value(11.0));
    // The cell reads A1 through the name: editing A1 recalculates it.
    book.setCellValue(0, {0, 0}, 5.0);
    QCOMPARE(book.cellValue(0, 10, 5), Value(15.0));
    // A cell the lambda is applied to is a dependency too.
    QVERIFY(book.setCellInput(0, {11, 5}, QStringLiteral("=ADDK(B1)")));
    QCOMPARE(book.cellValue(0, 11, 5), Value(7.0));
    book.setCellValue(0, {0, 1}, 100.0);
    QCOMPARE(book.cellValue(0, 11, 5), Value(105.0));
    // Redefining the name and reindexing changes every user of it.
    define(book, {{QStringLiteral("ADDK"), QStringLiteral("LAMBDA(x,x*2)")}});
    QCOMPARE(book.cellValue(0, 10, 5), Value(20.0));
    QCOMPARE(book.cellValue(0, 11, 5), Value(200.0));
    // A name used inside another's body brings its own references along.
    define(book, {{QStringLiteral("ADDC"), QStringLiteral("LAMBDA(x,x+$C$3)")},
                  {QStringLiteral("TOP"), QStringLiteral("LAMBDA(x,ADDC(x)*2)")}});
    QVERIFY(book.setCellInput(0, {12, 5}, QStringLiteral("=TOP(1)")));
    QCOMPARE(book.cellValue(0, 12, 5), Value(20.0)); // (1+9)*2
    book.setCellValue(0, {2, 2}, 19.0);
    QCOMPARE(book.cellValue(0, 12, 5), Value(40.0));
    // Removing a name leaves #NAME? behind.
    book.setDefinedNames({});
    book.reindexAll();
    QCOMPARE(book.cellValue(0, 12, 5), Value(Err::Name));
}

void CalcLambdaTest::structuralEditsReachLambdaBodies()
{
    Workbook book;
    fillBlock(book);
    book.setCellValue(0, {0, 6}, 1000.0); // G1
    define(book, {{QStringLiteral("ADDG"), QStringLiteral("LAMBDA(x,x+Sheet1!$G$1)")}});
    QVERIFY(book.setCellInput(0, {5, 0}, QStringLiteral("=MAP(A1:A3,LAMBDA(x,x+$G$1))")));
    QVERIFY(book.setCellInput(0, {9, 0}, QStringLiteral("=ADDG(1)")));
    QCOMPARE(book.cellValue(0, 5, 0), Value(1001.0));
    QCOMPARE(book.cellValue(0, 9, 0), Value(1001.0));
    // A new row 1: G1 becomes G2 in the cell's lambda body and in the name's.
    applyStructureEdit(book, {StructureOp::InsertRows, 0, 0, 1});
    QVERIFY(book.cellFormula(0, 6, 0).contains(QStringLiteral("$G$2")));
    QVERIFY(book.cellFormula(0, 6, 0).startsWith(QStringLiteral("MAP(A2:A4,LAMBDA(x,x+$G$2))")));
    QCOMPARE(book.cellValue(0, 6, 0), Value(1001.0));
    QCOMPARE(book.cellValue(0, 10, 0), Value(1001.0));
    QVERIFY(book.definedNames().first().formula.contains(QStringLiteral("$G$2")));
    // The value G2 now holds is what the lambdas read.
    book.setCellValue(0, {1, 6}, 5.0);
    QCOMPARE(book.cellValue(0, 6, 0), Value(6.0));
    QCOMPARE(book.cellValue(0, 10, 0), Value(6.0));
    // Deleting the cell the body reads turns it into #REF!.
    applyStructureEdit(book, {StructureOp::RemoveColumns, 0, 6, 1});
    QVERIFY(book.cellFormula(0, 6, 0).contains(QStringLiteral("#REF!")));
    QCOMPARE(book.cellValue(0, 10, 0), Value(Err::Ref));
}

void CalcLambdaTest::spillsFollowTheirInputs()
{
    Workbook book;
    fillBlock(book);
    book.setCellValue(0, {0, 5}, 2.0); // F1: two rows
    QVERIFY(book.setCellInput(0, {0, 8}, QStringLiteral("=MAP(A1:INDEX(A:A,F1),LAMBDA(x,x*2))")));
    QCOMPARE(book.cellValue(0, 0, 8), Value(2.0));
    QCOMPARE(book.cellValue(0, 1, 8), Value(8.0));
    QVERIFY(isBlank(book.cellValue(0, 2, 8)));
    book.setCellValue(0, {0, 5}, 3.0); // three rows
    QCOMPARE(book.cellValue(0, 2, 8), Value(14.0));
    book.setCellValue(0, {0, 5}, 1.0); // one: no spill left
    QVERIFY(isBlank(book.cellValue(0, 1, 8)));
    QCOMPARE(book.cellValue(0, 0, 8), Value(2.0));
    // MAKEARRAY resizes with its arguments.
    QVERIFY(book.setCellInput(0, {0, 10}, QStringLiteral("=MAKEARRAY(F1,F1,LAMBDA(r,c,r+c))")));
    book.setCellValue(0, {0, 5}, 3.0);
    QCOMPARE(book.cellValue(0, 2, 12), Value(6.0));
    book.setCellValue(0, {0, 5}, 2.0);
    QVERIFY(isBlank(book.cellValue(0, 2, 12)));
    QCOMPARE(book.cellValue(0, 1, 11), Value(4.0));
}

void CalcLambdaTest::completionOffersLambdaNames()
{
    Workbook book;
    fillBlock(book);
    define(book, {{QStringLiteral("SCALEBY"), QStringLiteral("LAMBDA(x,[factor],x*factor)")},
                  {QStringLiteral("PLAIN"), QStringLiteral("Sheet1!$A$1")}});
    const auto entries = [&book](const QString &text) {
        return formulaCompletions(book, 0, {0, 0}, text, int(text.size())).entries;
    };
    // The special forms the evaluator handles itself are typed like functions.
    QStringList labels;
    for (const Completion &entry : entries(QStringLiteral("=LA"))) {
        labels.append(entry.label + QLatin1Char('|') + entry.detail);
    }
    QVERIFY2(labels.contains(QStringLiteral("LAMBDA|LAMBDA([parameter1, parameter2, …,] calculation)")), qPrintable(labels.join(',')));
    labels.clear();
    for (const Completion &entry : entries(QStringLiteral("=MA"))) {
        labels.append(entry.label);
    }
    QVERIFY(labels.contains(QStringLiteral("MAP")) && labels.contains(QStringLiteral("MAKEARRAY")));
    QVERIFY(entries(QStringLiteral("=ISO")).first().label == QStringLiteral("ISOMITTED")
            || entries(QStringLiteral("=ISO")).size() > 1);
    // A name holding a LAMBDA completes as a function with its parameters.
    const auto named = entries(QStringLiteral("=SCALE"));
    QCOMPARE(named.size(), 1);
    QCOMPARE(named.first().kind, QStringLiteral("function"));
    QCOMPARE(named.first().detail, QStringLiteral("SCALEBY(x, [factor])"));
    QCOMPARE(named.first().insert, QStringLiteral("SCALEBY("));
    // A plain name stays a name.
    const auto plain = entries(QStringLiteral("=PLA"));
    QCOMPARE(plain.first().kind, QStringLiteral("name"));
    QCOMPARE(functionSignature(QStringLiteral("groupby")),
             QStringLiteral("GROUPBY(row_fields, values, function, [field_headers], [total_depth], [sort_order], [filter_array], [field_relationship])"));
    // The trim operators' internal functions are not offered.
    for (const Completion &entry : entries(QStringLiteral("=_TR"))) {
        QFAIL(qPrintable(entry.label));
    }
}

namespace {

// Evaluates a deep recursion on a thread with only 6 MB of stack - below the
// 8 MB of the main thread, above the 4 MB the LAMBDA recursion may use.
class RecursionThread : public QThread {
public:
    Value deep;
    Value fat;
    Value endless;

protected:
    void run() override
    {
        Workbook book;
        fillBlock(book);
        define(book, {{QStringLiteral("DEEP"), QStringLiteral("LAMBDA(n,IF(n<=0,0,1+DEEP(n-1)))")},
                      // each level also goes through MAP, LET and arithmetic: far more stack per level
                      {QStringLiteral("FAT"), QStringLiteral("LAMBDA(n,IF(n<=0,0,LET(a,SUM(MAP({1},LAMBDA(v,FAT(n-1)))),a+1)))")},
                      {QStringLiteral("FOREVER"), QStringLiteral("LAMBDA(n,FOREVER(n+1))")}});
        deep = eval(book, QStringLiteral("DEEP(100000)"));
        fat = eval(book, QStringLiteral("FAT(100000)"));
        endless = eval(book, QStringLiteral("FOREVER(0)"));
    }
};

} // namespace

void CalcLambdaTest::deepRecursionOnASmallStack()
{
    RecursionThread thread;
    thread.setStackSize(6 * 1024 * 1024);
    thread.start();
    QVERIFY(thread.wait(120000));
    // Past the limit every shape ends in #NUM! - none overflows the stack.
    QCOMPARE(thread.deep, Value(Err::Num));
    QCOMPARE(thread.fat, Value(Err::Num));
    QCOMPARE(thread.endless, Value(Err::Num));
}

void CalcLambdaTest::recoveryAndUndoKeepLambdas()
{
    // A formula's text is what recovery and undo store: it must parse back to the same call.
    for (const char *text : {"LAMBDA(x,[y],x+1)(3)", "MAP(A1:A3,LAMBDA(x,x*2))", "LET(f,LAMBDA(x,x+1),f(2))", "MyFn(1,)",
                             "SUM(A1:.A9)+SUM(A1:B2 B1:C3)+SUM((A1,B2))", "BYROW(A1:C3,SUM)"}) {
        const QString once = nodeText(parseFormula(QString::fromLatin1(text)).root);
        QCOMPARE(once, QString::fromLatin1(text));
        QCOMPARE(nodeText(parseFormula(once).root), once);
    }
    Workbook book;
    fillBlock(book);
    QVERIFY(book.setCellInput(0, {10, 0}, QStringLiteral("=LAMBDA(x,x*3)(A1)+MAP(A1:A2,LAMBDA(v,v))")));
    QCOMPARE(book.cellFormula(0, 10, 0), QStringLiteral("LAMBDA(x,x*3)(A1)+MAP(A1:A2,LAMBDA(v,v))"));
}

QTEST_APPLESS_MAIN(CalcLambdaTest)
#include "tst_calc_lambda.moc"
