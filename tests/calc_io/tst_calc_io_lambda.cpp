// SPDX-License-Identifier: GPL-3.0-or-later
// M102 (D-118) interchange for the 365 formula language. Excel stores LAMBDA
// and the functions after it as _xlfn.NAME, every LET / LAMBDA parameter as
// _xlpm.name (an optional one as [_xlpm.name]), the reference-trim operators
// as calls of _xlfn._TRO_TRAILING / _LEADING / _ALL, and a Name Manager
// LAMBDA as a definedName whose body is the same formula text. The workbook
// below is built by hand that way, loaded, evaluated, saved (schema-valid),
// and read back equal.

#include "xlsx_bridge.h"
#include "xlsx_formula.h"

#include "calc_io_schema.h"
#include "excel_inspect.h"
#include "excel_package.h"

#include <QCoreApplication>
#include <QFile>
#include <QTemporaryDir>

#include <QtTest>

using namespace QindaOffice::Calc;
using QindaOffice::Test::ExcelSheet;
using QindaOffice::Test::ExcelWorkbook;
using QindaOffice::Test::SavedCell;

class CalcIoLambdaTest : public QObject {
    Q_OBJECT
private slots:
    void spellingsRoundTrip();
    void trimOperatorsOnlyBecomeCallsInTheFile();
    void anExcelShapedWorkbookLoadsEvaluatesAndSaves();
    void namedLambdasSurviveTheirDefinitionChanges();

private:
    QTemporaryDir m_dir;
};

static CellAddr addr(const char *a1)
{
    const QString text = QString::fromLatin1(a1);
    int i = 0;
    while (i < text.size() && text.at(i).isLetter()) {
        ++i;
    }
    return {text.mid(i).toInt() - 1, colFromName(text.left(i)).value_or(0)};
}

static Value value(const Workbook &wb, qint32 sheet, const char *a1)
{
    const CellAddr at = addr(a1);
    return wb.cellValue(sheet, at.row, at.col);
}

static QString formulaText(const Workbook &wb, qint32 sheet, const char *a1)
{
    const Cell *cell = wb.sheetAt(sheet).cellAt(addr(a1));
    return cell != nullptr && cell->hasFormula() ? cell->formula : QStringLiteral("<no formula>");
}

void CalcIoLambdaTest::spellingsRoundTrip()
{
    const QList<QPair<QString, QString>> both = {
        {QStringLiteral("LAMBDA(x,x+1)(3)"), QStringLiteral("_xlfn.LAMBDA(_xlpm.x,_xlpm.x+1)(3)")},
        {QStringLiteral("LAMBDA(x,[y],IF(ISOMITTED(y),x,x+y))"),
         QStringLiteral("_xlfn.LAMBDA(_xlpm.x,[_xlpm.y],IF(_xlfn.ISOMITTED(_xlpm.y),_xlpm.x,_xlpm.x+_xlpm.y))")},
        {QStringLiteral("MAP(A1:A3,LAMBDA(x,x*2))"), QStringLiteral("_xlfn.MAP(A1:A3,_xlfn.LAMBDA(_xlpm.x,_xlpm.x*2))")},
        {QStringLiteral("REDUCE(0,A1:A3,LAMBDA(a,v,a+v))"),
         QStringLiteral("_xlfn.REDUCE(0,A1:A3,_xlfn.LAMBDA(_xlpm.a,_xlpm.v,_xlpm.a+_xlpm.v))")},
        {QStringLiteral("SCAN(0,A1:A3,LAMBDA(a,v,a+v))"),
         QStringLiteral("_xlfn.SCAN(0,A1:A3,_xlfn.LAMBDA(_xlpm.a,_xlpm.v,_xlpm.a+_xlpm.v))")},
        {QStringLiteral("MAKEARRAY(2,2,LAMBDA(r,c,r*c))"),
         QStringLiteral("_xlfn.MAKEARRAY(2,2,_xlfn.LAMBDA(_xlpm.r,_xlpm.c,_xlpm.r*_xlpm.c))")},
        {QStringLiteral("BYROW(A1:C3,SUM)"), QStringLiteral("_xlfn.BYROW(A1:C3,SUM)")},
        {QStringLiteral("BYCOL(A1:C3,LAMBDA(c,MAX(c)))"),
         QStringLiteral("_xlfn.BYCOL(A1:C3,_xlfn.LAMBDA(_xlpm.c,MAX(_xlpm.c)))")},
        {QStringLiteral("MAP(A1:A3,CONCAT)"), QStringLiteral("_xlfn.MAP(A1:A3,_xlfn.CONCAT)")},
        {QStringLiteral("MyFn(2)+MYFN2(A1)"), QStringLiteral("MyFn(2)+MYFN2(A1)")},
        {QStringLiteral("LET(f,LAMBDA(x,x+1),f(2))"),
         QStringLiteral("_xlfn.LET(_xlpm.f,_xlfn.LAMBDA(_xlpm.x,_xlpm.x+1),_xlpm.f(2))")},
        {QStringLiteral("LAMBDA(x,LAMBDA(y,x+y))(1)(2)"),
         QStringLiteral("_xlfn.LAMBDA(_xlpm.x,_xlfn.LAMBDA(_xlpm.y,_xlpm.x+_xlpm.y))(1)(2)")},
        {QStringLiteral("GROUPBY(A1:A9,B1:B9,SUM)"), QStringLiteral("_xlfn.GROUPBY(A1:A9,B1:B9,SUM)")},
        {QStringLiteral("GROUPBY(A1:A9,B1:B9,HSTACK(SUM,COUNT))"),
         QStringLiteral("_xlfn.GROUPBY(A1:A9,B1:B9,_xlfn.HSTACK(SUM,COUNT))")},
        {QStringLiteral("GROUPBY(A1:A9,B1:B9,PERCENTOF)"), QStringLiteral("_xlfn.GROUPBY(A1:A9,B1:B9,_xlfn.PERCENTOF)")},
        {QStringLiteral("PIVOTBY(A1:A9,B1:B9,C1:C9,SUM,3,2,-1,1,1)"),
         QStringLiteral("_xlfn.PIVOTBY(A1:A9,B1:B9,C1:C9,SUM,3,2,-1,1,1)")},
        {QStringLiteral("TRIMRANGE(A1:A9)"), QStringLiteral("_xlfn.TRIMRANGE(A1:A9)")},
        {QStringLiteral("TEXTSPLIT(\"a,b\",\",\")"), QStringLiteral("_xlfn.TEXTSPLIT(\"a,b\",\",\")")},
        {QStringLiteral("REGEXTEST(A1,\"\\d+\")"), QStringLiteral("_xlfn.REGEXTEST(A1,\"\\d+\")")},
        {QStringLiteral("REGEXEXTRACT(A1,\"\\d+\",1)"), QStringLiteral("_xlfn.REGEXEXTRACT(A1,\"\\d+\",1)")},
        {QStringLiteral("REGEXREPLACE(A1,\"a\",\"b\")"), QStringLiteral("_xlfn.REGEXREPLACE(A1,\"a\",\"b\")")},
        {QStringLiteral("ARRAYTOTEXT(A1:B2,1)+LEN(VALUETOTEXT(A1))"),
         QStringLiteral("_xlfn.ARRAYTOTEXT(A1:B2,1)+LEN(_xlfn.VALUETOTEXT(A1))")},
        {QStringLiteral("ENCODEURL(A1)&FILTERXML(A2,\"//a\")"), QStringLiteral("_xlfn.ENCODEURL(A1)&_xlfn.FILTERXML(A2,\"//a\")")},
        {QStringLiteral("DBCS(A1)&ASC(A2)&JIS(A3)&BAHTTEXT(1)"), QStringLiteral("_xlfn.DBCS(A1)&ASC(A2)&JIS(A3)&BAHTTEXT(1)")},
        {QStringLiteral("AREAS((A1,B2))+SUM(A1:C3 B2:D4)+SUM((A1:A2,C1:C2))"),
         QStringLiteral("AREAS((A1,B2))+SUM(A1:C3 B2:D4)+SUM((A1:A2,C1:C2))")},
        {QStringLiteral("LENB(A1)+EUROCONVERT(1,\"DEM\",\"EUR\")+CELL(\"address\",A1)+INFO(\"recalc\")"),
         QStringLiteral("LENB(A1)+EUROCONVERT(1,\"DEM\",\"EUR\")+CELL(\"address\",A1)+INFO(\"recalc\")")},
    };
    for (const auto &[engine, file] : both) {
        QCOMPARE(IO::formulaForFile(engine), file);
        QCOMPARE(IO::formulaFromFile(file), engine);
    }
    // A LET name is no worksheet function: it is never prefixed, and an
    // optional parameter written as a column reference is not one.
    QCOMPARE(IO::formulaForFile(QStringLiteral("LET(CONCAT,1,MAP(A1:A2,LAMBDA(v,v+CONCAT)))")),
             QStringLiteral("_xlfn.LET(_xlpm.CONCAT,1,_xlfn.MAP(A1:A2,_xlfn.LAMBDA(_xlpm.v,_xlpm.v+_xlpm.CONCAT)))"));
    QCOMPARE(IO::formulaForFile(QStringLiteral("Table1[[#This Row],[Qty]]+LAMBDA(x,[y],x)(1)"), QStringLiteral("Table1")),
             QStringLiteral("Table1[[#This Row],[Qty]]+_xlfn.LAMBDA(_xlpm.x,[_xlpm.y],_xlpm.x)(1)"));
    // A name that spells a future function stays a name outside the helpers;
    // as an argument of one the file layer (which sees no names) takes it for the function.
    QCOMPARE(IO::formulaForFile(QStringLiteral("SUM(Days)+MAP(A1:A2,Days)")), QStringLiteral("SUM(Days)+_xlfn.MAP(A1:A2,_xlfn.DAYS)"));
}

void CalcIoLambdaTest::trimOperatorsOnlyBecomeCallsInTheFile()
{
    const QList<QPair<QString, QString>> both = {
        {QStringLiteral("SUM(A1:.E10)"), QStringLiteral("SUM(_xlfn._TRO_TRAILING(A1:E10))")},
        {QStringLiteral("SUM(A1.:E10)"), QStringLiteral("SUM(_xlfn._TRO_LEADING(A1:E10))")},
        {QStringLiteral("SUM(A1.:.E10)"), QStringLiteral("SUM(_xlfn._TRO_ALL(A1:E10))")},
        {QStringLiteral("SUM(A:.A)+COUNT(B.:.B)"), QStringLiteral("SUM(_xlfn._TRO_TRAILING(A:A))+COUNT(_xlfn._TRO_ALL(B:B))")},
        {QStringLiteral("SUM(Sheet2!A1.:.E10)"), QStringLiteral("SUM(_xlfn._TRO_ALL(Sheet2!A1:E10))")},
        {QStringLiteral("SUM('My Data'!$A$1:.$E$10)"), QStringLiteral("SUM(_xlfn._TRO_TRAILING('My Data'!$A$1:$E$10))")},
    };
    for (const auto &[engine, file] : both) {
        QCOMPARE(IO::formulaForFile(engine), file);
        QCOMPARE(IO::formulaFromFile(file), engine);
    }
    // A call whose argument is not a plain range stays a call (it evaluates too).
    const QString odd = QStringLiteral("SUM(_xlfn._TRO_ALL(INDEX(A:A,1):B9))");
    QCOMPARE(IO::formulaFromFile(odd), QStringLiteral("SUM(_TRO_ALL(INDEX(A:A,1):B9))"));
    QCOMPARE(IO::formulaForFile(IO::formulaFromFile(odd)), odd);
    // The function form of the same thing is not turned into dots.
    QCOMPARE(IO::formulaForFile(QStringLiteral("TRIMRANGE(A1:E10,2,2)")), QStringLiteral("_xlfn.TRIMRANGE(A1:E10,2,2)"));
    // Text that merely contains the dots is left alone.
    QCOMPARE(IO::formulaForFile(QStringLiteral("\"A1:.E10\"&\".:\"")), QStringLiteral("\"A1:.E10\"&\".:\""));
}

void CalcIoLambdaTest::anExcelShapedWorkbookLoadsEvaluatesAndSaves()
{
    ExcelWorkbook book;
    book.sheets.append(ExcelSheet{QStringLiteral("Data"), QByteArrayLiteral(
        "<row r=\"1\"><c r=\"A1\"><v>1</v></c>"
        "<c r=\"B1\"><f>_xlfn.LAMBDA(_xlpm.x,_xlpm.x+1)(3)</f><v>4</v></c>"
        "<c r=\"C1\"><f>MYFN(2)</f><v>21</v></c>"
        "<c r=\"D1\"><f>_xlfn.LET(_xlpm.f,_xlfn.LAMBDA(_xlpm.n,_xlpm.n*2),_xlpm.f(3))</f><v>6</v></c>"
        "<c r=\"E1\"><f>SUM(_xlfn._TRO_TRAILING(A1:A9))</f><v>6</v></c>"
        "<c r=\"F1\"><f>_xlfn.LAMBDA(_xlpm.x,[_xlpm.y],IF(_xlfn.ISOMITTED(_xlpm.y),_xlpm.x,_xlpm.x+_xlpm.y))(5)</f><v>5</v></c></row>"
        "<row r=\"2\"><c r=\"A2\"><v>2</v></c>"
        "<c r=\"B2\"><f t=\"array\" ref=\"B2:B4\">_xlfn.MAP(A1:A3,_xlfn.LAMBDA(_xlpm.x,_xlpm.x*2))</f><v>2</v></c>"
        "<c r=\"C2\"><f>_xlfn.REDUCE(0,A1:A3,_xlfn.LAMBDA(_xlpm.a,_xlpm.v,_xlpm.a+_xlpm.v))</f><v>6</v></c>"
        "<c r=\"D2\"><f>_xlfn.BYROW(A1:B3,SUM)</f><v>1</v></c></row>"
        "<row r=\"3\"><c r=\"A3\"><v>3</v></c><c r=\"B3\"><v>4</v></c></row>"
        "<row r=\"4\"><c r=\"B4\"><v>6</v></c></row>"), {}, {}});
    book.definedNames = QByteArrayLiteral(
        "<definedName name=\"MYFN\" comment=\"x: the number to scale\">"
        "_xlfn.LAMBDA(_xlpm.x,Data!$A$1+_xlpm.x*10)</definedName>");
    QFile source(m_dir.filePath(QStringLiteral("lambda.xlsx")));
    QVERIFY(source.open(QIODevice::WriteOnly));
    source.write(book.build());
    source.close();

    const auto check = [](const Workbook &wb) {
        QCOMPARE(value(wb, 0, "B1"), Value(4.0));
        QCOMPARE(value(wb, 0, "C1"), Value(21.0));              // the name's LAMBDA, A1 = 1
        QCOMPARE(value(wb, 0, "D1"), Value(6.0));
        QCOMPARE(value(wb, 0, "E1"), Value(6.0));               // the trimmed column
        QCOMPARE(value(wb, 0, "F1"), Value(5.0));               // the optional parameter left out
        QCOMPARE(value(wb, 0, "B2"), Value(2.0));
        QCOMPARE(value(wb, 0, "B3"), Value(4.0));
        QCOMPARE(value(wb, 0, "B4"), Value(6.0));
        QCOMPARE(value(wb, 0, "C2"), Value(6.0));
        QCOMPARE(value(wb, 0, "D2"), Value(5.0));               // BYROW(A1:B3,SUM): row 1 is 1 + 4
    };
    Workbook wb;
    QString error;
    QVERIFY2(IO::readXlsxFile(source.fileName(), &wb, &error), qPrintable(error));
    check(wb);
    // The engine's text: prefixes off, parameters plain, the trim as dots.
    QCOMPARE(formulaText(wb, 0, "B1"), QStringLiteral("LAMBDA(x,x+1)(3)"));
    QCOMPARE(formulaText(wb, 0, "C1"), QStringLiteral("MYFN(2)"));
    QCOMPARE(formulaText(wb, 0, "E1"), QStringLiteral("SUM(A1:.A9)"));
    QCOMPARE(formulaText(wb, 0, "F1"), QStringLiteral("LAMBDA(x,[y],IF(ISOMITTED(y),x,x+y))(5)"));
    QCOMPARE(wb.definedNames().size(), 1);
    QCOMPARE(wb.definedNames().first().formula, QStringLiteral("LAMBDA(x,Data!$A$1+x*10)"));
    QCOMPARE(wb.definedNames().first().comment, QStringLiteral("x: the number to scale"));

    const QString saved = m_dir.filePath(QStringLiteral("lambda-saved.xlsx"));
    QVERIFY2(IO::writeXlsxFile(wb, saved, &error), qPrintable(error));
    QQO_VERIFY_XLSX_SCHEMA(saved);
    const auto package = QindaOffice::Ooxml::Package::load(saved);
    QVERIFY(package);
    const QHash<QString, SavedCell> cells =
        QindaOffice::Test::savedCells(*package, QStringLiteral("xl/worksheets/sheet1.xml"));
    // <f> text exactly as Excel writes it.
    QCOMPARE(cells.value(QStringLiteral("B1")).formula, QStringLiteral("_xlfn.LAMBDA(_xlpm.x,_xlpm.x+1)(3)"));
    QCOMPARE(cells.value(QStringLiteral("C1")).formula, QStringLiteral("MYFN(2)"));
    QCOMPARE(cells.value(QStringLiteral("D1")).formula,
             QStringLiteral("_xlfn.LET(_xlpm.f,_xlfn.LAMBDA(_xlpm.n,_xlpm.n*2),_xlpm.f(3))"));
    QCOMPARE(cells.value(QStringLiteral("E1")).formula, QStringLiteral("SUM(_xlfn._TRO_TRAILING(A1:A9))"));
    QCOMPARE(cells.value(QStringLiteral("F1")).formula,
             QStringLiteral("_xlfn.LAMBDA(_xlpm.x,[_xlpm.y],IF(_xlfn.ISOMITTED(_xlpm.y),_xlpm.x,_xlpm.x+_xlpm.y))(5)"));
    QCOMPARE(cells.value(QStringLiteral("B2")).formula, QStringLiteral("_xlfn.MAP(A1:A3,_xlfn.LAMBDA(_xlpm.x,_xlpm.x*2))"));
    QCOMPARE(cells.value(QStringLiteral("C2")).formula,
             QStringLiteral("_xlfn.REDUCE(0,A1:A3,_xlfn.LAMBDA(_xlpm.a,_xlpm.v,_xlpm.a+_xlpm.v))"));
    QCOMPARE(cells.value(QStringLiteral("D2")).formula, QStringLiteral("_xlfn.BYROW(A1:B3,SUM)"));
    const auto names = QindaOffice::Test::savedDefinedNames(*package);
    QCOMPARE(names.size(), 1);
    QCOMPARE(names.first().name, QStringLiteral("MYFN"));
    QCOMPARE(names.first().body, QStringLiteral("_xlfn.LAMBDA(_xlpm.x,Data!$A$1+_xlpm.x*10)"));
    QCOMPARE(names.first().comment, QStringLiteral("x: the number to scale"));

    Workbook back;
    QVERIFY2(IO::readXlsxFile(saved, &back, &error), qPrintable(error));
    check(back);
    for (const char *a1 : {"B1", "C1", "D1", "E1", "F1", "B2", "C2", "D2"}) {
        QCOMPARE(formulaText(back, 0, a1), formulaText(wb, 0, a1));
    }
    QCOMPARE(back.definedNames().size(), wb.definedNames().size());
    for (qsizetype i = 0; i < wb.definedNames().size(); ++i) {
        QCOMPARE(back.definedNames().at(i).name, wb.definedNames().at(i).name);
        QCOMPARE(back.definedNames().at(i).formula, wb.definedNames().at(i).formula);
        QCOMPARE(back.definedNames().at(i).comment, wb.definedNames().at(i).comment);
    }
}

void CalcIoLambdaTest::namedLambdasSurviveTheirDefinitionChanges()
{
    ExcelWorkbook book;
    book.sheets.append(ExcelSheet{QStringLiteral("Data"), QByteArrayLiteral(
        "<row r=\"1\"><c r=\"A1\"><v>1</v></c><c r=\"B1\"><f>ADDA(10)</f><v>11</v></c>"
        "<c r=\"C1\"><f>SUMTO(4)</f><v>10</v></c></row>"), {}, {}});
    book.definedNames = QByteArrayLiteral(
        "<definedName name=\"ADDA\">_xlfn.LAMBDA(_xlpm.x,_xlpm.x+Data!$A$1)</definedName>"
        "<definedName name=\"SUMTO\">_xlfn.LAMBDA(_xlpm.n,IF(_xlpm.n&lt;=0,0,_xlpm.n+SUMTO(_xlpm.n-1)))</definedName>");
    QFile source(m_dir.filePath(QStringLiteral("named.xlsx")));
    QVERIFY(source.open(QIODevice::WriteOnly));
    source.write(book.build());
    source.close();
    Workbook wb;
    QString error;
    QVERIFY2(IO::readXlsxFile(source.fileName(), &wb, &error), qPrintable(error));
    QCOMPARE(value(wb, 0, "B1"), Value(11.0));
    QCOMPARE(value(wb, 0, "C1"), Value(10.0));
    // Editing the cell the name reads recalculates the cell that calls it.
    wb.setCellValue(0, addr("A1"), 5.0);
    QCOMPARE(value(wb, 0, "B1"), Value(15.0));
    // Redefining the name (the Name Manager's edit) and recalculating.
    QList<DefinedName> names = wb.definedNames();
    names[0].formula = QStringLiteral("LAMBDA(x,x*100)");
    names[0].ast = nullptr;
    wb.setDefinedNames(names);
    wb.recalcAll();
    QCOMPARE(value(wb, 0, "B1"), Value(1000.0));
    const QString saved = m_dir.filePath(QStringLiteral("named-saved.xlsx"));
    QVERIFY2(IO::writeXlsxFile(wb, saved, &error), qPrintable(error));
    QQO_VERIFY_XLSX_SCHEMA(saved);
    const auto package = QindaOffice::Ooxml::Package::load(saved);
    QVERIFY(package);
    const auto saved_names = QindaOffice::Test::savedDefinedNames(*package);
    QCOMPARE(saved_names.value(0).body, QStringLiteral("_xlfn.LAMBDA(_xlpm.x,_xlpm.x*100)"));
    QCOMPARE(saved_names.value(1).body, QStringLiteral("_xlfn.LAMBDA(_xlpm.n,IF(_xlpm.n<=0,0,_xlpm.n+SUMTO(_xlpm.n-1)))"));
}

int main(int argc, char *argv[])
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QCoreApplication app(argc, argv);
    CalcIoLambdaTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_calc_io_lambda.moc"
