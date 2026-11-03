// SPDX-License-Identifier: GPL-3.0-or-later
// M100 (D-116): the financial functions against what Microsoft documents,
// worked by hand where the LibreOffice oracle (functions_m100.tsv) differs
// or is silent. Every expectation here is either a Microsoft documentation
// example (compared to the digits the page prints), an identity the
// functions must keep (PRICE and YIELD invert each other, MDURATION is the
// price's slope, an odd first coupon of exactly one period is a regular
// one), or a number worked out from the Microsoft formulas by hand.

#include "eval.h"
#include "functions/functions.h"
#include "parser.h"
#include "workbook.h"

#include <QCoreApplication>
#include <QtTest>

#include <cmath>

using namespace QindaOffice::Calc;

class CalcFunctionsM100FinancialTest : public QObject {
    Q_OBJECT
private slots:
    void microsoftExamples();
    void lastCouponPeriodAccruesSimpleInterest();
    void durationIsThePricesSlope();
    void yieldsInvertPrices();
    void oddCouponsMeetTheRegularOnes();
    void oddCouponsLongerThanAPeriod();
    void accruedInterestFollowsQuasiCouponPeriods();
    void treasuryBillsCountActualDays();
    void depreciationRules();
    void errorsFollowExcelsOrder();
    void datesMayBeText();
    void yearFractionIsOneCopy();
    void everyFunctionIsRegistered();
};

namespace {

Value eval(const QString &expr)
{
    static Workbook wb = [] {
        Workbook w;
        w.addSheet(QStringLiteral("Sheet1"));
        return w;
    }();
    const ParseResult parsed = parseFormula(expr);
    if (!parsed.error.isEmpty() || !parsed.root) {
        return Err::Name;
    }
    EvalContext ctx{&wb, 0, {}, {}};
    return evalNode(parsed.root, ctx);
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

// A Microsoft example: the page prints `printed` ("16.666667"); the answer
// must be within one unit of its last digit (the page rounds, except that
// PRICEMAT's 99.9844989 is printed as 99.98449).
bool matchesPrinted(const QString &expr, const QString &printed)
{
    const int decimals = printed.contains(QLatin1Char('.')) ? int(printed.size() - printed.indexOf(QLatin1Char('.')) - 1) : 0;
    return std::abs(number(expr) - printed.toDouble()) <= std::pow(10.0, -decimals) + 1e-12;
}

QString date(int y, int m, int d)
{
    return QStringLiteral("DATE(%1,%2,%3)").arg(y).arg(m).arg(d);
}

} // namespace

// The examples on Microsoft's function pages (support.microsoft.com), each
// compared to the digits printed there.
void CalcFunctionsM100FinancialTest::microsoftExamples()
{
    struct Example {
        const char *expr;
        const char *printed;
    };
    const Example examples[] = {
        {"ACCRINT(DATE(2008,3,1),DATE(2008,8,31),DATE(2008,5,1),0.1,1000,2,0)", "16.666667"},
        {"ACCRINT(DATE(2008,3,5),DATE(2008,8,31),DATE(2008,5,1),0.1,1000,2,0)", "15.555556"},
        {"ACCRINT(DATE(2008,4,5),DATE(2008,8,31),DATE(2008,5,1),0.1,1000,2,0,FALSE)", "7.222222"},
        {"ACCRINTM(DATE(2008,4,1),DATE(2008,6,15),0.1,1000,3)", "20.54795"},
        {"AMORDEGRC(2400,DATE(2008,8,19),DATE(2008,12,31),300,1,0.15,1)", "776"},
        {"AMORLINC(2400,DATE(2008,8,19),DATE(2008,12,31),300,1,0.15,1)", "360"},
        {"COUPDAYBS(DATE(2011,1,25),DATE(2011,11,15),2,1)", "71"},
        {"COUPDAYS(DATE(2011,1,25),DATE(2011,11,15),2,1)", "181"},
        {"COUPDAYSNC(DATE(2011,1,25),DATE(2011,11,15),2,1)", "110"},
        {"COUPNCD(DATE(2011,1,25),DATE(2011,11,15),2,1)", "40678"},
        {"COUPNUM(DATE(2011,1,25),DATE(2011,11,15),2,1)", "2"},
        {"COUPPCD(DATE(2011,1,25),DATE(2011,11,15),2,1)", "40497"},
        {"DISC(DATE(2007,1,25),DATE(2007,6,15),97.975,100,1)", "0.052420"},
        {"DOLLARDE(1.02,16)", "1.125"},
        {"DOLLARDE(1.1,32)", "1.3125"},
        {"DOLLARFR(1.125,16)", "1.02"},
        {"DOLLARFR(1.125,32)", "1.04"},
        {"DURATION(DATE(2008,1,1),DATE(2016,1,1),0.08,0.09,2,1)", "5.993775"},
        {"MDURATION(DATE(2008,1,1),DATE(2016,1,1),0.08,0.09,2,1)", "5.73567"},
        {"INTRATE(DATE(2008,2,15),DATE(2008,5,15),1000000,1014420,2)", "0.05768"},
        {"ISPMT(0.1/12,1,36,8000000)", "-64814.81"},
        {"ISPMT(0.1,1,3,8000000)", "-533333.33"},
        {"ODDFPRICE(DATE(2008,11,11),DATE(2021,3,1),DATE(2008,10,15),DATE(2009,3,1),0.0785,0.0625,100,2,1)", "113.597717"},
        {"ODDFYIELD(DATE(2008,11,11),DATE(2021,3,1),DATE(2008,10,15),DATE(2009,3,1),0.0575,84.5,100,2,0)", "0.0772"},
        {"ODDLPRICE(DATE(2008,2,7),DATE(2008,6,15),DATE(2007,10,15),0.0375,0.0405,100,2,0)", "99.87829"},
        {"ODDLYIELD(DATE(2008,4,20),DATE(2008,6,15),DATE(2007,12,24),0.0375,99.875,100,2,0)", "0.045192"},
        {"PRICE(DATE(2008,2,15),DATE(2017,11,15),0.0575,0.065,100,2,0)", "94.63436"},
        {"PRICEDISC(DATE(2008,2,16),DATE(2008,3,1),0.0525,100,2)", "99.79583"},
        {"PRICEMAT(DATE(2008,2,15),DATE(2008,4,13),DATE(2007,11,11),0.061,0.061,0)", "99.98449"},
        {"RECEIVED(DATE(2008,2,15),DATE(2008,5,15),1000000,0.0575,2)", "1014584.654"},
        {"TBILLEQ(DATE(2008,3,31),DATE(2008,6,1),0.0914)", "0.094151"},
        {"TBILLPRICE(DATE(2008,3,31),DATE(2008,6,1),0.09)", "98.45"},
        {"TBILLYIELD(DATE(2008,3,31),DATE(2008,6,1),98.45)", "0.091417"},
        {"VDB(2400,300,3650,0,1)", "1.32"},
        {"VDB(2400,300,120,0,1)", "40"},
        {"VDB(2400,300,10,0,1)", "480"},
        {"VDB(2400,300,120,6,18)", "396.31"},
        {"VDB(2400,300,120,6,18,1.5)", "311.81"},
        {"VDB(2400,300,10,0,0.875,1.5)", "315"},
        {"YIELD(DATE(2008,2,15),DATE(2016,11,15),0.0575,95.04287,100,2,0)", "0.065"},
        {"YIELDDISC(DATE(2008,2,16),DATE(2008,3,1),99.795,100,2)", "0.052823"},
        {"YIELDMAT(DATE(2008,3,15),DATE(2008,11,3),DATE(2007,11,8),0.0625,100.0123,0)", "0.060954"},
    };
    for (const Example &e : examples) {
        QVERIFY2(matchesPrinted(QString::fromLatin1(e.expr), QString::fromLatin1(e.printed)),
                 qPrintable(QStringLiteral("%1 = %2, Microsoft prints %3")
                                .arg(QString::fromLatin1(e.expr), toText(eval(QString::fromLatin1(e.expr))), QString::fromLatin1(e.printed))));
    }
}

// A security with one coupon left accrues simple interest to its redemption -
// the form Microsoft gives for YIELD "if there is one coupon period or less
// until redemption" and the inverse of it for PRICE. LibreOffice compounds
// that period (101.977017 here), which is why these are not oracle rows.
void CalcFunctionsM100FinancialTest::lastCouponPeriodAccruesSimpleInterest()
{
    // 2018-09-08 .. 2018-12-30, coupons 30 June / 30 December: A = 70 days,
    // DSC = 113 days; E = 180 on actual/360, 183 on actual/actual.
    const QString dates = date(2018, 9, 8) + QLatin1Char(',') + date(2018, 12, 30);
    QVERIFY(near(number(QStringLiteral("PRICE(%1,0.1118,0.0442,100,2,2)").arg(dates)), 101.97121353180447));
    QVERIFY(near(number(QStringLiteral("PRICE(%1,0.1118,0.0442,100,2,1)").arg(dates)), 102.03021901053756));
    QVERIFY(near(number(QStringLiteral("PRICE(%1,0.1118,0.0442,100,2,0)").arg(dates)), 102.04593790084596));
    QVERIFY(near(number(QStringLiteral("YIELD(%1,0.1118,101.97121353180447,100,2,2)").arg(dates)), 0.0442, 1e-12));
    QCOMPARE(eval(QStringLiteral("COUPNUM(%1,2,2)").arg(dates)), Value(1.0));
}

// MDURATION is -(dP/dy)/P for the full price: the slope of PRICE plus the
// accrued interest, measured from the engine's own PRICE. DURATION is that
// times (1 + y/f). Settlement mid-period, so the first cash flow is a
// fraction of a period away.
void CalcFunctionsM100FinancialTest::durationIsThePricesSlope()
{
    const QString dates = date(2008, 3, 15) + QLatin1Char(',') + date(2013, 1, 1);
    const double rate = 0.06;
    const double y = 0.05;
    const auto price = [&](double yld) { return number(QStringLiteral("PRICE(%1,%2,%3,100,2,1)").arg(dates).arg(rate).arg(yld, 0, 'f', 10)); };
    const double accrued = 100.0 * rate / 2.0 * number(QStringLiteral("COUPDAYBS(%1,2,1)").arg(dates)) / number(QStringLiteral("COUPDAYS(%1,2,1)").arg(dates));
    const double h = 1e-6;
    const double slope = -(price(y + h) - price(y - h)) / (2 * h) / (price(y) + accrued);
    const double modified = number(QStringLiteral("MDURATION(%1,%2,%3,2,1)").arg(dates).arg(rate).arg(y));
    QVERIFY(near(modified, slope, 1e-6));
    QVERIFY(near(number(QStringLiteral("DURATION(%1,%2,%3,2,1)").arg(dates).arg(rate).arg(y)), modified * (1 + y / 2)));
    QVERIFY(near(modified, 4.102547207020345));
    QVERIFY(near(number(QStringLiteral("DURATION(%1,%2,%3,2,1)").arg(dates).arg(rate).arg(y)), 4.205110887195853));
    // A bond bought on a coupon date measures whole periods; LibreOffice
    // answers 5.99195 for Microsoft's own 5.993775.
    QVERIFY(near(number(QStringLiteral("DURATION(%1,%2,0.08,0.09,2,1)").arg(date(2008, 1, 1), date(2016, 1, 1))), 5.993774955545185));
}

// PRICE then YIELD gives the yield back for every basis, frequency and month
// end (including the single-coupon closed form and a zero coupon).
void CalcFunctionsM100FinancialTest::yieldsInvertPrices()
{
    struct Bond {
        int sy, sm, sd, my, mm, md;
        double rate, yld;
        int freq, basis;
    };
    const Bond bonds[] = {
        {2008, 2, 15, 2017, 11, 15, 0.0575, 0.065, 2, 0}, {2011, 1, 25, 2016, 11, 15, 0.08, 0.07, 4, 1},
        {2012, 3, 31, 2020, 9, 30, 0.045, 0.052, 1, 2},   {2010, 6, 30, 2025, 12, 31, 0.0, 0.03, 2, 3},
        {2013, 5, 1, 2023, 2, 28, 0.035, 0.0425, 4, 4},   {2000, 2, 29, 2030, 2, 28, 0.1, 0.12, 1, 1},
        {2018, 9, 8, 2018, 12, 30, 0.1118, 0.0442, 2, 2}, {2006, 7, 28, 2006, 9, 22, 0.1121, 0.1283, 1, 4},
        {2015, 1, 31, 2019, 7, 31, 0.06, 0.0, 2, 0},      {2007, 3, 26, 2007, 5, 13, 0.0817, 0.03, 1, 3},
    };
    for (const Bond &b : bonds) {
        const QString head = QStringLiteral("%1,%2,%3,").arg(date(b.sy, b.sm, b.sd), date(b.my, b.mm, b.md)).arg(b.rate);
        const double price = number(QStringLiteral("PRICE(%1%2,100,%3,%4)").arg(head).arg(b.yld).arg(b.freq).arg(b.basis));
        QVERIFY2(price > 0, qPrintable(head));
        const double back = number(QStringLiteral("YIELD(%1%2,100,%3,%4)").arg(head).arg(price, 0, 'f', 12).arg(b.freq).arg(b.basis));
        QVERIFY2(near(back, b.yld, 1e-9), qPrintable(QStringLiteral("%1: yield %2 for %3").arg(head).arg(back).arg(b.yld)));
    }
    // A price far above redemption is a negative yield; one no yield can
    // reach is #NUM! (Microsoft: YIELD fails to settle).
    const QString head = date(2008, 2, 15) + QLatin1Char(',') + date(2017, 11, 15);
    QVERIFY(number(QStringLiteral("YIELD(%1,0.05,150,100,2,1)").arg(head)) < 0);
    QCOMPARE(eval(QStringLiteral("YIELD(%1,0.05,0,100,2,1)").arg(head)), Value(Err::Num));
}

// An odd first coupon whose issue date is the regular coupon date before
// settlement IS a regular first coupon: ODDFPRICE equals PRICE. (On
// actual/360 and actual/365 the odd coupon is days/(360/f), not a whole
// coupon, so only bases 0, 1 and 4 line up.) Likewise ODDLPRICE with the
// last interest date the previous coupon date is PRICE's one-coupon form.
void CalcFunctionsM100FinancialTest::oddCouponsMeetTheRegularOnes()
{
    const QString settlement = date(2008, 11, 11);
    const QString maturity = date(2021, 3, 1);
    for (const int basis : {0, 1, 4}) {
        const double regular = number(QStringLiteral("PRICE(%1,%2,0.0785,0.0625,100,2,%3)").arg(settlement, maturity).arg(basis));
        const double odd = number(QStringLiteral("ODDFPRICE(%1,%2,%3,%4,0.0785,0.0625,100,2,%5)")
                                      .arg(settlement, maturity, date(2008, 9, 1), date(2009, 3, 1)).arg(basis));
        QVERIFY2(near(odd, regular), qPrintable(QString::number(basis)));
        QVERIFY(near(number(QStringLiteral("ODDFYIELD(%1,%2,%3,%4,0.0785,%5,100,2,%6)")
                                .arg(settlement, maturity, date(2008, 9, 1), date(2009, 3, 1)).arg(odd, 0, 'f', 12).arg(basis)), 0.0625));
        const double last = number(QStringLiteral("ODDLPRICE(%1,%2,%3,0.0375,0.0405,100,2,%4)")
                                       .arg(date(2008, 2, 7), date(2008, 3, 1), date(2007, 9, 1)).arg(basis));
        QVERIFY(near(last, number(QStringLiteral("PRICE(%1,%2,0.0375,0.0405,100,2,%3)").arg(date(2008, 2, 7), date(2008, 3, 1)).arg(basis))));
        QVERIFY(near(number(QStringLiteral("ODDLYIELD(%1,%2,%3,0.0375,%4,100,2,%5)")
                                .arg(date(2008, 2, 7), date(2008, 3, 1), date(2007, 9, 1)).arg(last, 0, 'f', 12).arg(basis)), 0.0405));
    }
}

// A first coupon two periods long (issue on the quasi-coupon date two
// periods before the first coupon) pays two coupons' worth, and a last
// coupon of 1 1/3 periods is spread over two quasi-coupon periods: the sums
// of Microsoft's long-period formulas, worked out period by period.
void CalcFunctionsM100FinancialTest::oddCouponsLongerThanAPeriod()
{
    QVERIFY(near(number(QStringLiteral("ODDFPRICE(%1,%2,%3,%4,0.0785,0.0625,100,2,0)")
                            .arg(date(2008, 11, 11), date(2021, 3, 1), date(2008, 3, 1), date(2009, 3, 1))), 113.50821256773685));
    QVERIFY(near(number(QStringLiteral("ODDLPRICE(%1,%2,%3,0.04,0.05,100,2,0)")
                            .arg(date(2008, 3, 15), date(2008, 10, 15), date(2007, 9, 1))), 99.37210976158346));
    // The ordering the page requires: maturity > first_coupon > settlement > issue.
    QCOMPARE(eval(QStringLiteral("ODDFPRICE(%1,%2,%3,%4,0.05,0.05,100,2,0)")
                      .arg(date(2008, 11, 11), date(2021, 3, 1), date(2008, 12, 1), date(2009, 3, 1))), Value(Err::Num));
    QCOMPARE(eval(QStringLiteral("ODDFPRICE(%1,%2,%3,%4,0.05,0.05,100,2,0)")
                      .arg(date(2008, 11, 11), date(2008, 12, 1), date(2008, 10, 1), date(2009, 3, 1))), Value(Err::Num));
    QCOMPARE(eval(QStringLiteral("ODDLPRICE(%1,%2,%3,0.05,0.05,100,2,0)")
                      .arg(date(2008, 2, 7), date(2008, 6, 15), date(2008, 3, 1))), Value(Err::Num));
}

// ACCRINT sums settlement-minus-issue over the quasi-coupon periods counted
// back from first_interest (Microsoft: Σ A_i/NL_i). On actual/actual each
// period is its own length - 61 of 184 days here, not 61/366 of a year -
// and calc_method FALSE counts from first_interest once settlement is past it.
void CalcFunctionsM100FinancialTest::accruedInterestFollowsQuasiCouponPeriods()
{
    const QString head = date(2008, 3, 1) + QLatin1Char(',') + date(2008, 8, 31) + QLatin1Char(',');
    QVERIFY(near(number(QStringLiteral("ACCRINT(%1%2,0.1,1000,2,1)").arg(head, date(2008, 5, 1))), 1000 * 0.1 / 2 * 61.0 / 184.0));
    QVERIFY(near(number(QStringLiteral("ACCRINT(%1%2,0.1,1000,2,0,FALSE)").arg(head, date(2008, 12, 15))), 29.166666666666668));
    QVERIFY(near(number(QStringLiteral("ACCRINT(%1%2,0.1,1000,2,0,TRUE)").arg(head, date(2008, 12, 15))), 78.88888888888889));
    QVERIFY(near(number(QStringLiteral("ACCRINT(%1%2,0.1,1000,2,0)").arg(head, date(2008, 12, 15))), 78.88888888888889));
    // Before first_interest the method makes no difference; par defaults to 1000.
    QVERIFY(near(number(QStringLiteral("ACCRINT(%1%2,0.1,,2,0,FALSE)").arg(head, date(2008, 5, 1))), 16.666666666666668));
    // European 30/360 caps a 31st at 30 on both ends: 2025-07-14 .. 2027-07-31 is 736 days.
    QVERIFY(near(number(QStringLiteral("ACCRINT(%1,%2,%3,0.0637,863.8,4,4)").arg(date(2025, 7, 14), date(2025, 12, 14), date(2027, 7, 31))),
                 863.8 * 0.0637 / 4 * 736.0 / 90.0));
}

// Microsoft: DSM is "the number of days from settlement to maturity",
// "excluding any maturity date that is more than one calendar year after
// the settlement date". LibreOffice counts 30/360 days plus one (61 days
// for 31 Jan .. 31 Mar, where there are 59).
void CalcFunctionsM100FinancialTest::treasuryBillsCountActualDays()
{
    const QString head = date(2011, 1, 31) + QLatin1Char(',') + date(2011, 3, 31);
    QVERIFY(near(number(QStringLiteral("TBILLPRICE(%1,0.09)").arg(head)), 98.525));
    QVERIFY(near(number(QStringLiteral("TBILLYIELD(%1,98.525)").arg(head)), 0.09134737376300485));
    QVERIFY(near(number(QStringLiteral("TBILLEQ(%1,0.09)").arg(head)), 0.09261608728749049));
    // Exactly a year is allowed; a day more, no rate, or settlement after maturity is #NUM!.
    QVERIFY(isNumber(eval(QStringLiteral("TBILLPRICE(%1,%2,0.05)").arg(date(2011, 1, 1), date(2012, 1, 1)))));
    QCOMPARE(eval(QStringLiteral("TBILLPRICE(%1,%2,0.05)").arg(date(2011, 1, 1), date(2012, 1, 2))), Value(Err::Num));
    QCOMPARE(eval(QStringLiteral("TBILLPRICE(%1,%2,0)").arg(date(2011, 1, 1), date(2011, 6, 1))), Value(Err::Num));
    QCOMPARE(eval(QStringLiteral("TBILLYIELD(%1,%2,0)").arg(date(2011, 1, 1), date(2011, 6, 1))), Value(Err::Num));
    QCOMPARE(eval(QStringLiteral("TBILLEQ(%1,%2,0.05)").arg(date(2011, 6, 1), date(2011, 6, 1))), Value(Err::Num));
}

void CalcFunctionsM100FinancialTest::depreciationRules()
{
    // AMORDEGRC rounds at 15 digits: 131/360 * 0.375 * 2400 is 327.5 to the
    // eye and 327.49999999999994 to the processor; it is 328.
    QCOMPARE(eval(QStringLiteral("AMORDEGRC(2400,%1,%2,300,0,0.15,4)").arg(date(2008, 8, 19), date(2008, 12, 31))), Value(328.0));
    // The page's table of bases has no 2 (actual/360) for the AMOR functions.
    QCOMPARE(eval(QStringLiteral("AMORLINC(2400,%1,%2,300,1,0.15,2)").arg(date(2008, 8, 19), date(2008, 12, 31))), Value(Err::Num));
    QCOMPARE(eval(QStringLiteral("AMORDEGRC(2400,%1,%2,300,1,0.15,2)").arg(date(2008, 8, 19), date(2008, 12, 31))), Value(Err::Num));
    // The last period takes half the book value, later ones nothing.
    QCOMPARE(eval(QStringLiteral("AMORDEGRC(2400,%1,%2,300,1,1,1)").arg(date(2008, 8, 19), date(2008, 12, 31))), Value(761.0));
    // VDB: a stretch of periods takes its share of every period it touches
    // (0.87 of period 2, periods 3 and 4, 0.06 of period 5 here).
    QVERIFY(near(number(QStringLiteral("VDB(47657.53,4727.19,7,1.13,4.06)")), 20583.7315417981));
    // The straight-line switch takes over in period 7 here; no_switch keeps declining.
    QVERIFY(near(number(QStringLiteral("VDB(1000,100,10,6,9)")), 128.25792));
    QVERIFY(near(number(QStringLiteral("VDB(1000,100,10,6,9,2,TRUE)")), 127.926272));
    QVERIFY(near(number(QStringLiteral("VDB(2400,300,10,2,5,2,TRUE)")), 749.568));
    QCOMPARE(eval(QStringLiteral("VDB(2400,300,10,5,3)")), Value(Err::Num));
    QCOMPARE(eval(QStringLiteral("VDB(2400,300,10,0,11)")), Value(Err::Num));
    QCOMPARE(eval(QStringLiteral("VDB(2400,3000,10,0,3)")), Value(Err::Num));
    // ISPMT with no periods divides by zero; DOLLARDE/DOLLARFR split fraction 0 from fraction < 0.
    QCOMPARE(eval(QStringLiteral("ISPMT(0.1,1,0,1000)")), Value(Err::Div0));
    QCOMPARE(eval(QStringLiteral("DOLLARDE(1.02,0)")), Value(Err::Div0));
    QCOMPARE(eval(QStringLiteral("DOLLARDE(1.02,0.5)")), Value(Err::Div0));
    QCOMPARE(eval(QStringLiteral("DOLLARDE(1.02,-1)")), Value(Err::Num));
    QCOMPARE(eval(QStringLiteral("DOLLARFR(1.125,0)")), Value(Err::Div0));
    QCOMPARE(eval(QStringLiteral("DOLLARFR(1.125,-1)")), Value(Err::Num));
    QVERIFY(near(number(QStringLiteral("DOLLARDE(-1.02,16)")), -1.125));
}

// Arguments are read left to right: an error value or text that is no
// number stops the read where it is; only then do the range checks answer #NUM!.
void CalcFunctionsM100FinancialTest::errorsFollowExcelsOrder()
{
    const QString tail = QStringLiteral("0.05,0.06,100,2,1");
    const QString maturity = date(2017, 11, 15);
    QCOMPARE(eval(QStringLiteral("PRICE(NA(),\"x\",%1)").arg(tail)), Value(Err::NA));
    QCOMPARE(eval(QStringLiteral("PRICE(\"x\",NA(),%1)").arg(tail)), Value(Err::Value));
    QCOMPARE(eval(QStringLiteral("PRICE(%1,%2,-1,\"x\",100,2,1)").arg(date(2008, 2, 15), maturity)), Value(Err::Value));
    QCOMPARE(eval(QStringLiteral("PRICE(%1,%2,-1,0.06,100,2,1)").arg(date(2008, 2, 15), maturity)), Value(Err::Num));
    QCOMPARE(eval(QStringLiteral("PRICE(%1,%2,0.05,0.06,100,3,1)").arg(date(2008, 2, 15), maturity)), Value(Err::Num));
    QCOMPARE(eval(QStringLiteral("PRICE(%1,%2,0.05,0.06,100,2,5)").arg(date(2008, 2, 15), maturity)), Value(Err::Num));
    QCOMPARE(eval(QStringLiteral("PRICE(%1,%2,0.05,0.06,100,2,1)").arg(maturity, date(2008, 2, 15))), Value(Err::Num));
    QCOMPARE(eval(QStringLiteral("COUPNUM(%1,%2,2.9,1.9)").arg(date(2011, 1, 25), date(2011, 11, 15))), Value(2.0));
    QCOMPARE(eval(QStringLiteral("COUPNUM(-1,%1,2,1)").arg(date(2011, 11, 15))), Value(Err::Num));
    QCOMPARE(eval(QStringLiteral("COUPNUM(%1,%2,2,1,9)").arg(date(2011, 1, 25), date(2011, 11, 15))), Value(Err::Value));
}

// Microsoft: "Problems can occur if dates are entered as text" - but Excel
// converts them, and so does DATEVALUE here.
void CalcFunctionsM100FinancialTest::datesMayBeText()
{
    QCOMPARE(eval(QStringLiteral("COUPNUM(\"1/25/2011\",\"11/15/2011\",2,1)")), Value(2.0));
    QCOMPARE(eval(QStringLiteral("COUPNUM(\"2011-01-25\",\"2011-11-15\",2,1)")), Value(2.0));
    QCOMPARE(eval(QStringLiteral("COUPNUM(\"January\",\"2011-11-15\",2,1)")), Value(Err::Value));
    QVERIFY(near(number(QStringLiteral("YEARFRAC(\"2011-01-01\",\"2011-07-01\")")), 0.5));
}

// YEARFRAC and the bond functions count days through one module; these are
// the cases the earlier YEARFRAC got wrong (LibreOffice and Excel agree on them).
void CalcFunctionsM100FinancialTest::yearFractionIsOneCopy()
{
    const auto yf = [](int y1, int m1, int d1, int y2, int m2, int d2, int basis) {
        return number(QStringLiteral("YEARFRAC(%1,%2,%3)").arg(date(y1, m1, d1), date(y2, m2, d2)).arg(basis));
    };
    QVERIFY(near(yf(2011, 1, 30, 2011, 2, 28, 0), 28.0 / 360));  // only a start on February's last day moves to the 30th
    QVERIFY(near(yf(2011, 2, 28, 2011, 3, 31, 0), 31.0 / 360));
    QVERIFY(near(yf(2011, 6, 1, 2012, 6, 1, 1), 1.0));           // a leap day inside makes the year 366 long
    QVERIFY(near(yf(2012, 2, 29, 2013, 2, 28, 1), 365.0 / 366));
    QVERIFY(near(yf(2011, 1, 1, 2013, 6, 30, 1), 911.0 / ((365 + 366 + 365) / 3.0))); // longer than a year: the average year
    QVERIFY(near(yf(2011, 12, 31, 2011, 1, 1, 1), 364.0 / 365));  // either order
    QVERIFY(near(yf(2011, 1, 31, 2011, 3, 31, 4), 60.0 / 360));
    QCOMPARE(eval(QStringLiteral("YEARFRAC(%1,%2,5)").arg(date(2011, 1, 1), date(2011, 2, 1))), Value(Err::Num));
    QCOMPARE(eval(QStringLiteral("YEARFRAC(%1,%2)").arg(date(2011, 1, 1), date(2011, 1, 1))), Value(0.0));
}

void CalcFunctionsM100FinancialTest::everyFunctionIsRegistered()
{
    const QStringList names{
        "ACCRINT", "ACCRINTM", "AMORDEGRC", "AMORLINC", "COUPDAYBS", "COUPDAYS", "COUPDAYSNC", "COUPNCD", "COUPNUM",
        "COUPPCD", "DISC", "DOLLARDE", "DOLLARFR", "DURATION", "INTRATE", "ISPMT", "MDURATION", "ODDFPRICE", "ODDFYIELD",
        "ODDLPRICE", "ODDLYIELD", "PRICE", "PRICEDISC", "PRICEMAT", "RECEIVED", "TBILLEQ", "TBILLPRICE", "TBILLYIELD",
        "VDB", "YIELD", "YIELDDISC", "YIELDMAT"};
    QCOMPARE(names.size(), 32);
    for (const QString &name : names) {
        QVERIFY2(functionRegistry().contains(name), qPrintable(name));
    }
}

int main(int argc, char *argv[])
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QCoreApplication app(argc, argv);
    CalcFunctionsM100FinancialTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_calc_functions_m100.moc"
