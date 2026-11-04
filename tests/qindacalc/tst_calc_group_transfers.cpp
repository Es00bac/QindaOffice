// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_io/calc_io_schema.h"
#include "calc_paste_support.h"
#include "qindacalc/src/calc_edit_access.h"
#include "xlsx_bridge.h"
#include <QSignalSpy>
using namespace CalcTest;
using namespace CalcTest::M78;
using namespace CalcTest::M106Paste;
namespace
{
void seed(App::SpreadsheetDocument &doc, int count = 2)
{
    auto &book = *doc.workbook();
    while (book.sheetCount() < count)
        book.addSheet(QStringLiteral("Sheet%1").arg(book.sheetCount() + 1));
    for (int s = 0; s < count; ++s) {
        book.setCellValue(s, {0, 0}, Calc::Value(double(s ? 10 : 1)));
        book.setCellValue(s, {1, 0}, Calc::Value(double(s ? 30 : 3)));
        book.setCellValue(s, {1, 1}, Calc::Value(double(50 + s)));
    }
    QList<qint32> group;
    for (int s = 0; s < count; ++s)
        group.append(s);
    doc.setSheetGroup(group);
    doc.undoStack()->clear();
}
void protectedTarget(App::SpreadsheetDocument &doc, int index, const Calc::CellRange &area, bool password)
{
    auto &sheet = doc.workbook()->sheetAt(index);
    auto p = sheet.protection();
    p.enabled = true;
    sheet.setProtection(p);
    Calc::ProtectedRange range;
    range.name = QStringLiteral("Fill target");
    range.areas = {area};
    if (password)
        Calc::setProtectedRangePassword(&range, QStringLiteral("secret"));
    sheet.setProtectedRanges({range});
}
bool unlock(App::SpreadsheetDocument &doc, int index, const QList<int> &choices)
{
    return !choices.isEmpty() && doc.editAccess()
                                     ->unlock(index,
                                              Calc::protectedRangeAccessKey(
                                                  doc.workbook()->sheetAt(index).protectedRanges().at(choices.first())),
                                              QStringLiteral("secret"))
                                     .isEmpty();
}
} // namespace
class GroupTransfersTest : public QObject
{
    Q_OBJECT
  private slots:
    void laterProtectedSheetLeavesAllTargetsUntouched_data()
    {
        QTest::addColumn<int>("command");
        for (int i = 0; i < 6; ++i)
            QTest::newRow(qPrintable(QString::number(i))) << i;
    }
    void laterProtectedSheetLeavesAllTargetsUntouched()
    {
        QFETCH(int, command);
        App::SpreadsheetDocument doc;
        seed(doc, command == 5 ? 3 : 2);
        if (command == 4)
            for (int s = 0; s < 2; ++s) {
                doc.workbook()->setCellValue(s, {0, 0}, Calc::Value(QStringLiteral("one two three four five six")));
                doc.workbook()->setCellValue(s, {1, 0}, Calc::Value());
            }
        const int last = doc.workbook()->sheetCount() - 1;
        auto p = doc.workbook()->sheetAt(last).protection();
        p.enabled = true;
        doc.workbook()->sheetAt(last).setProtection(p);
        const auto before = doc.recoverySnapshot();
        QSignalSpy changed(&doc, &App::SpreadsheetDocument::contentChanged);
        bool ok = false;
        QString error;
        const auto clip = App::captureClip(doc, {{0, 0}, {1, 0}});
        if (command == 0) {
            const auto out = doc.pasteClip(clip, {{1, 1}, {1, 1}}, {});
            ok = out.ok;
            error = out.refusal;
        }
        if (command == 1) {
            const auto out = doc.autoFill({{{0, 0}, {1, 0}}, {{0, 0}, {4, 0}}});
            ok = out.ok;
            error = out.refusal;
        }
        if (command == 2) {
            const auto out = doc.fillDirection({{0, 0}, {4, 0}}, App::FillDirection::Down);
            ok = out.ok;
            error = out.refusal;
        }
        if (command == 3) {
            Calc::SeriesSpec series;
            series.step = 2;
            const auto out = doc.fillSeries({{0, 0}, {4, 0}}, series, false);
            ok = out.ok;
            error = out.refusal;
        }
        if (command == 4)
            ok = doc.justifyCells({{0, 0}, {5, 0}});
        if (command == 5) {
            const auto out = doc.fillAcrossSheets({{0, 0}, {1, 0}}, 0);
            ok = out.ok;
            error = out.refusal;
        }
        QVERIFY(!ok);
        if (command != 4)
            QVERIFY(!error.isEmpty());
        QCOMPARE(doc.recoverySnapshot(), before);
        QCOMPARE(doc.undoStack()->count(), 0);
        QCOMPARE(changed.size(), 0);
        QCOMPARE(doc.activeSheet(), 0);
    }
    void laterSourceAndMergeRefusalsAreAtomic()
    {
        App::SpreadsheetDocument doc;
        seed(doc);
        auto &book = *doc.workbook();
        book.sheetAt(1).addMerge({{2, 0}, {2, 1}});
        auto before = doc.recoverySnapshot();
        const auto out = doc.autoFill({{{0, 0}, {1, 0}}, {{0, 0}, {4, 0}}});
        QVERIFY(!out.ok);
        QVERIFY(out.refusal.contains(QLatin1String("merged")));
        QCOMPARE(doc.recoverySnapshot(), before);
        QCOMPARE(doc.undoStack()->count(), 0);
        book.sheetAt(1).removeMergeAt({2, 0});
        book.setCellValue(1, {0, 0}, Calc::Value(QStringLiteral("not numeric")));
        before = doc.recoverySnapshot();
        Calc::SeriesSpec series;
        series.step = 2;
        const auto refused = doc.fillSeries({{0, 0}, {4, 0}}, series, false);
        QVERIFY(!refused.ok);
        QVERIFY(!refused.refusal.isEmpty());
        QCOMPARE(doc.recoverySnapshot(), before);
        book.setCellValue(0, {0, 0}, Calc::Value(QStringLiteral("alpha beta gamma delta")));
        book.setCellValue(1, {0, 0}, Calc::Value(3.0));
        before = doc.recoverySnapshot();
        QVERIFY(!doc.justifyCells({{0, 0}, {5, 0}}));
        QCOMPARE(doc.recoverySnapshot(), before);
    }
    void passwordCancellationAndInterveningEditsLeaveOriginalCells()
    {
        App::SpreadsheetDocument doc;
        seed(doc);
        for (int s = 0; s < 2; ++s)
            protectedTarget(doc, s, {{2, 0}, {4, 0}}, true);
        bool stable = true;
        int prompts = 0;
        doc.editAccess()->setPrompt([&](qint32 s, Calc::CellAddr, const QList<int> &choices) {
            ++prompts;
            stable &= doc.activeSheet() == 0 && Calc::isBlank(doc.workbook()->cellValue(0, 2, 0));
            return s == 0 && unlock(doc, s, choices);
        });
        const auto before = doc.recoverySnapshot();
        const App::FillRequest request{{{0, 0}, {1, 0}}, {{0, 0}, {4, 0}}};
        const auto rejected = doc.autoFill(request);
        QVERIFY(!rejected.ok);
        QCOMPARE(prompts, 2);
        QVERIFY(stable);
        QCOMPARE(doc.recoverySnapshot(), before);
        QVERIFY(doc.editAccess()->isUnlocked(0, 0));
        QCOMPARE(doc.undoStack()->count(), 0);
        doc.editAccess()->setPrompt([&](qint32 s, Calc::CellAddr, const QList<int> &choices) {
            doc.editWorkbook(
                QStringLiteral("Newer edit"),
                [](Calc::Workbook &book, qint32 *) {
                    book.setCellValue(0, {8, 8}, Calc::Value(22.0));
                    return QString();
                },
                false);
            return unlock(doc, s, choices);
        });
        QVERIFY(!doc.autoFill(request).ok);
        QCOMPARE(doc.workbook()->cellValue(0, 8, 8), Calc::Value(22.0));
        QCOMPARE(doc.undoStack()->count(), 1);
        QVERIFY(Calc::isBlank(doc.workbook()->cellValue(0, 2, 0)));
    }
    void fillsReadLockedSourcesAndCommitDifferentSheetSeriesOnce()
    {
        App::SpreadsheetDocument doc;
        seed(doc);
        for (int s = 0; s < 2; ++s)
            protectedTarget(doc, s, {{2, 0}, {4, 0}}, false);
        QSignalSpy changed(&doc, &App::SpreadsheetDocument::contentChanged);
        const auto result = doc.autoFill({{{0, 0}, {1, 0}}, {{0, 0}, {4, 0}}});
        QVERIFY2(result.ok, qPrintable(result.refusal));
        QCOMPARE(changed.size(), 1);
        QCOMPARE(doc.undoStack()->count(), 1);
        QCOMPARE(doc.workbook()->cellValue(0, 4, 0), Calc::Value(9.0));
        QCOMPARE(doc.workbook()->cellValue(1, 4, 0), Calc::Value(90.0));
        QCOMPARE(doc.workbook()->cellValue(0, 0, 0), Calc::Value(1.0));
        QCOMPARE(doc.workbook()->cellValue(1, 0, 0), Calc::Value(10.0));
        doc.undoStack()->undo();
        QVERIFY(Calc::isBlank(doc.workbook()->cellValue(1, 4, 0)));
        doc.undoStack()->redo();
        QCOMPARE(doc.workbook()->cellValue(1, 4, 0), Calc::Value(90.0));
        QCOMPARE(doc.activeSheet(), 0);
    }
    void formatOnlyFillUsesFormattingPermissionWithoutValueAccess()
    {
        App::SpreadsheetDocument doc;
        seed(doc);
        auto &book = *doc.workbook();
        for (int s = 0; s < 2; ++s) {
            Calc::CellStyle bold;
            bold.bold = true;
            book.sheetAt(s).setStyleIdAt({0, 0}, book.addStyle(bold));
            book.setCellValue(s, {2, 0}, Calc::Value(77.0));
            auto p = book.sheetAt(s).protection();
            p.enabled = true;
            p.formatCells = false;
            book.sheetAt(s).setProtection(p);
        }
        App::FillRequest request{{{0, 0}, {0, 0}}, {{0, 0}, {2, 0}}};
        request.formatsOnly = true;
        const auto out = doc.autoFill(request);
        QVERIFY2(out.ok, qPrintable(out.refusal));
        QCOMPARE(doc.undoStack()->count(), 1);
        for (int s = 0; s < 2; ++s) {
            QCOMPARE(book.cellValue(s, 2, 0), Calc::Value(77.0));
            QVERIFY(book.style(book.sheetAt(s).styleIdAt({2, 0}))->bold);
        }
    }
    void partialTileCommentsAndFillAcrossSurviveSaveAndUndo()
    {
        App::SpreadsheetDocument doc;
        seed(doc, 3);
        auto &book = *doc.workbook();
        auto threads = book.sheetAt(0).threadedComments();
        const auto person = Calc::makeCommentPerson(QStringLiteral("Author"));
        QVERIFY(Calc::addCommentThread(&threads, {0, 0}, person, QStringLiteral("Source one")).isEmpty());
        QVERIFY(Calc::addCommentThread(&threads, {1, 0}, person, QStringLiteral("Source two")).isEmpty());
        book.sheetAt(0).setThreadedComments(threads);
        App::FillRequest request{{{0, 0}, {1, 0}}, {{0, 0}, {4, 0}}};
        request.kind = Calc::FillKind::Copy;
        const auto out = doc.autoFill(request);
        QVERIFY2(out.ok, qPrintable(out.refusal));
        QCOMPARE(book.sheetAt(0).threadedComments().comments.size(), 5); // full tile plus partial tile retained
        QVERIFY(Calc::validateCommentThreads(book.sheetAt(0).threadedComments()).isEmpty());
        const auto across = doc.fillAcrossSheets({{0, 0}, {4, 0}}, 0);
        QVERIFY2(across.ok, qPrintable(across.refusal));
        QCOMPARE(book.sheetAt(1).threadedComments().comments.size(), 5);
        QCOMPARE(book.sheetAt(2).threadedComments().comments.size(), 5);
        const auto firstId = book.sheetAt(1).threadedComments().comments.first().id;
        QVERIFY(firstId != book.sheetAt(2).threadedComments().comments.first().id);
        QTemporaryDir dir;
        QString error;
        const auto file = dir.filePath(QStringLiteral("group.xlsx"));
        QVERIFY2(doc.save(file, &error), qPrintable(error));
        QQO_VERIFY_XLSX_SCHEMA(file);
        Calc::Workbook back;
        QVERIFY2(Calc::IO::readXlsxFile(file, &back, &error), qPrintable(error));
        QCOMPARE(back.sheetAt(1).threadedComments().comments.first().id, firstId);
        QVERIFY(doc.fillAcrossSheets({{0, 0}, {4, 0}}, 0).ok);
        QVERIFY(book.sheetAt(1).threadedComments().comments.first().id != firstId);
        QVERIFY2(doc.save(file, &error), qPrintable(error));
        QQO_VERIFY_XLSX_SCHEMA(file);
        doc.undoStack()->undo();
        QCOMPARE(doc.workbook()->sheetAt(1).threadedComments().comments.first().id, firstId);
    }
    void groupedFillInRealWindow_data()
    {
        QTest::addColumn<int>("width");
        QTest::newRow("wide") << 1280;
        QTest::newRow("narrow") << 520;
    }
    void groupedFillInRealWindow()
    {
        QFETCH(int, width);
        Scene scene(QSize(width, 760));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        seed(*scene.doc);
        const auto out = scene.doc->autoFill({{{0, 0}, {1, 0}}, {{0, 0}, {4, 0}}});
        QVERIFY2(out.ok, qPrintable(out.refusal));
        scene.grid->setSelectionAreas({{{0, 0}, {4, 0}}});
        grab(scene, QStringLiteral("M106-group-fill-%1").arg(width));
    }
};
CALC_TEST_MAIN(GroupTransfersTest)
#include "tst_calc_group_transfers.moc"
