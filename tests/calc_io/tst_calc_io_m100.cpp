// SPDX-License-Identifier: GPL-3.0-or-later
// M100 (D-116): the workbook formulas of the financial, engineering and maths
// functions through the xlsx bridge. A package built by hand the way Excel
// writes it (excel_package.h) carries one formula per new function, spelled
// as Excel spells them - _xlfn. on the 2013 and later ones (ACOT, ACOTH,
// ERF.PRECISE, ERFC.PRECISE, IMCOSH, IMCOT, IMCSC, IMCSCH, IMSEC, IMSECH,
// IMSINH, IMTAN), nothing on the Analysis ToolPak names and on ISO.CEILING
// (the ISO/IEC 29500 name) - with cached values of 0 so the load's
// recalculation has to produce every number. It is loaded, saved, checked
// against the ECMA-376 schemas and against the formula text Excel would
// write, loaded again, and compared cell for cell.

#include "xlsx_bridge.h"
#include "xlsx_formula.h"

#include "calc_io_schema.h"
#include "excel_inspect.h"
#include "excel_package.h"

#include <QCoreApplication>
#include <QFile>
#include <QTemporaryDir>

#include <QtTest>

#include <cmath>

using namespace QindaOffice::Calc;
using QindaOffice::Test::ExcelSheet;
using QindaOffice::Test::ExcelWorkbook;
using QindaOffice::Test::SavedCell;

class CalcIoM100Test : public QObject {
    Q_OBJECT
private slots:
    void everyNewFunctionLoadsSavesAndReadsBack();
    void futureFunctionPrefixesAreExcels();
    void isoCeilingReadsEitherWayAndWritesBare();

private:
    QTemporaryDir m_dir;
};

namespace {

struct Row {
    const char *file;   // the <f> text, as Excel writes it
    const char *engine; // the text the engine shows ("" = the same)
    double number;      // expected value when `text` is null
    const char *text;
};

// Data in E1:E3 (complex text) and F1:F3 (coefficients), formulas in A.
const Row kRows[] = {
    {"ACCRINT(DATE(2008,3,1),DATE(2008,8,31),DATE(2008,5,1),0.1,1000,2,0)", "", 16.666666666666668, nullptr},
    {"ACCRINTM(DATE(2008,4,1),DATE(2008,6,15),0.1,1000,3)", "", 20.547945205479452, nullptr},
    {"AMORDEGRC(2400,DATE(2008,8,19),DATE(2008,12,31),300,1,0.15,1)", "", 776, nullptr},
    {"AMORLINC(2400,DATE(2008,8,19),DATE(2008,12,31),300,1,0.15,1)", "", 360, nullptr},
    {"COUPDAYBS(DATE(2011,1,25),DATE(2011,11,15),2,1)", "", 71, nullptr},
    {"COUPDAYS(DATE(2011,1,25),DATE(2011,11,15),2,1)", "", 181, nullptr},
    {"COUPDAYSNC(DATE(2011,1,25),DATE(2011,11,15),2,1)", "", 110, nullptr},
    {"COUPNCD(DATE(2011,1,25),DATE(2011,11,15),2,1)", "", 40678, nullptr},
    {"COUPNUM(DATE(2011,1,25),DATE(2011,11,15),2,1)", "", 2, nullptr},
    {"COUPPCD(DATE(2011,1,25),DATE(2011,11,15),2,1)", "", 40497, nullptr},
    {"DISC(DATE(2007,1,25),DATE(2007,6,15),97.975,100,1)", "", 0.05242021276595766, nullptr},
    {"DOLLARDE(1.02,16)", "", 1.125, nullptr},
    {"DOLLARFR(1.125,16)", "", 1.02, nullptr},
    {"DURATION(DATE(2008,1,1),DATE(2016,1,1),0.08,0.09,2,1)", "", 5.993774955545185, nullptr},
    {"INTRATE(DATE(2008,2,15),DATE(2008,5,15),1000000,1014420,2)", "", 0.05768, nullptr},
    {"ISPMT(0.1/12,1,36,8000000)", "", -64814.81481481481, nullptr},
    {"MDURATION(DATE(2008,1,1),DATE(2016,1,1),0.08,0.09,2,1)", "", 5.735669813918838, nullptr},
    {"ODDFPRICE(DATE(2008,11,11),DATE(2021,3,1),DATE(2008,10,15),DATE(2009,3,1),0.0785,0.0625,100,2,1)", "", 113.59771747407889, nullptr},
    {"ODDFYIELD(DATE(2008,11,11),DATE(2021,3,1),DATE(2008,10,15),DATE(2009,3,1),0.0575,84.5,100,2,0)", "", 0.0772455415978174, nullptr},
    {"ODDLPRICE(DATE(2008,2,7),DATE(2008,6,15),DATE(2007,10,15),0.0375,0.0405,100,2,0)", "", 99.8782860147213, nullptr},
    {"ODDLYIELD(DATE(2008,4,20),DATE(2008,6,15),DATE(2007,12,24),0.0375,99.875,100,2,0)", "", 0.045192235629169, nullptr},
    {"PRICE(DATE(2008,2,15),DATE(2017,11,15),0.0575,0.065,100,2,0)", "", 94.63436162132213, nullptr},
    {"PRICEDISC(DATE(2008,2,16),DATE(2008,3,1),0.0525,100,2)", "", 99.79583333333333, nullptr},
    {"PRICEMAT(DATE(2008,2,15),DATE(2008,4,13),DATE(2007,11,11),0.061,0.061,0)", "", 99.98449887555694, nullptr},
    {"RECEIVED(DATE(2008,2,15),DATE(2008,5,15),1000000,0.0575,2)", "", 1014584.6544071, nullptr},
    {"TBILLEQ(DATE(2008,3,31),DATE(2008,6,1),0.0914)", "", 0.09415149356594302, nullptr},
    {"TBILLPRICE(DATE(2008,3,31),DATE(2008,6,1),0.09)", "", 98.45, nullptr},
    {"TBILLYIELD(DATE(2008,3,31),DATE(2008,6,1),98.45)", "", 0.09141696292534234, nullptr},
    {"VDB(2400,300,10,0,0.875,1.5)", "", 315, nullptr},
    {"YIELD(DATE(2008,2,15),DATE(2016,11,15),0.0575,95.04287,100,2,0)", "", 0.0650000068807548, nullptr},
    {"YIELDDISC(DATE(2008,2,16),DATE(2008,3,1),99.795,100,2)", "", 0.05282257198686, nullptr},
    {"YIELDMAT(DATE(2008,3,15),DATE(2008,11,3),DATE(2007,11,8),0.0625,100.0123,0)", "", 0.06095433369154, nullptr},
    {"BESSELI(1.5,1)", "", 0.981666428475, nullptr},
    {"BESSELJ(1.9,2)", "", 0.32992582867, nullptr},
    {"BESSELK(1.5,1)", "", 0.277387803632, nullptr},
    {"BESSELY(2.5,1)", "", 0.145918137508, nullptr},
    {"COMPLEX(3,4,\"j\")", "", 0, "3+4j"},
    {"CONVERT(68,\"F\",\"C\")", "", 20, nullptr},
    {"ERF(0.745)", "", 0.707928920095738, nullptr},
    {"_xlfn.ERF.PRECISE(1)", "ERF.PRECISE(1)", 0.842700792949715, nullptr},
    {"ERFC(1)", "", 0.157299207050285, nullptr},
    {"_xlfn.ERFC.PRECISE(1)", "ERFC.PRECISE(1)", 0.157299207050285, nullptr},
    {"IMABS(\"5+12i\")", "", 13, nullptr},
    {"IMAGINARY(\"3+4i\")", "", 4, nullptr},
    {"IMARGUMENT(\"3+4i\")", "", 0.927295218001612, nullptr},
    {"IMCONJUGATE(\"3+4i\")", "", 0, "3-4i"},
    {"IMCOS(\"1+i\")", "", 0, "0.833730025131149-0.988897705762865i"},
    {"_xlfn.IMCOSH(\"1+i\")", "IMCOSH(\"1+i\")", 0, "0.833730025131149+0.988897705762865i"},
    {"_xlfn.IMCOT(\"1+i\")", "IMCOT(\"1+i\")", 0, "0.217621561854403-0.868014142895925i"},
    {"_xlfn.IMCSC(\"1+i\")", "IMCSC(\"1+i\")", 0, "0.621518017170428-0.303931001628426i"},
    {"_xlfn.IMCSCH(\"1+i\")", "IMCSCH(\"1+i\")", 0, "0.303931001628426-0.621518017170428i"},
    {"IMDIV(\"-238+240i\",\"10+24i\")", "", 0, "5+12i"},
    {"IMEXP(\"1+i\")", "", 0, "1.46869393991589+2.28735528717884i"},
    {"IMLN(\"3+4i\")", "", 0, "1.6094379124341+0.927295218001612i"},
    {"IMLOG10(\"3+4i\")", "", 0, "0.698970004336019+0.402719196273373i"},
    {"IMLOG2(\"3+4i\")", "", 0, "2.32192809488736+1.33780421245098i"},
    {"IMPOWER(\"2+3i\",3)", "", 0, "-46+9i"},
    {"IMPRODUCT(\"3+4i\",\"5-3i\")", "", 0, "27+11i"},
    {"IMREAL(\"6-9i\")", "", 6, nullptr},
    {"_xlfn.IMSEC(\"1+i\")", "IMSEC(\"1+i\")", 0, "0.498337030555187+0.591083841721045i"},
    {"_xlfn.IMSECH(\"1+i\")", "IMSECH(\"1+i\")", 0, "0.498337030555187-0.591083841721045i"},
    {"IMSIN(\"3+4i\")", "", 0, "3.85373803791938-27.0168132580039i"},
    {"_xlfn.IMSINH(\"1+i\")", "IMSINH(\"1+i\")", 0, "0.634963914784736+1.29845758141598i"},
    {"IMSQRT(\"1+i\")", "", 0, "1.09868411346781+0.455089860562227i"},
    {"IMSUB(\"13+4i\",\"5+3i\")", "", 0, "8+i"},
    {"IMSUM($E$1:$E$3)", "", 0, "9+i"},
    {"_xlfn.IMTAN(\"1+i\")", "IMTAN(\"1+i\")", 0, "0.271752585319512+1.08392332733869i"},
    {"_xlfn.ACOT(2)", "ACOT(2)", 0.463647609000806, nullptr},
    {"_xlfn.ACOTH(6)", "ACOTH(6)", 0.168236118310606, nullptr},
    {"FACTDOUBLE(7)", "", 105, nullptr},
    {"ISO.CEILING(4.3,-2)", "", 6, nullptr},
    {"MULTINOMIAL(2,3,4)", "", 1260, nullptr},
    {"ROMAN(499,1)", "", 0, "LDVLIV"},
    {"SERIESSUM(2,0,1,$F$1:$F$3)", "", 17, nullptr},
};

QByteArray sheetXml()
{
    QByteArray rows;
    const int count = int(sizeof(kRows) / sizeof(kRows[0]));
    for (int i = 0; i < count; ++i) {
        const int r = i + 1;
        rows += "<row r=\"" + QByteArray::number(r) + "\"><c r=\"A" + QByteArray::number(r) + "\"><f>"
            + QByteArray(kRows[i].file).replace("&", "&amp;") + "</f><v>0</v></c>";
        if (r == 1) rows += "<c r=\"E1\" t=\"inlineStr\"><is><t>1+2i</t></is></c><c r=\"F1\"><v>1</v></c>";
        if (r == 2) rows += "<c r=\"E2\" t=\"inlineStr\"><is><t>3-i</t></is></c><c r=\"F2\"><v>2</v></c>";
        if (r == 3) rows += "<c r=\"E3\"><v>5</v></c><c r=\"F3\"><v>3</v></c>";
        rows += "</row>";
    }
    return rows;
}

CellAddr addr(int row)
{
    return {row, 0};
}

bool near(double got, double want)
{
    return std::abs(got - want) <= 1e-9 * std::max(1.0, std::abs(want));
}

} // namespace

void CalcIoM100Test::everyNewFunctionLoadsSavesAndReadsBack()
{
    ExcelWorkbook book;
    book.sheets.append(ExcelSheet{QStringLiteral("M100"), sheetXml(), {}, {}});
    const QString source = m_dir.filePath(QStringLiteral("m100.xlsx"));
    QFile file(source);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(book.build());
    file.close();

    Workbook first;
    QString error;
    QVERIFY2(IO::readXlsxFile(source, &first, &error), qPrintable(error));
    const int count = int(sizeof(kRows) / sizeof(kRows[0]));
    for (int i = 0; i < count; ++i) {
        const Value got = first.cellValue(0, i, 0);
        const Row &row = kRows[i];
        QVERIFY2(!isErr(got), qPrintable(QStringLiteral("%1 = %2").arg(QString::fromLatin1(row.file), toText(got))));
        if (row.text != nullptr) {
            QCOMPARE(got, Value(QString::fromUtf8(row.text)));
        } else {
            QVERIFY2(isNumber(got) && near(std::get<double>(got), row.number),
                     qPrintable(QStringLiteral("%1 = %2, want %3").arg(QString::fromLatin1(row.file), toText(got)).arg(row.number)));
        }
        // The engine's text carries no _xlfn. prefix.
        const QString shown = QString::fromLatin1(row.engine[0] != '\0' ? row.engine : row.file);
        QCOMPARE(first.sheetAt(0).cellAt(addr(i))->formula, shown);
    }

    const QString saved = m_dir.filePath(QStringLiteral("m100-saved.xlsx"));
    QVERIFY2(IO::writeXlsxFile(first, saved, &error), qPrintable(error));
    QQO_VERIFY_XLSX_SCHEMA(saved);

    // <f> as Excel writes it, and a cached value of the right type.
    const auto package = QindaOffice::Ooxml::Package::load(saved);
    QVERIFY(package);
    const QHash<QString, SavedCell> cells = QindaOffice::Test::savedCells(*package, QStringLiteral("xl/worksheets/sheet1.xml"));
    for (int i = 0; i < count; ++i) {
        const SavedCell cell = cells.value(QStringLiteral("A%1").arg(i + 1));
        QVERIFY2(cell.hasFormula, qPrintable(QString::fromLatin1(kRows[i].file)));
        QCOMPARE(cell.formula, QString::fromLatin1(kRows[i].file));
        if (kRows[i].text != nullptr) {
            QCOMPARE(cell.type, QStringLiteral("str"));
            QCOMPARE(cell.value, QString::fromUtf8(kRows[i].text));
        } else {
            QVERIFY2(cell.type.isEmpty() || cell.type == QLatin1String("n"),
                     qPrintable(QStringLiteral("%1 saved as t=%2").arg(QString::fromLatin1(kRows[i].file), cell.type)));
            QVERIFY(near(cell.value.toDouble(), kRows[i].number));
        }
    }

    Workbook back;
    QVERIFY2(IO::readXlsxFile(saved, &back, &error), qPrintable(error));
    for (int i = 0; i < count; ++i) {
        QCOMPARE(back.cellValue(0, i, 0), first.cellValue(0, i, 0));
        QCOMPARE(back.sheetAt(0).cellAt(addr(i))->formula, first.sheetAt(0).cellAt(addr(i))->formula);
    }
}

// The 2013 and later functions are written with _xlfn. and read without it;
// the older ones (the Analysis ToolPak names) are neither. Each direction on
// its own, so a name missing from the table shows up as the one that fails.
void CalcIoM100Test::futureFunctionPrefixesAreExcels()
{
    const char *future[] = {"ACOT", "ACOTH", "ERF.PRECISE", "ERFC.PRECISE", "IMCOSH", "IMCOT", "IMCSC", "IMCSCH", "IMSEC", "IMSECH", "IMSINH", "IMTAN"};
    for (const char *name : future) {
        const QString bare = QStringLiteral("%1(1)").arg(QString::fromLatin1(name));
        const QString prefixed = QStringLiteral("_xlfn.") + bare;
        QCOMPARE(IO::formulaForFile(bare), prefixed);
        QCOMPARE(IO::formulaFromFile(prefixed), bare);
        QCOMPARE(IO::futureFunctionPrefix(QString::fromLatin1(name)), QStringLiteral("_xlfn."));
    }
    const char *plain[] = {"ACCRINT", "AMORDEGRC", "BESSELI", "BESSELY", "COMPLEX", "CONVERT", "COUPNUM", "DOLLARDE", "DURATION", "ERF", "ERFC",
                           "FACTDOUBLE", "IMABS", "IMARGUMENT", "IMCOS", "IMDIV", "IMEXP", "IMLN", "IMLOG10", "IMLOG2", "IMPOWER", "IMPRODUCT",
                           "IMREAL", "IMSIN", "IMSQRT", "IMSUB", "IMSUM", "ISO.CEILING", "ISPMT", "MULTINOMIAL", "ODDFPRICE", "PRICE", "ROMAN",
                           "SERIESSUM", "TBILLEQ", "VDB", "YIELD"};
    for (const char *name : plain) {
        const QString call = QStringLiteral("%1(1)").arg(QString::fromLatin1(name));
        QCOMPARE(IO::formulaForFile(call), call);
        QCOMPARE(IO::formulaFromFile(call), call);
        QVERIFY2(IO::futureFunctionPrefix(QString::fromLatin1(name)).isEmpty(), name);
    }
    // Nested and lower case, as a user types it.
    QCOMPARE(IO::formulaForFile(QStringLiteral("acot(imabs(\"3+4i\"))+iso.ceiling(4.3)")),
             QStringLiteral("_xlfn.ACOT(IMABS(\"3+4i\"))+ISO.CEILING(4.3)"));
}

// ISO.CEILING is ISO/IEC 29500's name for CEILING.PRECISE and is written bare,
// as LibreOffice's export writes it (no Excel-made file was at hand to
// confirm); a producer that wrote _xlfn.ISO.CEILING anyway still opens, and
// saving writes it bare.
void CalcIoM100Test::isoCeilingReadsEitherWayAndWritesBare()
{
    ExcelWorkbook book;
    book.sheets.append(ExcelSheet{QStringLiteral("S"), QByteArrayLiteral(
        "<row r=\"1\"><c r=\"A1\"><f>ISO.CEILING(4.3,2)</f><v>0</v></c></row>"
        "<row r=\"2\"><c r=\"A2\"><f>_xlfn.ISO.CEILING(-4.3)</f><v>0</v></c></row>"), {}, {}});
    const QString source = m_dir.filePath(QStringLiteral("iso.xlsx"));
    QFile file(source);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(book.build());
    file.close();
    Workbook wb;
    QString error;
    QVERIFY2(IO::readXlsxFile(source, &wb, &error), qPrintable(error));
    QCOMPARE(wb.cellValue(0, 0, 0), Value(6.0));
    QCOMPARE(wb.cellValue(0, 1, 0), Value(-4.0));
    QCOMPARE(wb.sheetAt(0).cellAt(addr(1))->formula, QStringLiteral("ISO.CEILING(-4.3)"));
    const QString saved = m_dir.filePath(QStringLiteral("iso-saved.xlsx"));
    QVERIFY2(IO::writeXlsxFile(wb, saved, &error), qPrintable(error));
    QQO_VERIFY_XLSX_SCHEMA(saved);
    const auto package = QindaOffice::Ooxml::Package::load(saved);
    QVERIFY(package);
    const QHash<QString, SavedCell> cells = QindaOffice::Test::savedCells(*package, QStringLiteral("xl/worksheets/sheet1.xml"));
    QCOMPARE(cells.value(QStringLiteral("A1")).formula, QStringLiteral("ISO.CEILING(4.3,2)"));
    QCOMPARE(cells.value(QStringLiteral("A2")).formula, QStringLiteral("ISO.CEILING(-4.3)"));
}

int main(int argc, char *argv[])
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QCoreApplication app(argc, argv);
    CalcIoM100Test test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_calc_io_m100.moc"
