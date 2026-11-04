// SPDX-License-Identifier: GPL-3.0-or-later
// M106 (D-123): AutoFill's series kinds — numbers (copy, linear and growth
// trends), dates by day / weekday / month / year, times, text with numbers
// ("Item 1", "Q1", "1st", leading zeros), the day and month lists with their
// capitals, the owner's lists, both directions — the Edit ▸ Fill ▸ Series
// maths (linear, growth, date units, trend, step, stop) and the custom lists.

#include "custom_lists.h"
#include "fill_series.h"
#include "functions/functions.h"

#include <QDate>
#include <QtTest>

using namespace QindaOffice::Calc;

namespace {

FillSource num(double v, const QString &format = QString())
{
    FillSource s;
    s.value = v;
    s.formatCode = format;
    s.kind = numberKindOf(format);
    return s;
}

FillSource txt(const QString &t)
{
    FillSource s;
    s.value = t;
    return s;
}

double date(int y, int m, int d)
{
    return serialFromDate(QDate(y, m, d));
}

QString shown(const Value &v)
{
    return toText(v);
}

QStringList texts(const QList<Value> &values)
{
    QStringList out;
    for (const Value &v : values) {
        out.append(shown(v));
    }
    return out;
}

} // namespace

class FillTest final : public QObject {
    Q_OBJECT
    CustomLists lists;

private slots:
    void numberKinds()
    {
        QCOMPARE(int(numberKindOf(QStringLiteral("General"))), int(NumberKind::Number));
        QCOMPARE(int(numberKindOf(QStringLiteral("0.00"))), int(NumberKind::Number));
        QCOMPARE(int(numberKindOf(QStringLiteral("m/d/yyyy"))), int(NumberKind::Date));
        QCOMPARE(int(numberKindOf(QStringLiteral("mmm-yy"))), int(NumberKind::Date));
        QCOMPARE(int(numberKindOf(QStringLiteral("h:mm"))), int(NumberKind::Time));
        QCOMPARE(int(numberKindOf(QStringLiteral("h:mm AM/PM"))), int(NumberKind::Time));
        QCOMPARE(int(numberKindOf(QStringLiteral("mm:ss"))), int(NumberKind::Time));
        QCOMPARE(int(numberKindOf(QStringLiteral("[h]:mm:ss"))), int(NumberKind::Time));
        QCOMPARE(int(numberKindOf(QStringLiteral("yyyy-mm-dd hh:mm"))), int(NumberKind::DateTime));
        QCOMPARE(int(numberKindOf(QStringLiteral("\"day\" 0"))), int(NumberKind::Number));
        QCOMPARE(int(numberKindOf(QStringLiteral("[Red]0.00;[Blue]-0.00"))), int(NumberKind::Number));
        const DateShown monthYear = dateShownBy(QStringLiteral("mmm-yy"));
        QVERIFY(monthYear.month && monthYear.year && !monthYear.day);
        const DateShown yearOnly = dateShownBy(QStringLiteral("yyyy"));
        QVERIFY(yearOnly.year && !yearOnly.month && !yearOnly.day);
    }

    void oneNumberIsCopiedAndCtrlMakesItASeries()
    {
        const QList<FillSource> source{num(5)};
        QCOMPARE(texts(fillLine(source, 3, true, FillKind::Auto, lists)), (QStringList{"5", "5", "5"}));
        QVERIFY(!fillCapabilities(source, lists).autoIsSeries);
        QCOMPARE(texts(fillLine(source, 3, true, FillKind::Series, lists)), (QStringList{"6", "7", "8"}));
        QCOMPARE(texts(fillLine(source, 3, false, FillKind::Series, lists)), (QStringList{"4", "3", "2"}));
    }

    void twoNumbersContinueTheirStep()
    {
        QCOMPARE(texts(fillLine({num(1), num(2)}, 3, true, FillKind::Auto, lists)), (QStringList{"3", "4", "5"}));
        QCOMPARE(texts(fillLine({num(10), num(20)}, 3, true, FillKind::Auto, lists)), (QStringList{"30", "40", "50"}));
        // Backward: the series runs the other way from the far end.
        QCOMPARE(texts(fillLine({num(1), num(2)}, 3, false, FillKind::Auto, lists)), (QStringList{"0", "-1", "-2"}));
        // Rounded to 15 digits: no 0.30000000000000004.
        QCOMPARE(texts(fillLine({num(0.1), num(0.2)}, 2, true, FillKind::Auto, lists)), (QStringList{"0.3", "0.4"}));
    }

    void threeNumbersFollowTheirLeastSquaresLine()
    {
        // 1, 3, 5: exactly arithmetic.
        QCOMPARE(texts(fillLine({num(1), num(3), num(5)}, 2, true, FillKind::Auto, lists)), (QStringList{"7", "9"}));
        // 1, 2, 4: the line y = 0.8333 + 1.5 x runs on through 5.3333, 6.8333.
        const QList<Value> next = fillLine({num(1), num(2), num(4)}, 2, true, FillKind::LinearTrend, lists);
        QVERIFY(qAbs(std::get<double>(next.at(0)) - 5.3333333333333) < 1e-9);
        QVERIFY(qAbs(std::get<double>(next.at(1)) - 6.8333333333333) < 1e-9);
    }

    void growthTrend()
    {
        QCOMPARE(texts(fillLine({num(2), num(4)}, 3, true, FillKind::GrowthTrend, lists)), (QStringList{"8", "16", "32"}));
        QCOMPARE(texts(fillLine({num(3), num(9), num(27)}, 2, true, FillKind::GrowthTrend, lists)), (QStringList{"81", "243"}));
        // A non-positive value cannot grow: the linear trend answers.
        QCOMPARE(texts(fillLine({num(0), num(2)}, 2, true, FillKind::GrowthTrend, lists)), (QStringList{"4", "6"}));
        const FillCapabilities caps = fillCapabilities({num(2), num(4)}, lists);
        QVERIFY(caps.trends && caps.autoIsSeries && !caps.dates);
    }

    void copyKindRepeatsTheSource()
    {
        QCOMPARE(texts(fillLine({num(1), num(2)}, 5, true, FillKind::Copy, lists)), (QStringList{"1", "2", "1", "2", "1"}));
        QCOMPARE(texts(fillLine({num(1), num(2)}, 3, false, FillKind::Copy, lists)), (QStringList{"2", "1", "2"}));
        QCOMPARE(texts(fillLine({txt("alpha"), txt("beta")}, 3, true, FillKind::Auto, lists)),
                 (QStringList{"alpha", "beta", "alpha"}));
    }

    void datesByDay()
    {
        const QString fmt = QStringLiteral("m/d/yyyy");
        const QList<Value> out = fillLine({num(date(2024, 1, 30), fmt)}, 3, true, FillKind::Auto, lists);
        QCOMPARE(std::get<double>(out.at(0)), date(2024, 1, 31));
        QCOMPARE(std::get<double>(out.at(1)), date(2024, 2, 1));
        QCOMPARE(std::get<double>(out.at(2)), date(2024, 2, 2));
        const QList<Value> back = fillLine({num(date(2024, 3, 1), fmt)}, 2, false, FillKind::Auto, lists);
        QCOMPARE(std::get<double>(back.at(0)), date(2024, 2, 29));
        QCOMPARE(std::get<double>(back.at(1)), date(2024, 2, 28));
        QVERIFY(fillCapabilities({num(date(2024, 1, 1), fmt)}, lists).dates);
        QVERIFY(fillCapabilities({num(date(2024, 1, 1), fmt)}, lists).autoIsSeries);
    }

    void twoDatesAWeekApartStepByAWeek()
    {
        const QString fmt = QStringLiteral("m/d/yyyy");
        const QList<Value> out = fillLine({num(date(2024, 1, 1), fmt), num(date(2024, 1, 8), fmt)}, 2, true, FillKind::Auto, lists);
        QCOMPARE(std::get<double>(out.at(0)), date(2024, 1, 15));
        QCOMPARE(std::get<double>(out.at(1)), date(2024, 1, 22));
    }

    void twoDatesAMonthApartStepByMonths()
    {
        const QString fmt = QStringLiteral("m/d/yyyy");
        const QList<Value> out = fillLine({num(date(2024, 1, 15), fmt), num(date(2024, 2, 15), fmt)}, 3, true, FillKind::Auto, lists);
        QCOMPARE(std::get<double>(out.at(0)), date(2024, 3, 15));
        QCOMPARE(std::get<double>(out.at(1)), date(2024, 4, 15));
        QCOMPARE(std::get<double>(out.at(2)), date(2024, 5, 15));
        // A year apart: every year (twelve months).
        const QList<Value> years = fillLine({num(date(2020, 6, 1), fmt), num(date(2021, 6, 1), fmt)}, 2, true, FillKind::Auto, lists);
        QCOMPARE(std::get<double>(years.at(0)), date(2022, 6, 1));
        QCOMPARE(std::get<double>(years.at(1)), date(2023, 6, 1));
    }

    void aMonthYearFormatStepsByMonth()
    {
        const QList<Value> out = fillLine({num(date(2024, 11, 1), QStringLiteral("mmm-yy"))}, 3, true, FillKind::Auto, lists);
        QCOMPARE(std::get<double>(out.at(0)), date(2024, 12, 1));
        QCOMPARE(std::get<double>(out.at(1)), date(2025, 1, 1));
        QCOMPARE(std::get<double>(out.at(2)), date(2025, 2, 1));
        const QList<Value> years = fillLine({num(date(2024, 5, 1), QStringLiteral("yyyy"))}, 2, true, FillKind::Auto, lists);
        QCOMPARE(std::get<double>(years.at(0)), date(2025, 5, 1));
    }

    void dateUnitsFromTheOptionsMenu()
    {
        const QString fmt = QStringLiteral("m/d/yyyy");
        const QList<FillSource> friday{num(date(2024, 3, 1), fmt)}; // a Friday
        const QList<Value> weekdays = fillLine(friday, 3, true, FillKind::Weekdays, lists);
        QCOMPARE(std::get<double>(weekdays.at(0)), date(2024, 3, 4)); // Monday
        QCOMPARE(std::get<double>(weekdays.at(1)), date(2024, 3, 5));
        QCOMPARE(std::get<double>(weekdays.at(2)), date(2024, 3, 6));
        const QList<Value> months = fillLine({num(date(2024, 1, 31), fmt)}, 3, true, FillKind::Months, lists);
        QCOMPARE(std::get<double>(months.at(0)), date(2024, 2, 29)); // clamped to the month's end
        QCOMPARE(std::get<double>(months.at(1)), date(2024, 3, 31));
        QCOMPARE(std::get<double>(months.at(2)), date(2024, 4, 30));
        const QList<Value> years = fillLine({num(date(2024, 2, 29), fmt)}, 2, true, FillKind::Years, lists);
        QCOMPARE(std::get<double>(years.at(0)), date(2025, 2, 28));
        QCOMPARE(std::get<double>(years.at(1)), date(2026, 2, 28));
        const QList<Value> days = fillLine({num(date(2024, 1, 15), fmt), num(date(2024, 2, 15), fmt)}, 2, true, FillKind::Days, lists);
        QCOMPARE(std::get<double>(days.at(0)), date(2024, 2, 16)); // one day: the unit was changed
    }

    void aTimeGoesOnByTheHour()
    {
        const QList<Value> out = fillLine({num(9.0 / 24.0, QStringLiteral("h:mm"))}, 3, true, FillKind::Auto, lists);
        QCOMPARE(texts(out).size(), 3);
        QVERIFY(qAbs(std::get<double>(out.at(0)) - 10.0 / 24.0) < 1e-12);
        QVERIFY(qAbs(std::get<double>(out.at(2)) - 12.0 / 24.0) < 1e-12);
        const QList<Value> two = fillLine({num(9.0 / 24.0, QStringLiteral("h:mm")), num(9.5 / 24.0, QStringLiteral("h:mm"))}, 2,
                                          true, FillKind::Auto, lists);
        QVERIFY(qAbs(std::get<double>(two.at(0)) - 10.0 / 24.0) < 1e-12);
        QVERIFY(qAbs(std::get<double>(two.at(1)) - 10.5 / 24.0) < 1e-12);
    }

    void textWithANumberCounts()
    {
        QCOMPARE(texts(fillLine({txt("Item 1")}, 3, true, FillKind::Auto, lists)), (QStringList{"Item 2", "Item 3", "Item 4"}));
        QCOMPARE(texts(fillLine({txt("Item 5")}, 3, false, FillKind::Auto, lists)), (QStringList{"Item 4", "Item 3", "Item 2"}));
        QCOMPARE(texts(fillLine({txt("Q1")}, 5, true, FillKind::Auto, lists)), (QStringList{"Q2", "Q3", "Q4", "Q5", "Q6"}));
        QCOMPARE(texts(fillLine({txt("Item 1"), txt("Item 3")}, 2, true, FillKind::Auto, lists)), (QStringList{"Item 5", "Item 7"}));
        QCOMPARE(texts(fillLine({txt("A001")}, 3, true, FillKind::Auto, lists)), (QStringList{"A002", "A003", "A004"}));
        QCOMPARE(texts(fillLine({txt("Row 9")}, 2, true, FillKind::Auto, lists)), (QStringList{"Row 10", "Row 11"}));
        QCOMPARE(texts(fillLine({txt("Week 1 Day 1")}, 2, true, FillKind::Auto, lists)), (QStringList{"Week 1 Day 2", "Week 1 Day 3"}));
        // Different words around the number: not a series.
        QCOMPARE(texts(fillLine({txt("Item 1"), txt("Lot 2")}, 2, true, FillKind::Auto, lists)), (QStringList{"Item 1", "Lot 2"}));
        QVERIFY(fillCapabilities({txt("Item 1")}, lists).autoIsSeries);
        QCOMPARE(texts(fillLine({txt("Item 1")}, 2, true, FillKind::Copy, lists)), (QStringList{"Item 1", "Item 1"}));
    }

    void ordinalsKeepTheirSuffix()
    {
        QCOMPARE(texts(fillLine({txt("1st")}, 4, true, FillKind::Auto, lists)), (QStringList{"2nd", "3rd", "4th", "5th"}));
        QCOMPARE(texts(fillLine({txt("10th")}, 4, true, FillKind::Auto, lists)), (QStringList{"11th", "12th", "13th", "14th"}));
        QCOMPARE(texts(fillLine({txt("20th")}, 3, true, FillKind::Auto, lists)), (QStringList{"21st", "22nd", "23rd"}));
        QCOMPARE(texts(fillLine({txt("1ST")}, 2, true, FillKind::Auto, lists)), (QStringList{"2ND", "3RD"}));
    }

    void dayAndMonthNamesWrapAndKeepCapitals()
    {
        QCOMPARE(texts(fillLine({txt("Mon")}, 8, true, FillKind::Auto, lists)),
                 (QStringList{"Tue", "Wed", "Thu", "Fri", "Sat", "Sun", "Mon", "Tue"}));
        QCOMPARE(texts(fillLine({txt("Monday")}, 2, true, FillKind::Auto, lists)), (QStringList{"Tuesday", "Wednesday"}));
        QCOMPARE(texts(fillLine({txt("Nov")}, 3, true, FillKind::Auto, lists)), (QStringList{"Dec", "Jan", "Feb"}));
        QCOMPARE(texts(fillLine({txt("JAN")}, 2, true, FillKind::Auto, lists)), (QStringList{"FEB", "MAR"}));
        QCOMPARE(texts(fillLine({txt("jan")}, 2, true, FillKind::Auto, lists)), (QStringList{"feb", "mar"}));
        QCOMPARE(texts(fillLine({txt("Mar")}, 3, false, FillKind::Auto, lists)), (QStringList{"Feb", "Jan", "Dec"}));
        // "May" is in both month lists; the short one comes first.
        QCOMPARE(texts(fillLine({txt("May")}, 1, true, FillKind::Auto, lists)), (QStringList{"Jun"}));
        QCOMPARE(texts(fillLine({txt("September")}, 2, true, FillKind::Auto, lists)), (QStringList{"October", "November"}));
        // Mon, Wed: every other day.
        QCOMPARE(texts(fillLine({txt("Mon"), txt("Wed")}, 3, true, FillKind::Auto, lists)), (QStringList{"Fri", "Sun", "Tue"}));
        // Two names of different lists are no series.
        QCOMPARE(texts(fillLine({txt("Mon"), txt("Jan")}, 2, true, FillKind::Auto, lists)), (QStringList{"Mon", "Jan"}));
    }

    void ownerListsAreContinuedToo()
    {
        CustomLists mine;
        mine.setUserLists({{"Low", "Medium", "High"}, {"Ann"}});
        QCOMPARE(mine.userLists().size(), 1); // a list needs two entries
        QCOMPARE(texts(fillLine({txt("Medium")}, 4, true, FillKind::Auto, mine)), (QStringList{"High", "Low", "Medium", "High"}));
        QCOMPARE(texts(fillLine({txt("low")}, 2, true, FillKind::Auto, mine)), (QStringList{"medium", "high"}));
        QCOMPARE(texts(fillLine({txt("High")}, 2, false, FillKind::Auto, mine)), (QStringList{"Medium", "Low"}));
        // Without the list the same text is just copied.
        QCOMPARE(texts(fillLine({txt("Medium")}, 2, true, FillKind::Auto, lists)), (QStringList{"Medium", "Medium"}));
    }

    void customListEditing()
    {
        QCOMPARE(CustomLists::parseEntries(QStringLiteral("a, b ,c\nd\r\n,,e")), (QStringList{"a", "b", "c", "d", "e"}));
        CustomLists mine;
        QCOMPARE(mine.builtinCount(), qsizetype(4));
        QVERIFY(mine.canAdd({"North", "South"}));
        QVERIFY(!mine.canAdd({"only"}));
        QVERIFY(!mine.canAdd({"jan", "feb", "mar", "apr", "may", "jun", "jul", "aug", "sep", "oct", "nov", "dec"}));
        mine.setUserLists({{"North", "South"}});
        QVERIFY(!mine.canAdd({"north", "SOUTH"}));
        const CustomLists::Hit hit = mine.find(QStringLiteral(" south "));
        QCOMPARE(hit.list, 4);
        QCOMPARE(hit.index, 1);
        QVERIFY(!mine.find(QStringLiteral("west")).valid());
        QVERIFY(!mine.find(QString()).valid());
        QCOMPARE(matchCase(QStringLiteral("Tue"), QStringLiteral("MON")), QStringLiteral("TUE"));
        QCOMPARE(matchCase(QStringLiteral("Tue"), QStringLiteral("mon")), QStringLiteral("tue"));
        QCOMPARE(matchCase(QStringLiteral("Tue"), QStringLiteral("Mon")), QStringLiteral("Tue"));
    }

    void seriesDialogLinearGrowthAndStop()
    {
        SeriesSpec linear;
        linear.type = SeriesSpec::Type::Linear;
        linear.step = 2;
        // Start 1, five cells: 1, 3, 5, 7, 9 (the first is the start).
        QCOMPARE(texts(seriesLine({num(1)}, 5, linear, lists)), (QStringList{"3", "5", "7", "9"}));
        linear.stop = 6;
        QCOMPARE(texts(seriesLine({num(1)}, 5, linear, lists)), (QStringList{"3", "5"})); // 7 is past the stop
        linear.stop = 7; // inclusive
        QCOMPARE(texts(seriesLine({num(1)}, 5, linear, lists)), (QStringList{"3", "5", "7"}));
        linear.step = -1;
        linear.stop = -2;
        QCOMPARE(texts(seriesLine({num(1)}, 9, linear, lists)), (QStringList{"0", "-1", "-2"}));
        SeriesSpec growth;
        growth.type = SeriesSpec::Type::Growth;
        growth.step = 3;
        QCOMPARE(texts(seriesLine({num(1)}, 5, growth, lists)), (QStringList{"3", "9", "27", "81"}));
        growth.stop = 30;
        QCOMPARE(texts(seriesLine({num(1)}, 9, growth, lists)), (QStringList{"3", "9", "27"}));
        growth.step = 0.5;
        growth.stop = 0.2;
        QCOMPARE(texts(seriesLine({num(8)}, 9, growth, lists)), (QStringList{"4", "2", "1", "0.5", "0.25"}));
        // The other cells of the selection are written over: only the first is a start.
        linear.stop.reset();
        linear.step = 10;
        QCOMPARE(texts(seriesLine({num(1), num(5)}, 3, linear, lists)), (QStringList{"11", "21"}));
    }

    void seriesDialogTrendUsesTheStartingValues()
    {
        SeriesSpec trend;
        trend.type = SeriesSpec::Type::Linear;
        trend.trend = true;
        trend.step = 99; // ignored
        QCOMPARE(texts(seriesLine({num(2), num(4)}, 5, trend, lists)), (QStringList{"6", "8", "10"}));
        SeriesSpec growth;
        growth.type = SeriesSpec::Type::Growth;
        growth.trend = true;
        QCOMPARE(texts(seriesLine({num(2), num(6)}, 4, growth, lists)), (QStringList{"18", "54"}));
        // A start that is not a number gives nothing.
        QVERIFY(seriesLine({txt("x")}, 4, trend, lists).isEmpty());
        QVERIFY(seriesLine({num(1)}, 1, trend, lists).isEmpty());
    }

    void seriesDialogDates()
    {
        const QString fmt = QStringLiteral("m/d/yyyy");
        SeriesSpec spec;
        spec.type = SeriesSpec::Type::Date;
        spec.dateUnit = FillKind::Months;
        spec.step = 2;
        QList<Value> out = seriesLine({num(date(2024, 1, 31), fmt)}, 4, spec, lists);
        QCOMPARE(out.size(), 3);
        QCOMPARE(std::get<double>(out.at(0)), date(2024, 3, 31));
        QCOMPARE(std::get<double>(out.at(1)), date(2024, 5, 31));
        QCOMPARE(std::get<double>(out.at(2)), date(2024, 7, 31));
        spec.dateUnit = FillKind::Weekdays;
        spec.step = 1;
        out = seriesLine({num(date(2024, 3, 1), fmt)}, 3, spec, lists);
        QCOMPARE(std::get<double>(out.at(0)), date(2024, 3, 4));
        QCOMPARE(std::get<double>(out.at(1)), date(2024, 3, 5));
        spec.dateUnit = FillKind::Years;
        spec.stop = date(2026, 1, 1);
        out = seriesLine({num(date(2024, 1, 1), fmt)}, 10, spec, lists);
        QCOMPARE(out.size(), 2);
        QCOMPARE(std::get<double>(out.at(1)), date(2026, 1, 1));
        spec.dateUnit = FillKind::Days;
        spec.step = 7;
        spec.stop.reset();
        out = seriesLine({num(date(2024, 1, 1), fmt)}, 3, spec, lists);
        QCOMPARE(std::get<double>(out.at(1)), date(2024, 1, 15));
    }

    void seriesDialogAutoFillContinuesLikeADrag()
    {
        SeriesSpec spec;
        spec.type = SeriesSpec::Type::AutoFill;
        QCOMPARE(texts(seriesLine({txt("Mon")}, 4, spec, lists)), (QStringList{"Tue", "Wed", "Thu"}));
        QCOMPARE(texts(seriesLine({txt("Item 1")}, 3, spec, lists)), (QStringList{"Item 2", "Item 3"}));
        QCOMPARE(texts(seriesLine({num(1), num(2)}, 4, spec, lists)), (QStringList{"2", "3", "4"})); // only the first is the start: +1
    }
};

QTEST_APPLESS_MAIN(FillTest)
#include "tst_calc_fill.moc"
