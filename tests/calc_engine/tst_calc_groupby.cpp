// SPDX-License-Identifier: GPL-3.0-or-later
// M102 (D-118): GROUPBY, PIVOTBY and PERCENTOF. Hand-worked from Microsoft's
// documentation of the arguments (the data is H1:K7, a sales table: Region,
// Product, Sales, Qty); how the layout is decided where the documentation is
// silent is stated at the top of libs/calc_engine/src/functions/groupby*.cpp.
//
//   Region Product Sales Qty
//   East   Apple     10    1
//   East   Banana    20    2
//   West   Apple     30    3
//   West   Banana    40    4
//   East   Apple      5    5
//   West   Cherry    15    6

#include "m102_support.h"

using namespace QindaOffice::Calc;
using namespace M102;

class CalcGroupByTest : public QObject {
    Q_OBJECT
private slots:
    void percentOf();
    void groupsAndTotals();
    void headerModes();
    void orderAndFilter();
    void hierarchyAndSubtotals();
    void functionsAndColumns();
    void refusals();
    void spillsFollowTheData();
    void pivotCrossTab();
    void pivotOptions();
    void pivotPercentOf();
};

namespace {

Workbook sales()
{
    Workbook book;
    fillBlock(book); // A1:C3 = 1..9, E1:E3 text
    const char *const rows[][4] = {{"Region", "Product", "Sales", "Qty"}, {"East", "Apple", "10", "1"},
                                   {"East", "Banana", "20", "2"},         {"West", "Apple", "30", "3"},
                                   {"West", "Banana", "40", "4"},         {"East", "Apple", "5", "5"},
                                   {"West", "Cherry", "15", "6"}};
    for (qint32 r = 0; r < 7; ++r) {
        for (qint32 c = 0; c < 4; ++c) {
            const QString text = QString::fromLatin1(rows[r][c]);
            bool number = false;
            const double d = text.toDouble(&number);
            book.setCellValue(0, {r, 7 + c}, number ? Value(d) : Value(text));
        }
    }
    return book;
}

} // namespace

void CalcGroupByTest::percentOf()
{
    Workbook book = sales();
    M102_CHECK(book, "PERCENTOF(A1:A2,A1:A3)", "0.41666666666667");           // (1+4) / (1+4+7)
    M102_CHECK(book, "PERCENTOF(5,20)", "0.25");
    M102_CHECK(book, "PERCENTOF(A1,A9)", "#DIV/0!");                           // nothing to be a share of
    M102_CHECK(book, "PERCENTOF({1,\"x\",3},{1,\"x\",3,4})", "0.5");           // text is left out, as SUM does
    M102_CHECK(book, "PERCENTOF(1/0,5)", "#DIV/0!");
}

void CalcGroupByTest::groupsAndTotals()
{
    Workbook book = sales();
    M102_CHECK(book, "GROUPBY(H2:H7,J2:J7,SUM)", "East,35;West,85;Total,120");
    M102_CHECK(book, "GROUPBY(H2:H7,J2:J7,SUM,,0)", "East,35;West,85");             // total_depth 0
    M102_CHECK(book, "GROUPBY(H2:H7,J2:J7,SUM,,-1)", "Total,120;East,35;West,85");  // negative: first
    M102_CHECK(book, "GROUPBY(H2:H7,J2:J7,MAX)", "East,20;West,40;Total,40");
    M102_CHECK(book, "GROUPBY(H2:H7,J2:J7,COUNT)", "East,3;West,3;Total,6");
    M102_CHECK(book, "GROUPBY(H2:H7,J2:J7,LAMBDA(x,ROUND(AVERAGE(x),1)))", "East,11.7;West,28.3;Total,20");
    M102_CHECK(book, "GROUPBY(H2:H7,J2:J7,PERCENTOF)", "East,0.29166666666667;West,0.70833333333333;Total,1");
    M102_CHECK(book, "GROUPBY({\"a\";\"A\";\"b\"},{1;2;3},SUM)", "a,3;b,3;Total,6");   // keys ignore case
    M102_CHECK(book, "GROUPBY({10;2;2},{1;1;1},SUM)", "2,2;10,1;Total,3");           // numbers sort as numbers
    M102_CHECK(book, "GROUPBY({\"x\"},{5},SUM)", "x,5;Total,5");
    M102_CHECK(book, "GROUPBY(H2:H7,J2:J7,SUM,,0)", "East,35;West,85");
}

void CalcGroupByTest::headerModes()
{
    Workbook book = sales();
    // Detected: text over numbers means headers, and they show.
    M102_CHECK(book, "GROUPBY(H1:H7,J1:J7,SUM)", "Region,Sales;East,35;West,85;Total,120");
    M102_CHECK(book, "GROUPBY(H1:H7,J1:J7,SUM,3)", "Region,Sales;East,35;West,85;Total,120");
    M102_CHECK(book, "GROUPBY(H1:H7,J1:J7,SUM,1)", "East,35;West,85;Total,120");      // headers read, not shown
    M102_CHECK(book, "GROUPBY(H2:H7,J2:J7,SUM,2)", "Group,Value;East,35;West,85;Total,120"); // none, generated
    M102_CHECK(book, "GROUPBY(H2:I7,J2:J7,SUM,2,0)", "Group 1,Group 2,Value;East,Apple,15;,Banana,20;West,Apple,30;,Banana,40;,Cherry,15");
    // Mode 0: the header row is data, text summing to nothing.
    M102_CHECK(book, "GROUPBY(H1:H7,J1:J7,SUM,0)", "East,35;Region,0;West,85;Total,120");
    M102_CHECK(book, "GROUPBY(H1:H7,J1:J7,SUM,4)", "#VALUE!");
    M102_CHECK(book, "GROUPBY(H1:H7,J1:J7,SUM,-1)", "#VALUE!");
}

void CalcGroupByTest::orderAndFilter()
{
    Workbook book = sales();
    M102_CHECK(book, "GROUPBY(H2:H7,J2:J7,SUM,,,-1)", "West,85;East,35;Total,120");     // descending by the first field
    M102_CHECK(book, "GROUPBY(H2:H7,J2:J7,SUM,,,-2)", "West,85;East,35;Total,120");     // descending by the value
    M102_CHECK(book, "GROUPBY(H2:H7,J2:J7,SUM,,,2)", "East,35;West,85;Total,120");
    M102_CHECK(book, "GROUPBY(H2:I7,J2:J7,SUM,,0,-3)", "West,Banana,40;,Apple,30;,Cherry,15;East,Banana,20;,Apple,15");
    M102_CHECK(book, "GROUPBY(H2:I7,J2:J7,SUM,,0,{-3})", "West,Banana,40;,Apple,30;,Cherry,15;East,Banana,20;,Apple,15");
    M102_CHECK(book, "GROUPBY(H2:I7,J2:J7,SUM,,0,{1,-2})", "East,Banana,20;,Apple,15;West,Cherry,15;,Banana,40;,Apple,30");
    M102_CHECK(book, "GROUPBY(H2:H7,J2:J7,SUM,,,,J2:J7>10)", "East,20;West,85;Total,105");     // a filter per row
    M102_CHECK(book, "GROUPBY(H1:H7,J1:J7,SUM,3,,,J1:J7>10)", "Region,Sales;East,20;West,85;Total,105"); // spanning the header
    M102_CHECK(book, "GROUPBY(H2:H7,J2:J7,SUM,,,,{TRUE;FALSE;TRUE;FALSE;TRUE;FALSE})", "East,15;West,30;Total,45");
    M102_CHECK(book, "GROUPBY(H2:H7,J2:J7,SUM,,,,J2:J7>999)", "#CALC!");                       // nothing left
    M102_CHECK(book, "GROUPBY(H2:H7,J2:J7,SUM,,,,{TRUE;FALSE})", "#VALUE!");                    // wrong length
    M102_CHECK(book, "GROUPBY(H2:H7,J2:J7,SUM,,,9)", "#VALUE!");                                // no such column
    M102_CHECK(book, "GROUPBY(H2:H7,J2:J7,SUM,,,0)", "#VALUE!");
}

void CalcGroupByTest::hierarchyAndSubtotals()
{
    Workbook book = sales();
    M102_CHECK(book, "GROUPBY(H2:I7,J2:J7,SUM)",
               "East,Apple,15;,Banana,20;West,Apple,30;,Banana,40;,Cherry,15;Total,,120");   // an outer label once
    M102_CHECK(book, "GROUPBY(H2:I7,J2:J7,SUM,,2)",
               "East,Apple,15;,Banana,20;East Total,,35;West,Apple,30;,Banana,40;,Cherry,15;West Total,,85;Total,,120");
    M102_CHECK(book, "GROUPBY(H2:I7,J2:J7,SUM,,3)",
               "East,Apple,15;,Banana,20;East Total,,35;West,Apple,30;,Banana,40;,Cherry,15;West Total,,85;Total,,120"); // no level 3
    M102_CHECK(book, "GROUPBY(H2:I7,J2:J7,SUM,,-2)",
               "Total,,120;East Total,,35;East,Apple,15;,Banana,20;West Total,,85;West,Apple,30;,Banana,40;,Cherry,15");
    M102_CHECK(book, "GROUPBY(H2:I7,J2:J7,SUM,,1)",
               "East,Apple,15;,Banana,20;West,Apple,30;,Banana,40;,Cherry,15;Total,,120");
    // The table relationship: one line per combination, every label written.
    M102_CHECK(book, "GROUPBY(H2:I7,J2:J7,SUM,,,,,1)",
               "East,Apple,15;East,Banana,20;West,Apple,30;West,Banana,40;West,Cherry,15;Total,,120");
    M102_CHECK(book, "GROUPBY(H2:I7,J2:J7,SUM,,2,,,1)",                                       // no subtotals in a table
               "East,Apple,15;East,Banana,20;West,Apple,30;West,Banana,40;West,Cherry,15;Total,,120");
    M102_CHECK(book, "GROUPBY(H2:I7,J2:J7,SUM,,0,-3,,1)",
               "West,Banana,40;West,Apple,30;East,Banana,20;East,Apple,15;West,Cherry,15");
    M102_CHECK(book, "GROUPBY(H2:I7,J2:J7,SUM,,,,,2)", "#VALUE!");
    // A group's own aggregate is over its rows, not a sum of its children's.
    M102_CHECK(book, "GROUPBY(H2:I7,J2:J7,MAX,,2)",
               "East,Apple,10;,Banana,20;East Total,,20;West,Apple,30;,Banana,40;,Cherry,15;West Total,,40;Total,,40");
}

void CalcGroupByTest::functionsAndColumns()
{
    Workbook book = sales();
    M102_CHECK(book, "GROUPBY(H2:H7,J2:J7,HSTACK(SUM,COUNT))", "East,35,3;West,85,3;Total,120,6");
    M102_CHECK(book, "GROUPBY(H1:H7,J1:J7,HSTACK(SUM,COUNT))", "Region,Sum of Sales,Count of Sales;East,35,3;West,85,3;Total,120,6");
    M102_CHECK(book, "GROUPBY(H1:H7,J1:J7,HSTACK(MAX,LAMBDA(x,MIN(x))))", "Region,Max of Sales,Function 2 of Sales;East,20,5;West,40,15;Total,40,5");
    M102_CHECK(book, "GROUPBY(H2:H7,J2:K7,SUM)", "East,35,8;West,85,13;Total,120,21");
    M102_CHECK(book, "GROUPBY(H1:H7,J1:K7,SUM)", "Region,Sales,Qty;East,35,8;West,85,13;Total,120,21");
    M102_CHECK(book, "GROUPBY(H2:H7,J2:K7,HSTACK(SUM,MAX))", "East,35,20,8,5;West,85,40,13,6;Total,120,40,21,6"); // each column, each function
    M102_CHECK(book, "GROUPBY(H2:H7,J2:J7,LAMBDA(x,x))", "East,#CALC!;West,#CALC!;Total,#CALC!");              // a function gives one value
    M102_CHECK(book, "GROUPBY(H2:H7,J2:J7,LAMBDA(x,y,x))", "East,#VALUE!;West,#VALUE!;Total,#VALUE!");        // and takes one column
    M102_CHECK(book, "GROUPBY(H2:H7,J2:J7,LAMBDA(x,SUM(x)/0))", "East,#DIV/0!;West,#DIV/0!;Total,#DIV/0!");
}

void CalcGroupByTest::refusals()
{
    Workbook book = sales();
    M102_CHECK(book, "GROUPBY(H2:H7,J2:J6,SUM)", "#VALUE!");                          // different heights
    M102_CHECK(book, "GROUPBY(H2:H7,J2:J7,5)", "#VALUE!");                            // not a function
    M102_CHECK(book, "GROUPBY(H2:H7,J2:J7,\"SUM\")", "#VALUE!");
    M102_CHECK(book, "GROUPBY(H2:H7,J2:J7,NOSUCHFN)", "#NAME?");
    M102_CHECK(book, "GROUPBY(1/0,J2:J7,SUM)", "#DIV/0!");
    M102_CHECK(book, "GROUPBY(H2:H7,J2:J7,SUM,,\"x\")", "#VALUE!");                    // total_depth is a number
    M102_CHECK(book, "PIVOTBY(H2:H7,I2:I7,J2:J6,SUM)", "#VALUE!");
    M102_CHECK(book, "PIVOTBY(H2:H7,I2:I7,J2:J7,SUM,,,,,,,9)", "#VALUE!");           // relative_to 0..4
    M102_CHECK(book, "PIVOTBY(H2:H7,I2:I7,J2:J7,3)", "#VALUE!");
}

void CalcGroupByTest::spillsFollowTheData()
{
    Workbook book = sales();
    QVERIFY(book.setCellInput(0, {0, 14}, QStringLiteral("=GROUPBY(H2:H9,J2:J9,SUM)"))); // O1, two rows spare
    // Blank rows 8, 9 add a blank group (shown empty) and a total.
    book.setCellValue(0, {7, 7}, QStringLiteral("North"));
    book.setCellValue(0, {7, 9}, 7.0);
    QCOMPARE(book.cellValue(0, 0, 14), Value(QStringLiteral("East")));
    QCOMPARE(book.cellValue(0, 1, 14), Value(QStringLiteral("North")));
    QCOMPARE(book.cellValue(0, 1, 15), Value(7.0));
    QCOMPARE(book.cellValue(0, 3, 14), Value(QStringLiteral("")));                      // the blank key: an empty label
    QCOMPARE(book.cellValue(0, 4, 14), Value(QStringLiteral("Total")));
    QCOMPARE(book.cellValue(0, 4, 15), Value(127.0));
    book.setCellValue(0, {1, 9}, 100.0); // J2: East grows by 80
    QCOMPARE(book.cellValue(0, 0, 15), Value(125.0));
    QCOMPARE(book.cellValue(0, 4, 15), Value(217.0));
    // A new group appears in its place and the spill grows.
    book.setCellValue(0, {8, 7}, QStringLiteral("Central"));
    book.setCellValue(0, {8, 9}, 1.0);
    QCOMPARE(book.cellValue(0, 0, 14), Value(QStringLiteral("Central")));
    QCOMPARE(book.cellValue(0, 4, 14), Value(QStringLiteral("Total")));           // the blank group is gone: one line fewer
    QVERIFY(isBlank(book.cellValue(0, 5, 14)));
}

void CalcGroupByTest::pivotCrossTab()
{
    Workbook book = sales();
    M102_CHECK(book, "PIVOTBY(H2:H7,I2:I7,J2:J7,SUM)",
               ",Apple,Banana,Cherry,Total;East,15,20,,35;West,30,40,15,85;Total,45,60,15,120");
    M102_CHECK(book, "PIVOTBY(H1:H7,I1:I7,J1:J7,SUM)",                                 // headers over the row labels
               "Region,Apple,Banana,Cherry,Total;East,15,20,,35;West,30,40,15,85;Total,45,60,15,120");
    M102_CHECK(book, "PIVOTBY(H2:H7,I2:I7,J2:J7,SUM,,0,,0)", ",Apple,Banana,Cherry;East,15,20,;West,30,40,15");
    M102_CHECK(book, "PIVOTBY(H2:H7,I2:I7,J2:J7,COUNT)", ",Apple,Banana,Cherry,Total;East,2,1,,3;West,1,1,1,3;Total,3,2,1,6");
    M102_CHECK(book, "PIVOTBY(H2:H7,I2:I7,J2:J7,MAX,,-1,,-1)",                         // totals first
               ",Total,Apple,Banana,Cherry;Total,40,30,40,15;East,20,10,20,;West,40,30,40,15");
    // Two row fields with subtotals, one column group.
    M102_CHECK(book, "PIVOTBY(H2:I7,{\"x\";\"x\";\"x\";\"x\";\"x\";\"x\"},J2:J7,SUM,,2)",
               ",,x,Total;East,Apple,15,15;,Banana,20,20;East Total,,35,35;West,Apple,30,30;,Banana,40,40;,Cherry,15,15;West Total,,85,85;Total,,120,120");
    // Two column fields: a label row for each, an outer label on its group's first column.
    M102_CHECK(book, "PIVOTBY(I2:I7,HSTACK(H2:H7,J2:J7>15),J2:J7,SUM)",
               ",East,,West,,Total;,FALSE,TRUE,FALSE,TRUE,;Apple,15,,,30,45;Banana,,20,,40,60;Cherry,,,15,,15;"
               "Total,15,20,15,70,120");
    // Two value columns: each column group has one column per value, named in a row of their own.
    M102_CHECK(book, "PIVOTBY(H2:H7,I2:I7,J2:K7,SUM)",
               ",Apple,,Banana,,Cherry,,Total,;,Value 1,Value 2,Value 1,Value 2,Value 1,Value 2,Value 1,Value 2;"
               "East,15,6,20,2,,,35,8;West,30,3,40,4,15,6,85,13;Total,45,9,60,6,15,6,120,21");
}

void CalcGroupByTest::pivotOptions()
{
    Workbook book = sales();
    M102_CHECK(book, "PIVOTBY(H2:H7,I2:I7,J2:J7,SUM,,,-2)",                              // rows by their total, largest first
               ",Apple,Banana,Cherry,Total;West,30,40,15,85;East,15,20,,35;Total,45,60,15,120");
    M102_CHECK(book, "PIVOTBY(H2:H7,I2:I7,J2:J7,SUM,,,,,-1)",                            // columns in reverse
               ",Cherry,Banana,Apple,Total;East,,20,15,35;West,15,40,30,85;Total,15,60,45,120");
    M102_CHECK(book, "PIVOTBY(H2:H7,I2:I7,J2:J7,SUM,,,,,-2)",                            // columns by their total
               ",Banana,Apple,Cherry,Total;East,20,15,,35;West,40,30,15,85;Total,60,45,15,120");
    M102_CHECK(book, "PIVOTBY(H2:H7,I2:I7,J2:J7,SUM,,,,,,J2:J7>10)",
               ",Apple,Banana,Cherry,Total;East,,20,,20;West,30,40,15,85;Total,30,60,15,105");
    M102_CHECK(book, "PIVOTBY(H1:H7,I2:I7,J2:J7,SUM)", "#VALUE!");                         // different heights
    M102_CHECK(book, "PIVOTBY(H2:H7,I2:I7,J2:J7,SUM,,,,,,J2:J7>999)", "#CALC!");
}

void CalcGroupByTest::pivotPercentOf()
{
    Workbook book = sales();
    // relative_to 0: each column's total is 100%.
    M102_CHECK(book, "PIVOTBY(H2:H7,I2:I7,J2:J7,PERCENTOF)",
               ",Apple,Banana,Cherry,Total;East,0.33333333333333,0.33333333333333,,0.29166666666667;"
               "West,0.66666666666667,0.66666666666667,1,0.70833333333333;Total,1,1,1,1");
    // 1: each row's total is 100%.
    M102_CHECK(book, "PIVOTBY(H2:H7,I2:I7,J2:J7,PERCENTOF,,,,,,,1)",
               ",Apple,Banana,Cherry,Total;East,0.42857142857143,0.57142857142857,,1;"
               "West,0.35294117647059,0.47058823529412,0.17647058823529,1;Total,0.375,0.5,0.125,1");
    // 2: the grand total.
    M102_CHECK(book, "PIVOTBY(H2:H7,I2:I7,J2:J7,PERCENTOF,,,,,,,2)",
               ",Apple,Banana,Cherry,Total;East,0.125,0.16666666666667,,0.29166666666667;"
               "West,0.25,0.33333333333333,0.125,0.70833333333333;Total,0.375,0.5,0.125,1");
}

QTEST_APPLESS_MAIN(CalcGroupByTest)
#include "tst_calc_groupby.moc"
