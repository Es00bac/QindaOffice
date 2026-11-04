// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_m78_support.h"
#include "qindacalc/src/calc_edit_access.h"
#include <QSignalSpy>
using namespace CalcTest;
using namespace CalcTest::M78;
namespace Calc = QindaOffice::Calc;
namespace App = QindaOffice::Apps::QindaCalc;
namespace
{
void seed(App::SpreadsheetDocument &doc, bool protectBoth = false)
{
    auto &book = *doc.workbook();
    book.addSheet(QStringLiteral("Second"));
    for (int s = 0; s < 2; ++s) {
        book.setCellValue(s, {0, 0}, Calc::Value(double(10 * (s + 1))));
        book.sheetAt(s).setCommentAt({0, 0}, {QStringLiteral("Author"), QStringLiteral("Keep this note")});
        if (s == 1 || protectBoth) {
            Calc::ProtectedRange range;
            range.name = QStringLiteral("Input");
            range.areas = {{{0, 0}, {0, 0}}};
            Calc::setProtectedRangePassword(&range, QStringLiteral("secret"));
            book.sheetAt(s).setProtectedRanges({range});
            auto p = book.sheetAt(s).protection();
            p.enabled = true;
            book.sheetAt(s).setProtection(p);
        }
    }
    doc.setSheetGroup({0, 1});
    doc.undoStack()->clear();
}
bool unlock(App::SpreadsheetDocument &doc, int sheet, const QList<int> &choices)
{
    return !choices.isEmpty() && doc.editAccess()
                                     ->unlock(sheet,
                                              Calc::protectedRangeAccessKey(
                                                  doc.workbook()->sheetAt(sheet).protectedRanges().at(choices.first())),
                                              QStringLiteral("secret"))
                                     .isEmpty();
}
class Observe final : public Calc::UserFunctionProvider
{
  public:
    QList<bool> observations;
    std::function<bool()> completed;
    bool hasFunction(const QString &name) const override { return name == QLatin1String("OBSERVE"); }
    bool isVolatile(const QString &) const override { return false; }
    Calc::Arg call(const QString &, const QVector<Calc::Arg> &, const Calc::EvalContext &) override
    {
        observations.append(completed());
        return Calc::Value(42.0);
    }
};
} // namespace
class CalcGroupTransactionsTest : public QObject
{
    Q_OBJECT
  private slots:
    void laterSheetRefusalIsAtomic_data()
    {
        QTest::addColumn<int>("command");
        for (int i = 0; i < 9; ++i)
            QTest::newRow(qPrintable(QString::number(i))) << i;
    }
    void laterSheetRefusalIsAtomic()
    {
        QFETCH(int, command);
        App::SpreadsheetDocument doc;
        seed(doc);
        const auto before = doc.recoverySnapshot();
        QSignalSpy changed(&doc, &App::SpreadsheetDocument::contentChanged);
        QSignalSpy denied(&doc, &App::SpreadsheetDocument::editRefused);
        App::StylePatch patch;
        patch.bold = true;
        App::BorderPlan border;
        border.clearAll = true;
        const QList<Calc::CellRange> areas{{{0, 0}, {0, 0}}, {{2, 2}, {3, 3}}};
        switch (command) {
        case 0:
            doc.applyInput({0, 0}, QStringLiteral("99"));
            break;
        case 1:
            doc.applyInputs({{{0, 0}, QStringLiteral("99")}, {{2, 2}, QStringLiteral("8")}}, QStringLiteral("Batch"));
            break;
        case 2:
            doc.clearAreas(areas, App::ClearWhat::Contents);
            break;
        case 3:
            doc.clearAreas(areas, App::ClearWhat::All);
            break;
        case 4:
            doc.clearAreas(areas, App::ClearWhat::Notes);
            break;
        case 5:
            doc.restyleAreas(areas, patch, QStringLiteral("Bold"));
            break;
        case 6:
            doc.applyBordersAreas(areas, border, QStringLiteral("Border"));
            break;
        case 7:
            doc.setColumnWidths({0, 2}, 180);
            break;
        case 8:
            doc.setRowHeights({0, 2}, 40);
            break;
        }
        QCOMPARE(doc.recoverySnapshot(), before);
        QCOMPARE(doc.undoStack()->count(), 0);
        QCOMPARE(changed.size(), 0);
        QVERIFY(!denied.isEmpty());
        QVERIFY(!doc.isDirty());
        QCOMPARE(doc.activeSheet(), 0);
    }
    void laterPasswordCancellationKeepsEarlierGrantButNoEdits()
    {
        App::SpreadsheetDocument doc;
        seed(doc, true);
        int prompts = 0;
        bool viewStable = true, untouched = true;
        doc.editAccess()->setPrompt([&](qint32 s, Calc::CellAddr, const QList<int> &choices) {
            ++prompts;
            viewStable &= doc.activeSheet() == 0;
            untouched &= doc.workbook()->cellValue(0, 0, 0) == Calc::Value(10.0) &&
                         doc.workbook()->cellValue(1, 0, 0) == Calc::Value(20.0);
            return s == 0 && unlock(doc, s, choices);
        });
        const auto before = doc.recoverySnapshot();
        doc.applyInput({0, 0}, QStringLiteral("99"));
        QCOMPARE(prompts, 2);
        QVERIFY(viewStable && untouched);
        QCOMPARE(doc.recoverySnapshot(), before);
        QCOMPARE(doc.undoStack()->count(), 0);
        QVERIFY(doc.editAccess()->isUnlocked(0, 0));
        QVERIFY(!doc.editAccess()->isUnlocked(1, 0));
        doc.editAccess()->setPrompt(
            [&](qint32 s, Calc::CellAddr, const QList<int> &choices) { return unlock(doc, s, choices); });
        QSignalSpy changed(&doc, &App::SpreadsheetDocument::contentChanged);
        doc.applyInput({0, 0}, QStringLiteral("99"));
        QCOMPARE(changed.size(), 1);
        QCOMPARE(doc.undoStack()->count(), 1);
        QCOMPARE(doc.workbook()->cellValue(0, 0, 0), Calc::Value(99.0));
        QCOMPARE(doc.workbook()->cellValue(1, 0, 0), Calc::Value(99.0));
        doc.undoStack()->undo();
        QCOMPARE(doc.workbook()->cellValue(0, 0, 0), Calc::Value(10.0));
        QCOMPARE(doc.workbook()->cellValue(1, 0, 0), Calc::Value(20.0));
        doc.undoStack()->redo();
        QCOMPARE(doc.workbook()->cellValue(1, 0, 0), Calc::Value(99.0));
        QCOMPARE(doc.activeSheet(), 0);
    }
    void promptEditsAndGroupChangesAbortThePendingPlan()
    {
        App::SpreadsheetDocument doc;
        seed(doc);
        doc.editAccess()->setPrompt([&](qint32 s, Calc::CellAddr, const QList<int> &choices) {
            doc.editWorkbook(
                QStringLiteral("Intervening"),
                [](Calc::Workbook &book, qint32 *) {
                    book.setCellValue(0, {3, 3}, Calc::Value(8.0));
                    return QString();
                },
                false);
            return unlock(doc, s, choices);
        });
        doc.applyInput({0, 0}, QStringLiteral("99"));
        QCOMPARE(doc.workbook()->cellValue(0, 0, 0), Calc::Value(10.0));
        QCOMPARE(doc.workbook()->cellValue(1, 0, 0), Calc::Value(20.0));
        QCOMPARE(doc.workbook()->cellValue(0, 3, 3), Calc::Value(8.0));
        QCOMPARE(doc.undoStack()->count(), 1);
        doc.editAccess()->relock();
        doc.editAccess()->setPrompt([&](qint32 s, Calc::CellAddr, const QList<int> &choices) {
            doc.setSheetGroup({});
            return unlock(doc, s, choices);
        });
        doc.applyInput({0, 0}, QStringLiteral("99"));
        QCOMPARE(doc.workbook()->cellValue(0, 0, 0), Calc::Value(10.0));
        QCOMPARE(doc.undoStack()->count(), 1);
        QVERIFY(!doc.isGrouped());
    }
    void laterValidationAndArrayRefusalPrecedeAllWrites()
    {
        App::SpreadsheetDocument doc;
        seed(doc);
        doc.workbook()->sheetAt(1).setProtection({});
        Calc::ValidationRule rule;
        rule.range = {{0, 0}, {0, 0}};
        rule.min = 1;
        rule.max = 10;
        rule.showError = true;
        doc.workbook()->sheetAt(1).setValidations({rule});
        QSignalSpy rejected(&doc, &App::SpreadsheetDocument::inputRejected);
        doc.applyInput({0, 0}, QStringLiteral("99"));
        QCOMPARE(rejected.size(), 1);
        QCOMPARE(doc.undoStack()->count(), 0);
        QCOMPARE(doc.workbook()->cellValue(0, 0, 0), Calc::Value(10.0));
        doc.workbook()->setCellInput(1, {0, 0}, QStringLiteral("=20"));
        auto &sheet = doc.workbook()->sheetAt(1);
        auto cells = sheet.cells();
        cells[Calc::CellAddr{0, 0}.key()].arrayRange = {{0, 0}, {1, 0}};
        sheet.replaceContents(cells, sheet.styleIds(), sheet.columnWidths(), sheet.rowHeights(), sheet.merges());
        const auto before = doc.recoverySnapshot();
        doc.clearAreas({{{0, 0}, {0, 0}}}, App::ClearWhat::Contents);
        QCOMPARE(doc.recoverySnapshot(), before);
        QCOMPARE(doc.undoStack()->count(), 0);
    }
    void functionsSeeTheCompleteGroupOnce()
    {
        App::SpreadsheetDocument doc;
        seed(doc);
        doc.workbook()->sheetAt(1).setProtection({});
        auto observer = std::make_shared<Observe>();
        observer->completed = [&] {
            return doc.workbook()->cellValue(0, 0, 0) == Calc::Value(99.0) &&
                   doc.workbook()->cellValue(1, 0, 0) == Calc::Value(99.0);
        };
        doc.workbook()->setUserFunctions(observer);
        doc.workbook()->setCellInput(0, {0, 1}, QStringLiteral("=OBSERVE(A1,Second!A1)"));
        observer->observations.clear();
        doc.applyInput({0, 0}, QStringLiteral("99"));
        QCOMPARE(observer->observations, (QList<bool>{true}));
        for (int s = 0; s < 2; ++s) {
            Calc::PivotTable pivot;
            pivot.extent = {{0, 0}, {0, 0}};
            doc.workbook()->sheetAt(s).setPivots({pivot});
        }
        observer->observations.clear();
        observer->completed = [&] {
            return Calc::isBlank(doc.workbook()->cellValue(0, 0, 0)) &&
                   Calc::isBlank(doc.workbook()->cellValue(1, 0, 0));
        };
        doc.clearAreas({{{0, 0}, {0, 0}}}, App::ClearWhat::Contents);
        QCOMPARE(observer->observations, (QList<bool>{true}));
        QVERIFY(doc.workbook()->sheetAt(0).pivots().isEmpty());
        QVERIFY(doc.workbook()->sheetAt(1).pivots().isEmpty());
    }
    void wholeLineFormattingAndSparseClearingKeepOneUndo()
    {
        App::SpreadsheetDocument doc;
        seed(doc);
        doc.workbook()->sheetAt(1).setProtection({});
        App::StylePatch patch;
        patch.bold = true;
        doc.restyleAreas({{{2, 0}, {2, 0}}, {{5, 0}, {5, 0}}}, patch, QStringLiteral("Rows"), Calc::LineKind::Rows);
        for (int s = 0; s < 2; ++s)
            QVERIFY(doc.workbook()->style(doc.workbook()->sheetAt(s).styleIdAt({5, 15000}))->bold);
        QCOMPARE(doc.undoStack()->count(), 1);
        doc.undoStack()->undo();
        for (int s = 0; s < 2; ++s)
            QVERIFY(!doc.workbook()->style(doc.workbook()->sheetAt(s).styleIdAt({5, 15000}))->bold);
        doc.undoStack()->redo();
        for (int s = 0; s < 2; ++s)
            doc.workbook()->setCellValue(s, {900000, 15000}, Calc::Value(5.0));
        doc.clearAreas({{{0, 0}, {Calc::Sheet::kMaxRows - 1, Calc::Sheet::kMaxCols - 1}}}, App::ClearWhat::All);
        QCOMPARE(doc.undoStack()->count(), 2);
        for (int s = 0; s < 2; ++s) {
            QVERIFY(Calc::isBlank(doc.workbook()->cellValue(s, 900000, 15000)));
            QVERIFY(doc.workbook()->sheetAt(s).rowStyleIds().isEmpty());
        }
        doc.undoStack()->undo();
        QCOMPARE(doc.workbook()->cellValue(1, 900000, 15000), Calc::Value(5.0));
    }
    void cancelledGroupInRealWindow_data()
    {
        QTest::addColumn<int>("width");
        QTest::newRow("wide") << 1280;
        QTest::newRow("narrow") << 520;
    }
    void cancelledGroupInRealWindow()
    {
        QFETCH(int, width);
        Scene scene(QSize(width, 760));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        seed(*scene.doc);
        scene.doc->editAccess()->setPrompt([](qint32, Calc::CellAddr, const QList<int> &) { return false; });
        scene.doc->applyInput({0, 0}, QStringLiteral("99"));
        QCOMPARE(scene.doc->workbook()->cellValue(0, 0, 0), Calc::Value(10.0));
        QCOMPARE(scene.doc->activeSheet(), 0);
        grab(scene, QStringLiteral("M106-group-cancel-%1").arg(width));
    }
};
CALC_TEST_MAIN(CalcGroupTransactionsTest)
#include "tst_calc_group_transactions.moc"
