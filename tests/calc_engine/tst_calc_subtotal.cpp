// SPDX-License-Identifier: GPL-3.0-or-later
// M108 (D-125): Data ▸ Subtotal and Group ▸ Auto Outline — the rows Subtotal
// inserts at each change (label, SUBTOTAL formula and function number per
// Excel's table, Grand row, summary above or below), the 1 2 3 outline
// levels, nesting without Replace, Page break between groups, Remove All,
// formulas elsewhere following the inserted rows; and Auto Outline reading
// the formulas that summarise (nested groups, summary above, columns) and
// Clear Outline.

#include "subtotal.h"

#include "sheet.h"
#include "workbook.h"

#include <QtTest>

using namespace QindaOffice::Calc;

namespace {

CellAddr at(qint32 row, qint32 col)
{
    return {row, col};
}

struct Fixture {
    Workbook book;
    Sheet *sheet = nullptr;
    Fixture()
    {
        sheet = &book.addSheet(QStringLiteral("S"));
        const QList<QStringList> rows{
            {QStringLiteral("Region"), QStringLiteral("Product"), QStringLiteral("Sales"), QStringLiteral("Units")},
            {QStringLiteral("East"), QStringLiteral("Apple"), QStringLiteral("10"), QStringLiteral("1")},
            {QStringLiteral("East"), QStringLiteral("Pear"), QStringLiteral("20"), QStringLiteral("2")},
            {QStringLiteral("West"), QStringLiteral("Apple"), QStringLiteral("5"), QStringLiteral("3")},
            {QStringLiteral("West"), QStringLiteral("Plum"), QStringLiteral("15"), QStringLiteral("4")},
            {QStringLiteral("West"), QStringLiteral("Pear"), QStringLiteral("30"), QStringLiteral("5")},
            {QStringLiteral("North"), QStringLiteral("Fig"), QStringLiteral("8"), QStringLiteral("6")},
        };
        for (int r = 0; r < rows.size(); ++r) {
            for (int c = 0; c < rows.at(r).size(); ++c) {
                book.setCellInput(0, at(r, c), rows.at(r).at(c));
            }
        }
    }
    SubtotalRequest request() const
    {
        SubtotalRequest r;
        r.list = {at(0, 0), at(6, 3)};
        r.groupColumn = 0;
        r.columns = {2};
        return r;
    }
    QString text(qint32 row, qint32 col) const { return toText(book.cellValue(0, row, col)); }
    QString formula(qint32 row, qint32 col) const
    {
        const Cell *cell = sheet->cellAt(at(row, col));
        return cell != nullptr ? cell->formula : QString();
    }
    quint8 level(qint32 row) const { return sheet->outline().line(OutlineAxis::Rows, row).level; }
};

} // namespace

class CalcSubtotalTest : public QObject {
    Q_OBJECT
private slots:
    void sumBelowTheGroupsWithAGrandRow();
    void summaryAboveAndEveryFunction();
    void severalColumnsAndTheLabelColumn();
    void replaceNestAndRemoveAll();
    void pageBreaksBetweenGroups();
    void formulasElsewhereFollowTheRows();
    void refusals();
    void autoOutlineReadsTheSummaryFormulas();
    void autoOutlineSummaryAboveAndColumns();
    void autoOutlineNestsAGrandTotalThatAddsSubtotals();
    void clearOutlineShowsWhatGroupsHid();
};

void CalcSubtotalTest::sumBelowTheGroupsWithAGrandRow()
{
    Fixture f;
    const SubtotalResult result = subtotal(f.book, 0, f.request());
    QVERIFY2(result.error.isEmpty(), qPrintable(result.error));
    QCOMPARE(result.groups, 3);
    QCOMPARE(result.list, (CellRange{at(0, 0), at(10, 3)}));
    // East (2 rows) + Total, West (3) + Total, North (1) + Total, Grand Total.
    QCOMPARE(f.text(3, 0), QStringLiteral("East Total"));
    QCOMPARE(f.formula(3, 2), QStringLiteral("SUBTOTAL(9,C2:C3)"));
    QCOMPARE(toNumber(f.book.cellValue(0, 3, 2)).value_or(-1), 30.0);
    QCOMPARE(f.text(7, 0), QStringLiteral("West Total"));
    QCOMPARE(f.formula(7, 2), QStringLiteral("SUBTOTAL(9,C5:C7)"));
    QCOMPARE(toNumber(f.book.cellValue(0, 7, 2)).value_or(-1), 50.0);
    QCOMPARE(f.text(9, 0), QStringLiteral("North Total"));
    QCOMPARE(f.formula(9, 2), QStringLiteral("SUBTOTAL(9,C9:C9)"));
    QCOMPARE(f.text(10, 0), QStringLiteral("Grand Total"));
    QCOMPARE(f.formula(10, 2), QStringLiteral("SUBTOTAL(9,C2:C10)"));
    // The grand total ignores the subtotals inside its range.
    QCOMPARE(toNumber(f.book.cellValue(0, 10, 2)).value_or(-1), 88.0);
    // The data kept their places in order.
    QCOMPARE(f.text(4, 1), QStringLiteral("Apple"));
    QCOMPARE(f.text(6, 1), QStringLiteral("Pear"));
    // 1 2 3: details level 2, group subtotals level 1, the grand row level 0.
    for (const qint32 row : {1, 2, 4, 5, 6, 8}) {
        QCOMPARE(int(f.level(row)), 2);
    }
    for (const qint32 row : {3, 7, 9}) {
        QCOMPARE(int(f.level(row)), 1);
    }
    QCOMPARE(int(f.level(10)), 0);
    QCOMPARE(int(f.level(0)), 0);
    QVERIFY(f.sheet->outline().summaryBelow);
    QCOMPARE(int(f.sheet->outline().maxLevel(OutlineAxis::Rows)), 2);
    // The subtotal rows are bold.
    QVERIFY(f.book.style(f.sheet->styleIdAt(at(3, 0)))->bold);
    QVERIFY(f.book.style(f.sheet->styleIdAt(at(10, 2)))->bold);
    QVERIFY(f.book.style(f.sheet->styleIdAt(at(1, 0))) == nullptr || !f.book.style(f.sheet->styleIdAt(at(1, 0)))->bold);
}

void CalcSubtotalTest::summaryAboveAndEveryFunction()
{
    Fixture f;
    SubtotalRequest request = f.request();
    request.summaryBelow = false;
    request.function = SubtotalFunction::Average;
    QVERIFY(subtotal(f.book, 0, request).error.isEmpty());
    // Grand row first, then each group's subtotal above its rows.
    QCOMPARE(f.text(1, 0), QStringLiteral("Grand Average"));
    QCOMPARE(f.formula(1, 2), QStringLiteral("SUBTOTAL(1,C3:C11)"));
    QCOMPARE(f.text(2, 0), QStringLiteral("East Average"));
    QCOMPARE(f.formula(2, 2), QStringLiteral("SUBTOTAL(1,C4:C5)"));
    QCOMPARE(toNumber(f.book.cellValue(0, 2, 2)).value_or(-1), 15.0);
    QCOMPARE(f.text(3, 1), QStringLiteral("Apple")); // East's first detail row
    QCOMPARE(f.text(5, 0), QStringLiteral("West Average"));
    QVERIFY(!f.sheet->outline().summaryBelow);
    QCOMPARE(int(f.level(1)), 0);
    QCOMPARE(int(f.level(2)), 1);
    QCOMPARE(int(f.level(3)), 2);

    // Excel's function numbers and label words.
    const QList<std::tuple<SubtotalFunction, int, QString>> table{
        {SubtotalFunction::Sum, 9, QStringLiteral("Total")},     {SubtotalFunction::Count, 3, QStringLiteral("Count")},
        {SubtotalFunction::Average, 1, QStringLiteral("Average")}, {SubtotalFunction::Max, 4, QStringLiteral("Max")},
        {SubtotalFunction::Min, 5, QStringLiteral("Min")},       {SubtotalFunction::Product, 6, QStringLiteral("Product")},
        {SubtotalFunction::CountNumbers, 2, QStringLiteral("Count")}, {SubtotalFunction::StdDev, 7, QStringLiteral("StdDev")},
        {SubtotalFunction::StdDevP, 8, QStringLiteral("StdDevp")}, {SubtotalFunction::Var, 10, QStringLiteral("Var")},
        {SubtotalFunction::VarP, 11, QStringLiteral("Varp")}};
    for (const auto &[function, number, word] : table) {
        QCOMPARE(subtotalFunctionNumber(function), number);
        QCOMPARE(subtotalLabelWord(function), word);
    }
    // Max over the groups.
    Fixture g;
    SubtotalRequest maximum = g.request();
    maximum.function = SubtotalFunction::Max;
    QVERIFY(subtotal(g.book, 0, maximum).error.isEmpty());
    QCOMPARE(toNumber(g.book.cellValue(0, 7, 2)).value_or(-1), 30.0); // West's largest
    QCOMPARE(toNumber(g.book.cellValue(0, 10, 2)).value_or(-1), 30.0);
}

void CalcSubtotalTest::severalColumnsAndTheLabelColumn()
{
    Fixture f;
    SubtotalRequest request = f.request();
    request.columns = {2, 3};
    QVERIFY(subtotal(f.book, 0, request).error.isEmpty());
    QCOMPARE(f.formula(3, 2), QStringLiteral("SUBTOTAL(9,C2:C3)"));
    QCOMPARE(f.formula(3, 3), QStringLiteral("SUBTOTAL(9,D2:D3)"));
    QCOMPARE(toNumber(f.book.cellValue(0, 7, 3)).value_or(-1), 12.0); // West units 3+4+5
    // The group column itself being subtotalled puts the label in the first free column.
    Fixture g;
    SubtotalRequest odd = g.request();
    odd.groupColumn = 2;
    odd.columns = {2};
    QVERIFY(subtotal(g.book, 0, odd).error.isEmpty());
    QCOMPARE(g.text(2, 0), QStringLiteral("10 Total")); // Sales 10 starts its own group, labelled in column A
}

void CalcSubtotalTest::replaceNestAndRemoveAll()
{
    Fixture f;
    QVERIFY(subtotal(f.book, 0, f.request()).error.isEmpty());
    // Again with Replace: the same list, not a doubled one.
    SubtotalRequest again = f.request();
    again.list = {at(0, 0), at(10, 3)};
    again.function = SubtotalFunction::Count;
    const SubtotalResult redone = subtotal(f.book, 0, again);
    QVERIFY2(redone.error.isEmpty(), qPrintable(redone.error));
    QCOMPARE(redone.list, (CellRange{at(0, 0), at(10, 3)}));
    QCOMPARE(f.text(3, 0), QStringLiteral("East Count"));
    QCOMPARE(f.formula(3, 2), QStringLiteral("SUBTOTAL(3,C2:C3)"));
    QCOMPARE(int(f.sheet->outline().maxLevel(OutlineAxis::Rows)), 2);

    // Without Replace a second subtotal nests inside the first (by Product here).
    Fixture g;
    QVERIFY(subtotal(g.book, 0, g.request()).error.isEmpty());
    SubtotalRequest nest = g.request();
    nest.list = {at(0, 0), at(10, 3)};
    nest.groupColumn = 1;
    nest.replace = false;
    nest.function = SubtotalFunction::Count;
    const SubtotalResult nested = subtotal(g.book, 0, nest);
    QVERIFY2(nested.error.isEmpty(), qPrintable(nested.error));
    QVERIFY(nested.groups >= 5); // Apple, Pear | Apple, Plum, Pear | Fig
    QCOMPARE(toNumber(g.book.cellValue(0, nested.list.bottomRight.row, 2)).value_or(-1), 6.0); // Grand: 6 values (Count)
    // The first subtotals are still there and still add up their own groups.
    int totals = 0;
    for (qint32 r = 0; r <= nested.list.bottomRight.row; ++r) {
        totals += g.text(r, 0).endsWith(QStringLiteral("East Total")) ? 1 : 0;
    }
    QCOMPARE(totals, 1);

    // Remove All: the original list, no subtotal rows, no groups.
    Fixture h;
    QVERIFY(subtotal(h.book, 0, h.request()).error.isEmpty());
    const SubtotalResult removed = removeSubtotals(h.book, 0, {at(0, 0), at(10, 3)});
    QCOMPARE(removed.list, (CellRange{at(0, 0), at(6, 3)}));
    QCOMPARE(h.text(3, 0), QStringLiteral("West"));
    QCOMPARE(h.text(6, 2), QStringLiteral("8"));
    QCOMPARE(int(h.sheet->outline().maxLevel(OutlineAxis::Rows)), 0);
    for (qint32 r = 0; r <= 10; ++r) {
        QVERIFY(!h.sheet->isRowHidden(r));
    }
    // Hidden detail rows are shown again when the outline goes.
    Fixture k;
    QVERIFY(subtotal(k.book, 0, k.request()).error.isEmpty());
    SheetOutline outline = k.sheet->outline();
    setLinesHidden(outline, OutlineAxis::Rows, 1, 2, true);
    k.sheet->setOutline(outline);
    static_cast<void>(removeSubtotals(k.book, 0, {at(0, 0), at(10, 3)}));
    QVERIFY(!k.sheet->isRowHidden(1));
}

void CalcSubtotalTest::pageBreaksBetweenGroups()
{
    Fixture f;
    SubtotalRequest request = f.request();
    request.pageBreaks = true;
    QVERIFY(subtotal(f.book, 0, request).error.isEmpty());
    // A new page starts after East's and West's subtotal rows (rows 3 and 7).
    QCOMPARE(f.sheet->pageSetup().rowBreaks, (QList<qint32>{4, 8}));
}

void CalcSubtotalTest::formulasElsewhereFollowTheRows()
{
    Fixture f;
    f.book.setCellInput(0, at(0, 5), QStringLiteral("=SUM(C2:C7)"));
    f.book.setCellInput(0, at(1, 5), QStringLiteral("=C7"));
    QVERIFY(subtotal(f.book, 0, f.request()).error.isEmpty());
    // The sum now spans the rows inserted inside it (SUM counts the subtotal cells as well).
    QCOMPARE(f.formula(0, 5), QStringLiteral("SUM(C2:C9)"));
    QCOMPARE(f.formula(1, 5), QStringLiteral("C9")); // the North row moved down by three
    QCOMPARE(toNumber(f.book.cellValue(0, 1, 5)).value_or(-1), 8.0);
}

void CalcSubtotalTest::refusals()
{
    Fixture f;
    SubtotalRequest request = f.request();
    request.columns.clear();
    QVERIFY(!subtotal(f.book, 0, request).error.isEmpty());
    request = f.request();
    request.groupColumn = 9;
    QVERIFY(!subtotal(f.book, 0, request).error.isEmpty());
    request = f.request();
    request.list = {at(0, 0), at(0, 3)};
    QVERIFY(!subtotal(f.book, 0, request).error.isEmpty());
    // A table cannot be subtotalled; neither can merged cells.
    TableSpec table;
    table.name = QStringLiteral("T");
    table.range = {at(0, 0), at(6, 3)};
    table.columnNames = {QStringLiteral("Region"), QStringLiteral("Product"), QStringLiteral("Sales"), QStringLiteral("Units")};
    f.sheet->setTables({table});
    QVERIFY(subtotal(f.book, 0, f.request()).error.contains(QStringLiteral("table")));
    f.sheet->setTables({});
    f.sheet->addMerge({at(1, 0), at(1, 1)});
    QVERIFY(subtotal(f.book, 0, f.request()).error.contains(QStringLiteral("merged")));
    QCOMPARE(f.text(3, 0), QStringLiteral("West")); // nothing was inserted
}

void CalcSubtotalTest::autoOutlineReadsTheSummaryFormulas()
{
    Workbook book;
    Sheet &sheet = book.addSheet(QStringLiteral("S"));
    book.setCellInput(0, at(0, 0), QStringLiteral("Item"));
    // rows 1-3 detail, 4 subtotal, 5-7 detail, 8 subtotal, 9 grand total over 1..8
    for (const int r : {1, 2, 3, 5, 6, 7}) {
        book.setCellInput(0, at(r, 0), QStringLiteral("x"));
        book.setCellInput(0, at(r, 1), QString::number(r));
    }
    book.setCellInput(0, at(4, 1), QStringLiteral("=SUM(B2:B4)"));
    book.setCellInput(0, at(8, 1), QStringLiteral("=SUM(B6:B8)"));
    book.setCellInput(0, at(9, 1), QStringLiteral("=SUM(B2:B9)"));
    QCOMPARE(autoOutline(book, 0), 3);
    for (const int r : {1, 2, 3, 5, 6, 7}) {
        QCOMPARE(int(sheet.outline().line(OutlineAxis::Rows, r).level), 2);
    }
    QCOMPARE(int(sheet.outline().line(OutlineAxis::Rows, 4).level), 1);
    QCOMPARE(int(sheet.outline().line(OutlineAxis::Rows, 8).level), 1);
    QCOMPARE(int(sheet.outline().line(OutlineAxis::Rows, 9).level), 0);
    QCOMPARE(int(sheet.outline().line(OutlineAxis::Rows, 0).level), 0);
    // Doing it again replaces the outline, it does not nest it deeper.
    QCOMPARE(autoOutline(book, 0), 3);
    QCOMPARE(int(sheet.outline().maxLevel(OutlineAxis::Rows)), 2);
}

void CalcSubtotalTest::autoOutlineSummaryAboveAndColumns()
{
    Workbook book;
    Sheet &sheet = book.addSheet(QStringLiteral("S"));
    // Summary row ABOVE its details, and a summary column to the RIGHT of its details.
    SheetOutline outline;
    outline.summaryBelow = false;
    sheet.setOutline(outline);
    book.setCellInput(0, at(0, 1), QStringLiteral("=SUM(B2:B4)"));
    for (int r = 1; r <= 3; ++r) {
        book.setCellInput(0, at(r, 1), QString::number(r));
        book.setCellInput(0, at(r, 2), QString::number(r * 2));
        book.setCellInput(0, at(r, 3), QStringLiteral("=B%1+C%1").arg(r + 1));
    }
    // D2:D4 sum B and C of the same row: a column summary of columns B:C.
    const int made = autoOutline(book, 0);
    QCOMPARE(made, 2);
    for (int r = 1; r <= 3; ++r) {
        QCOMPARE(int(sheet.outline().line(OutlineAxis::Rows, r).level), 1);
    }
    QCOMPARE(int(sheet.outline().line(OutlineAxis::Rows, 0).level), 0);
    QCOMPARE(int(sheet.outline().line(OutlineAxis::Columns, 1).level), 1);
    QCOMPARE(int(sheet.outline().line(OutlineAxis::Columns, 2).level), 1);
    QCOMPARE(int(sheet.outline().line(OutlineAxis::Columns, 3).level), 0);
    QVERIFY(!sheet.outline().summaryBelow);
}

void CalcSubtotalTest::autoOutlineNestsAGrandTotalThatAddsSubtotals()
{
    Workbook book;
    Sheet &sheet = book.addSheet(QStringLiteral("S"));
    // A report whose grand total adds the two subtotal cells, not a range: A4 and A8.
    for (const int r : {0, 1, 2, 4, 5, 6}) {
        book.setCellInput(0, at(r, 0), QString::number(r + 1));
    }
    book.setCellInput(0, at(3, 0), QStringLiteral("=SUM(A1:A3)"));
    book.setCellInput(0, at(7, 0), QStringLiteral("=SUM(A5:A7)"));
    book.setCellInput(0, at(8, 0), QStringLiteral("=A4+A8"));
    QCOMPARE(autoOutline(book, 0), 3);
    // The grand total's group covers the sections' details too, which nest one level deeper.
    for (const int r : {0, 1, 2, 4, 5, 6}) {
        QCOMPARE(int(sheet.outline().line(OutlineAxis::Rows, r).level), 2);
    }
    QCOMPARE(int(sheet.outline().line(OutlineAxis::Rows, 3).level), 1);
    QCOMPARE(int(sheet.outline().line(OutlineAxis::Rows, 7).level), 1);
    QCOMPARE(int(sheet.outline().line(OutlineAxis::Rows, 8).level), 0);
    QCOMPARE(autoOutline(book, 0), 3);
    QCOMPARE(int(sheet.outline().maxLevel(OutlineAxis::Rows)), 2);
}

void CalcSubtotalTest::clearOutlineShowsWhatGroupsHid()
{
    Workbook book;
    Sheet &sheet = book.addSheet(QStringLiteral("S"));
    SheetOutline outline;
    groupLines(outline, OutlineAxis::Rows, 1, 3);
    groupLines(outline, OutlineAxis::Columns, 1, 2);
    setGroupCollapsed(outline, OutlineAxis::Rows, outlineGroups(outline, OutlineAxis::Rows).first(), true);
    LineOutline filtered = outline.line(OutlineAxis::Rows, 7);
    filtered.hidden = true;
    filtered.filtered = true;
    outline.setLine(OutlineAxis::Rows, 7, filtered);
    sheet.setOutline(outline);
    QVERIFY(sheet.isRowHidden(1));
    clearOutline(sheet);
    QVERIFY(sheet.outline().lines(OutlineAxis::Columns).isEmpty());
    QVERIFY(!sheet.isRowHidden(1)); // what the group hid is shown
    QVERIFY(sheet.isRowHidden(7));  // what a filter hid stays hidden
    QCOMPARE(int(sheet.outline().maxLevel(OutlineAxis::Rows)), 0);
}

QTEST_MAIN(CalcSubtotalTest)
#include "tst_calc_subtotal.moc"
