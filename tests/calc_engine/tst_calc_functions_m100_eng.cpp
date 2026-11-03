// SPDX-License-Identifier: GPL-3.0-or-later
// M100 (D-116): the engineering and maths functions against what Microsoft
// documents, worked by hand where the LibreOffice oracle
// (functions_m100.tsv) differs or is silent: Microsoft's examples, Excel's
// own Bessel digits, the error kinds the pages specify (#N/A for an unknown
// CONVERT unit, #VALUE! for a bad COMPLEX suffix or ROMAN form,
// #DIV/0! for IMARGUMENT(0)), the Excel 365 text of complex results
// (E notation, units), and ranges.

#include "eval.h"
#include "functions/functions.h"
#include "parser.h"
#include "workbook.h"

#include <QCoreApplication>
#include <QtTest>

#include <cmath>

using namespace QindaOffice::Calc;

class CalcFunctionsM100EngineeringTest : public QObject {
    Q_OBJECT
private slots:
    void microsoftExamples();
    void besselFunctionsAreExcelsOwn();
    void errorFunctionsTakeNegativeLimits();
    void complexNumbersAreText();
    void complexErrorsAndUnits();
    void complexResultsHaveNoNoiseThatExcelAvoids();
    void complexListsTakeRanges();
    void convertUnitsAndPrefixes();
    void convertErrorsAndTemperature();
    void romanForms();
    void mathFunctions();
    void everyFunctionIsRegistered();
};

namespace {

Workbook &book()
{
    static Workbook wb = [] {
        Workbook w;
        w.addSheet(QStringLiteral("Sheet1"));
        // A1:A3 complex text with a blank in A4 and a logical in A5; B1:B3 coefficients.
        w.setCellValue(0, {0, 0}, Value(QStringLiteral("1+2i")));
        w.setCellValue(0, {1, 0}, Value(QStringLiteral("3-i")));
        w.setCellValue(0, {2, 0}, 5.0);
        w.setCellValue(0, {4, 0}, true);
        w.setCellValue(0, {0, 1}, 1.0);
        w.setCellValue(0, {1, 1}, 2.0);
        w.setCellValue(0, {2, 1}, 3.0);
        w.setCellValue(0, {3, 1}, Value(QStringLiteral("x")));
        return w;
    }();
    return wb;
}

Value eval(const QString &expr)
{
    const ParseResult parsed = parseFormula(expr);
    if (!parsed.error.isEmpty() || !parsed.root) {
        return Err::Name;
    }
    EvalContext ctx{&book(), 0, {}, {}};
    return evalNode(parsed.root, ctx);
}

Value text(const char *s)
{
    return Value(QString::fromUtf8(s));
}

double number(const QString &expr)
{
    const Value v = eval(expr);
    return isNumber(v) ? std::get<double>(v) : std::numeric_limits<double>::quiet_NaN();
}

bool near(double got, double want, double tolerance = 1e-9)
{
    return std::abs(got - want) <= tolerance * std::max(1.0, std::abs(want));
}

bool printed(const char *expr, const char *digits)
{
    const QString d = QString::fromLatin1(digits);
    const int decimals = d.contains(QLatin1Char('.')) ? int(d.size() - d.indexOf(QLatin1Char('.')) - 1) : 0;
    return std::abs(number(QString::fromLatin1(expr)) - d.toDouble()) <= 0.5 * std::pow(10.0, -decimals) + 1e-12;
}

} // namespace

void CalcFunctionsM100EngineeringTest::microsoftExamples()
{
    struct Example {
        const char *expr;
        const char *digits;
    };
    for (const Example &e : {Example{"BESSELI(1.5,1)", "0.981666428"}, {"BESSELJ(1.9,2)", "0.329925829"},
                             {"BESSELK(1.5,1)", "0.277387804"}, {"BESSELY(2.5,1)", "0.145918138"},
                             {"CONVERT(1,\"lbm\",\"kg\")", "0.453592"}, {"CONVERT(CONVERT(100,\"ft\",\"m\"),\"ft\",\"m\")", "9.290304"},
                             {"ERF(0.745)", "0.70792892"}, {"ERF(1)", "0.84270079"}, {"ERFC(1)", "0.15729921"},
                             {"ERF.PRECISE(1)", "0.842700793"}, {"ERFC.PRECISE(1)", "0.157299207"}, {"IMABS(\"5+12i\")", "13"},
                             {"IMARGUMENT(\"3+4i\")", "0.927295218"}, {"IMREAL(\"6-9i\")", "6"}, {"IMAGINARY(\"3+4i\")", "4"},
                             {"ACOT(2)", "0.463647609"}, {"ACOTH(6)", "0.168236118"}, {"FACTDOUBLE(6)", "48"}, {"FACTDOUBLE(7)", "105"},
                             {"ISO.CEILING(4.3)", "5"}, {"ISO.CEILING(-4.3)", "-4"}, {"ISO.CEILING(4.3,2)", "6"}, {"ISO.CEILING(4.3,-2)", "6"},
                             {"MULTINOMIAL(2,3,4)", "1260"}, {"SERIESSUM(PI()/4,0,2,{1,-0.5,0.041666667,-0.001388889})", "0.707103"}}) {
        QVERIFY2(printed(e.expr, e.digits), qPrintable(QStringLiteral("%1 = %2, Microsoft prints %3")
                                                           .arg(QString::fromLatin1(e.expr), toText(eval(QString::fromLatin1(e.expr))), QString::fromLatin1(e.digits))));
    }
    const std::pair<const char *, const char *> texts[] = {
        {"COMPLEX(3,4)", "3+4i"}, {"COMPLEX(3,4,\"j\")", "3+4j"}, {"COMPLEX(0,1)", "i"}, {"COMPLEX(1,0)", "1"},
        {"IMCONJUGATE(\"3+4i\")", "3-4i"}, {"IMCOS(\"1+i\")", "0.833730025131149-0.988897705762865i"},
        {"IMDIV(\"-238+240i\",\"10+24i\")", "5+12i"}, {"IMEXP(\"1+i\")", "1.46869393991589+2.28735528717884i"},
        {"IMLN(\"3+4i\")", "1.6094379124341+0.927295218001612i"}, {"IMLOG10(\"3+4i\")", "0.698970004336019+0.402719196273373i"},
        {"IMLOG2(\"3+4i\")", "2.32192809488736+1.33780421245098i"}, {"IMPOWER(\"2+3i\",3)", "-46+9i"},
        {"IMPRODUCT(\"3+4i\",\"5-3i\")", "27+11i"}, {"IMPRODUCT(\"1+2i\",30)", "30+60i"},
        {"IMSIN(\"3+4i\")", "3.85373803791938-27.0168132580039i"}, {"IMSQRT(\"1+i\")", "1.09868411346781+0.455089860562227i"},
        {"IMCOSH(\"4+3i\")", "-27.0349456030742+3.85115333481178i"}, {"IMSINH(\"4+3i\")", "-27.0168132580039+3.85373803791938i"},
        {"IMCOT(\"4+3i\")", "0.00490118239430447-0.999266927805902i"}, {"IMCSC(\"4+3i\")", "-0.0754898329158637+0.0648774713706355i"},
        {"IMSECH(\"4+3i\")", "-0.0362534969158689-0.00516434460775318i"}, {"IMTAN(\"4+3i\")", "0.00490825806749606+1.00070953606723i"},
        {"IMSUB(\"13+4i\",\"5+3i\")", "8+i"}, {"IMSUM(\"3+4i\",\"5-3i\")", "8+i"},
        {"ROMAN(499,0)", "CDXCIX"}, {"ROMAN(499,1)", "LDVLIV"}, {"ROMAN(499,2)", "XDIX"}, {"ROMAN(499,3)", "VDIV"}, {"ROMAN(499,4)", "ID"},
    };
    for (const auto &[expr, want] : texts) {
        QCOMPARE(eval(QString::fromLatin1(expr)), text(want));
    }
    QCOMPARE(eval(QStringLiteral("CONVERT(68,\"F\",\"C\")")), Value(20.0));
    QCOMPARE(eval(QStringLiteral("CONVERT(2.5,\"ft\",\"sec\")")), Value(Err::NA));
}

// Excel's Bessel functions are Abramowitz & Stegun's polynomials continued by
// Miller's recurrence, so their digits are not the exact ones: Microsoft
// prints 0.329925829 for BESSELJ(1.9,2), exactly 0.329925728. These are
// reproduced to the digit, and stay within 1e-6 of the exact values.
void CalcFunctionsM100EngineeringTest::besselFunctionsAreExcelsOwn()
{
    QVERIFY(near(number(QStringLiteral("BESSELJ(1.9,2)")), 0.32992582867, 1e-10));
    QVERIFY(near(number(QStringLiteral("BESSELJ(1.9,2)")), 0.329925727692387, 1e-6));
    QVERIFY(near(number(QStringLiteral("BESSELI(1.5,1)")), 0.981666428577907, 1e-6));
    QVERIFY(near(number(QStringLiteral("BESSELK(1.5,1)")), 0.277387800456844, 1e-6));
    QVERIFY(near(number(QStringLiteral("BESSELY(2.5,1)")), 0.145918137966786, 1e-6));
    // Tabulated values (Abramowitz & Stegun, tables 9.1, 9.8).
    QVERIFY(near(number(QStringLiteral("BESSELJ(1,0)")), 0.7651976865579666, 1e-7));
    QVERIFY(near(number(QStringLiteral("BESSELJ(1,1)")), 0.4400505857449335, 1e-7));
    QVERIFY(near(number(QStringLiteral("BESSELJ(10,0)")), -0.2459357644513483, 1e-7));
    QVERIFY(near(number(QStringLiteral("BESSELJ(10,2)")), 0.254630313685121, 1e-7));  // x > n: upward recurrence
    QVERIFY(near(number(QStringLiteral("BESSELJ(100,5)")), -0.0741957369645138, 1e-6));
    QVERIFY(near(number(QStringLiteral("BESSELI(1,0)")), 1.266065877752008, 1e-6));
    QVERIFY(near(number(QStringLiteral("BESSELK(1,0)")), 0.4210244382407083, 1e-6));
    QVERIFY(near(number(QStringLiteral("BESSELK(5,2)")), 0.00530894373524362, 1e-6));
    QVERIFY(near(number(QStringLiteral("BESSELY(1,0)")), 0.0882569642156770, 1e-6));
    QVERIFY(near(number(QStringLiteral("BESSELY(10,2)")), -0.00586808244220874, 1e-6));
    // n is truncated; negative x follows the parity of the order for J and I;
    // x = 0 is exact; K and Y need x > 0; a negative order is #NUM!.
    QCOMPARE(eval(QStringLiteral("BESSELJ(1.9,2.9)")), eval(QStringLiteral("BESSELJ(1.9,2)")));
    QCOMPARE(number(QStringLiteral("BESSELJ(-1.5,1)")), -number(QStringLiteral("BESSELJ(1.5,1)")));
    QCOMPARE(number(QStringLiteral("BESSELJ(-1.5,2)")), number(QStringLiteral("BESSELJ(1.5,2)")));
    QCOMPARE(number(QStringLiteral("BESSELI(-1.5,3)")), -number(QStringLiteral("BESSELI(1.5,3)")));
    QCOMPARE(eval(QStringLiteral("BESSELJ(0,0)")), Value(1.0));
    QCOMPARE(eval(QStringLiteral("BESSELJ(0,3)")), Value(0.0));
    QCOMPARE(eval(QStringLiteral("BESSELI(0,0)")), Value(1.0));
    QCOMPARE(eval(QStringLiteral("BESSELI(0,2)")), Value(0.0));
    for (const char *fn : {"BESSELK", "BESSELY"}) {
        QCOMPARE(eval(QStringLiteral("%1(0,1)").arg(QLatin1String(fn))), Value(Err::Num));
        QCOMPARE(eval(QStringLiteral("%1(-1,1)").arg(QLatin1String(fn))), Value(Err::Num));
    }
    for (const char *fn : {"BESSELJ", "BESSELI", "BESSELK", "BESSELY"}) {
        QCOMPARE(eval(QStringLiteral("%1(1,-1)").arg(QLatin1String(fn))), Value(Err::Num));
        QCOMPARE(eval(QStringLiteral("%1(\"a\",1)").arg(QLatin1String(fn))), Value(Err::Value));
        QCOMPARE(eval(QStringLiteral("%1(1,\"a\")").arg(QLatin1String(fn))), Value(Err::Value));
    }
    QCOMPARE(eval(QStringLiteral("BESSELI(800,1)")), Value(Err::Num)); // overflows
}

void CalcFunctionsM100EngineeringTest::errorFunctionsTakeNegativeLimits()
{
    QVERIFY(near(number(QStringLiteral("ERF(-1)")), -0.8427007929497149));
    QVERIFY(near(number(QStringLiteral("ERFC(-1)")), 1.8427007929497148));
    QVERIFY(near(number(QStringLiteral("ERF.PRECISE(-0.5)")), -0.5204998778130465));
    QVERIFY(near(number(QStringLiteral("ERFC.PRECISE(10)")), 2.088487583762545e-45, 1e-12));
    QVERIFY(near(number(QStringLiteral("ERF(1,2)")), 0.9953222650189527 - 0.8427007929497149));
    QVERIFY(near(number(QStringLiteral("ERF(2,1)")), -(0.9953222650189527 - 0.8427007929497149)));
    QCOMPARE(eval(QStringLiteral("ERF(1,)")), eval(QStringLiteral("ERF(1)")));
    QCOMPARE(eval(QStringLiteral("ERF(\"a\")")), Value(Err::Value));
    QCOMPARE(eval(QStringLiteral("ERF(1,\"a\")")), Value(Err::Value));
    QCOMPARE(eval(QStringLiteral("ERFC.PRECISE(NA())")), Value(Err::NA));
}

void CalcFunctionsM100EngineeringTest::complexNumbersAreText()
{
    // 15 significant digits, upper-case E, parts that are zero left out.
    QCOMPARE(eval(QStringLiteral("COMPLEX(1/3,2/3)")), text("0.333333333333333+0.666666666666667i"));
    QCOMPARE(eval(QStringLiteral("COMPLEX(1E-10,1)")), text("1E-10+i"));
    QCOMPARE(eval(QStringLiteral("COMPLEX(1.5E20,-1)")), text("1.5E+20-i"));
    QCOMPARE(eval(QStringLiteral("COMPLEX(0,0)")), text("0"));
    QCOMPARE(eval(QStringLiteral("COMPLEX(0,-1)")), text("-i"));
    QCOMPARE(eval(QStringLiteral("COMPLEX(12,-3.5)")), text("12-3.5i"));
    QCOMPARE(eval(QStringLiteral("COMPLEX(,)")), text("0"));
    QCOMPARE(eval(QStringLiteral("COMPLEX(2,)")), text("2"));
    // The forms the parser takes: i or j, signs, exponents, a bare unit.
    QCOMPARE(number(QStringLiteral("IMABS(\"1E2+3E-1i\")")), std::hypot(100.0, 0.3));
    QCOMPARE(eval(QStringLiteral("IMREAL(\"+3+4i\")")), Value(3.0));
    QCOMPARE(eval(QStringLiteral("IMAGINARY(\"-j\")")), Value(-1.0));
    QCOMPARE(eval(QStringLiteral("IMAGINARY(\".5-.5i\")")), Value(-0.5));
    QCOMPARE(eval(QStringLiteral("IMREAL(5)")), Value(5.0));
    QCOMPARE(eval(QStringLiteral("IMREAL(\"1e5\")")), Value(100000.0));
    // Results keep the unit of their arguments.
    QCOMPARE(eval(QStringLiteral("IMCONJUGATE(\"3+4j\")")), text("3-4j"));
    QCOMPARE(eval(QStringLiteral("IMSUM(\"1j\",\"2j\")")), text("3j"));
    QCOMPARE(eval(QStringLiteral("IMSQRT(\"-4\")")), text("2i"));
    QCOMPARE(eval(QStringLiteral("IMSQRT(\"-4j\")")), text("1.4142135623731-1.4142135623731j")); // sqrt(-4j) = sqrt(2)(1 - j)
    QCOMPARE(eval(QStringLiteral("IMSQRT(\"i\")")), text("0.707106781186548+0.707106781186548i"));
    QCOMPARE(eval(QStringLiteral("IMPOWER(\"1+i\",2)")), text("2i"));       // whole powers are exact products
    QCOMPARE(eval(QStringLiteral("IMPOWER(\"i\",3)")), text("-i"));
    QCOMPARE(eval(QStringLiteral("IMPOWER(\"2+3i\",0)")), text("1"));
    QCOMPARE(eval(QStringLiteral("IMPOWER(\"2\",0.5)")), text("1.4142135623731"));
    QCOMPARE(eval(QStringLiteral("IMPOWER(\"2+i\",-2)")), text("0.12-0.16i"));
    // A function Excel computes through polar form keeps its 1e-16 noise, in E notation.
    QCOMPARE(eval(QStringLiteral("IMEXP(\"3.14159265358979i\")")), text("-1+3.23108914886517E-15i"));
}

void CalcFunctionsM100EngineeringTest::complexErrorsAndUnits()
{
    QCOMPARE(eval(QStringLiteral("COMPLEX(2,3,\"I\")")), Value(Err::Value));
    QCOMPARE(eval(QStringLiteral("COMPLEX(2,3,\"k\")")), Value(Err::Value));
    QCOMPARE(eval(QStringLiteral("COMPLEX(\"a\",3)")), Value(Err::Value));
    for (const char *bad : {"\"\"", "\"3 + 4i\"", "\" 3+4i\"", "\"3+4I\"", "\"1+2\"", "\"abc\"", "\"1+2i3\"", "\"--1\"", "\"i+1\"", "\"3+4ii\""}) {
        QCOMPARE(eval(QStringLiteral("IMABS(%1)").arg(QLatin1String(bad))), Value(Err::Num));
    }
    QCOMPARE(eval(QStringLiteral("IMABS(TRUE)")), Value(Err::Value));   // a logical is #VALUE!, text that is no number #NUM!
    QCOMPARE(eval(QStringLiteral("IMSUM(TRUE,\"1\")")), Value(Err::Value));
    QCOMPARE(eval(QStringLiteral("IMSUM(\"1+i\",\"2+j\")")), Value(Err::Value)); // i and j do not mix
    QCOMPARE(eval(QStringLiteral("IMDIV(\"4i\",\"2j\")")), Value(Err::Value));
    QCOMPARE(eval(QStringLiteral("IMSUB(\"1+i\",\"1+j\")")), Value(Err::Value));
    QCOMPARE(eval(QStringLiteral("IMARGUMENT(\"0\")")), Value(Err::Div0));
    QCOMPARE(eval(QStringLiteral("IMARGUMENT(\"1+1i\")")), Value(M_PI / 4));
    QCOMPARE(eval(QStringLiteral("IMDIV(\"1\",\"0\")")), Value(Err::Num));
    QCOMPARE(eval(QStringLiteral("IMLN(\"0\")")), Value(Err::Num));
    QCOMPARE(eval(QStringLiteral("IMLOG10(\"0\")")), Value(Err::Num));
    QCOMPARE(eval(QStringLiteral("IMPOWER(\"0\",0)")), Value(Err::Num));
    QCOMPARE(eval(QStringLiteral("IMPOWER(\"0\",-1)")), Value(Err::Num));
    QCOMPARE(eval(QStringLiteral("IMPOWER(\"0\",2)")), text("0"));
    QCOMPARE(eval(QStringLiteral("IMPOWER(\"1+i\",\"a\")")), Value(Err::Value));
    for (const char *fn : {"IMCOT", "IMCSC", "IMCSCH"}) {
        QCOMPARE(eval(QStringLiteral("%1(\"0\")").arg(QLatin1String(fn))), Value(Err::Num));
    }
    QCOMPARE(eval(QStringLiteral("IMSEC(\"0\")")), text("1"));
    QCOMPARE(eval(QStringLiteral("IMSIN(\"0+1000i\")")), Value(Err::Num)); // overflow
    QCOMPARE(eval(QStringLiteral("IMEXP(\"1000\")")), Value(Err::Num));
    QCOMPARE(eval(QStringLiteral("IMABS(1/0)")), Value(Err::Div0));
}

// Where Excel shows clean results, so do these: the real part of
// IMSQRT("-4") and IMPOWER of a whole power are exact, IMTAN of 2-3i keeps
// the digits of its small real part.
void CalcFunctionsM100EngineeringTest::complexResultsHaveNoNoiseThatExcelAvoids()
{
    QCOMPARE(eval(QStringLiteral("IMSQRT(\"-9\")")), text("3i"));
    QCOMPARE(eval(QStringLiteral("IMSQRT(\"3+4i\")")), text("2+i"));
    QCOMPARE(eval(QStringLiteral("IMSQRT(\"-3-4i\")")), text("1-2i"));
    QCOMPARE(eval(QStringLiteral("IMPOWER(\"3-4j\",2)")), text("-7-24j"));
    QCOMPARE(eval(QStringLiteral("IMPOWER(\"1+i\",4)")), text("-4"));
    QCOMPARE(eval(QStringLiteral("IMPRODUCT(\"i\",\"i\")")), text("-1"));
    QCOMPARE(eval(QStringLiteral("IMLOG10(\"10\")")), text("1"));
    QCOMPARE(eval(QStringLiteral("IMLOG2(\"8\")")), text("3"));
    QCOMPARE(eval(QStringLiteral("IMEXP(\"0\")")), text("1"));
    QCOMPARE(eval(QStringLiteral("IMTAN(\"0\")")), text("0"));
    QVERIFY(near(number(QStringLiteral("IMREAL(IMTAN(\"2-3i\"))")), -0.003764025641504249, 1e-13));
    QVERIFY(std::abs(number(QStringLiteral("IMREAL(IMTAN(\"2-3i\"))")) + 0.003764025641504249) < 1e-15);
}

// IMSUM and IMPRODUCT take ranges: blank cells and logicals are skipped,
// numbers are real parts, text must be a complex number.
void CalcFunctionsM100EngineeringTest::complexListsTakeRanges()
{
    QCOMPARE(eval(QStringLiteral("IMSUM(A1:A3)")), text("9+i"));
    QCOMPARE(eval(QStringLiteral("IMSUM(A1:A5)")), text("9+i"));      // the blank A4 and the logical A5
    QCOMPARE(eval(QStringLiteral("IMPRODUCT(A1:A3)")), text("25+25i")); // (1+2i)(3-i)5
    QCOMPARE(eval(QStringLiteral("IMSUM(A1:A2,\"2\",{1,2})")), text("9+i"));
    QCOMPARE(eval(QStringLiteral("IMSUM(B1:B3)")), text("6"));
    QCOMPARE(eval(QStringLiteral("IMSUM(B1:B4)")), Value(Err::Num));    // B4 is the text "x"
}

void CalcFunctionsM100EngineeringTest::convertUnitsAndPrefixes()
{
    // The groups, one conversion each.
    QVERIFY(near(number(QStringLiteral("CONVERT(1,\"mi\",\"km\")")), 1.609344));
    QVERIFY(near(number(QStringLiteral("CONVERT(1,\"ft\",\"in\")")), 12.0));
    QVERIFY(near(number(QStringLiteral("CONVERT(1,\"gal\",\"l\")")), 3.785411784));
    QVERIFY(near(number(QStringLiteral("CONVERT(1,\"hr\",\"mn\")")), 60.0));
    QVERIFY(near(number(QStringLiteral("CONVERT(1,\"yr\",\"day\")")), 365.25));
    QVERIFY(near(number(QStringLiteral("CONVERT(1,\"lbm\",\"g\")")), 453.592309748811));   // the table's own constant
    QVERIFY(near(number(QStringLiteral("CONVERT(1,\"atm\",\"Pa\")")), 101324.996583));
    QVERIFY(near(number(QStringLiteral("CONVERT(1,\"Wh\",\"J\")")), 3600.0));
    QVERIFY(near(number(QStringLiteral("CONVERT(1,\"ha\",\"m2\")")), 10000.0));
    QVERIFY(near(number(QStringLiteral("CONVERT(1,\"mph\",\"m/s\")")), 0.44704));
    QVERIFY(near(number(QStringLiteral("CONVERT(1,\"byte\",\"bit\")")), 8.0));
    QVERIFY(near(number(QStringLiteral("CONVERT(1,\"T\",\"ga\")")), 10000.0));
    QVERIFY(near(number(QStringLiteral("CONVERT(1,\"HP\",\"W\")")), 745.699921403228));
    QVERIFY(near(number(QStringLiteral("CONVERT(1,\"lbf\",\"N\")")), 4.448222));
    QCOMPARE(eval(QStringLiteral("CONVERT(1,\"p\",\"Pa\")")), Value(1.0)); // "p" is Pascal too
    // Metric prefixes (the unit must take them) and the squared and cubed ones.
    QCOMPARE(eval(QStringLiteral("CONVERT(1,\"km\",\"m\")")), Value(1000.0));
    QVERIFY(near(number(QStringLiteral("CONVERT(1,\"mm\",\"m\")")), 1e-3));
    QVERIFY(near(number(QStringLiteral("CONVERT(1,\"um\",\"m\")")), 1e-6));
    QVERIFY(near(number(QStringLiteral("CONVERT(1,\"dam\",\"m\")")), 10.0));
    QVERIFY(near(number(QStringLiteral("CONVERT(1,\"em\",\"m\")")), 10.0));
    QVERIFY(near(number(QStringLiteral("CONVERT(1,\"Ym\",\"m\")")), 1e24));
    QVERIFY(near(number(QStringLiteral("CONVERT(1,\"ym\",\"m\")")), 1e-24));
    QVERIFY(near(number(QStringLiteral("CONVERT(1,\"hPa\",\"Pa\")")), 100.0));
    QVERIFY(near(number(QStringLiteral("CONVERT(1,\"km2\",\"m2\")")), 1e6));
    QVERIFY(near(number(QStringLiteral("CONVERT(1,\"cm3\",\"m^3\")")), 1e-6));
    QVERIFY(near(number(QStringLiteral("CONVERT(1,\"ke\",\"J\")")), 1e-4));
    // Binary prefixes belong to bit and byte alone.
    QCOMPARE(eval(QStringLiteral("CONVERT(1,\"kibyte\",\"byte\")")), Value(1024.0));
    QCOMPARE(eval(QStringLiteral("CONVERT(1,\"Mibit\",\"kibit\")")), Value(1024.0));
    QCOMPARE(eval(QStringLiteral("CONVERT(1,\"kbyte\",\"byte\")")), Value(1000.0));
    QVERIFY(near(number(QStringLiteral("CONVERT(1,\"Yibyte\",\"byte\")")), std::ldexp(1.0, 80)));
    QCOMPARE(eval(QStringLiteral("CONVERT(1,\"kimi\",\"mi\")")), Value(Err::NA));
}

void CalcFunctionsM100EngineeringTest::convertErrorsAndTemperature()
{
    // #N/A: unknown, wrong case, no prefix allowed, different groups, a number as a unit.
    for (const char *call : {"CONVERT(1,\"ft\",\"kg\")", "CONVERT(1,\"Kg\",\"g\")", "CONVERT(1,\"KM\",\"m\")", "CONVERT(1,\"M\",\"m\")",
                             "CONVERT(1,\"kft\",\"m\")", "CONVERT(1,\"kC\",\"C\")", "CONVERT(1,\"\",\"m\")", "CONVERT(1,\"ft\",1)",
                             "CONVERT(1,\"da\",\"m\")", "CONVERT(1,\"Min\",\"sec\")", "CONVERT(1,\"mHz\",\"Hz\")"}) {
        QCOMPARE(eval(QString::fromLatin1(call)), Value(Err::NA));
    }
    QCOMPARE(eval(QStringLiteral("CONVERT(\"a\",\"ft\",\"in\")")), Value(Err::Value));
    QCOMPARE(eval(QStringLiteral("CONVERT(NA(),\"ft\",\"in\")")), Value(Err::NA));
    // Temperature goes through kelvin; only kelvin takes a prefix.
    QVERIFY(near(number(QStringLiteral("CONVERT(100,\"C\",\"F\")")), 212.0));
    QVERIFY(near(number(QStringLiteral("CONVERT(0,\"K\",\"C\")")), -273.15));
    QVERIFY(near(number(QStringLiteral("CONVERT(0,\"K\",\"F\")")), -459.67));
    QVERIFY(near(number(QStringLiteral("CONVERT(100,\"C\",\"Rank\")")), 671.67));
    QVERIFY(near(number(QStringLiteral("CONVERT(100,\"C\",\"Reau\")")), 80.0));
    QVERIFY(near(number(QStringLiteral("CONVERT(1,\"C\",\"mK\")")), 274150.0));
    QVERIFY(near(number(QStringLiteral("CONVERT(-40,\"C\",\"fah\")")), -40.0));
    QVERIFY(near(number(QStringLiteral("CONVERT(1,\"kel\",\"kel\")")), 1.0));
}

// Forms 1-3 let the subtractive symbol sink to a smaller one while the
// value holds; TRUE is the classic form and FALSE the simplified one.
void CalcFunctionsM100EngineeringTest::romanForms()
{
    const std::tuple<int, int, const char *> cases[] = {
        {1994, 0, "MCMXCIV"}, {1994, 1, "MLMXLIV"}, {1994, 2, "MXMIV"}, {1994, 4, "MXMIV"}, {999, 0, "CMXCIX"},
        {999, 1, "LMVLIV"}, {999, 2, "XMIX"}, {999, 3, "VMIV"}, {999, 4, "IM"}, {3999, 0, "MMMCMXCIX"}, {49, 4, "IL"},
        {4, 4, "IV"}, {9, 4, "IX"}, {3888, 4, "MMMDCCCLXXXVIII"}, {2024, 4, "MMXXIV"},
    };
    for (const auto &[n, form, want] : cases) {
        QCOMPARE(eval(QStringLiteral("ROMAN(%1,%2)").arg(n).arg(form)), text(want));
    }
    QCOMPARE(eval(QStringLiteral("ROMAN(499,TRUE)")), text("CDXCIX"));
    QCOMPARE(eval(QStringLiteral("ROMAN(499,FALSE)")), text("ID"));
    QCOMPARE(eval(QStringLiteral("ROMAN(0)")), text(""));
    QVERIFY(isText(eval(QStringLiteral("ROMAN(0)"))));
    QCOMPARE(eval(QStringLiteral("ROMAN(3.9)")), text("III"));
    QCOMPARE(eval(QStringLiteral("ROMAN(\"12\")")), text("XII"));
    for (const char *call : {"ROMAN(4000)", "ROMAN(-1)", "ROMAN(499,5)", "ROMAN(499,-1)", "ROMAN(\"x\")", "ROMAN(499,\"x\")"}) {
        QCOMPARE(eval(QString::fromLatin1(call)), Value(Err::Value));
    }
    // ARABIC reads every form back.
    for (int n = 1; n < 4000; n += 37) {
        for (int form = 0; form <= 4; ++form) {
            QCOMPARE(eval(QStringLiteral("ARABIC(ROMAN(%1,%2))").arg(n).arg(form)), Value(double(n)));
        }
    }
}

void CalcFunctionsM100EngineeringTest::mathFunctions()
{
    QVERIFY(std::abs(number(QStringLiteral("ACOT(1E10)")) - 1e-10) < 1e-22);       // atan(1/x), not pi/2 - atan(x)
    QVERIFY(near(number(QStringLiteral("ACOT(-1)")), 3 * M_PI / 4));
    QVERIFY(near(number(QStringLiteral("ACOT(0)")), M_PI / 2));
    QVERIFY(near(number(QStringLiteral("ACOTH(-6)")), -0.168236118310606));
    for (const char *call : {"ACOTH(1)", "ACOTH(-1)", "ACOTH(0.5)", "ACOTH(0)"}) {
        QCOMPARE(eval(QString::fromLatin1(call)), Value(Err::Num));
    }
    QCOMPARE(eval(QStringLiteral("FACTDOUBLE(5.9)")), Value(15.0));
    QCOMPARE(eval(QStringLiteral("FACTDOUBLE(0)")), Value(1.0));
    QCOMPARE(eval(QStringLiteral("FACTDOUBLE(-1)")), Value(Err::Num));
    QCOMPARE(eval(QStringLiteral("FACTDOUBLE(301)")), Value(Err::Num));
    QVERIFY(near(number(QStringLiteral("FACTDOUBLE(300)")), 8.15441406938059e307, 1e-12));
    QCOMPARE(eval(QStringLiteral("ISO.CEILING(22.25,0.1)")), eval(QStringLiteral("CEILING.PRECISE(22.25,0.1)")));
    QCOMPARE(eval(QStringLiteral("ISO.CEILING(4.3,0)")), Value(0.0));
    // The multinomial coefficient is exact while it fits: (200)!/(100!)^2.
    QCOMPARE(eval(QStringLiteral("MULTINOMIAL(1,2,3,4,5,6,7)")), Value(2431106898187968000.0)); // 28!/(1!2!3!4!5!6!7!)
    QVERIFY(near(number(QStringLiteral("MULTINOMIAL(100,100)")), 9.05485146561033e58, 1e-12));
    QCOMPARE(eval(QStringLiteral("MULTINOMIAL(B1:B3)")), Value(60.0));  // 6!/(1!2!3!)
    QCOMPARE(eval(QStringLiteral("MULTINOMIAL(2.9,3.1)")), Value(10.0)); // truncated
    QCOMPARE(eval(QStringLiteral("MULTINOMIAL(-1,2)")), Value(Err::Num));
    QCOMPARE(eval(QStringLiteral("MULTINOMIAL(\"x\",1)")), Value(Err::Value));
    QCOMPARE(eval(QStringLiteral("MULTINOMIAL(1000,1000)")), Value(Err::Num)); // 2^2000: beyond a double
    // SERIESSUM: row-major coefficients, a text coefficient is #VALUE!, x = n = 0 too.
    QCOMPARE(eval(QStringLiteral("SERIESSUM(2,0,1,B1:B3)")), Value(1 + 4 + 12.0));
    QCOMPARE(eval(QStringLiteral("SERIESSUM(2,1,2,B1:B3)")), Value(2 + 16 + 96.0));
    QCOMPARE(eval(QStringLiteral("SERIESSUM(2,0,1,B1:B4)")), Value(Err::Value));
    QCOMPARE(eval(QStringLiteral("SERIESSUM(0,0,1,B1:B3)")), Value(Err::Value));
    QCOMPARE(eval(QStringLiteral("SERIESSUM(0,1,1,B1:B3)")), Value(0.0));
    QCOMPARE(eval(QStringLiteral("SERIESSUM(0,-1,1,B1:B3)")), Value(Err::Div0));
    QCOMPARE(eval(QStringLiteral("SERIESSUM(-2,0.5,1,B1:B2)")), Value(Err::Num));
    QCOMPARE(eval(QStringLiteral("SERIESSUM(2,0,1,5)")), Value(5.0));
    QCOMPARE(eval(QStringLiteral("SERIESSUM(\"2\",0,1,B1:B3)")), Value(17.0));
}

void CalcFunctionsM100EngineeringTest::everyFunctionIsRegistered()
{
    const QStringList names{
        "BESSELI", "BESSELJ", "BESSELK", "BESSELY", "COMPLEX", "CONVERT", "ERF", "ERF.PRECISE", "ERFC", "ERFC.PRECISE",
        "IMABS", "IMAGINARY", "IMARGUMENT", "IMCONJUGATE", "IMCOS", "IMCOSH", "IMCOT", "IMCSC", "IMCSCH", "IMDIV", "IMEXP",
        "IMLN", "IMLOG10", "IMLOG2", "IMPOWER", "IMPRODUCT", "IMREAL", "IMSEC", "IMSECH", "IMSIN", "IMSINH", "IMSQRT", "IMSUB",
        "IMSUM", "IMTAN", "ACOT", "ACOTH", "FACTDOUBLE", "ISO.CEILING", "MULTINOMIAL", "ROMAN", "SERIESSUM"};
    QCOMPARE(names.size(), 42);
    for (const QString &name : names) {
        QVERIFY2(functionRegistry().contains(name), qPrintable(name));
    }
}

int main(int argc, char *argv[])
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QCoreApplication app(argc, argv);
    CalcFunctionsM100EngineeringTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_calc_functions_m100_eng.moc"
