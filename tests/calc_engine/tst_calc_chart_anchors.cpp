// SPDX-License-Identifier: GPL-3.0-or-later
#include "chart_data.h"
#include "chart_copy.h"
#include "drawing_anchor_json.h"
#include "drawing_geometry.h"
#include "line_edits.h"
#include "structure.h"
#include <QtTest>
using namespace QindaOffice::Calc;
namespace {
ChartSpec chartFor(Workbook &book, DrawingAnchor::Placement placement)
{
    for (int row = 0; row < 6; ++row) book.setCellInput(0, {row, 8}, QString::number(row + 1));
    const CellRange data{{0, 8}, {5, 8}};
    auto chart = makeChart(book, QStringLiteral("histogram"), 0, data, guessChartLayout(book, 0, data, QStringLiteral("histogram")), {}, 2, 1);
    chart.placement = placement;
    setDrawingFrame(chart, book.sheetAt(0), QRectF(70.25, 45.5, 250.125, 101.75));
    return chart;
}
}
class ChartAnchorTest : public QObject {
    Q_OBJECT
private slots:
    void gridPlacementAndStructuralEdits()
    {
        Workbook book; book.addSheet(QStringLiteral("Data"));
        for (auto placement : {DrawingAnchor::Placement::MoveAndSize, DrawingAnchor::Placement::Move, DrawingAnchor::Placement::Free})
            book.charts.append(chartFor(book, placement));
        const auto original = drawingFrame(book.charts[0], book.sheetAt(0));
        const int start = book.charts[0].anchorRow, end = book.charts[0].endRow;
        book.sheetAt(0).setRowHeight(3, 60);
        QCOMPARE(drawingFrame(book.charts[0], book.sheetAt(0)).height(), original.height() + 40);
        QCOMPARE(drawingFrame(book.charts[1], book.sheetAt(0)), original);
        QCOMPARE(drawingFrame(book.charts[2], book.sheetAt(0)), original);
        applyStructureEdit(book, {StructureOp::InsertRows, 0, 1, 2});
        QCOMPARE(book.charts.size(), 3);
        QCOMPARE(book.charts[0].anchorRow, start + 2); QCOMPARE(book.charts[0].endRow, end + 2);
        QCOMPARE(book.charts[1].anchorRow, start + 2); QCOMPARE(book.charts[1].endRow, end);
        QCOMPARE(drawingFrame(book.charts[2], book.sheetAt(0)), original);
        QVERIFY(book.charts[0].series[0].valRange.contains(QStringLiteral("I1:I8")) || book.charts[0].series[0].valRange.contains(QStringLiteral("$I$1:$I$8")));
    }
    void cutMovesBothMarkersOnceAndCopiesIdentity()
    {
        Workbook book; book.addSheet(QStringLiteral("Data")); book.addSheet(QStringLiteral("Target"));
        auto chart = chartFor(book, DrawingAnchor::Placement::MoveAndSize);
        chart.sourceSheet = QStringLiteral("xl/worksheets/sheet1.xml"); chart.sourceObject = 4;
        book.charts.append(chart);
        const int row = chart.anchorRow, col = chart.anchorCol;
        const CellMove cut{0, {{row, col}, {row, col}}, {row + 2, col + 1}, 1};
        QVERIFY(cellMoveRefusal(book, cut).isEmpty()); applyCellMove(book, cut);
        QCOMPARE(book.charts[0].sheet, 1); QCOMPARE(book.charts[0].anchorRow, row + 2); QCOMPARE(book.charts[0].anchorCol, col + 1);
        QCOMPARE(book.charts[0].endRow, chart.endRow + 2); QCOMPARE(book.charts[0].endCol, chart.endCol + 1);
        QCOMPARE(book.charts[0].id, chart.id);
        QCOMPARE(copySheetCharts(book, 1, 0), 1);
        QVERIFY(book.charts[1].id != chart.id); QCOMPARE(book.charts[1].sourceSheet, chart.sourceSheet); QCOMPARE(book.charts[1].sourceObject, 4);
        QVERIFY(moveSheet(book, 1, 0)); QCOMPARE(book.charts[0].sheet, 0); QCOMPARE(book.charts[1].sheet, 1);
        const CellShiftEdit insert{0, {{book.charts[0].anchorRow + 1, 0}, {book.charts[0].anchorRow + 1, 10}}, CellShiftKind::InsertDown};
        QVERIFY(cellShiftRefusal(book, insert).isEmpty()); applyCellShift(book, insert);
        QCOMPARE(book.charts[0].anchorRow, row + 2); QCOMPARE(book.charts[0].endRow, chart.endRow + 3);
    }
    void fixedCutUsesCurrentGridAndProtection()
    {
        Workbook book; book.addSheet(QStringLiteral("Data")); book.addSheet(QStringLiteral("Target"));
        auto chart = chartFor(book, DrawingAnchor::Placement::Free); book.charts.append(chart);
        book.sheetAt(0).setRowHeight(0, 40); // absolute y now falls in row 1
        auto normalized = chart; QVERIFY(setDrawingFrame(normalized, book.sheetAt(0), drawingFrame(chart, book.sheetAt(0))));
        QVERIFY(normalized.anchorRow != chart.anchorRow);
        CellMove cut{0, {{normalized.anchorRow, normalized.anchorCol}, {normalized.anchorRow, normalized.anchorCol}}, {5, 4}, 1};
        auto protection = book.sheetAt(0).protection(); protection.enabled = true; protection.objects = true; book.sheetAt(0).setProtection(protection);
        QVERIFY(!cellMoveRefusal(book, cut).isEmpty());
        book.charts[0].locked = false; QVERIFY(cellMoveRefusal(book, cut).isEmpty()); applyCellMove(book, cut);
        QCOMPARE(book.charts[0].sheet, 1); QCOMPARE(book.charts[0].anchorRow, 5);
        QCOMPARE(drawingFrame(book.charts[0], book.sheetAt(1)).size(), drawingFrame(chart, book.sheetAt(0)).size());
    }
    void boundsAndJson()
    {
        Workbook book; book.addSheet(QStringLiteral("Data")); auto chart = chartFor(book, DrawingAnchor::Placement::MoveAndSize);
        chart.endRow = Sheet::kMaxRows - 1; book.charts.append(chart);
        QString error; QVERIFY(!planLineEdits(book, 0, {{{1, 0}, {1, 10}}}, true, true, false, &error));
        const CellShiftEdit shift{0, {{1, chart.endCol}, {1, chart.endCol}}, CellShiftKind::InsertDown}; QVERIFY(!cellShiftRefusal(book, shift).isEmpty());
        chart.hidden = true; chart.locked = false; chart.printable = false; chart.lockAspect = true;
        chart.sourceFrame = QRectF(1, 2, 3, 4); chart.sourceSheet = QStringLiteral("sheet"); chart.sourceObject = 7;
        const auto back = drawingAnchorFromJson(drawingAnchorToJson(chart)); QCOMPARE(back, static_cast<const DrawingAnchor &>(chart));
        const auto old = drawingAnchorFromJson({{QStringLiteral("row"), 9}}, ChartSpec());
        QCOMPARE(old.widthPx, 480.0); QCOMPARE(old.heightPx, 320.0); QCOMPARE(old.anchorRow, 9); QVERIFY(!old.lockAspect);
        QVERIFY(!old.info.initialized);
        QVERIFY(!drawingAnchorFromJson({{QStringLiteral("row"), 2}}).info.initialized);
        ImageSpec picture; const auto pictureBack = drawingAnchorFromJson(drawingAnchorToJson(picture)); QCOMPARE(pictureBack, static_cast<const DrawingAnchor &>(picture));
    }
};
QTEST_GUILESS_MAIN(ChartAnchorTest)
#include "tst_calc_chart_anchors.moc"
