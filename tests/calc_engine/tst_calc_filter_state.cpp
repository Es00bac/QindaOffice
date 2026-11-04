// SPDX-License-Identifier: GPL-3.0-or-later
// M108 (D-125): AutoFilter state - columns applying left to right and Top 10
// measuring what is left, Reapply and Clear as commands, SUBTOTAL seeing only
// what a filter hid, the rows a file hid, filters through structural edits, a
// table's own filter, the dropdown's lists from the other columns' rows, the
// records count and the legacy checklist.

#include "filter_test_support.h"

using namespace FilterTest;

class CalcFilterStateTest : public QObject {
    Q_OBJECT
private slots:
    void columnsApplyLeftToRightAndTopTenMeasuresWhatIsLeft();
    void reapplyIsExplicit();
    void clearingShowsTheRowsAgain();
    void subtotalExcludesFilteredRowsOnly();
    void reconcileFlagsTheFilesHiddenRows();
    void filtersFollowStructuralEdits();
    void aTablesFilterWorksAndFollowsItsColumns();
    void dropdownListsComeFromTheOtherColumnsRows();
    void recordsCountAndViews();
    void legacyChecklistStillFilters();
};

void CalcFilterStateTest::columnsApplyLeftToRightAndTopTenMeasuresWhatIsLeft()
{
    Fixture f;
    f.set(0, valuesFilter({QStringLiteral("East"), QStringLiteral("West")}, false)); // 10 25 40 25 60 40 (rows 1 2 3 5 8)
    f.set(1, top10Filter(true, false, 2));
    // Of the rows East/West leaves (10 25 40 60 40), the top 2 are 60 and the 40s.
    QCOMPARE(shown(f.book, 1, 8), (QList<qint32>{3, 5, 8}));
    // Both criteria are in force together (AND across columns).
    QVERIFY(f.sheet->autoFilter().columns.contains(0) && f.sheet->autoFilter().columns.contains(1));
}

void CalcFilterStateTest::reapplyIsExplicit()
{
    Fixture f;
    f.set(0, valuesFilter({QStringLiteral("East")}, false));
    QCOMPARE(shown(f.book, 1, 8), (QList<qint32>{1, 3, 8}));
    // Editing a visible row so it no longer matches leaves it where it is …
    put(f.book, 1, 0, QStringLiteral("Mars"));
    QCOMPARE(shown(f.book, 1, 8), (QList<qint32>{1, 3, 8}));
    // … until Reapply.
    applyFilters(f.book, 0, kToday);
    QCOMPARE(shown(f.book, 1, 8), (QList<qint32>{3, 8}));
    // Editing a hidden row to match shows nothing yet either.
    put(f.book, 2, 0, QStringLiteral("East"));
    QCOMPARE(shown(f.book, 1, 8), (QList<qint32>{3, 8}));
    applyFilters(f.book, 0, kToday);
    QCOMPARE(shown(f.book, 1, 8), (QList<qint32>{2, 3, 8}));
}

void CalcFilterStateTest::clearingShowsTheRowsAgain()
{
    Fixture f;
    f.set(0, valuesFilter({QStringLiteral("East")}, false));
    QVERIFY(!f.sheet->filteredOutRows().isEmpty());
    f.clear();
    QVERIFY(f.sheet->filteredOutRows().isEmpty());
    QVERIFY(!f.sheet->isRowHidden(2));
    // A row hidden by hand inside the list is shown by a filter that lets it through.
    f.sheet->setOutline([&] {
        SheetOutline o = f.sheet->outline();
        setLinesHidden(o, OutlineAxis::Rows, 4, 4, true);
        return o;
    }());
    f.set(0, valuesFilter({QStringLiteral("North")}, false));
    QVERIFY(!f.sheet->isRowHidden(4));
    f.clear();
    showFilteredRows(*f.sheet, *filterViewAtHeader(*f.sheet, at(0, 0)));
    QVERIFY(f.sheet->filteredOutRows().isEmpty());
}

void CalcFilterStateTest::subtotalExcludesFilteredRowsOnly()
{
    Fixture f;
    put(f.book, 10, 1, QStringLiteral("=SUBTOTAL(9,B2:B9)"));
    put(f.book, 11, 1, QStringLiteral("=SUBTOTAL(109,B2:B9)"));
    put(f.book, 12, 1, QStringLiteral("=SUM(B2:B9)"));
    QCOMPARE(toNumber(f.book.cellValue(0, 10, 1)).value_or(-1), 295.0);
    f.set(0, valuesFilter({QStringLiteral("East")}, false)); // 10 + 40 + 40
    f.book.recalcAll();
    QCOMPARE(toNumber(f.book.cellValue(0, 10, 1)).value_or(-1), 90.0);
    QCOMPARE(toNumber(f.book.cellValue(0, 12, 1)).value_or(-1), 295.0);
    // A row hidden by hand: SUBTOTAL(9) still counts it, SUBTOTAL(109) does not.
    SheetOutline outline = f.sheet->outline();
    setLinesHidden(outline, OutlineAxis::Rows, 3, 3, true); // the East 40
    f.sheet->setOutline(outline);
    f.book.recalcAll();
    QCOMPARE(toNumber(f.book.cellValue(0, 10, 1)).value_or(-1), 90.0);
    QCOMPARE(toNumber(f.book.cellValue(0, 11, 1)).value_or(-1), 50.0);
}

void CalcFilterStateTest::reconcileFlagsTheFilesHiddenRows()
{
    Fixture f;
    AutoFilter filter = f.sheet->autoFilter();
    filter.columns.insert(0, valuesFilter({QStringLiteral("East")}, false));
    f.sheet->setAutoFilter(filter);
    // A file as Excel writes it: the rows the filter excludes are hidden, nothing says whose.
    SheetOutline outline;
    for (const qint32 row : {2, 4, 5, 6, 7}) {
        outline.setLine(OutlineAxis::Rows, row, LineOutline{0, true, false, false});
    }
    f.sheet->setOutline(outline);
    QVERIFY(f.sheet->filteredOutRows().isEmpty());
    reconcileFilterFlags(f.book, 0, kToday);
    QCOMPARE(f.sheet->filteredOutRows().size(), 5);
    f.clear();
    QVERIFY(!f.sheet->isRowHidden(2)); // clearing the filter shows them
    // A file saved by a program that hid nothing: reconcile filters now.
    filter.columns.insert(0, valuesFilter({QStringLiteral("North")}, false));
    f.sheet->setAutoFilter(filter);
    reconcileFilterFlags(f.book, 0, kToday);
    QCOMPARE(shown(f.book, 1, 8), (QList<qint32>{4}));
}

void CalcFilterStateTest::filtersFollowStructuralEdits()
{
    Fixture f;
    f.set(1, customFilter({FilterCustom::Op::GreaterThan, QStringLiteral("30")})); // Amount
    QCOMPARE(shown(f.book, 1, 8), (QList<qint32>{3, 5, 7, 8}));
    // A column inserted LEFT of the range: the criteria stay with Amount.
    applyStructureEdit(f.book, {StructureOp::InsertColumns, 0, 0, 1});
    QCOMPARE(f.sheet->autoFilter().range.topLeft.col, 1);
    QVERIFY(f.sheet->autoFilter().columns.contains(1));
    QVERIFY(f.sheet->autoFilter().column(2) != nullptr);
    QVERIFY(f.sheet->autoFilter().column(1) == nullptr);
    // A column inserted INSIDE the range: Amount moves right and keeps them.
    applyStructureEdit(f.book, {StructureOp::InsertColumns, 0, 2, 1});
    QVERIFY(f.sheet->autoFilter().column(3) != nullptr);
    QVERIFY(f.sheet->autoFilter().column(2) == nullptr);
    QCOMPARE(f.sheet->autoFilter().range.bottomRight.col, 3);
    // A row inserted inside the filtered body is visible, not filtered away.
    applyStructureEdit(f.book, {StructureOp::InsertRows, 0, 2, 1});
    QVERIFY(!f.sheet->isRowHidden(2));
    QVERIFY(f.sheet->isRowHidden(3)); // the old row 2 (Amount 25) is still filtered, now row 3
    QCOMPARE(f.sheet->autoFilter().range.bottomRight.row, 9);
    // Removing the filtered column drops its criteria.
    applyStructureEdit(f.book, {StructureOp::RemoveColumns, 0, 3, 1});
    QVERIFY(f.sheet->autoFilter().columns.isEmpty());
    QCOMPARE(f.sheet->autoFilter().range.bottomRight.col, 2);
}

void CalcFilterStateTest::aTablesFilterWorksAndFollowsItsColumns()
{
    Workbook book;
    Sheet &sheet = book.addSheet(QStringLiteral("S"));
    put(book, 0, 1, QStringLiteral("Item"));
    put(book, 0, 2, QStringLiteral("Qty"));
    for (int r = 1; r <= 4; ++r) {
        put(book, r, 1, r % 2 ? QStringLiteral("odd") : QStringLiteral("even"));
        put(book, r, 2, QString::number(r * 10));
    }
    TableSpec table;
    table.name = QStringLiteral("Table1");
    table.range = {at(0, 1), at(4, 2)};
    table.columnNames = {QStringLiteral("Item"), QStringLiteral("Qty")};
    table.filter.columns.insert(1, customFilter({FilterCustom::Op::GreaterThanOrEqual, QStringLiteral("30")}));
    sheet.setTables({table});
    const QList<FilterView> views = filterViews(sheet);
    QCOMPARE(views.size(), 1);
    QVERIFY(views.first().table);
    QCOMPARE(applyFilters(book, 0, kToday), 2);
    QCOMPARE(shown(book, 1, 4), (QList<qint32>{3, 4}));
    QVERIFY(filterViewAtHeader(sheet, at(0, 2)).has_value());
    QVERIFY(!filterViewAtHeader(sheet, at(0, 0)).has_value());
    // A column inserted before the table does not move the criteria off Qty.
    applyStructureEdit(book, {StructureOp::InsertColumns, 0, 0, 1});
    QVERIFY(book.sheetAt(0).tables().first().filter.columns.contains(1));
    // A column inserted between Item and Qty shifts Qty's criteria to the right.
    applyStructureEdit(book, {StructureOp::InsertColumns, 0, 3, 1});
    QVERIFY(book.sheetAt(0).tables().first().filter.columns.contains(2));
    QVERIFY(!book.sheetAt(0).tables().first().filter.columns.contains(1));
    // Removing Item leaves Qty first.
    applyStructureEdit(book, {StructureOp::RemoveColumns, 0, 2, 1});
    QVERIFY(book.sheetAt(0).tables().first().filter.columns.contains(1));
    // A table with its buttons off shows no filter.
    TableSpec plain = book.sheetAt(0).tables().first();
    plain.autoFilter = false;
    book.sheetAt(0).setTables({plain});
    QVERIFY(filterViews(book.sheetAt(0)).isEmpty());
}

void CalcFilterStateTest::dropdownListsComeFromTheOtherColumnsRows()
{
    Fixture f;
    // Amount filtered to > 30: Region's dropdown offers the regions of those rows only,
    // but lists them all as items of its own column.
    f.set(1, customFilter({FilterCustom::Op::GreaterThan, QStringLiteral("30")}));
    const FilterView view = *filterViewAtHeader(*f.sheet, at(0, 0));
    const FilterColumnInfo region = filterColumnInfo(f.book, 0, view, 0, kToday);
    QCOMPARE(region.title, QStringLiteral("Region"));
    QStringList texts;
    for (const FilterItem &item : region.items) {
        texts.append(item.text);
    }
    QCOMPARE(texts, (QStringList{QStringLiteral("East"), QStringLiteral("west")}));
    QCOMPARE(region.items.first().count, 2); // East twice (40, 40)
    QCOMPARE(region.blanks, 1);              // the blank Region has 90
    QVERIFY(region.hasText);
    QVERIFY(!region.dateColumn);
    // Amount's own list ignores Amount's criterion.
    const FilterColumnInfo amount = filterColumnInfo(f.book, 0, view, 1, kToday);
    QCOMPARE(amount.items.size(), 6); // 5 10 25 40 60 90
    QCOMPARE(amount.items.first().text, QStringLiteral("5"));
    QVERIFY(amount.hasNumbers);
    QVERIFY(amount.current.isActive());
    // Checked: the items the criteria let through.
    QVERIFY(!amount.items.first().checked); // 5 fails > 30
    QVERIFY(amount.items.last().checked);   // 90 passes
    // Values criterion: the list shows what is checked.
    f.clear();
    f.set(0, valuesFilter({QStringLiteral("East")}, false));
    const FilterColumnInfo again = filterColumnInfo(f.book, 0, *filterViewAtHeader(*f.sheet, at(0, 0)), 0, kToday);
    QCOMPARE(again.items.first().text, QStringLiteral("East"));
    QVERIFY(again.items.first().checked);
    QVERIFY(!again.items.at(1).checked);
    QVERIFY(!again.blankChecked);
    // Colours the visible rows show.
    CellStyle fill;
    fill.bg = StyleColor(Rgb{9, 9, 9});
    f.sheet->setStyleIdAt(at(1, 0), f.book.addStyle(fill));
    const FilterColumnInfo colours = filterColumnInfo(f.book, 0, *filterViewAtHeader(*f.sheet, at(0, 0)), 0, kToday);
    QCOMPARE(colours.fillColors, (QList<Rgb>{Rgb{9, 9, 9}}));
    QVERIFY(colours.noFill);
}

void CalcFilterStateTest::recordsCountAndViews()
{
    Fixture f;
    const FilterView view = *filterViewContaining(*f.sheet, at(3, 0));
    QCOMPARE(filterCount(*f.sheet, view).total, 8);
    QVERIFY(!filterCount(*f.sheet, view).filtering);
    f.set(0, valuesFilter({QStringLiteral("East")}, false));
    const FilterCount count = filterCount(*f.sheet, view);
    QCOMPARE(count.found, 3);
    QCOMPARE(count.total, 8);
    QVERIFY(count.filtering);
    QVERIFY(!filterViewContaining(*f.sheet, at(20, 0)).has_value());
    QCOMPARE(excludedRows(f.book, 0, view, kToday), (QList<qint32>{2, 4, 5, 6, 7}));
    QCOMPARE(excludedRows(f.book, 0, view, kToday, 0), (QList<qint32>{})); // all but column A: no other criteria
}

void CalcFilterStateTest::legacyChecklistStillFilters()
{
    Fixture f;
    AutoFilter filter = f.sheet->autoFilter();
    filter.allowed.insert(1, {QStringLiteral("25"), QStringLiteral("40")});
    f.sheet->setAutoFilter(filter);
    applyFilters(f.book, 0, kToday);
    QCOMPARE(shown(f.book, 1, 8), (QList<qint32>{2, 3, 4, 8}));
    QVERIFY(f.sheet->autoFilter().columnFiltered(1));
}

QTEST_MAIN(CalcFilterStateTest)
#include "tst_calc_filter_state.moc"
