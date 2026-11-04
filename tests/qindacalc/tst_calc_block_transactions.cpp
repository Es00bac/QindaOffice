// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_io/calc_io_schema.h"
#include "calc_paste_support.h"
#include "qindacalc/src/calc_edit_access.h"
#include "qindacalc/src/calc_undo.h"
#include "structure_cells.h"
#include "xlsx_bridge.h"
#include <QSignalSpy>
using namespace CalcTest;
using namespace CalcTest::M78;
using namespace CalcTest::M106Paste;
namespace
{
void seed(App::SpreadsheetDocument &doc)
{
    auto &book = *doc.workbook();
    book.addSheet(QStringLiteral("Second"));
    for (int s = 0; s < 2; ++s) {
        book.setCellValue(s, {0, 0}, Calc::Value(double(10 + s)));
        book.setCellValue(s, {1, 1}, Calc::Value(double(30 + s)));
        book.setCellInput(s, {0, 5}, QStringLiteral("=A1*2"));
        book.setCellInput(s, {0, 6}, QStringLiteral("=B2*3"));
    }
    doc.setSheetGroup({0, 1});
    doc.undoStack()->clear();
}
class Observe final : public Calc::UserFunctionProvider
{
  public:
    QList<bool> calls;
    std::function<bool()> complete;
    bool hasFunction(const QString &name) const override { return name == QLatin1String("OBSERVE"); }
    bool isVolatile(const QString &) const override { return false; }
    Calc::Arg call(const QString &, const QVector<Calc::Arg> &, const Calc::EvalContext &) override
    {
        calls.append(complete());
        return Calc::Value(42.0);
    }
};
bool unlock(App::SpreadsheetDocument &doc, int sheet, const QList<int> &choices)
{
    return !choices.isEmpty() && doc.editAccess()
                                     ->unlock(sheet,
                                              Calc::protectedRangeAccessKey(
                                                  doc.workbook()->sheetAt(sheet).protectedRanges().at(choices.first())),
                                              QStringLiteral("secret"))
                                     .isEmpty();
}
} // namespace
class CalcBlockTransactionsTest : public QObject
{
    Q_OBJECT
  private slots:
    void laterSheetRefusal_data()
    {
        QTest::addColumn<int>("operation");
        for (int i = 0; i < 7; ++i)
            QTest::newRow(qPrintable(QString::number(i))) << i;
    }
    void laterSheetRefusal()
    {
        QFETCH(int, operation);
        App::SpreadsheetDocument doc;
        seed(doc);
        auto p = doc.workbook()->sheetAt(1).protection();
        p.enabled = true;
        doc.workbook()->sheetAt(1).setProtection(p);
        const auto before = doc.recoverySnapshot();
        const auto revision = doc.workbook()->rangeRevision();
        QSignalSpy changed(&doc, &App::SpreadsheetDocument::contentChanged);
        bool ok = false;
        const Calc::CellRange source{{0, 0}, {0, 0}}, block{{1, 1}, {1, 1}};
        const auto clip = App::captureClip(doc, source);
        switch (operation) {
        case 0:
            ok = doc.insertCells(block, Calc::CellShiftKind::InsertDown);
            break;
        case 1:
            ok = doc.deleteCells(block, Calc::CellShiftKind::DeleteUp);
            break;
        case 2:
            ok = doc.insertClipCells(clip, {1, 1}, Calc::CellShiftKind::InsertDown);
            break;
        case 3:
            ok = doc.moveCells(source, {1, 1}, false, false);
            break;
        case 4:
            ok = doc.moveCells(source, {1, 1}, false, true, Calc::CellShiftKind::InsertDown);
            break;
        case 5:
            ok = doc.moveCells(source, {1, 1}, true, false);
            break;
        case 6:
            ok = doc.moveCells(source, {1, 1}, true, true, Calc::CellShiftKind::InsertDown);
            break;
        }
        QVERIFY(!ok);
        QCOMPARE(doc.recoverySnapshot(), before);
        QCOMPARE(doc.workbook()->rangeRevision(), revision);
        QCOMPARE(changed.size(), 0);
        QCOMPARE(doc.undoStack()->count(), 0);
        QCOMPARE(doc.activeSheet(), 0);
        QVERIFY(!doc.isDirty());
    }
    void laterPostShiftCommentRefusalNeverRunsCalculations()
    {
        App::SpreadsheetDocument doc;
        seed(doc);
        auto &book = *doc.workbook();
        auto observer = std::make_shared<Observe>();
        observer->complete = [] { return true; };
        book.setUserFunctions(observer);
        book.setCellInput(0, {8, 8}, QStringLiteral("=OBSERVE(B2)"));
        auto threads = book.sheetAt(0).threadedComments();
        const auto author = Calc::makeCommentPerson(QStringLiteral("Source author"));
        QVERIFY(Calc::addCommentThread(&threads, {0, 0}, author, QStringLiteral("Source")).isEmpty());
        book.sheetAt(0).setThreadedComments(threads);
        auto other = author;
        other.displayName = QStringLiteral("Conflicting author");
        threads = {};
        QVERIFY(Calc::addCommentThread(&threads, {9, 9}, other, QStringLiteral("Keep")).isEmpty());
        book.sheetAt(1).setThreadedComments(threads);
        const auto clip = App::captureClip(doc, {{0, 0}, {0, 0}});
        const auto before = doc.recoverySnapshot();
        observer->calls.clear();
        QVERIFY(!doc.insertClipCells(clip, {1, 1}, Calc::CellShiftKind::InsertDown));
        QCOMPARE(doc.recoverySnapshot(), before);
        QVERIFY(observer->calls.isEmpty());
        QCOMPARE(doc.undoStack()->count(), 0);
    }
    void planningCloneKeepsCachedValuesAndNeverEvaluates()
    {
        App::SpreadsheetDocument doc;
        seed(doc);
        auto &book = *doc.workbook();
        auto observer = std::make_shared<Observe>();
        observer->complete = [] { return true; };
        book.setUserFunctions(observer);
        book.setCellInput(0, {8, 8}, QStringLiteral("=OBSERVE()"));
        book.setCellInput(0, {9, 9}, QStringLiteral("=1+2"));
        book.sheetAt(0).ensureCell({9, 9}).value = Calc::Value(123.0);
        observer->calls.clear();
        const auto before = doc.recoverySnapshot();
        Calc::Workbook trial;
        App::restoreSnapshotForPlanning(&trial, App::takeSnapshot(book, 0));
        QVERIFY(trial.isBulkLoading());
        QVERIFY(!trial.userFunctions());
        QCOMPARE(trial.cellValue(0, 9, 9), Calc::Value(123.0));
        Calc::applyCellShift(trial, {0, {{1, 1}, {1, 1}}, Calc::CellShiftKind::InsertDown});
        QCOMPARE(trial.cellValue(0, 9, 9), Calc::Value(123.0));
        QVERIFY(observer->calls.isEmpty());
        QCOMPARE(doc.recoverySnapshot(), before);
    }
    void successfulMovesUpdateReferencesAndRecalculateTheWholeGroupOnce()
    {
        App::SpreadsheetDocument doc;
        seed(doc);
        auto &book = *doc.workbook();
        auto observer = std::make_shared<Observe>();
        observer->complete = [&] {
            return Calc::isBlank(book.cellValue(0, 0, 0)) && Calc::isBlank(book.cellValue(1, 0, 0)) &&
                   book.cellValue(0, 1, 1) == Calc::Value(10.0) && book.cellValue(1, 1, 1) == Calc::Value(11.0);
        };
        book.setUserFunctions(observer);
        book.setCellInput(0, {8, 8}, QStringLiteral("=OBSERVE(A1,Second!A1)"));
        observer->calls.clear();
        QSignalSpy changed(&doc, &App::SpreadsheetDocument::contentChanged);
        int confirms = 0;
        QVERIFY(doc.moveCells({{0, 0}, {0, 0}}, {1, 1}, false, true, Calc::CellShiftKind::InsertDown, [&] {
            ++confirms;
            return true;
        }));
        QCOMPARE(confirms, 1);
        QCOMPARE(changed.size(), 1);
        QCOMPARE(doc.undoStack()->count(), 1);
        QCOMPARE(observer->calls, (QList<bool>{true}));
        for (int s = 0; s < 2; ++s) {
            QCOMPARE(book.cellValue(s, 2, 1), Calc::Value(double(30 + s)));
            QCOMPARE(book.sheetAt(s).cellAt({0, 5})->formula, QStringLiteral("B2*2"));
            QCOMPARE(book.sheetAt(s).cellAt({0, 6})->formula, QStringLiteral("B3*3"));
        }
        doc.undoStack()->undo();
        QCOMPARE(doc.workbook()->cellValue(1, 0, 0), Calc::Value(11.0));
        QCOMPARE(doc.workbook()->cellValue(1, 1, 1), Calc::Value(31.0));
        doc.undoStack()->redo();
        QCOMPARE(doc.workbook()->cellValue(1, 1, 1), Calc::Value(11.0));
        QCOMPARE(doc.activeSheet(), 0);
    }
    void copiedMovesUseEachSheetSourceAndInsertionFormats()
    {
        App::SpreadsheetDocument doc;
        seed(doc);
        auto &book = *doc.workbook();
        Calc::CellStyle bold;
        bold.bold = true;
        const auto id = book.addStyle(bold);
        for (int s = 0; s < 2; ++s)
            book.sheetAt(s).setStyleIdAt({0, 1}, id);
        QVERIFY(doc.insertCells({{1, 1}, {1, 1}}, Calc::CellShiftKind::InsertDown));
        for (int s = 0; s < 2; ++s) {
            QCOMPARE(book.sheetAt(s).styleIdAt({1, 1}), id);
            QCOMPARE(book.cellValue(s, 2, 1), Calc::Value(double(30 + s)));
        }
        doc.undoStack()->undo();
        QVERIFY(doc.moveCells({{0, 0}, {0, 0}}, {1, 1}, true, true, Calc::CellShiftKind::InsertDown));
        QCOMPARE(book.cellValue(0, 1, 1), Calc::Value(10.0));
        QCOMPARE(book.cellValue(1, 1, 1), Calc::Value(11.0));
        QCOMPARE(book.cellValue(1, 0, 0), Calc::Value(11.0));
        QCOMPARE(book.cellValue(1, 2, 1), Calc::Value(31.0));
        QCOMPARE(doc.undoStack()->count(), 1);
    }
    void insertedCopyRequiresDestinationAccessBeforeShifting()
    {
        App::SpreadsheetDocument doc; seed(doc); auto &book=*doc.workbook();
        auto p=book.sheetAt(1).protection(); p.enabled=true; p.insertRows=false; book.sheetAt(1).setProtection(p);
        Calc::ProtectedRange range; range.name=QStringLiteral("Paste target"); range.areas={{{1,1},{1,1}}};
        Calc::setProtectedRangePassword(&range,QStringLiteral("secret")); book.sheetAt(1).setProtectedRanges({range});
        const auto clip=App::captureClip(doc,{{0,0},{0,0}}); const auto before=doc.recoverySnapshot(); int prompts=0;
        doc.editAccess()->setPrompt([&](qint32 sheet,Calc::CellAddr,const QList<int>&) { ++prompts; return sheet==0; });
        QVERIFY(!doc.insertClipCells(clip,{1,1},Calc::CellShiftKind::InsertDown));
        QCOMPARE(prompts,1); QCOMPARE(doc.recoverySnapshot(),before); QCOMPARE(doc.undoStack()->count(),0);
        doc.editAccess()->setPrompt([&](qint32 sheet,Calc::CellAddr,const QList<int>&choices) { return unlock(doc,sheet,choices); });
        QVERIFY(doc.insertClipCells(clip,{1,1},Calc::CellShiftKind::InsertDown));
        QCOMPARE(book.cellValue(1,1,1),Calc::Value(10.0)); QCOMPARE(book.cellValue(1,2,1),Calc::Value(31.0)); QCOMPARE(doc.undoStack()->count(),1);
    }
    void insertedTextKeepsTheInheritedFormat()
    {
        App::SpreadsheetDocument doc;
        seed(doc);
        auto &book = *doc.workbook();
        Calc::CellStyle above;
        above.bold = true;
        above.numberFormat = QStringLiteral("0.00");
        const auto id = book.addStyle(above);
        for (int s = 0; s < 2; ++s)
            book.sheetAt(s).setStyleIdAt({0, 1}, id);
        const auto text = QindaOffice::CalcTransfer::clipFromText(QStringLiteral("99"));
        QVERIFY(!text.formatsKnown);
        QVERIFY(doc.insertClipCells(text, {1, 1}, Calc::CellShiftKind::InsertDown));
        for (int s = 0; s < 2; ++s) {
            QCOMPARE(book.cellValue(s, 1, 1), Calc::Value(99.0));
            QCOMPARE(book.sheetAt(s).styleIdAt({1, 1}), id);
        }
        QCOMPARE(doc.undoStack()->count(), 1);
        doc.undoStack()->undo();
        QCOMPARE(book.cellValue(1, 1, 1), Calc::Value(31.0));
    }
    void aSourceInsideTheShiftFollowsItsOriginalCells()
    {
        App::SpreadsheetDocument doc;
        seed(doc);
        auto &book = *doc.workbook();
        for (int s = 0; s < 2; ++s)
            book.setCellValue(s, {4, 1}, Calc::Value(double(70 + s)));
        QVERIFY(doc.moveCells({{4, 1}, {4, 1}}, {1, 1}, false, true, Calc::CellShiftKind::InsertDown));
        QCOMPARE(book.cellValue(0, 1, 1), Calc::Value(70.0));
        QCOMPARE(book.cellValue(1, 1, 1), Calc::Value(71.0));
        QVERIFY(Calc::isBlank(book.cellValue(1, 5, 1)));
        QCOMPARE(book.cellValue(1, 2, 1), Calc::Value(31.0));
    }
    void spillAnchorsCanMoveButInsertedChildOverwritesRefuse()
    {
        App::SpreadsheetDocument doc;
        seed(doc);
        auto &book = *doc.workbook();
        for (int s = 0; s < 2; ++s)
            book.setCellInput(s, {0, 0}, QStringLiteral("=SEQUENCE(1,2)"));
        QVERIFY(doc.moveCells({{0, 0}, {0, 0}}, {4, 2}, false, true, Calc::CellShiftKind::InsertDown));
        for (int s = 0; s < 2; ++s) {
            QVERIFY(Calc::isBlank(book.cellValue(s, 0, 0)));
            QVERIFY(Calc::isBlank(book.cellValue(s, 0, 1)));
            QCOMPARE(book.cellValue(s, 4, 2), Calc::Value(1.0));
            QCOMPARE(book.cellValue(s, 4, 3), Calc::Value(2.0));
        }
        for (int s = 0; s < 2; ++s)
            book.setCellValue(s, {0, 0}, Calc::Value(55.0));
        const auto before = doc.recoverySnapshot();
        const auto steps = doc.undoStack()->count();
        QVERIFY(!doc.moveCells({{0, 0}, {0, 0}}, {4, 3}, false, true, Calc::CellShiftKind::InsertDown));
        QCOMPARE(doc.recoverySnapshot(), before);
        QCOMPARE(doc.undoStack()->count(), steps);
    }
    void cancellationAndChangedCutConfirmationDoNotWrite()
    {
        App::SpreadsheetDocument doc;
        seed(doc);
        auto &book = *doc.workbook();
        for (int s = 0; s < 2; ++s) {
            auto p = book.sheetAt(s).protection();
            p.enabled = true;
            p.insertRows = false;
            book.sheetAt(s).setProtection(p);
            Calc::ProtectedRange range;
            range.name = QStringLiteral("Move");
            range.areas = {{{0, 0}, {0, 0}}, {{1, 1}, {1, 1}}};
            Calc::setProtectedRangePassword(&range, QStringLiteral("secret"));
            book.sheetAt(s).setProtectedRanges({range});
        }
        bool stable = true;
        doc.editAccess()->setPrompt([&](qint32 s, Calc::CellAddr, const QList<int> &choices) {
            stable &= doc.activeSheet() == 0;
            return s == 0 && unlock(doc, s, choices);
        });
        const auto before = doc.recoverySnapshot();
        int confirms = 0;
        QVERIFY(!doc.moveCells({{0, 0}, {0, 0}}, {1, 1}, false, true, Calc::CellShiftKind::InsertDown, [&] {
            ++confirms;
            return true;
        }));
        QVERIFY(stable);
        QCOMPARE(confirms, 0);
        QCOMPARE(doc.recoverySnapshot(), before);
        QCOMPARE(doc.undoStack()->count(), 0);
        doc.editAccess()->setPrompt(
            [&](qint32 s, Calc::CellAddr, const QList<int> &choices) { return unlock(doc, s, choices); });
        QVERIFY(!doc.moveCells({{0, 0}, {0, 0}}, {1, 1}, false, true, Calc::CellShiftKind::InsertDown,
                               [] { return false; }));
        QCOMPARE(doc.recoverySnapshot(), before);
        QCOMPARE(doc.undoStack()->count(), 0);
    }
    void crossSheetCutConsumesOnceAndRoundTrips()
    {
        Scene scene(QSize(1280, 760));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        seed(*scene.doc);
        scene.doc->setSheetGroup({});
        auto &book = *scene.doc->workbook();
        QVERIFY(App::cutRangeToClipboard(scene.doc, {{0, 0}, {0, 0}}));
        scene.doc->setActiveSheet(1);
        const auto pasted = App::pasteClipboardInto(scene.doc, {{1, 1}, {1, 1}}, {}, Calc::CellShiftKind::InsertDown);
        QVERIFY2(pasted.ok, qPrintable(pasted.refusal));
        QVERIFY(!App::clipboardIsCut());
        QVERIFY(Calc::isBlank(book.cellValue(0, 0, 0)));
        QCOMPARE(book.cellValue(1, 1, 1), Calc::Value(10.0));
        QCOMPARE(book.cellValue(1, 2, 1), Calc::Value(31.0));
        QCOMPARE(scene.doc->undoStack()->count(), 1);
        QTemporaryDir dir;
        const auto path = dir.filePath(QStringLiteral("cut.xlsx"));
        QString error;
        QVERIFY2(scene.doc->save(path, &error), qPrintable(error));
        QQO_VERIFY_XLSX_SCHEMA(path);
        Calc::Workbook back;
        QVERIFY2(Calc::IO::readXlsxFile(path, &back, &error), qPrintable(error));
        QCOMPARE(back.cellValue(0, 0, 5), Calc::Value(20.0));
        scene.doc->undoStack()->undo();
        QCOMPARE(scene.doc->workbook()->cellValue(0, 0, 0), Calc::Value(10.0));
        scene.doc->undoStack()->redo();
        QCOMPARE(scene.doc->workbook()->cellValue(1, 1, 1), Calc::Value(10.0));
    }
    void groupedMoveWindow_data()
    {
        QTest::addColumn<int>("width");
        QTest::newRow("wide") << 1280;
        QTest::newRow("narrow") << 520;
    }
    void groupedMoveWindow()
    {
        QFETCH(int, width);
        Scene scene(QSize(width, 760));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        seed(*scene.doc);
        QVERIFY(scene.doc->moveCells({{0, 0}, {0, 0}}, {1, 1}, false, true, Calc::CellShiftKind::InsertDown));
        scene.grid->setCursorCell(1, 1);
        grab(scene, QStringLiteral("M106-group-block-%1").arg(width));
    }
};
CALC_TEST_MAIN(CalcBlockTransactionsTest)
#include "tst_calc_block_transactions.moc"
