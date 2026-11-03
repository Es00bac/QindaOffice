// SPDX-License-Identifier: GPL-3.0-or-later
// M103 (D-119) through the real QindaCalc window and document: 3-D references
// with the sheet edits the app offers — Duplicate Sheet, Move Sheet, Insert
// Sheet (after the active sheet), delete and rename — each one undo step and
// carried by the recovery payload; the formula bar's spelling; and the sheet
// names a 3-D reference could not read (a colon, slashes, ? * and brackets)
// refused. The links half of M103 is tst_calc_links_ui.

#include "calc_m78_support.h"

#include "structure.h"

using namespace CalcTest;
using namespace CalcTest::M78;
using namespace QindaOffice::Calc;

class Calc3dUiTest : public QObject {
    Q_OBJECT
private slots:
    void spansFollowSheetEditsWithUndoAndRecovery();
    void insertSheetBetweenTheEndsJoinsTheSpan();
    void sheetNamesTheSpanSyntaxCannotRead();
};

void Calc3dUiTest::spansFollowSheetEditsWithUndoAndRecovery()
{
    SpreadsheetDocument doc;
    doc.insertSheet(QStringLiteral("Sheet2"));
    doc.insertSheet(QStringLiteral("Sheet3"));
    doc.insertSheet(QStringLiteral("Summary"));
    for (qint32 sheet = 0; sheet < 3; ++sheet) {
        doc.setActiveSheet(sheet);
        doc.applyInput({0, 0}, QString::number(sheet + 1));
    }
    doc.setActiveSheet(3);
    doc.applyInput({0, 0}, QStringLiteral("=SUM(Sheet1:Sheet3!A1)"));
    Workbook &book = *doc.workbook();
    const auto sum = [&book] { return book.cellValue(book.sheetIndex(QStringLiteral("Summary")), 0, 0); };
    const auto text = [&book] {
        const Cell *cell = book.sheetAt(book.sheetIndex(QStringLiteral("Summary"))).cellAt({0, 0});
        return cell != nullptr ? cell->formula : QString();
    };
    QCOMPARE(sum(), Value(6.0));

    // Duplicate Sheet puts the copy after Sheet2: inside the span.
    doc.duplicateSheet(1, QStringLiteral("Sheet2 copy"));
    QCOMPARE(sum(), Value(8.0));
    QCOMPARE(text(), QStringLiteral("SUM(Sheet1:Sheet3!A1)"));
    doc.undoStack()->undo();
    QCOMPARE(sum(), Value(6.0));
    QCOMPARE(book.sheetCount(), 4);
    doc.undoStack()->redo();
    QCOMPARE(sum(), Value(8.0));
    doc.undoStack()->undo();

    // Moving a middle sheet out of the span (to the end) takes it out.
    doc.moveSheet(1, 3);
    QCOMPARE(sum(), Value(4.0));
    doc.undoStack()->undo();
    QCOMPARE(sum(), Value(6.0));

    // The first end sheet past the last: Excel writes first sheet first.
    doc.moveSheet(0, 2);
    QCOMPARE(text(), QStringLiteral("SUM(Sheet3:Sheet1!A1)"));
    QCOMPARE(sum(), Value(4.0));
    doc.undoStack()->undo();
    QCOMPARE(text(), QStringLiteral("SUM(Sheet1:Sheet3!A1)"));

    // Deleting an end shrinks the span; undo gives the sheet and the text back.
    doc.removeSheet(0);
    QCOMPARE(text(), QStringLiteral("SUM(Sheet2:Sheet3!A1)"));
    QCOMPARE(sum(), Value(5.0));
    doc.undoStack()->undo();
    QCOMPARE(text(), QStringLiteral("SUM(Sheet1:Sheet3!A1)"));
    QCOMPARE(sum(), Value(6.0));
    doc.removeSheet(2);
    QCOMPARE(text(), QStringLiteral("SUM(Sheet1:Sheet2!A1)"));
    doc.undoStack()->undo();

    // A rename changes the text; the formula bar shows it as Excel does.
    doc.renameSheet(0, QStringLiteral("Q1 Data"));
    QCOMPARE(text(), QStringLiteral("SUM('Q1 Data:Sheet3'!A1)"));
    doc.setActiveSheet(book.sheetIndex(QStringLiteral("Summary")));
    QCOMPARE(doc.inputTextAt({0, 0}), QStringLiteral("=SUM('Q1 Data:Sheet3'!A1)"));
    QCOMPARE(sum(), Value(6.0));

    // The recovery payload carries the span, its text and its value.
    SpreadsheetDocument recovered;
    QString error;
    QVERIFY2(recovered.loadRecovery(doc.recoverySnapshot(), &error), qPrintable(error));
    const qint32 summary = recovered.workbook()->sheetIndex(QStringLiteral("Summary"));
    QCOMPARE(recovered.workbook()->sheetAt(summary).cellAt({0, 0})->formula, QStringLiteral("SUM('Q1 Data:Sheet3'!A1)"));
    QCOMPARE(recovered.workbook()->cellValue(summary, 0, 0), Value(6.0));
    // ... and the rename undoes, with every edit before it already undone.
    doc.undoStack()->undo();
    QCOMPARE(text(), QStringLiteral("SUM(Sheet1:Sheet3!A1)"));
    QCOMPARE(doc.inputTextAt({0, 0}), QStringLiteral("=SUM(Sheet1:Sheet3!A1)"));
}

void Calc3dUiTest::insertSheetBetweenTheEndsJoinsTheSpan()
{
    Scene scene(QSize(1280, 800));
    QVERIFY2(scene.ready(), qPrintable(scene.error));
    QVERIFY(QTest::qWaitForWindowExposed(scene.window));
    // Sheet1, Sheet2, Sheet3, Summary with 1, 2, 3 in A1 of the first three.
    for (const char *name : {"Sheet2", "Sheet3", "Summary"}) {
        scene.doc->insertSheet(QString::fromLatin1(name));
    }
    for (qint32 sheet = 0; sheet < 3; ++sheet) {
        scene.host.setActiveSheet(sheet);
        type(scene, 0, 0, QString::number(sheet + 1));
    }
    scene.host.setActiveSheet(3);
    type(scene, 0, 0, QStringLiteral("=SUM(Sheet1:Sheet3!A1)"));
    QCOMPARE(scene.doc->workbook()->cellValue(3, 0, 0), Value(6.0));
    // Insert Sheet with Sheet2 active puts the new sheet after it, between
    // the ends of the span (Excel's new-sheet button).
    scene.host.setActiveSheet(1);
    trigger(scene, ActionId::kInsertSheet);
    const Workbook &book = *scene.doc->workbook();
    QCOMPARE(book.sheetCount(), 5);
    QCOMPARE(book.sheetName(2).startsWith(QLatin1String("Sheet")), true);
    QCOMPARE(scene.doc->activeSheet(), 2);
    scene.doc->applyInput({0, 0}, QStringLiteral("100"));
    const qint32 summary = book.sheetIndex(QStringLiteral("Summary"));
    QCOMPARE(book.cellValue(summary, 0, 0), Value(106.0));
    QCOMPARE(book.sheetAt(summary).cellAt({0, 0})->formula, QStringLiteral("SUM(Sheet1:Sheet3!A1)"));
    // With the last sheet active the new sheet is the last one, outside it.
    scene.host.setActiveSheet(book.sheetCount() - 1);
    trigger(scene, ActionId::kInsertSheet);
    QCOMPARE(book.sheetCount(), 6);
    scene.doc->applyInput({0, 0}, QStringLiteral("1000"));
    QCOMPARE(book.cellValue(summary, 0, 0), Value(106.0));
    // Undo walks back one step at a time: the typed 1000, the last sheet, the
    // typed 100 (the sum loses its extra term), the sheet between the ends.
    scene.doc->undoStack()->undo();
    scene.doc->undoStack()->undo();
    QCOMPARE(book.sheetCount(), 5);
    QCOMPARE(book.cellValue(summary, 0, 0), Value(106.0));
    scene.doc->undoStack()->undo();
    QCOMPARE(book.cellValue(summary, 0, 0), Value(6.0));
    scene.doc->undoStack()->undo();
    QCOMPARE(book.sheetCount(), 4);
    QCOMPARE(book.cellValue(book.sheetIndex(QStringLiteral("Summary")), 0, 0), Value(6.0));
}

void Calc3dUiTest::sheetNamesTheSpanSyntaxCannotRead()
{
    Scene scene(QSize(1280, 800));
    QVERIFY2(scene.ready(), qPrintable(scene.error));
    QVERIFY(QTest::qWaitForWindowExposed(scene.window));
    for (const QString &bad : {QStringLiteral("A:B"), QStringLiteral("a/b"), QStringLiteral("[x]"), QStringLiteral("what?"),
                               QStringLiteral("'quoted"), QStringLiteral("0123456789012345678901234567890123")}) {
        scene.host.renameSheet(0, bad);
        QCOMPARE(scene.doc->workbook()->sheetName(0), QStringLiteral("Sheet1"));
        QVERIFY2(scene.host.statusMessage().contains(QStringLiteral("31 characters")), qPrintable(bad));
    }
    scene.host.renameSheet(0, QStringLiteral("Q1 Data"));
    QCOMPARE(scene.doc->workbook()->sheetName(0), QStringLiteral("Q1 Data"));
    // The name box does not try to go to a span or another workbook.
    scene.host.commitNameBox(QStringLiteral("Sheet1:Sheet3!A1"));
    QVERIFY(scene.host.statusMessage().contains(QStringLiteral("several sheets")));
    scene.host.commitNameBox(QStringLiteral("[Book2.xlsx]Sheet1!A1"));
    QVERIFY(scene.host.statusMessage().contains(QStringLiteral("another workbook")));
    QCOMPARE(scene.doc->workbook()->externalLinks.size(), 0); // looking is not linking
}


CALC_TEST_MAIN(Calc3dUiTest)
#include "tst_calc_3d_ui.moc"
