// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_test_support.h"
#include "pivot_compute.h"
#include "pivot_items.h"
#include "standard_actions.h"
#include "support/quick_dump.h"

using namespace CalcTest;
using namespace QindaOffice::Calc;
namespace ActionId = QindaOffice::Quick::ActionId;

namespace {
CellAddr itemCell(const Workbook &book, const PivotRef &ref, qint32 rowItem, qint32 colItem)
{
    const auto *pivot = pivotOf(book, ref);
    const auto &render = *pivot->render;
    const auto &result = *pivot->result;
    qint32 row = -1;
    qint32 col = -1;
    for (qsizetype r = 0; r < render.rowLines.size(); ++r) {
        const auto &line = render.rowLines.at(r);
        if (line.type == PivotLine::Type::Data && line.node >= 0
            && result.rows.nodes.at(line.node).path == QVector<qint32>{rowItem}) row = qint32(r);
    }
    for (qsizetype c = 0; c < render.colLines.size(); ++c) {
        const auto &line = render.colLines.at(c);
        if (line.type == PivotLine::Type::Data && line.node >= 0
            && result.cols.nodes.at(line.node).path == QVector<qint32>{colItem}) col = qint32(c);
    }
    return row >= 0 && col >= 0 ? CellAddr{render.body.topLeft.row + render.firstDataRow + row,
        render.body.topLeft.col + render.firstDataCol + col} : CellAddr{};
}
Value grand(const SpreadsheetDocument &doc, const PivotRef &ref)
{
    return pivotOf(*doc.workbook(), ref)->result->valuesAt(0, 0)->first();
}
}

class CalcPivotItemsUiTest : public QObject {
    Q_OBJECT
private slots:
    void editorCellRulesSolveOrderAndRecovery_data()
    {
        QTest::addColumn<int>("width");
        QTest::newRow("1280") << 1280;
        QTest::newRow("520") << 520;
    }
    void editorCellRulesSolveOrderAndRecovery()
    {
        QFETCH(int, width);
        Scene scene(QSize(width, 800));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        const QStringList rows{QStringLiteral("Region,Product,Sales"), QStringLiteral("East,Apple,10"),
            QStringLiteral("West,Pear,20"), QStringLiteral("East,Pear,30")};
        for (int r = 0; r < rows.size(); ++r) {
            const auto cells = rows.at(r).split(QLatin1Char(','));
            for (int c = 0; c < cells.size(); ++c) scene.doc->applyInput({r, c}, cells.at(c));
        }
        const PivotSource source{scene.doc->workbook()->sheetName(0), {{0, 0}, {3, 2}}, {}};
        const auto ref = scene.doc->insertPivotTable(source, true, -1, {});
        QVERIFY(ref.isValid());
        QVERIFY(scene.doc->changePivot(ref, [](PivotTable &pivot, const PivotCache &cache) {
            pivotPlaceField(pivot, cache, 0, PivotArea::Rows);
            pivotPlaceField(pivot, cache, 1, PivotArea::Columns);
            pivotPlaceField(pivot, cache, 2, PivotArea::Values);
        }, QStringLiteral("Arrange")));
        scene.grid->setCursorCell(pivotOf(*scene.doc->workbook(), ref)->location);
        auto *ribbon = scene.item(QStringLiteral("officeRibbon"));
        QVERIFY(ribbon);
        QVariant activated;
        QVERIFY(QMetaObject::invokeMethod(ribbon, "activateTab", Q_RETURN_ARG(QVariant, activated),
            Q_ARG(QVariant, QStringLiteral("pivotAnalyze"))));
        QVERIFY(activated.toBool());
        QTest::qWait(250);
        for (const char *id : {ActionId::kCalcPivotCalculatedItem, ActionId::kCalcPivotSolveOrder, ActionId::kCalcPivotListFormulas}) {
            auto *button = findItem(ribbon, QStringLiteral("ribbonAction_") + QString::fromLatin1(id));
            QVERIFY2(button && button->isVisible(), id);
        }
        QindaOffice::Test::saveGrab(scene.window, QStringLiteral("qindacalc_m112_item_ribbon_%1").arg(width));
        scene.host.actions()->trigger(QString::fromLatin1(ActionId::kCalcPivotCalculatedItem));
        auto *dialog = scene.window->findChild<QObject *>(QStringLiteral("pivotCalculatedItemDialog"));
        QVERIFY(dialog);
        QTRY_VERIFY(dialog->property("opened").toBool());
        auto *name = scene.item(QStringLiteral("pivotItemName"));
        auto *formula = scene.item(QStringLiteral("pivotItemFormula"));
        QVERIFY(name && formula);
        name->setProperty("text", QStringLiteral("Forecast"));
        formula->setProperty("text", QStringLiteral("=*1.5"));
        formula->setProperty("cursorPosition", 1);
        auto *insertItem = scene.item(QStringLiteral("pivotItemInsert"));
        QVERIFY(insertItem && insertItem->isEnabled());
        QTest::mouseClick(scene.window, Qt::LeftButton, Qt::NoModifier,
            insertItem->mapToScene(QPointF(insertItem->width() / 2, insertItem->height() / 2)).toPoint());
        QCOMPARE(formula->property("text").toString(), QStringLiteral("='Region'['East']*1.5"));
        formula->setProperty("text", QStringLiteral("=East*1.5"));
        QTest::qWait(250);
        QindaOffice::Test::saveGrab(scene.window, QStringLiteral("qindacalc_m112_item_editor_%1").arg(width));
        QVERIFY(QMetaObject::invokeMethod(dialog, "accept"));
        QTRY_VERIFY(!dialog->property("visible").toBool());
        QCOMPARE(grand(*scene.doc, ref), Value(120.0));
        const CellAddr apple = itemCell(*scene.doc->workbook(), ref, 2, 0);
        const CellAddr pear = itemCell(*scene.doc->workbook(), ref, 2, 1);
        QVERIFY(apple.isValid() && pear.isValid());
        scene.grid->setCursorCell(apple);
        QCOMPARE(scene.doc->inputTextAt(apple), QStringLiteral("=East*1.5"));
        scene.doc->applyInput(apple, QStringLiteral("=East*2"));
        QCOMPARE(scene.doc->inputTextAt(apple), QStringLiteral("=East*2"));
        QCOMPARE(grand(*scene.doc, ref), Value(125.0));
        scene.doc->undoStack()->undo();
        QCOMPARE(grand(*scene.doc, ref), Value(120.0));
        scene.doc->undoStack()->redo();
        QCOMPARE(grand(*scene.doc, ref), Value(125.0));

        scene.grid->setSelectionAreas({{apple, apple}, {pear, pear}});
        QCOMPARE(scene.host.pivotItemSelection().value(QStringLiteral("count")).toInt(), 2);
        scene.host.actions()->trigger(QString::fromLatin1(ActionId::kCalcPivotCalculatedItem));
        QTRY_VERIFY(dialog->property("opened").toBool());
        auto *scope = scene.item(QStringLiteral("pivotItemCellScope"));
        QVERIFY(scope && scope->isEnabled());
        scope->setProperty("checked", true);
        formula->setProperty("text", QStringLiteral("=East*3"));
        QTest::qWait(250);
        QindaOffice::Test::saveGrab(scene.window, QStringLiteral("qindacalc_m112_item_cells_%1").arg(width));
        const int before = scene.doc->undoStack()->count();
        QVERIFY(QMetaObject::invokeMethod(dialog, "accept"));
        QTRY_VERIFY(!dialog->property("visible").toBool());
        QCOMPARE(scene.doc->undoStack()->count(), before + 1);
        QCOMPARE(grand(*scene.doc, ref), Value(180.0));
        scene.host.actions()->trigger(QString::fromLatin1(ActionId::kCalcPivotSolveOrder));
        auto *solve = scene.window->findChild<QObject *>(QStringLiteral("pivotSolveOrderDialog"));
        QVERIFY(solve);
        QTRY_VERIFY(solve->property("opened").toBool());
        auto *down = scene.item(QStringLiteral("pivotSolveMoveDown"));
        QVERIFY(down && down->isEnabled());
        QTest::mouseClick(scene.window, Qt::LeftButton, Qt::NoModifier,
            down->mapToScene(QPointF(down->width() / 2, down->height() / 2)).toPoint());
        QCOMPARE(grand(*scene.doc, ref), Value(165.0));
        QTest::mouseClick(scene.window, Qt::LeftButton, Qt::NoModifier,
            down->mapToScene(QPointF(down->width() / 2, down->height() / 2)).toPoint());
        QCOMPARE(grand(*scene.doc, ref), Value(120.0));
        QTest::qWait(250);
        QindaOffice::Test::saveGrab(scene.window, QStringLiteral("qindacalc_m112_solve_order_%1").arg(width));
        QVERIFY(QMetaObject::invokeMethod(solve, "accept"));
        QTRY_VERIFY(!solve->property("visible").toBool());

        SpreadsheetDocument recovered;
        QString error;
        QVERIFY2(recovered.loadRecovery(scene.doc->recoverySnapshot(), &error), qPrintable(error));
        QCOMPARE(grand(recovered, ref), Value(120.0));
        QCOMPARE(recovered.workbook()->pivotCaches.first().calculatedItems, scene.doc->workbook()->pivotCaches.first().calculatedItems);
        QTemporaryDir files;
        const QString path = files.filePath(QStringLiteral("calculated-items.xlsx"));
        QVERIFY2(scene.doc->save(path, &error), qPrintable(error));
        SpreadsheetDocument reopened;
        QVERIFY2(reopened.load(path, &error), qPrintable(error));
        QVERIFY(pivotOf(*reopened.workbook(), ref)->modelled);
        QCOMPARE(grand(reopened, ref), Value(120.0));

        scene.host.actions()->trigger(QString::fromLatin1(ActionId::kCalcPivotListFormulas));
        QCOMPARE(scene.doc->workbook()->sheetCount(), 3);
        QCOMPARE(scene.grid->cursorCell(), (CellAddr{0, 0}));
        QCOMPARE(scene.doc->workbook()->cellValue(scene.doc->activeSheet(), 1, 0), Value(QStringLiteral("Calculated item")));
        QCOMPARE(scene.doc->workbook()->cellValue(scene.doc->activeSheet(), 1, 4), Value(1.0));
        QTest::qWait(250);
        QindaOffice::Test::saveGrab(scene.window, QStringLiteral("qindacalc_m112_formula_list_%1").arg(width));
        scene.doc->undoStack()->undo();
        QCOMPARE(scene.doc->workbook()->sheetCount(), 2);
        QCOMPARE(grand(*scene.doc, ref), Value(120.0));
    }
};
CALC_TEST_MAIN(CalcPivotItemsUiTest)
#include "tst_calc_pivot_items_ui.moc"
