// SPDX-License-Identifier: GPL-3.0-or-later
// M108 (D-125): AutoFilter — every kind of criterion Excel's <filterColumn>
// holds (checked values with blanks and date groups, custom conditions with
// wildcards, Top 10, above / below average, the date periods from a fixed
// "today", colour and icon filters), applying and re-applying as Excel does
// (a filter hides rows when applied; editing leaves them until Reapply),
// SUBTOTAL seeing what a filter hid, the dropdown's lists, the records count,
// and filters through structural edits — for sheets and for tables.
// Part one: the criterion kinds. tst_calc_filter_state.cpp has applying and
// re-applying, clearing, SUBTOTAL, the file's hidden rows, structural edits,
// tables, the dropdown lists and the records count.

#include "filter_test_support.h"

using namespace FilterTest;

class CalcFilterTest : public QObject {
    Q_OBJECT
private slots:
    void valuesHideAndShowRowsAndNeverTheHeader();
    void blanksAndCaseOfCheckedValues();
    void dateItemsGroupByYearMonthDay();
    void customFiltersAndWildcards();
    void customChoicesMapToExcelsConditions();
    void top10TiesPercentAndBottom();
    void averageAndDatePeriodsFromAFixedToday();
    void colourAndIconFilters();
    void wildcardsAndDatePeriodsDirectly();
};

void CalcFilterTest::valuesHideAndShowRowsAndNeverTheHeader()
{
    Fixture f;
    f.set(0, valuesFilter({QStringLiteral("East")}, false));
    QCOMPARE(shown(f.book, 0, 8), (QList<qint32>{0, 1, 3, 8}));
    // Hidden by the filter, and marked as the filter's.
    QVERIFY(f.sheet->isRowHidden(2));
    QVERIFY(f.sheet->outline().line(OutlineAxis::Rows, 2).filtered);
    QVERIFY(!f.sheet->isRowHidden(0));
    // The check is not case sensitive: West matches the "west" row too.
    f.set(0, valuesFilter({QStringLiteral("West")}, false));
    QCOMPARE(shown(f.book, 0, 8), (QList<qint32>{0, 2, 5}));
}

void CalcFilterTest::blanksAndCaseOfCheckedValues()
{
    Fixture f;
    f.set(0, valuesFilter({QStringLiteral("North")}, true)); // North and (Blanks)
    QCOMPARE(shown(f.book, 0, 8), (QList<qint32>{0, 4, 7}));
    f.set(0, valuesFilter({}, true));
    QCOMPARE(shown(f.book, 0, 8), (QList<qint32>{0, 7}));
}

void CalcFilterTest::dateItemsGroupByYearMonthDay()
{
    Workbook book;
    Sheet &sheet = book.addSheet(QStringLiteral("S"));
    CellStyle style;
    style.numberFormat = QStringLiteral("yyyy-mm-dd");
    const qint32 dateStyle = book.addStyle(style);
    put(book, 0, 0, QStringLiteral("When"));
    const QList<QDate> days{QDate(2025, 3, 15), QDate(2026, 3, 1), QDate(2026, 3, 15), QDate(2026, 4, 2), QDate(2026, 3, 15)};
    for (int i = 0; i < days.size(); ++i) {
        book.setCellValue(0, at(i + 1, 0), Value(serialFromDate(days.at(i))));
        sheet.setStyleIdAt(at(i + 1, 0), dateStyle);
    }
    AutoFilter filter;
    filter.range = {at(0, 0), at(5, 0)};
    filter.active = true;
    sheet.setAutoFilter(filter);
    const auto apply = [&](const QList<FilterDateItem> &items) {
        filter.columns.insert(0, valuesFilter({}, false, items));
        sheet.setAutoFilter(filter);
        applyFilters(book, 0, kToday);
        return shown(book, 1, 5);
    };
    QCOMPARE(apply({dateItemOf(serial(2026, 1, 1), FilterDateItem::Grouping::Year)}), (QList<qint32>{2, 3, 4, 5}));
    QCOMPARE(apply({dateItemOf(serial(2026, 3, 1), FilterDateItem::Grouping::Month)}), (QList<qint32>{2, 3, 5}));
    QCOMPARE(apply({dateItemOf(serial(2026, 3, 15), FilterDateItem::Grouping::Day), dateItemOf(serial(2026, 4, 9), FilterDateItem::Grouping::Month)}),
             (QList<qint32>{3, 4, 5}));
    // The grouping fields: a Day item is year + month + day.
    const FilterDateItem day = dateItemOf(serial(2026, 3, 15), FilterDateItem::Grouping::Day);
    QCOMPARE(day.year, 2026);
    QCOMPARE(day.month, 3);
    QCOMPARE(day.day, 15);
    QVERIFY(dateItemMatches(day, serial(2026, 3, 15) + 0.75)); // a time of day does not matter
    QVERIFY(!dateItemMatches(day, serial(2025, 3, 15)));
    // The dropdown of a column of dates is a date tree.
    const FilterColumnInfo info = filterColumnInfo(book, 0, *filterViewAtHeader(sheet, at(0, 0)), 0, kToday);
    QVERIFY(info.dateColumn);
    QCOMPARE(info.items.size(), 4);
    QCOMPARE(info.items.first().text, QStringLiteral("2025-03-15"));
    QCOMPARE(info.items.at(2).count, 2); // 2026-03-15 twice
}

void CalcFilterTest::customFiltersAndWildcards()
{
    Fixture f;
    // Between: >= 25 and <= 40
    f.set(1, betweenFilter(QStringLiteral("25"), QStringLiteral("40")));
    QCOMPARE(shown(f.book, 1, 8), (QList<qint32>{2, 3, 4, 8}));
    // Or: below 10 or above 80
    f.set(1, customFilter({FilterCustom::Op::LessThan, QStringLiteral("10")}, FilterCustom{FilterCustom::Op::GreaterThan, QStringLiteral("80")}, false));
    QCOMPARE(shown(f.book, 1, 8), (QList<qint32>{6, 7}));
    // Does not equal: text cells and blanks pass a numeric NotEqual too
    f.clear();
    f.set(0, customFilter({FilterCustom::Op::NotEqual, QStringLiteral("east")}));
    QCOMPARE(shown(f.book, 1, 8), (QList<qint32>{2, 4, 5, 6, 7}));
    // Wildcards: ? one character, * a run, ~ escapes.
    f.set(0, customFilter({FilterCustom::Op::Equal, QStringLiteral("?est")}));
    QCOMPARE(shown(f.book, 1, 8), (QList<qint32>{2, 5}));
    f.set(0, customFilter({FilterCustom::Op::Equal, QStringLiteral("*th")}));
    QCOMPARE(shown(f.book, 1, 8), (QList<qint32>{4, 6}));
    f.set(0, customFilter({FilterCustom::Op::Equal, QStringLiteral("*s*")}));
    QCOMPARE(shown(f.book, 1, 8), (QList<qint32>{1, 2, 3, 5, 6, 8})); // East/West/South contain an s
    put(f.book, 3, 0, QStringLiteral("a*b"));
    f.set(0, customFilter({FilterCustom::Op::Equal, QStringLiteral("a~*b")}));
    QCOMPARE(shown(f.book, 1, 8), (QList<qint32>{3}));
    // Text compares as text, without regard to case.
    f.set(0, customFilter({FilterCustom::Op::GreaterThan, QStringLiteral("s")}));
    QCOMPARE(shown(f.book, 1, 8), (QList<qint32>{2, 5, 6})); // West, west, South
    // A number criterion on a wildcard-free text criterion of digits.
    f.clear();
    f.set(1, customFilter({FilterCustom::Op::Equal, QStringLiteral("4*")}));
    QCOMPARE(shown(f.book, 1, 8), (QList<qint32>{3, 8})); // 40, 40 by their display text
}

void CalcFilterTest::customChoicesMapToExcelsConditions()
{
    const FilterCustom begins = customFromChoice(CustomChoice::BeginsWith, QStringLiteral("ab"));
    QCOMPARE(begins.op, FilterCustom::Op::Equal);
    QCOMPARE(begins.value, QStringLiteral("ab*"));
    QCOMPARE(customFromChoice(CustomChoice::DoesNotEndWith, QStringLiteral("z")).value, QStringLiteral("*z"));
    QCOMPARE(customFromChoice(CustomChoice::DoesNotEndWith, QStringLiteral("z")).op, FilterCustom::Op::NotEqual);
    QCOMPARE(customFromChoice(CustomChoice::Contains, QStringLiteral("m")).value, QStringLiteral("*m*"));
    QCOMPARE(customFromChoice(CustomChoice::GreaterThanOrEqual, QStringLiteral("5.50")).value, QStringLiteral("5.5"));
    // And back, for the Custom AutoFilter dialog.
    for (int i = 0; i < kCustomChoiceCount; ++i) {
        const CustomChoice choice = CustomChoice(i);
        const CustomRow row = customRowOf(customFromChoice(choice, QStringLiteral("abc")));
        QCOMPARE(int(row.choice), i);
        QCOMPARE(row.operand, QStringLiteral("abc"));
    }
    // A pattern with a wildcard inside stays a plain equals.
    QCOMPARE(int(customRowOf({FilterCustom::Op::Equal, QStringLiteral("a*b")}).choice), int(CustomChoice::Equals));
    QCOMPARE(customChoiceText(CustomChoice::DoesNotBeginWith), QStringLiteral("does not begin with"));
}

void CalcFilterTest::top10TiesPercentAndBottom()
{
    Fixture f;
    // Amounts 10 25 40 25 60 5 90 40: the top 3 are 90, 60 and the 40s (ties come along).
    f.set(1, top10Filter(true, false, 3));
    QCOMPARE(shown(f.book, 1, 8), (QList<qint32>{3, 5, 7, 8}));
    f.set(1, top10Filter(false, false, 2)); // bottom 2: 5 and 10
    QCOMPARE(shown(f.book, 1, 8), (QList<qint32>{1, 6}));
    f.set(1, top10Filter(true, true, 25)); // top 25 % of 8 values: 2 items
    QCOMPARE(shown(f.book, 1, 8), (QList<qint32>{5, 7}));
    f.set(1, top10Filter(true, true, 1)); // never fewer than one
    QCOMPARE(shown(f.book, 1, 8), (QList<qint32>{7}));
    f.set(1, top10Filter(true, false, 500)); // more than there are
    QCOMPARE(shown(f.book, 1, 8).size(), 8);
}

void CalcFilterTest::averageAndDatePeriodsFromAFixedToday()
{
    Fixture f;
    // Mean of 10 25 40 25 60 5 90 40 = 36.875
    f.set(1, dynamicFilter(QStringLiteral("aboveAverage")));
    QCOMPARE(shown(f.book, 1, 8), (QList<qint32>{3, 5, 7, 8}));
    f.set(1, dynamicFilter(QStringLiteral("belowAverage")));
    QCOMPARE(shown(f.book, 1, 8), (QList<qint32>{1, 2, 4, 6}));

    Workbook book;
    Sheet &sheet = book.addSheet(QStringLiteral("S"));
    put(book, 0, 0, QStringLiteral("When"));
    const QList<QDate> days{QDate(2026, 11, 3), QDate(2026, 11, 2), QDate(2026, 11, 4), QDate(2026, 10, 31), QDate(2026, 11, 9),
                            QDate(2026, 8, 15), QDate(2027, 2, 1), QDate(2025, 12, 25), QDate(2026, 12, 25), QDate(2026, 11, 7),
                            QDate(2026, 1, 1)};
    for (int i = 0; i < days.size(); ++i) {
        book.setCellValue(0, at(i + 1, 0), Value(serialFromDate(days.at(i))));
    }
    AutoFilter filter;
    filter.range = {at(0, 0), at(days.size(), 0)};
    filter.active = true;
    sheet.setAutoFilter(filter);
    const auto period = [&](const char *type) {
        filter.columns.insert(0, dynamicFilter(QString::fromLatin1(type)));
        sheet.setAutoFilter(filter);
        applyFilters(book, 0, kToday);
        return shown(book, 1, qint32(days.size()));
    };
    QCOMPARE(period("today"), (QList<qint32>{1}));
    QCOMPARE(period("yesterday"), (QList<qint32>{2}));
    QCOMPARE(period("tomorrow"), (QList<qint32>{3}));
    QCOMPARE(period("thisWeek"), (QList<qint32>{1, 2, 3, 10})); // Sunday 11-01 to Saturday 11-07
    QCOMPARE(period("lastWeek"), (QList<qint32>{4}));
    QCOMPARE(period("nextWeek"), (QList<qint32>{5}));
    QCOMPARE(period("thisMonth"), (QList<qint32>{1, 2, 3, 5, 10}));
    QCOMPARE(period("lastMonth"), (QList<qint32>{4}));
    QCOMPARE(period("nextMonth"), (QList<qint32>{9}));
    QCOMPARE(period("thisQuarter"), (QList<qint32>{1, 2, 3, 4, 5, 9, 10}));
    QCOMPARE(period("lastQuarter"), (QList<qint32>{6}));
    QCOMPARE(period("nextQuarter"), (QList<qint32>{7}));
    QCOMPARE(period("thisYear"), (QList<qint32>{1, 2, 3, 4, 5, 6, 9, 10, 11}));
    QCOMPARE(period("lastYear"), (QList<qint32>{8}));
    QCOMPARE(period("nextYear"), (QList<qint32>{7}));
    QCOMPARE(period("yearToDate"), (QList<qint32>{1, 2, 4, 6, 11}));
    // All Dates in the Period: any year.
    QCOMPARE(period("Q1"), (QList<qint32>{7, 11}));
    QCOMPARE(period("Q4"), (QList<qint32>{1, 2, 3, 4, 5, 8, 9, 10}));
    QCOMPARE(period("M12"), (QList<qint32>{8, 9}));
    QCOMPARE(period("M2"), (QList<qint32>{7}));
    // A different "today" is a different week.
    filter.columns.insert(0, dynamicFilter(QStringLiteral("thisWeek")));
    sheet.setAutoFilter(filter);
    applyFilters(book, 0, QDate(2026, 11, 9));
    QCOMPARE(shown(book, 1, qint32(days.size())), (QList<qint32>{5}));
    QVERIFY(isDatePeriodType(QStringLiteral("lastQuarter")));
    QVERIFY(!isDatePeriodType(QStringLiteral("aboveAverage")));
}

void CalcFilterTest::colourAndIconFilters()
{
    Fixture f;
    const Rgb yellow{255, 255, 0};
    const Rgb blue{0, 0, 255};
    CellStyle fill;
    fill.bg = StyleColor(yellow);
    const qint32 fillStyle = f.book.addStyle(fill);
    CellStyle ink;
    ink.fg = StyleColor(blue);
    const qint32 inkStyle = f.book.addStyle(ink);
    f.sheet->setStyleIdAt(at(2, 1), fillStyle);
    f.sheet->setStyleIdAt(at(5, 1), fillStyle);
    f.sheet->setStyleIdAt(at(3, 1), inkStyle);
    f.set(1, colorFilter(true, yellow));
    QCOMPARE(shown(f.book, 1, 8), (QList<qint32>{2, 5}));
    f.set(1, colorFilter(true, std::nullopt)); // No Fill
    QCOMPARE(shown(f.book, 1, 8), (QList<qint32>{1, 3, 4, 6, 7, 8}));
    f.set(1, colorFilter(false, blue));
    QCOMPARE(shown(f.book, 1, 8), (QList<qint32>{3}));
    // A conditional format's colour counts, as on screen.
    CondFormatRule rule;
    rule.range = {at(1, 1), at(8, 1)};
    rule.op = CondFormatRule::Op::GreaterThan;
    rule.first = 80;
    rule.format.background = Rgb{255, 0, 0};
    f.sheet->setCondFormats({rule});
    f.set(1, colorFilter(true, Rgb{255, 0, 0}));
    QCOMPARE(shown(f.book, 1, 8), (QList<qint32>{7}));
    // Icons.
    CondFormatRule icons;
    icons.range = {at(1, 1), at(8, 1)};
    icons.op = CondFormatRule::Op::IconSet;
    icons.iconSet = QStringLiteral("3Arrows");
    icons.thresholds = {{CfThreshold::Type::Min, {}, true}, {CfThreshold::Type::Percent, QStringLiteral("33"), true},
                        {CfThreshold::Type::Percent, QStringLiteral("67"), true}};
    f.sheet->setCondFormats({icons});
    f.book.recalcAll();
    f.set(1, iconFilter(QStringLiteral("3Arrows"), 2));
    QCOMPARE(shown(f.book, 1, 8), (QList<qint32>{7})); // only 90 reaches 67 % of the way from 5 to 90
    f.set(1, iconFilter(QStringLiteral("3Arrows"), 1));
    QCOMPARE(shown(f.book, 1, 8), (QList<qint32>{3, 5, 8})); // 40, 60, 40
    f.set(1, iconFilter(QStringLiteral("3Arrows"), 3)); // legacy No Cell Icon sentinel
    QCOMPARE(shown(f.book, 1, 8), (QList<qint32>{}));
    f.set(1, iconFilter(QStringLiteral("3Arrows"), -1)); // CT_IconFilter without iconId
    QCOMPARE(shown(f.book, 1, 8), (QList<qint32>{}));
}

void CalcFilterTest::wildcardsAndDatePeriodsDirectly()
{
    QVERIFY(wildcardMatch(QStringLiteral("a?c*"), QStringLiteral("ABCDEF")));
    QVERIFY(!wildcardMatch(QStringLiteral("a?c"), QStringLiteral("abcd")));
    QVERIFY(wildcardMatch(QStringLiteral("*"), QString()));
    QVERIFY(wildcardMatch(QStringLiteral("~?"), QStringLiteral("?")));
    QVERIFY(!wildcardMatch(QStringLiteral("~?"), QStringLiteral("x")));
    QVERIFY(wildcardMatch(QStringLiteral("a~~b"), QStringLiteral("a~b")));
    QVERIFY(wildcardMatch(QStringLiteral("*b*b*"), QStringLiteral("abxbz")));
    QVERIFY(hasWildcards(QStringLiteral("x*")));
    QVERIFY(!hasWildcards(QStringLiteral("x~*")));
    QCOMPARE(escapeWildcards(QStringLiteral("a*b?~")), QStringLiteral("a~*b~?~~"));
    QVERIFY(isDateFormatCode(QStringLiteral("yyyy-mm-dd")));
    QVERIFY(isDateFormatCode(QStringLiteral("h:mm AM/PM")));
    QVERIFY(isDateFormatCode(QStringLiteral("[h]:mm")));
    QVERIFY(!isDateFormatCode(QStringLiteral("General")));
    QVERIFY(!isDateFormatCode(QStringLiteral("0.00E+00")));
    QVERIFY(!isDateFormatCode(QStringLiteral("#,##0 \"days\"")));
    QVERIFY(!isDateFormatCode(QStringLiteral("[Red]0.0")));
    const auto days = datePeriodDays(QStringLiteral("thisWeek"), kToday);
    QVERIFY(days.has_value());
    QCOMPARE(days->first, QDate(2026, 11, 1));
    QCOMPARE(days->second, QDate(2026, 11, 7));
    QVERIFY(!datePeriodDays(QStringLiteral("Q3"), kToday).has_value());
    QCOMPARE(datePeriodDays(QStringLiteral("yearToDate"), kToday)->second, kToday);
}

QTEST_MAIN(CalcFilterTest)
#include "tst_calc_filter.moc"
