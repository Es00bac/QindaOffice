// SPDX-License-Identifier: GPL-3.0-or-later
// M107 (D-124): the number format engine as Excel's grammar — digit
// placeholders with literals between them (zip, phone, social security),
// thousands and scalers, fractions, scientific and engineering notation,
// conditions, colours, locale tags, Accounting's fill, dates, times and
// elapsed times — against hand-worked Excel results, the validation the
// Format Cells Type field uses, and the categories as codes (every choice
// writes a code that reads back as that choice).

#include "number_format.h"
#include "number_format_catalog.h"

#include <QCoreApplication>
#include <QtTest>

using namespace QindaOffice::Calc;

namespace {

QString shown(const QString &code, double value)
{
    return NumberFormat(code).formatNumber(value).text;
}

} // namespace

class CalcNumfmtM107Test : public QObject {
    Q_OBJECT
private slots:
    void placeholdersAndLiterals_data();
    void placeholdersAndLiterals();
    void roundingIsOnFifteenDigits();
    void thousandsAndScalers();
    void fractions_data();
    void fractions();
    void scientific();
    void conditionsColoursAndSections();
    void accountingFillAndSpacing();
    void datesAndTimes_data();
    void datesAndTimes();
    void localeTags();
    void textAndGeneral();
    void validation();
    void builtinIds();
    void categoriesWriteAndReadBack();
    void negativeStyleSamples();
    void typeLists();
};

void CalcNumfmtM107Test::placeholdersAndLiterals_data()
{
    QTest::addColumn<QString>("code");
    QTest::addColumn<double>("value");
    QTest::addColumn<QString>("expected");
    QTest::newRow("zip") << "00000" << 1234.0 << "01234";
    QTest::newRow("zip4") << "00000\\-0000" << 123456789.0 << "12345-6789";
    QTest::newRow("zip4 short") << "00000\\-0000" << 1234567.0 << "00123-4567";
    const QString phone = QStringLiteral("[<=9999999]###\\-####;\\(###\\)\\ ###\\-####");
    QTest::newRow("phone local") << phone << 5551234.0 << "555-1234";
    QTest::newRow("phone area") << phone << 5105551234.0 << "(510) 555-1234";
    QTest::newRow("phone short") << phone << 1234.0 << "-1234";
    QTest::newRow("ssn") << "000\\-00\\-0000" << 123456789.0 << "123-45-6789";
    QTest::newRow("ssn short") << "000\\-00\\-0000" << 12345.0 << "000-01-2345";
    QTest::newRow("hash point zero") << "#.##" << 0.0 << ".";
    QTest::newRow("hash point whole") << "#.##" << 5.0 << "5.";
    QTest::newRow("hash point part") << "#.##" << 2.5 << "2.5";
    QTest::newRow("zero hash") << "0.0#" << 2.0 << "2.0";
    QTest::newRow("zero hash round") << "0.0#" << 2.345 << "2.35";
    QTest::newRow("question pads") << "0.0?" << 1.5 << "1.5 ";
    QTest::newRow("overflow digits") << "00" << 12345.0 << "12345";
    QTest::newRow("no integer slot") << ".00" << 12.5 << "12.50";
    QTest::newRow("literal before") << "\"No. \"000" << 7.0 << "No. 007";
    QTest::newRow("negative sign leads") << "\"$\"0.00" << -5.0 << "-$5.00";
    QTest::newRow("negative zero rounds") << "0.00" << -0.001 << "-0.00";
}

void CalcNumfmtM107Test::placeholdersAndLiterals()
{
    QFETCH(QString, code);
    QFETCH(double, value);
    QFETCH(QString, expected);
    QCOMPARE(shown(code, value), expected);
}

void CalcNumfmtM107Test::roundingIsOnFifteenDigits()
{
    // Excel rounds the 15 significant digits it keeps, not the binary value.
    QCOMPARE(shown(QStringLiteral("0.00"), 2.675), QStringLiteral("2.68"));
    QCOMPARE(shown(QStringLiteral("0.00"), 1.005), QStringLiteral("1.01"));
    QCOMPARE(shown(QStringLiteral("0.0"), 0.05), QStringLiteral("0.1"));
    QCOMPARE(shown(QStringLiteral("0"), 0.5), QStringLiteral("1"));
    QCOMPARE(shown(QStringLiteral("0"), 2.5), QStringLiteral("3"));
    QCOMPARE(shown(QStringLiteral("0"), -2.5), QStringLiteral("-3"));
    QCOMPARE(shown(QStringLiteral("0.00"), 0.999), QStringLiteral("1.00"));
    QCOMPARE(shown(QStringLiteral("0"), 99999.6), QStringLiteral("100000"));
    QCOMPARE(shown(QStringLiteral("#,##0"), 999999.5), QStringLiteral("1,000,000"));
    QCOMPARE(shown(QStringLiteral("0.00"), 0.07 * 100), QStringLiteral("7.00")); // 7.000000000000001
}

void CalcNumfmtM107Test::thousandsAndScalers()
{
    QCOMPARE(shown(QStringLiteral("#,##0"), 0), QStringLiteral("0"));
    QCOMPARE(shown(QStringLiteral("#,##0"), 999), QStringLiteral("999"));
    QCOMPARE(shown(QStringLiteral("#,##0"), 1000), QStringLiteral("1,000"));
    QCOMPARE(shown(QStringLiteral("#,##0.00"), 1234567.891), QStringLiteral("1,234,567.89"));
    QCOMPARE(shown(QStringLiteral("0,000"), 5), QStringLiteral("0,005"));
    QCOMPARE(shown(QStringLiteral("#,##0,"), 1234567), QStringLiteral("1,235"));
    QCOMPARE(shown(QStringLiteral("0.0,,\"M\""), 1234567), QStringLiteral("1.2M"));
    QCOMPARE(shown(QStringLiteral("0.0,"), 1500), QStringLiteral("1.5"));
    QCOMPARE(shown(QStringLiteral("#,##0;(#,##0)"), -1234), QStringLiteral("(1,234)"));
    QCOMPARE(shown(QStringLiteral("0%"), 0.125), QStringLiteral("13%"));
    QCOMPARE(shown(QStringLiteral("0.00%"), 1.5), QStringLiteral("150.00%"));
    QCOMPARE(shown(QStringLiteral("0%%"), 0.5), QStringLiteral("5000%%"));
}

void CalcNumfmtM107Test::fractions_data()
{
    QTest::addColumn<QString>("code");
    QTest::addColumn<double>("value");
    QTest::addColumn<QString>("expected");
    QTest::newRow("halves") << "# ?/?" << 3.5 << "3 1/2";
    QTest::newRow("quarter no whole") << "# ?/?" << 0.25 << " 1/4";
    QTest::newRow("whole only") << "# ?/?" << 3.0 << "3    ";
    QTest::newRow("pi one digit") << "# ?/?" << 3.14159 << "3 1/7";
    QTest::newRow("pi two digits") << "# ?\?/??" << 3.14159 << "3 14/99";
    QTest::newRow("three digit slots pad") << "# ??\?/???" << 3.5 << "3   1/2  ";
    QTest::newRow("halves fixed") << "# ?/2" << 2.5 << "2 1/2";
    QTest::newRow("quarters not reduced") << "# ?/4" << 0.4 << " 2/4";
    QTest::newRow("eighths") << "# ?/8" << 1.5 << "1 4/8";
    QTest::newRow("sixteenths") << "# ?\?/16" << 0.5 << "  8/16";
    QTest::newRow("tenths") << "# ?/10" << 0.3 << " 3/10";
    QTest::newRow("hundredths") << "# ?\?/100" << 0.07 << "  7/100";
    QTest::newRow("improper") << "?/?" << 2.5 << "5/2";
    QTest::newRow("carry") << "# ?/4" << 1.9 << "2    ";
    QTest::newRow("negative") << "# ?/?" << -1.5 << "-1 1/2";
}

void CalcNumfmtM107Test::fractions()
{
    QFETCH(QString, code);
    QFETCH(double, value);
    QFETCH(QString, expected);
    QCOMPARE(shown(code, value), expected);
}

void CalcNumfmtM107Test::scientific()
{
    QCOMPARE(shown(QStringLiteral("0.00E+00"), 12345), QStringLiteral("1.23E+04"));
    QCOMPARE(shown(QStringLiteral("0.00E+00"), 0.000123), QStringLiteral("1.23E-04"));
    QCOMPARE(shown(QStringLiteral("0.0E+0"), 123456), QStringLiteral("1.2E+5"));
    QCOMPARE(shown(QStringLiteral("0.00E+00"), 0), QStringLiteral("0.00E+00"));
    QCOMPARE(shown(QStringLiteral("0.00E+00"), 9999), QStringLiteral("1.00E+04")); // 9.999 rounds up
    QCOMPARE(shown(QStringLiteral("0.00E-00"), 12345), QStringLiteral("1.23E04"));
    QCOMPARE(shown(QStringLiteral("0.00E-00"), 0.00012), QStringLiteral("1.20E-04"));
    QCOMPARE(shown(QStringLiteral("0.00E+00"), -12345), QStringLiteral("-1.23E+04"));
    // Engineering: the exponent is a multiple of three.
    QCOMPARE(shown(QStringLiteral("##0.0E+0"), 12345), QStringLiteral("12.3E+3"));
    QCOMPARE(shown(QStringLiteral("##0.0E+0"), 123456), QStringLiteral("123.5E+3"));
    QCOMPARE(shown(QStringLiteral("##0.0E+0"), 1234567), QStringLiteral("1.2E+6"));
}

void CalcNumfmtM107Test::conditionsColoursAndSections()
{
    const QString scale = QStringLiteral("[>=1000000]0.0,,\"M\";[>=1000]0.0,\"K\";0");
    QCOMPARE(shown(scale, 1500000), QStringLiteral("1.5M"));
    QCOMPARE(shown(scale, 2500), QStringLiteral("2.5K"));
    QCOMPARE(shown(scale, 12), QStringLiteral("12"));
    QCOMPARE(shown(scale, -5), QStringLiteral("-5"));
    const FormattedText blue = NumberFormat(QStringLiteral("[Blue]0")).formatNumber(5);
    QVERIFY(blue.colour.has_value());
    QCOMPARE(int(blue.colour->b), 255);
    QCOMPARE(int(blue.colour->r), 0);
    const FormattedText palette = NumberFormat(QStringLiteral("[Color 10]0")).formatNumber(5);
    QVERIFY(palette.colour.has_value());
    QCOMPARE(int(palette.colour->g), 0x80);
    const NumberFormat negativeRed(QStringLiteral("#,##0.00_);[Red]\\(#,##0.00\\)"));
    QCOMPARE(negativeRed.formatNumber(-1234.5).text, QStringLiteral("(1,234.50)"));
    QVERIFY(negativeRed.formatNumber(-1234.5).colour.has_value());
    QCOMPARE(negativeRed.formatNumber(1234.5).text, QStringLiteral("1,234.50 "));
    QVERIFY(!negativeRed.formatNumber(1234.5).colour.has_value());
    // Hidden zero and the hide-all code.
    QCOMPARE(shown(QStringLiteral("0;-0;;@"), 0), QString());
    QCOMPARE(shown(QStringLiteral(";;;"), 12), QString());
    QCOMPARE(NumberFormat(QStringLiteral("0;-0;;@")).formatText(QStringLiteral("abc")).text, QStringLiteral("abc"));
    QCOMPARE(shown(QStringLiteral("0.0;[Red]-0.0;\"zero\""), 0), QStringLiteral("zero"));
    QCOMPARE(shown(QStringLiteral("[<100]0.00;0"), 50), QStringLiteral("50.00"));
    QCOMPARE(shown(QStringLiteral("[<100]0.00;0"), 150), QStringLiteral("150"));
}

void CalcNumfmtM107Test::accountingFillAndSpacing()
{
    const NumberFormat accounting(QStringLiteral("_(\"$\"* #,##0.00_);_(\"$\"* \\(#,##0.00\\);_(\"$\"* \"-\"??_);_(@_)"));
    const FormattedText positive = accounting.formatNumber(1234.5);
    QCOMPARE(positive.text, QStringLiteral(" $1,234.50 "));
    QCOMPARE(positive.fillAt, 2); // the cell's spare width goes between the symbol and the number
    QCOMPARE(positive.fillChar, QLatin1Char(' '));
    const FormattedText negative = accounting.formatNumber(-1234.5);
    QCOMPARE(negative.text, QStringLiteral(" $(1,234.50)"));
    QCOMPARE(negative.fillAt, 2);
    const FormattedText zero = accounting.formatNumber(0);
    QVERIFY(zero.text.contains(QLatin1Char('-')));
    QCOMPARE(zero.fillAt, 2);
    QCOMPARE(accounting.formatText(QStringLiteral("abc")).text, QStringLiteral(" abc "));
    // The repeat character is whatever follows the star.
    const FormattedText dots = NumberFormat(QStringLiteral("0*.")).formatNumber(5);
    QCOMPARE(dots.text, QStringLiteral("5"));
    QCOMPARE(dots.fillAt, 1);
    QCOMPARE(dots.fillChar, QLatin1Char('.'));
}

void CalcNumfmtM107Test::datesAndTimes_data()
{
    QTest::addColumn<QString>("code");
    QTest::addColumn<double>("value");
    QTest::addColumn<QString>("expected");
    // 45366 is Friday 2024-03-15.
    QTest::newRow("short date") << "m/d/yyyy" << 45366.0 << "3/15/2024";
    QTest::newRow("long") << "mmmm d, yyyy" << 45366.0 << "March 15, 2024";
    QTest::newRow("system long") << "[$-F800]dddd\\,\\ mmmm\\ dd\\,\\ yyyy" << 45366.0 << "Friday, March 15, 2024";
    QTest::newRow("short day") << "ddd" << 45366.0 << "Fri";
    QTest::newRow("month letter") << "mmmmm" << 45366.0 << "M";
    QTest::newRow("two digit year") << "dd-mmm-yy" << 45366.0 << "15-Mar-24";
    QTest::newRow("date and time") << "yyyy-mm-dd hh:mm:ss" << 45366.75 << "2024-03-15 18:00:00";
    QTest::newRow("pm") << "h:mm AM/PM" << 0.75 << "6:00 PM";
    QTest::newRow("am") << "h:mm AM/PM" << 0.25 << "6:00 AM";
    QTest::newRow("afternoon") << "h:mm AM/PM" << 0.5625 << "1:30 PM";
    QTest::newRow("noon") << "h:mm:ss AM/PM" << 0.5 << "12:00:00 PM";
    QTest::newRow("midnight") << "h:mm AM/PM" << 0.0 << "12:00 AM";
    QTest::newRow("a/p") << "h:mm A/P" << 0.75 << "6:00 P";
    QTest::newRow("24 hour") << "hh:mm:ss" << 0.9999884259 << "23:59:59";
    QTest::newRow("rounds to minute") << "h:mm" << 0.999999 << "0:00";
    QTest::newRow("elapsed hours") << "[h]:mm:ss" << 1.5 << "36:00:00";
    QTest::newRow("elapsed minutes") << "[mm]:ss" << 0.5 << "720:00";
    QTest::newRow("minutes and seconds") << "mm:ss" << 1.6 / 86400.0 << "00:02"; // 1.6 s rounds up
    QTest::newRow("tenths") << "mm:ss.0" << 1.5 / 86400.0 << "00:01.5";
    QTest::newRow("hundredths") << "h:mm:ss.00" << (3661.25) / 86400.0 << "1:01:01.25";
    QTest::newRow("month after hour is minute") << "d mmm yyyy h:mm" << 45366.5 + 5.0 / 1440.0 << "15 Mar 2024 12:05";
    QTest::newRow("dots") << "dd.mm.yyyy" << 45366.0 << "15.03.2024";
    QTest::newRow("negative") << "m/d/yyyy" << -1.0 << "#####";
    QTest::newRow("time of date only ignores time") << "d" << 45366.99999 << "15";
}

void CalcNumfmtM107Test::datesAndTimes()
{
    QFETCH(QString, code);
    QFETCH(double, value);
    QFETCH(QString, expected);
    QCOMPARE(shown(code, value), expected);
}

void CalcNumfmtM107Test::localeTags()
{
    QCOMPARE(shown(QStringLiteral("[$-407]dddd, d. mmmm yyyy"), 45366), QStringLiteral("Freitag, 15. März 2024"));
    QCOMPARE(shown(QStringLiteral("[$-40C]mmmm"), 45366), QStringLiteral("mars"));
    QCOMPARE(shown(QStringLiteral("[$-409]mmmm"), 45366), QStringLiteral("March"));
    QCOMPARE(shown(QStringLiteral("[$€-2]\\ #,##0.00"), 1234.5), QStringLiteral("€ 1,234.50"));
    QCOMPARE(shown(QStringLiteral("#,##0.00\\ [$€-1]"), 1234.5), QStringLiteral("1,234.50 €"));
    QCOMPARE(shown(QStringLiteral("[$£-809]#,##0.00"), 99.5), QStringLiteral("£99.50"));
    QCOMPARE(shown(QStringLiteral("[$-409]#,##0"), 1234), QStringLiteral("1,234"));
}

void CalcNumfmtM107Test::textAndGeneral()
{
    QCOMPARE(shown(QStringLiteral("@"), 12.5), QStringLiteral("12.5")); // a text format shows a number as General
    QCOMPARE(NumberFormat(QStringLiteral("@")).formatText(QStringLiteral("abc")).text, QStringLiteral("abc"));
    QCOMPARE(NumberFormat(QStringLiteral("\"x\"@\"y\"")).formatText(QStringLiteral("abc")).text, QStringLiteral("xabcy"));
    QCOMPARE(shown(QStringLiteral("General\" units\""), 5), QStringLiteral("5 units"));
    QCOMPARE(shown(QStringLiteral("General"), 0.25), QStringLiteral("0.25"));
    QCOMPARE(NumberFormat(QStringLiteral("0.00")).formatText(QStringLiteral("abc")).text, QStringLiteral("abc"));
    QCOMPARE(formatWithCode(Value(true), QStringLiteral("0.00")).text, QStringLiteral("TRUE"));
}

void CalcNumfmtM107Test::validation()
{
    for (const char *code : {"General", "0.00", "#,##0_);(#,##0)", "[Red]0;[Blue]-0", "[<=9999999]###\\-####;\\(###\\)\\ ###\\-####",
                             "m/d/yyyy h:mm AM/PM", "# ?/?", "0.00E+00", "@", "\"$\"#,##0.00", "0.00\\ \"kg\"", "_($* #,##0.00_)",
                             "[$-F800]dddd\\,\\ mmmm\\ dd\\,\\ yyyy", "[h]:mm:ss", "0;-0;;@", "#,##0.00 _€"}) {
        QVERIFY2(NumberFormat(QString::fromUtf8(code)).problem().isEmpty(), code);
    }
    for (const char *code : {"", "0.00 kg", "\"abc", "[Foo]0", "0.0.0", "yyyy 0.00", "0;0;0;@;0", "[>abc]0", "[Red", "0\\", "[Color 99]0",
                             "0.00 x", "[<5][>3]0"}) {
        const QString problem = NumberFormat(QString::fromUtf8(code)).problem();
        QVERIFY2(!problem.isEmpty(), code);
    }
    QVERIFY(NumberFormat(QStringLiteral("m/d/yyyy")).isDateTime());
    QVERIFY(!NumberFormat(QStringLiteral("0.00")).isDateTime());
}

void CalcNumfmtM107Test::builtinIds()
{
    QCOMPARE(NumberFormat::builtinCode(14), QStringLiteral("m/d/yyyy"));
    QCOMPARE(shown(NumberFormat::builtinCode(7), -5), QStringLiteral("($5.00)"));
    QCOMPARE(shown(NumberFormat::builtinCode(7), 5), QStringLiteral("$5.00 "));
    QCOMPARE(shown(NumberFormat::builtinCode(8), 1234.5), QStringLiteral("$1,234.50 "));
    QVERIFY(NumberFormat(NumberFormat::builtinCode(8)).formatNumber(-1).colour.has_value());
    QCOMPARE(shown(NumberFormat::builtinCode(5), 1234.4), QStringLiteral("$1,234 "));
    QCOMPARE(shown(NumberFormat::builtinCode(41), 1234.5), QStringLiteral(" 1,235 "));
    QCOMPARE(shown(NumberFormat::builtinCode(41), -1234.5), QStringLiteral(" (1,235)"));
    QCOMPARE(shown(NumberFormat::builtinCode(43), 0), QStringLiteral(" -   "));
    QCOMPARE(shown(NumberFormat::builtinCode(44), 1234.5), QStringLiteral(" $1,234.50 "));
    QCOMPARE(shown(NumberFormat::builtinCode(9), 0.5), QStringLiteral("50%"));
    QCOMPARE(shown(NumberFormat::builtinCode(10), 0.5), QStringLiteral("50.00%"));
    QCOMPARE(shown(NumberFormat::builtinCode(11), 12345), QStringLiteral("1.23E+04"));
    QCOMPARE(shown(NumberFormat::builtinCode(12), 0.5), QStringLiteral(" 1/2"));
    QCOMPARE(shown(NumberFormat::builtinCode(13), 0.5), QStringLiteral("  1/2 "));
    QCOMPARE(shown(NumberFormat::builtinCode(18), 0.75), QStringLiteral("6:00 PM"));
    QCOMPARE(shown(NumberFormat::builtinCode(20), 0.75), QStringLiteral("18:00"));
    QCOMPARE(shown(NumberFormat::builtinCode(37), -1234), QStringLiteral("(1,234)"));
    QCOMPARE(shown(NumberFormat::builtinCode(45), 90.0 / 86400.0), QStringLiteral("01:30"));
    QCOMPARE(shown(NumberFormat::builtinCode(46), 1.5), QStringLiteral("36:00:00"));
    QCOMPARE(shown(NumberFormat::builtinCode(48), 12345), QStringLiteral("12.3E+3"));
    QCOMPARE(shown(NumberFormat::builtinCode(49), 7), QStringLiteral("7"));
}

void CalcNumfmtM107Test::categoriesWriteAndReadBack()
{
    // Every choice writes a code that reads back as that choice.
    const auto roundTrips = [](const NumberChoice &choice) {
        const QString code = codeFor(choice);
        const NumberChoice back = choiceFor(code);
        return back == choice;
    };
    NumberChoice choice;
    QVERIFY(roundTrips(choice)); // General
    choice.category = NumberCategory::Number;
    for (int decimals : {0, 1, 2, 6, 30}) {
        for (bool thousands : {false, true}) {
            for (int negative = 0; negative < 4; ++negative) {
                choice.decimals = decimals;
                choice.thousands = thousands;
                choice.negative = negative;
                QVERIFY2(roundTrips(choice), qPrintable(codeFor(choice)));
            }
        }
    }
    choice = NumberChoice{};
    choice.category = NumberCategory::Currency;
    for (int symbol = 1; symbol < currencySymbols().size(); ++symbol) {
        for (int negative = 0; negative < 4; ++negative) {
            choice.symbol = symbol;
            choice.negative = negative;
            choice.decimals = negative % 3;
            QVERIFY2(roundTrips(choice), qPrintable(codeFor(choice)));
        }
    }
    choice = NumberChoice{};
    choice.category = NumberCategory::Accounting;
    for (int symbol = 0; symbol < currencySymbols().size(); ++symbol) {
        choice.symbol = symbol;
        choice.decimals = symbol % 3;
        QVERIFY2(roundTrips(choice), qPrintable(codeFor(choice)));
    }
    for (const NumberCategory category : {NumberCategory::Percentage, NumberCategory::Scientific}) {
        choice = NumberChoice{};
        choice.category = category;
        for (int decimals : {0, 2, 5}) {
            choice.decimals = decimals;
            QVERIFY2(roundTrips(choice), qPrintable(codeFor(choice)));
        }
    }
    for (const NumberCategory category : {NumberCategory::Date, NumberCategory::Time}) {
        choice = NumberChoice{};
        choice.category = category;
        const int types = int(numberTypes(category, choice, kSampleSerial).size());
        QVERIFY(types >= 10);
        for (int locale : {0, 1, 5, 13}) {
            for (int type = 0; type < types; ++type) {
                choice.locale = type < 2 && category == NumberCategory::Date ? 0 : locale;
                if (type == 0 && category == NumberCategory::Time) {
                    choice.locale = 0;
                }
                choice.type = type;
                const NumberChoice back = choiceFor(codeFor(choice));
                QCOMPARE(back.category, category);
                QCOMPARE(back.type, type);
            }
        }
    }
    for (const NumberCategory category : {NumberCategory::Fraction, NumberCategory::Special}) {
        choice = NumberChoice{};
        choice.category = category;
        const int types = int(numberTypes(category, choice, 5.5).size());
        QCOMPARE(types, category == NumberCategory::Fraction ? 9 : 4);
        for (int type = 0; type < types; ++type) {
            choice.type = type;
            QVERIFY2(roundTrips(choice), qPrintable(codeFor(choice)));
        }
    }
    choice = NumberChoice{};
    choice.category = NumberCategory::Text;
    QVERIFY(roundTrips(choice));
    // The codes Excel writes: they land on the category the dialog would pick.
    const struct {
        const char *code;
        NumberCategory category;
    } known[] = {{"0.00", NumberCategory::Number},
                 {"#,##0.00_);\\(#,##0.00\\)", NumberCategory::Number},
                 {"\"$\"#,##0.00_);\\(\"$\"#,##0.00\\)", NumberCategory::Currency},
                 {"_(\"$\"* #,##0.00_);_(\"$\"* \\(#,##0.00\\);_(\"$\"* \"-\"??_);_(@_)", NumberCategory::Accounting},
                 {"m/d/yyyy", NumberCategory::Date},
                 {"h:mm:ss", NumberCategory::Time},
                 {"0%", NumberCategory::Percentage},
                 {"0.00E+00", NumberCategory::Scientific},
                 {"# ?/?", NumberCategory::Fraction},
                 {"00000", NumberCategory::Special},
                 {"@", NumberCategory::Text},
                 {"General", NumberCategory::General},
                 {"0.00 \"kg\"", NumberCategory::Custom},
                 {"[Red]0.0;[Blue]-0.0", NumberCategory::Custom},
                 {"yyyy\"-\"mm", NumberCategory::Custom}};
    for (const auto &k : known) {
        QCOMPARE(choiceFor(QString::fromUtf8(k.code)).category, k.category);
    }
    const NumberChoice kept = choiceFor(QStringLiteral("0.00 \"kg\""));
    QCOMPARE(kept.custom, QStringLiteral("0.00 \"kg\""));
    QCOMPARE(categoryName(NumberCategory::Accounting), QStringLiteral("Accounting"));
    QCOMPARE(allCategories().size(), 12);
}

void CalcNumfmtM107Test::negativeStyleSamples()
{
    NumberChoice choice;
    choice.category = NumberCategory::Number;
    choice.decimals = 2;
    QList<NegativeStyle> styles = negativeStyles(choice);
    QCOMPARE(styles.size(), 4);
    QCOMPARE(styles.at(0).sample, QStringLiteral("-1234.10"));
    QVERIFY(!styles.at(0).red);
    QCOMPARE(styles.at(1).sample, QStringLiteral("1234.10"));
    QVERIFY(styles.at(1).red);
    QCOMPARE(styles.at(2).sample, QStringLiteral("(1234.10)"));
    QVERIFY(!styles.at(2).red);
    QCOMPARE(styles.at(3).sample, QStringLiteral("(1234.10)"));
    QVERIFY(styles.at(3).red);
    choice.thousands = true;
    QCOMPARE(negativeStyles(choice).at(0).sample, QStringLiteral("-1,234.10"));
    choice.category = NumberCategory::Currency;
    choice.symbol = 1; // $
    styles = negativeStyles(choice);
    QCOMPARE(styles.at(0).sample, QStringLiteral("-$1,234.10"));
    QCOMPARE(styles.at(2).sample, QStringLiteral("($1,234.10)"));
    QVERIFY(styles.at(3).red);
    choice.decimals = 0;
    QCOMPARE(negativeStyles(choice).at(0).sample, QStringLiteral("-$1,234"));
}

void CalcNumfmtM107Test::typeLists()
{
    NumberChoice choice;
    choice.category = NumberCategory::Date;
    QList<NumberType> dates = numberTypes(NumberCategory::Date, choice, kSampleSerial); // 3/14/2012 1:30:25 PM
    QCOMPARE(dates.at(0).sample, QStringLiteral("3/14/2012"));
    QCOMPARE(dates.at(1).sample, QStringLiteral("Wednesday, March 14, 2012"));
    QCOMPARE(dates.at(2).sample, QStringLiteral("3/14"));
    QCOMPARE(dates.at(3).sample, QStringLiteral("3/14/12"));
    QCOMPARE(dates.at(4).sample, QStringLiteral("03/14/12"));
    QCOMPARE(dates.at(5).sample, QStringLiteral("14-Mar"));
    QCOMPARE(dates.at(6).sample, QStringLiteral("14-Mar-12"));
    choice.locale = 5; // German
    dates = numberTypes(NumberCategory::Date, choice, kSampleSerial);
    QVERIFY(dates.at(10).code.startsWith(QLatin1String("[$-407]")));
    QCOMPARE(dates.at(10).sample, QStringLiteral("März 14, 2012"));
    choice.category = NumberCategory::Time;
    choice.locale = 0;
    const QList<NumberType> times = numberTypes(NumberCategory::Time, choice, 1.562789); // 37:30:25
    QCOMPARE(times.at(0).sample, QStringLiteral("1:30:25 PM"));
    QCOMPARE(times.at(1).sample, QStringLiteral("13:30"));
    QCOMPARE(times.at(2).sample, QStringLiteral("13:30:25"));
    QCOMPARE(times.at(3).sample, QStringLiteral("1:30 PM"));
    QCOMPARE(times.at(8).sample, QStringLiteral("37:30:25"));
    // h:mm shows the minute it rounds to, as Excel's does.
    QCOMPARE(shown(QStringLiteral("h:mm"), 40982.563137), QStringLiteral("13:31"));
    const QList<NumberType> special = numberTypes(NumberCategory::Special, choice, 5105551234.0);
    QCOMPARE(special.at(0).sample, QStringLiteral("5105551234"));
    QCOMPARE(special.at(2).sample, QStringLiteral("(510) 555-1234"));
    QCOMPARE(special.at(3).sample, QStringLiteral("5105-55-1234")); // wider than the format's nine digits: the extra digit leads
    QCOMPARE(sampleFor(QStringLiteral("0.00"), Value(2.0)), QStringLiteral("2.00"));
    QCOMPARE(sampleFor(QStringLiteral("0.00"), Value(QStringLiteral("abc"))), QStringLiteral("abc"));
    QVERIFY(builtinCustomCodes().size() > 30);
    for (const QString &code : builtinCustomCodes()) {
        QVERIFY2(NumberFormat(code).problem().isEmpty(), qPrintable(code));
    }
}

int main(int argc, char *argv[])
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QCoreApplication app(argc, argv);
    CalcNumfmtM107Test test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_calc_numfmt_m107.moc"
