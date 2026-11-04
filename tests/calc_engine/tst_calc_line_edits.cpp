// SPDX-License-Identifier: GPL-3.0-or-later
#include "line_edits.h"
#include "style_edit.h"
#include "workbook.h"
#include <QtTest>
using namespace QindaOffice::Calc;
class Probe final : public UserFunctionProvider
{
  public:
    int calls = 0;
    bool hasFunction(const QString &name) const override { return name == QLatin1String("PROBE"); }
    bool isVolatile(const QString &) const override { return false; }
    Arg call(const QString &, const QVector<Arg> &, const EvalContext &) override
    {
        ++calls;
        return Value(42.0);
    }
};
class CalcLineEditsTest : public QObject
{
    Q_OBJECT
  private slots:
    void nonadjacentInsertTracksReferencesFormatsAndRecalculatesOnce()
    {
        Workbook book;
        auto &sheet = book.addSheet(QStringLiteral("Sheet1"));
        CellStyle bold;
        bold.bold = true;
        CellStyle italic;
        italic.italic = true;
        const auto b = book.addStyle(bold), i = book.addStyle(italic);
        sheet.setRowStyleId(0, b);
        sheet.setRowStyleId(3, i);
        sheet.setStyleIdAt({3, 2}, b);
        for (int r = 0; r < 6; ++r)
            book.setCellValue(0, {r, 0}, Value(double(r + 1)));
        book.setCellInput(0, {8, 1}, QStringLiteral("=A2+A5"));
        auto probe = std::make_shared<Probe>();
        book.setUserFunctions(probe);
        book.setCellInput(0, {8, 2}, QStringLiteral("=PROBE()"));
        probe->calls = 0;
        const auto revision = book.rangeRevision();
        QString error;
        // Duplicate row 2 must be inserted once; descending original coordinates.
        const auto plan =
            planLineEdits(book, 0, {{{4, 2}, {4, 2}}, {{1, 0}, {1, 3}}, {{1, 5}, {1, 7}}}, true, true, false, &error);
        QVERIFY2(plan.has_value(), qPrintable(error));
        QCOMPARE(plan->edits.size(), 2);
        QCOMPARE(probe->calls, 0);
        book.beginBulkLoad();
        applyLineEdits(book, *plan);
        QVERIFY(book.isBulkLoading());
        QCOMPARE(probe->calls, 0);
        book.endBulkLoad();
        QVERIFY(!book.isBulkLoading());
        QCOMPARE(probe->calls, 1);
        QCOMPARE(book.cellValue(0, 2, 0), Value(2.0));
        QCOMPARE(book.cellValue(0, 6, 0), Value(5.0));
        QCOMPARE(book.cellValue(0, 10, 1), Value(7.0));
        QCOMPARE(sheet.cellAt({10, 1})->formula, QStringLiteral("A3+A7"));
        QCOMPARE(sheet.rowStyleId(1), b);
        QCOMPARE(sheet.rowStyleId(5), i);
        QCOMPARE(sheet.styleIdAt({5, 2}), b);
        QCOMPARE(plan->selectionAfter,
                 (QList<CellRange>{{{5, 2}, {5, 2}}, {{1, 0}, {1, 3}}, {{1, 5}, {1, 7}}}));
        QVERIFY(revision != book.rangeRevision());
    }
    void adjacentAndOverlappingColumnsDeleteOnce()
    {
        Workbook book;
        book.addSheet(QStringLiteral("Sheet1"));
        for (int c = 0; c < 8; ++c)
            book.setCellValue(0, {0, c}, Value(double(c)));
        const auto plan = planLineEdits(book, 0, {{{0, 1}, {3, 2}}, {{7, 2}, {9, 3}}, {{0, 6}, {0, 6}}}, false, false);
        QVERIFY(plan);
        QCOMPARE(plan->edits.size(), 2);
        applyLineEdits(book, *plan);
        QCOMPARE(book.cellValue(0, 0, 1), Value(4.0));
        QCOMPARE(book.cellValue(0, 0, 2), Value(5.0));
        QCOMPARE(book.cellValue(0, 0, 3), Value(7.0));
    }
    void cumulativeOverflowAndLaterArrayRefuseWithoutMutation()
    {
        Workbook book;
        auto &s = book.addSheet(QStringLiteral("Sheet1"));
        book.setCellValue(0, {Sheet::kMaxRows - 2, 0}, Value(9.0));
        QString error;
        const auto revision = book.rangeRevision();
        QVERIFY(!planLineEdits(book, 0, {{{0, 0}, {0, 0}}, {{8, 0}, {8, 0}}}, true, true, false, &error));
        QVERIFY(error.contains(QLatin1String("nonblank")));
        QCOMPARE(book.rangeRevision(), revision);
        book.setCellInput(0, {Sheet::kMaxRows - 2, 0}, QString());
        book.setCellInput(0, {8, 0}, QStringLiteral("=1"));
        auto cells = s.cells();
        cells[CellAddr{8, 0}.key()].arrayRange = {{8, 0}, {9, 0}};
        s.replaceContents(cells, s.styleIds(), s.columnWidths(), s.rowHeights(), s.merges());
        QVERIFY(!planLineEdits(book, 0, {{{0, 0}, {0, 0}}, {{9, 0}, {9, 0}}}, true, false, false, &error));
        QVERIFY(error.contains(QLatin1String("array")));
        QCOMPARE(book.cellValue(0, 8, 0), Value(1.0));
    }
    void fixedGridDropsOnlyTrailingBlanksAndInvalidatesReferences()
    {
        Workbook book;
        auto &s = book.addSheet(QStringLiteral("Sheet1"));
        book.addSheet(QStringLiteral("Other"));
        CellStyle bold;
        bold.bold = true;
        s.setStyleIdAt({Sheet::kMaxRows - 1, 2}, book.addStyle(bold));
        QVERIFY(!planLineEdits(book, 0, {{{0, 0}, {0, 0}}}, true, true));
        s.replaceContents(s.cells(), {}, s.columnWidths(), s.rowHeights(), s.merges());
        book.setCellInput(1, {0, 0}, QStringLiteral("=Sheet1!A1048576"));
        book.setCellInput(1, {1, 0}, QStringLiteral("=SUM(Sheet1!A1048575:A1048576)"));
        const auto plan = planLineEdits(book, 0, {{{0, 0}, {0, 0}}}, true, true);
        QVERIFY(plan);
        applyLineEdits(book, *plan);
        QVERIFY(s.styleIds().isEmpty());
        QCOMPARE(book.sheetAt(1).cellAt({0, 0})->formula, QStringLiteral("#REF!"));
        QCOMPARE(book.sheetAt(1).cellAt({1, 0})->formula, QStringLiteral("SUM(Sheet1!A1048576)"));
    }
    void uniformFormatsPreserveOverridesAndFutureBlankCells()
    {
        Workbook book;
        auto &s = book.addSheet(QStringLiteral("Sheet1"));
        CellStyle bold;
        bold.bold = true;
        s.setColumnStyleId(2, book.addStyle(bold));
        editStyles(book, 0, {{5, 0}, {5, Sheet::kMaxCols - 1}}, LineKind::Rows,
                   [](CellStyle *style, qint32 row, qint32 col)
                   {
                       QCOMPARE(row, 5);
                       QVERIFY(col == -1 || col == 2);
                       style->bold = false;
                   });
        QCOMPARE(s.rowStyleId(5), 0);
        QVERIFY(!book.style(s.styleIdAt({5, 2}))->bold);
        editUniformStyles(book, 0, {{0, 0}, {Sheet::kMaxRows - 1, Sheet::kMaxCols - 1}},
                          [](CellStyle &style) { style.locked = false; });
        QVERIFY(!book.style(s.styleIdAt({Sheet::kMaxRows - 1, Sheet::kMaxCols - 1}))->locked);
        QVERIFY(book.style(s.styleIdAt({8, 2}))->bold);
        QVERIFY(!book.style(s.styleIdAt({5, 2}))->bold);
        QCOMPARE(s.rowStyleIds().size(), 1);
        QCOMPARE(s.columnStyleIds().size(), Sheet::kMaxCols);
        QCOMPARE(s.styleIds().size(), 1);
    }
};
QTEST_GUILESS_MAIN(CalcLineEditsTest)
#include "tst_calc_line_edits.moc"
