// SPDX-License-Identifier: GPL-3.0-or-later
// M106 (D-123): Insert and Delete Cells with shifting, and moving a block of
// cells (calc_engine/structure_cells.h). The point is Excel's reference rule —
// a reference to a cell that moved follows it, a range follows only when the
// shift reaches the whole of its rows (columns), a range only partly inside the
// shifted stripe stays — and that every container of addresses follows with it:
// names, conditional formats and validations (cut into the pieces that moved),
// merges, tables, charts, notes, links, formats; and that what cannot follow
// is refused, in Excel's words, with nothing changed.

#include "chart_spec.h"
#include "chart_data.h"
#include "sheet.h"
#include "structure_cells.h"
#include "workbook.h"

#include <QtTest>

using namespace QindaOffice::Calc;

namespace {

QString formulaOf(Workbook &book, qint32 row, qint32 col)
{
    const Cell *cell = book.sheetAt(0).cellAt({row, col});
    return cell != nullptr ? cell->formula : QString();
}

QString textOf(Workbook &book, qint32 row, qint32 col)
{
    return toText(book.cellValue(0, row, col));
}

bool blankAt(Workbook &book, qint32 row, qint32 col)
{
    return isBlank(book.cellValue(0, row, col));
}

CellShiftEdit shift(CellShiftKind kind, qint32 row0, qint32 col0, qint32 row1, qint32 col1)
{
    return {0, {{row0, col0}, {row1, col1}}, kind};
}

} // namespace

class CalcCellsTest final : public QObject {
    Q_OBJECT
    Workbook book;

private slots:
    void init()
    {
        book = Workbook();
        book.addSheet(QStringLiteral("Sheet1"));
    }

    void insertRightMovesTheRowAndItsReferences()
    {
        for (int c = 0; c < 4; ++c) {
            book.setCellInput(0, {0, c}, QString::number(c + 1)); // A1:D1 = 1 2 3 4
        }
        book.setCellInput(0, {1, 0}, QStringLiteral("below"));
        book.setCellInput(0, {0, 5}, QStringLiteral("=SUM(B1:C1)")); // F1: inside the stripe
        book.setCellInput(0, {2, 5}, QStringLiteral("=B1"));          // a single cell that moves
        book.setCellInput(0, {3, 5}, QStringLiteral("=B2"));          // a cell that does not
        book.setCellInput(0, {4, 5}, QStringLiteral("=SUM(A1:C1)")); // spans the insertion point: grows
        book.setCellInput(0, {5, 5}, QStringLiteral("=SUM(A1:C3)")); // only partly inside the stripe: stays
        QVERIFY(cellShiftRefusal(book, shift(CellShiftKind::InsertRight, 0, 1, 0, 1)).isEmpty());
        applyCellShift(book, shift(CellShiftKind::InsertRight, 0, 1, 0, 1)); // B1, shift right
        QCOMPARE(textOf(book, 0, 0), QStringLiteral("1"));
        QVERIFY(blankAt(book, 0, 1));
        QCOMPARE(textOf(book, 0, 2), QStringLiteral("2"));
        QCOMPARE(textOf(book, 0, 4), QStringLiteral("4"));
        QCOMPARE(textOf(book, 1, 0), QStringLiteral("below")); // the other rows stay
        QCOMPARE(formulaOf(book, 0, 6), QStringLiteral("SUM(C1:D1)")); // F1 moved to G1, its range followed
        QCOMPARE(textOf(book, 0, 6), QStringLiteral("5")); // 2 + 3
        QCOMPARE(formulaOf(book, 2, 5), QStringLiteral("C1"));
        QCOMPARE(formulaOf(book, 3, 5), QStringLiteral("B2"));
        QCOMPARE(formulaOf(book, 4, 5), QStringLiteral("SUM(A1:D1)"));
        QCOMPARE(formulaOf(book, 5, 5), QStringLiteral("SUM(A1:C3)"));
    }

    void deleteLeftClosesTheGapAndKillsReferencesIntoIt()
    {
        for (int c = 0; c < 5; ++c) {
            book.setCellInput(0, {0, c}, QString::number(c + 1)); // A1:E1 = 1..5
        }
        book.setCellInput(0, {2, 0}, QStringLiteral("=C1"));
        book.setCellInput(0, {3, 0}, QStringLiteral("=B1"));
        book.setCellInput(0, {4, 0}, QStringLiteral("=SUM(A1:C1)"));
        book.setCellInput(0, {5, 0}, QStringLiteral("=SUM(B1:D1)"));
        book.setCellInput(0, {6, 0}, QStringLiteral("=SUM(B1:B1)"));
        applyCellShift(book, shift(CellShiftKind::DeleteLeft, 0, 1, 0, 1)); // delete B1, shift left
        QCOMPARE(textOf(book, 0, 1), QStringLiteral("3"));
        QCOMPARE(textOf(book, 0, 3), QStringLiteral("5"));
        QVERIFY(blankAt(book, 0, 4));
        QCOMPARE(formulaOf(book, 2, 0), QStringLiteral("B1"));
        QCOMPARE(formulaOf(book, 3, 0), QStringLiteral("#REF!"));
        QCOMPARE(formulaOf(book, 4, 0), QStringLiteral("SUM(A1:B1)"));  // shrinks
        QCOMPARE(formulaOf(book, 5, 0), QStringLiteral("SUM(B1:C1)"));  // B1:D1 loses its first column
        QCOMPARE(formulaOf(book, 6, 0), QStringLiteral("SUM(#REF!)"));
    }

    void insertDownAndDeleteUpUseTheColumnStripe()
    {
        for (int r = 0; r < 4; ++r) {
            book.setCellInput(0, {r, 0}, QString::number((r + 1) * 10)); // A1:A4 = 10 20 30 40
        }
        book.setCellInput(0, {0, 1}, QStringLiteral("x")); // B1 is outside the stripe
        book.setCellInput(0, {0, 3}, QStringLiteral("=SUM(A2:A4)"));
        book.setCellInput(0, {1, 3}, QStringLiteral("=SUM(A1:B4)")); // two columns wide: partly outside
        applyCellShift(book, shift(CellShiftKind::InsertDown, 1, 0, 2, 0)); // A2:A3, shift down by two
        QCOMPARE(textOf(book, 0, 0), QStringLiteral("10"));
        QVERIFY(blankAt(book, 1, 0) && blankAt(book, 2, 0));
        QCOMPARE(textOf(book, 3, 0), QStringLiteral("20"));
        QCOMPARE(textOf(book, 5, 0), QStringLiteral("40"));
        QCOMPARE(textOf(book, 0, 1), QStringLiteral("x")); // column B did not move
        QCOMPARE(formulaOf(book, 0, 3), QStringLiteral("SUM(A4:A6)"));
        QCOMPARE(formulaOf(book, 1, 3), QStringLiteral("SUM(A1:B4)"));
        applyCellShift(book, shift(CellShiftKind::DeleteUp, 1, 0, 2, 0)); // and back
        QCOMPARE(textOf(book, 1, 0), QStringLiteral("20"));
        QCOMPARE(textOf(book, 3, 0), QStringLiteral("40"));
        QVERIFY(blankAt(book, 4, 0));
        QCOMPARE(formulaOf(book, 0, 3), QStringLiteral("SUM(A2:A4)"));
    }

    void formatsNotesAndLinksTravelWithTheirCells()
    {
        book.setCellInput(0, {0, 0}, QStringLiteral("a"));
        book.setCellInput(0, {0, 1}, QStringLiteral("b"));
        CellStyle bold;
        bold.bold = true;
        const qint32 id = book.addStyle(bold);
        book.sheetAt(0).setStyleIdAt({0, 1}, id);
        book.sheetAt(0).setCommentAt({0, 1}, {QStringLiteral("me"), QStringLiteral("note")});
        Hyperlink link;
        link.range = {{0, 1}, {0, 1}};
        link.address = QStringLiteral("https://example.org/");
        book.sheetAt(0).setHyperlinks({link});
        applyCellShift(book, shift(CellShiftKind::InsertRight, 0, 0, 0, 0)); // insert A1, shift right
        QCOMPARE(book.sheetAt(0).styleIdAt({0, 2}), id);
        QCOMPARE(book.sheetAt(0).styleIdAt({0, 1}), 0);
        QVERIFY(book.sheetAt(0).commentAt({0, 2}) != nullptr && book.sheetAt(0).commentAt({0, 1}) == nullptr);
        QVERIFY(book.sheetAt(0).hyperlinkAt({0, 2}) != nullptr && book.sheetAt(0).hyperlinkAt({0, 1}) == nullptr);
    }

    void namesRulesAndValidationsFollowAndAreCutIntoPieces()
    {
        for (int r = 0; r < 3; ++r) {
            book.setCellInput(0, {r, 1}, QString::number(r + 1)); // B1:B3
        }
        RangeRef name;
        name.sheet = QStringLiteral("Sheet1");
        name.range = {{0, 1}, {2, 1}};
        book.defineName(QStringLiteral("Data"), name);
        CondFormatRule rule;
        rule.range = {{0, 1}, {2, 1}};
        rule.op = CondFormatRule::Op::GreaterThan;
        rule.first = 1;
        book.sheetAt(0).setCondFormats({rule});
        CondFormatRule expression;
        expression.range = {{0, 1}, {2, 1}};
        expression.op = CondFormatRule::Op::Expression;
        expression.formula = QStringLiteral("B1>1"); // relative to B1
        static_cast<void>(prepareCondRule(expression));
        book.sheetAt(0).setCondFormats({rule, expression});
        ValidationRule validation;
        validation.range = {{0, 1}, {2, 1}};
        validation.kind = ValidationRule::Kind::WholeNumber;
        validation.max = 9;
        book.sheetAt(0).setValidations({validation});

        applyCellShift(book, shift(CellShiftKind::InsertDown, 1, 1, 1, 1)); // B2, shift down
        // The name grows over the insertion, the rules are cut where the cells split.
        const auto data = book.namedRange(QStringLiteral("Data"));
        QVERIFY(data.has_value());
        QCOMPARE(data->range.bottomRight.row, qint32(3));
        const QList<CondFormatRule> formats = book.sheetAt(0).condFormats();
        QVERIFY(!book.sheetAt(0).validationAt({1, 1}));     // the new B2 holds nothing, so no rule
        QVERIFY(book.sheetAt(0).validationAt({0, 1}) != nullptr);
        QVERIFY(book.sheetAt(0).validationAt({2, 1}) != nullptr);
        QVERIFY(book.sheetAt(0).validationAt({3, 1}) != nullptr);
        int over = 0;
        int overNew = 0;
        for (const CondFormatRule &r : formats) {
            over += r.covers({0, 1}) ? 1 : 0;
            overNew += r.covers({1, 1}) ? 1 : 0;
        }
        QCOMPARE(over, 2);
        QCOMPARE(overNew, 0);
        // The Expression rule's formula stays true to the cells it came with: B4's rule reads B4.
        for (const CondFormatRule &r : formats) {
            if (r.op == CondFormatRule::Op::Expression && r.covers({3, 1})) {
                QCOMPARE(r.formula, QStringLiteral("B3>1")); // written for the piece's first cell, now B3
                QCOMPARE(r.range.topLeft.row, qint32(2));   // the piece B3:B4 on its own
            }
            if (r.op == CondFormatRule::Op::Expression && r.covers({0, 1})) {
                QCOMPARE(r.formula, QStringLiteral("B1>1"));
            }
        }
    }

    void mergesMoveWholeAndAreRefusedWhenCut()
    {
        book.sheetAt(0).addMerge({{3, 2}, {3, 3}}); // C4:D4
        book.sheetAt(0).addMerge({{5, 0}, {7, 0}}); // A6:A8, a column of three
        // C4:D4 sits in the stripe of an insert at A4 shifting right: it moves.
        QVERIFY(cellShiftRefusal(book, shift(CellShiftKind::InsertRight, 3, 0, 3, 0)).isEmpty());
        applyCellShift(book, shift(CellShiftKind::InsertRight, 3, 0, 3, 0));
        QVERIFY(book.sheetAt(0).mergeCovering({3, 3}) != nullptr);
        QCOMPARE(book.sheetAt(0).mergeCovering({3, 3})->topLeft.col, qint32(3));
        QVERIFY(book.sheetAt(0).mergeCovering({3, 2}) == nullptr);
        // An insert that would cut A6:A8 in two (its rows are only partly the stripe) is refused.
        const QString why = cellShiftRefusal(book, shift(CellShiftKind::InsertRight, 6, 0, 6, 0));
        QCOMPARE(why, QStringLiteral("To do this, all the merged cells need to be the same size."));
        // One that takes it whole moves it.
        QVERIFY(cellShiftRefusal(book, shift(CellShiftKind::InsertRight, 5, 0, 7, 0)).isEmpty());
        applyCellShift(book, shift(CellShiftKind::InsertRight, 5, 0, 7, 0));
        QVERIFY(book.sheetAt(0).mergeCovering({6, 1}) != nullptr);
        QCOMPARE(book.sheetAt(0).mergeCovering({6, 1})->topLeft.row, qint32(5));
    }

    void tablesMoveWholeAndAreRefusedWhenCut()
    {
        for (int r = 4; r < 8; ++r) {
            for (int c = 2; c < 4; ++c) {
                book.setCellInput(0, {r, c}, r == 4 ? QStringLiteral("h%1").arg(c) : QString::number(r * c));
            }
        }
        TableSpec table;
        table.name = QStringLiteral("Table1");
        table.range = {{4, 2}, {7, 3}};
        table.columnNames = {QStringLiteral("h2"), QStringLiteral("h3")};
        book.sheetAt(0).setTables({table});
        const QString refusal = QStringLiteral("This operation is not allowed. The operation is attempting to shift cells in a table on your worksheet.");
        QCOMPARE(cellShiftRefusal(book, shift(CellShiftKind::InsertRight, 4, 2, 4, 2)), refusal); // into the table
        QCOMPARE(cellShiftRefusal(book, shift(CellShiftKind::InsertDown, 6, 2, 6, 2)), refusal);  // through it
        QCOMPARE(cellShiftRefusal(book, shift(CellShiftKind::InsertRight, 5, 0, 5, 0)), refusal); // across part of its rows
        // Every row of it: the table is carried along.
        QVERIFY(cellShiftRefusal(book, shift(CellShiftKind::InsertRight, 4, 0, 7, 0)).isEmpty());
        applyCellShift(book, shift(CellShiftKind::InsertRight, 4, 0, 7, 0));
        QCOMPARE(book.sheetAt(0).tables().first().range.topLeft.col, qint32(3));
        QCOMPARE(book.sheetAt(0).tables().first().range.bottomRight.col, qint32(4));
        QCOMPARE(textOf(book, 5, 3), QString::number(5 * 2));
    }

    void arraysSpillsAndTheEdgeAreRefused()
    {
        book.setCellInput(0, {0, 0}, QStringLiteral("1"));
        book.setCellInput(0, {1, 0}, QStringLiteral("2"));
        const ParseResult parsed = parseFormula(QStringLiteral("A1:A2*2"));
        book.installArrayFormula(0, {{0, 2}, {1, 2}}, parsed.root, QStringLiteral("A1:A2*2"));
        const QString arrayWords = QStringLiteral("You can't change part of an array. Select the whole array formula to change or "
                                                  "delete it, or edit it and press Ctrl+Shift+Enter.");
        QCOMPARE(cellShiftRefusal(book, shift(CellShiftKind::DeleteUp, 1, 2, 1, 2)), arrayWords); // takes one cell of it
        QVERIFY(cellShiftRefusal(book, shift(CellShiftKind::InsertRight, 0, 0, 1, 0)).isEmpty()); // its rows, whole: it moves
        applyCellShift(book, shift(CellShiftKind::InsertRight, 0, 0, 1, 0));
        QVERIFY(book.sheetAt(0).cellAt({0, 3}) != nullptr && book.sheetAt(0).cellAt({0, 3})->isArrayAnchor());
        QCOMPARE(book.sheetAt(0).cellAt({0, 3})->arrayRange.bottomRight.row, qint32(1));
        QCOMPARE(textOf(book, 1, 3), QStringLiteral("4")); // its range followed the data to B1:B2
        // Cells pushed off the edge.
        book.setCellInput(0, {0, Sheet::kMaxCols - 1}, QStringLiteral("edge"));
        QCOMPARE(cellShiftRefusal(book, shift(CellShiftKind::InsertRight, 0, 0, 0, 0)), QStringLiteral("Cannot shift nonblank cells off of the worksheet."));
        // A PivotTable, a data table and Excel-kept rules are not shifted through.
        DataTableSpec dataTable;
        dataTable.ref = {{20, 20}, {22, 22}};
        book.sheetAt(0).setDataTables({dataTable});
        QVERIFY(!cellShiftRefusal(book, shift(CellShiftKind::InsertDown, 21, 21, 21, 21)).isEmpty());
        KeptRule kept;
        kept.kind = KeptRule::Kind::Validation;
        kept.ranges = {{{30, 1}, {30, 3}}};
        book.sheetAt(0).setKeptRules({kept});
        QVERIFY(!cellShiftRefusal(book, shift(CellShiftKind::InsertDown, 30, 2, 30, 2)).isEmpty());
        QVERIFY(cellShiftRefusal(book, shift(CellShiftKind::InsertDown, 40, 2, 40, 2)).isEmpty()); // elsewhere is fine
    }

    void chartsFollowTheirRangesAndAnchors()
    {
        for (int r = 0; r < 3; ++r) {
            book.setCellInput(0, {r, 0}, QString::number(r));
            book.setCellInput(0, {r, 1}, QString::number(r * 2));
        }
        ChartSpec spec;
        spec.sheet = 0;
        spec.rangeText = QStringLiteral("A1:B3");
        spec.anchorRow = 5;
        spec.anchorCol = 4;
        ChartSeriesSpec series;
        series.valRange = QStringLiteral("Sheet1!$B$1:$B$3");
        series.catRange = QStringLiteral("Sheet1!$A$1:$A$3");
        spec.series = {series};
        book.charts = {spec};
        applyCellShift(book, shift(CellShiftKind::InsertDown, 1, 0, 1, 1)); // A2:B2, shift down
        QCOMPARE(book.charts.size(), 1);
        QCOMPARE(book.charts.first().rangeText, QStringLiteral("A1:B4"));
        QCOMPARE(book.charts.first().series.first().valRange, QStringLiteral("Sheet1!$B$1:$B$4"));
        QCOMPARE(book.charts.first().anchorRow, 5); // E6 is outside the stripe
        applyCellShift(book, shift(CellShiftKind::InsertRight, 5, 4, 5, 4)); // E6, shift right: the anchor cell moves
        QCOMPARE(book.charts.first().anchorCol, 5);
    }

    void drawingMlChartsFollowMovedCells()
    {
        book.setCellInput(0, {0, 0}, QStringLiteral("Region"));
        book.setCellInput(0, {0, 1}, QStringLiteral("Sales"));
        book.setCellInput(0, {1, 0}, QStringLiteral("East"));
        book.setCellInput(0, {1, 1}, QStringLiteral("10"));
        book.setCellInput(0, {2, 0}, QStringLiteral("West"));
        book.setCellInput(0, {2, 1}, QStringLiteral("20"));
        book.charts = {makeChart(book, QStringLiteral("column.clustered"), 0, {{0, 0}, {2, 1}},
                                  {true, true, true}, QStringLiteral("Sales"), 10, 0)};
        QVERIFY(book.charts.first().part != nullptr);
        QVERIFY(cellMoveRefusal(book, {0, {{0, 0}, {2, 1}}, {4, 3}}).isEmpty());
        applyCellMove(book, {0, {{0, 0}, {2, 1}}, {4, 3}});
        auto model = chartModel(book.charts.first(), book);
        QCOMPARE(model.series.first().valueFormula, QStringLiteral("Sheet1!$E$6:$E$7"));
        QCOMPARE(model.series.first().categoryFormula, QStringLiteral("Sheet1!$D$6:$D$7"));
        QCOMPARE(model.series.first().values, (QList<double>{10, 20}));
        book.setCellInput(0, {5, 4}, QStringLiteral("99"));
        book.recalcAll();
        model = chartModel(book.charts.first(), book);
        QCOMPARE(model.series.first().values.first(), 99.0);
    }

    void aMoveCarriesTheBlockAndItsReferences()
    {
        book.setCellInput(0, {0, 0}, QStringLiteral("5"));        // A1
        book.setCellInput(0, {0, 1}, QStringLiteral("=A1*2"));    // B1: inside the block, refers inside it
        book.setCellInput(0, {9, 5}, QStringLiteral("=SUM(A3:A4)")); // refers to cells outside: stays put
        book.setCellInput(0, {5, 5}, QStringLiteral("=A1+B1"));   // refers to moved cells: follows both
        book.setCellInput(0, {6, 5}, QStringLiteral("=SUM(A1:A9)")); // a range only partly in the block: unchanged
        book.setCellInput(0, {7, 5}, QStringLiteral("=SUM(A1:B1)")); // exactly the block's row: moves
        CellStyle bold;
        bold.bold = true;
        book.sheetAt(0).setStyleIdAt({0, 0}, book.addStyle(bold));
        book.sheetAt(0).setCommentAt({0, 0}, {QStringLiteral("me"), QStringLiteral("n")});
        // Overwritten cells: D4 holds something and is referred to.
        book.setCellInput(0, {3, 3}, QStringLiteral("old"));
        book.setCellInput(0, {8, 5}, QStringLiteral("=D4"));
        QVERIFY(cellMoveRefusal(book, {0, {{0, 0}, {1, 1}}, {3, 3}}).isEmpty());
        applyCellMove(book, {0, {{0, 0}, {1, 1}}, {3, 3}}); // A1:B2 → D4
        QVERIFY(blankAt(book, 0, 0) && blankAt(book, 0, 1));
        QCOMPARE(textOf(book, 3, 3), QStringLiteral("5"));
        QCOMPARE(formulaOf(book, 3, 4), QStringLiteral("D4*2")); // the formula's reference followed the cell it named
        QCOMPARE(textOf(book, 3, 4), QStringLiteral("10"));
        QCOMPARE(formulaOf(book, 5, 5), QStringLiteral("D4+E4"));
        QCOMPARE(formulaOf(book, 6, 5), QStringLiteral("SUM(A1:A9)"));
        QCOMPARE(formulaOf(book, 7, 5), QStringLiteral("SUM(D4:E4)"));
        QCOMPARE(formulaOf(book, 9, 5), QStringLiteral("SUM(A3:A4)"));
        QCOMPARE(formulaOf(book, 8, 5), QStringLiteral("#REF!")); // D4 was overwritten: a reference to it is gone
        QVERIFY(book.sheetAt(0).styleIdAt({3, 3}) != 0 && book.sheetAt(0).styleIdAt({0, 0}) == 0);
        QVERIFY(book.sheetAt(0).commentAt({3, 3}) != nullptr && book.sheetAt(0).commentAt({0, 0}) == nullptr);
    }

    void aMoveOntoCellsOthersReferToMakesThemRef()
    {
        book.setCellInput(0, {0, 0}, QStringLiteral("moved"));
        book.setCellInput(0, {0, 3}, QStringLiteral("gone"));
        book.setCellInput(0, {2, 0}, QStringLiteral("=D1"));
        book.setCellInput(0, {3, 0}, QStringLiteral("=A1"));
        applyCellMove(book, {0, {{0, 0}, {0, 0}}, {0, 3}}); // A1 → D1, over "gone"
        QCOMPARE(textOf(book, 0, 3), QStringLiteral("moved"));
        QCOMPARE(formulaOf(book, 3, 0), QStringLiteral("D1")); // refers to the cell that moved: follows
        QCOMPARE(formulaOf(book, 2, 0), QStringLiteral("#REF!")); // it referred to the overwritten cell, as Excel's does
        // Beyond the sheet, a merged cell cut by it, a table: refused.
        QVERIFY(!cellMoveRefusal(book, {0, {{0, 0}, {0, 0}}, {Sheet::kMaxRows, 0}}).isEmpty());
        book.sheetAt(0).addMerge({{10, 0}, {10, 1}});
        QCOMPARE(cellMoveRefusal(book, {0, {{9, 1}, {9, 1}}, {10, 1}}), QStringLiteral("To do this, all the merged cells need to be the same size."));
    }
};

QTEST_APPLESS_MAIN(CalcCellsTest)
#include "tst_calc_cells.moc"
