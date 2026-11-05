// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_m78_support.h"
#include "qindacalc/src/calc_quick_analysis.h"
#include "xlsx_bridge.h"
#include "calc_io/calc_io_schema.h"
#include <QPainter>
#include <QUndoStack>
using namespace CalcTest;
using namespace CalcTest::M78;
using namespace QindaOffice::Apps::QindaCalc;
namespace Calc = QindaOffice::Calc;
namespace {
void data(Scene &scene)
{
    scene.doc->applyInputs({{{0, 0}, QStringLiteral("10")}, {{0, 1}, QStringLiteral("30")},
                           {{1, 0}, QStringLiteral("20")}, {{1, 1}, QStringLiteral("40")}}, QStringLiteral("Fixture"));
    scene.grid->setCursorCell(0, 0); scene.grid->setCursorCell(1, 1, true);
}
QImage render(SpreadsheetItem *grid)
{
    QImage image(qCeil(grid->width()), qCeil(grid->height()), QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent); QPainter painter(&image); static_cast<QQuickPaintedItem *>(grid)->paint(&painter); return image;
}
class CountingFunctions final : public Calc::UserFunctionProvider {
public:
    int calls = 0;
    bool hasFunction(const QString &name) const override { return name == u"COUNTED"; }
    bool isVolatile(const QString &) const override { return false; }
    Calc::Arg call(const QString &, const QVector<Calc::Arg> &, const Calc::EvalContext &) override { ++calls; return Calc::Value(27.0); }
};
}
class CalcQuickAnalysisUiTest : public QObject {
    Q_OBJECT
private slots:
    void init() { QTest::failOnWarning(QRegularExpression(QStringLiteral(".*QuickAnalysisPopover.*(TypeError|ReferenceError).*"))); }
    void drawingSelectionDoesNotAnalyzeLatentCells()
    {
        Scene scene; QVERIFY2(scene.ready(), qPrintable(scene.error)); data(scene);
        const auto id = scene.doc->insertShape(QStringLiteral("rect"), false, 3, 3); QVERIFY(!id.isNull());
        auto *tools = scene.host.quickAnalysis(); QVERIFY(tools->available());
        scene.grid->selectShape(id); QVERIFY(!tools->available());
        const auto before = scene.doc->recoverySnapshot(); const int undo = scene.doc->undoStack()->index();
        QVERIFY(!tools->apply(QStringLiteral("calcQuickSumBelow")).isEmpty());
        QCOMPARE(scene.doc->recoverySnapshot(), before); QCOMPARE(scene.doc->undoStack()->index(), undo);
        scene.grid->selectShape({}); QVERIFY(tools->available());
    }
    void totalsComputeBothDirectionsAndPercentFormattingIsOneUndo()
    {
        Scene scene; QVERIFY2(scene.ready(), qPrintable(scene.error)); data(scene);
        auto *tools = scene.host.quickAnalysis(); auto *book = scene.doc->workbook();
        const int before = scene.doc->undoStack()->index();
        QVERIFY(tools->apply(QStringLiteral("calcQuickSumBelow")).isEmpty());
        QCOMPARE(book->cellValue(0, 2, 0), Calc::Value(30.0)); QCOMPARE(book->cellValue(0, 2, 1), Calc::Value(70.0));
        QCOMPARE(scene.doc->undoStack()->index(), before + 1); scene.doc->undoStack()->undo();
        QVERIFY(tools->apply(QStringLiteral("calcQuickAverageRight")).isEmpty());
        QCOMPARE(book->cellValue(0, 0, 2), Calc::Value(20.0)); QCOMPARE(book->cellValue(0, 1, 2), Calc::Value(30.0));
        scene.doc->undoStack()->undo();
        QVERIFY(tools->apply(QStringLiteral("calcQuickPercentBelow")).isEmpty());
        QCOMPARE(book->cellValue(0, 2, 0), Calc::Value(0.3)); QCOMPARE(book->cellValue(0, 2, 1), Calc::Value(0.7));
        QCOMPARE(book->style(book->sheetAt(0).styleIdAt({2, 0}))->numberFormat, QStringLiteral("0.00%"));
        QCOMPARE(scene.doc->undoStack()->index(), before + 1); scene.doc->undoStack()->undo();
        QVERIFY(Calc::isBlank(book->cellValue(0, 2, 0))); QCOMPARE(book->sheetAt(0).styleIdAt({2, 0}), 0);
        QVERIFY(tools->apply(QStringLiteral("calcQuickRunningRight")).isEmpty());
        QCOMPARE(book->cellValue(0, 0, 2), Calc::Value(40.0)); QCOMPARE(book->cellValue(0, 1, 2), Calc::Value(100.0));
    }
    void occupiedMergedAndProtectedDestinationsRefuseWithoutPartialWrites()
    {
        Scene scene; QVERIFY2(scene.ready(), qPrintable(scene.error)); data(scene);
        auto *tools = scene.host.quickAnalysis(); auto *book = scene.doc->workbook();
        scene.doc->applyInput({2, 1}, QStringLiteral("Keep me")); const int before = scene.doc->undoStack()->index();
        QVERIFY(!tools->apply(QStringLiteral("calcQuickSumBelow")).isEmpty());
        QCOMPARE(scene.doc->undoStack()->index(), before); QVERIFY(Calc::isBlank(book->cellValue(0, 2, 0)));
        QCOMPARE(book->cellValue(0, 2, 1), Calc::Value(QStringLiteral("Keep me")));
        scene.doc->undoStack()->undo();
        book->sheetAt(0).addMerge({{2, 0}, {2, 1}});
        QVERIFY(!tools->apply(QStringLiteral("calcQuickSumBelow")).isEmpty()); QVERIFY(Calc::isBlank(book->cellValue(0, 2, 0)));
        book->sheetAt(0).clearMerges();
        StylePatch unlock; unlock.locked = false;
        scene.doc->restyleRange({{2, 0}, {2, 1}}, unlock, QStringLiteral("Unlock output"));
        const auto originalStyle = book->sheetAt(0).styleIdAt({2, 0});
        Calc::SheetProtection protection; protection.enabled = true; book->sheetAt(0).setProtection(protection);
        const int protectedUndo = scene.doc->undoStack()->index();
        QVERIFY(!tools->apply(QStringLiteral("calcQuickPercentBelow")).isEmpty());
        QCOMPARE(scene.doc->undoStack()->index(), protectedUndo);
        QVERIFY(Calc::isBlank(book->cellValue(0, 2, 0))); QCOMPARE(book->sheetAt(0).styleIdAt({2, 0}), originalStyle);
        // The same unlocked output permits content-only totals: the rejected
        // percent command was specifically blocked by format protection.
        QVERIFY(tools->apply(QStringLiteral("calcQuickSumBelow")).isEmpty());
        QCOMPARE(book->cellValue(0, 2, 0), Calc::Value(30.0));
    }
    void previewPaintsWithoutMutatingDocumentOrCallingLiveUserFunctions()
    {
        Scene scene; QVERIFY2(scene.ready(), qPrintable(scene.error)); QVERIFY(QTest::qWaitForWindowExposed(scene.window)); data(scene);
        auto provider = std::make_shared<CountingFunctions>(); scene.doc->workbook()->setUserFunctions(provider);
        scene.doc->applyInput({0, 0}, QStringLiteral("=COUNTED()"));
        QVERIFY(provider->calls > 0); const int calls = provider->calls;
        const auto snapshot = scene.doc->recoverySnapshot(); const int undo = scene.doc->undoStack()->index();
        const auto original = render(scene.grid); auto *tools = scene.host.quickAnalysis();
        QVERIFY(tools->preview(QStringLiteral("calcQuickColorScale")).isEmpty());
        QVERIFY(scene.grid->hasVisualPreview()); QCOMPARE(scene.grid->document(), scene.doc);
        QVERIFY(render(scene.grid) != original); QCOMPARE(provider->calls, calls);
        QCOMPARE(scene.doc->recoverySnapshot(), snapshot); QCOMPARE(scene.doc->undoStack()->index(), undo);
        tools->clearPreview(); QVERIFY(!scene.grid->hasVisualPreview()); QCOMPARE(render(scene.grid), original);
        QVERIFY(tools->preview(QStringLiteral("calcQuickSumBelow")).isEmpty()); QCOMPARE(provider->calls, calls);
        scene.doc->applyInput({4, 0}, QStringLiteral("8")); QVERIFY(!scene.grid->hasVisualPreview());
    }
    void nativeFormattingChartsTablesAndSparklinesSurviveSave()
    {
        Scene scene; QVERIFY2(scene.ready(), qPrintable(scene.error)); data(scene);
        auto *tools = scene.host.quickAnalysis(); auto *book = scene.doc->workbook();
        QVERIFY(tools->apply(QStringLiteral("calcQuickDataBars")).isEmpty()); QCOMPARE(book->sheetAt(0).condFormats().size(), 1);
        QVERIFY(tools->apply(QStringLiteral("calcQuickColumn")).isEmpty()); QCOMPARE(book->charts.size(), 1);
        QVERIFY(tools->apply(QStringLiteral("calcQuickSparkLine")).isEmpty()); QCOMPARE(book->sheetAt(0).sparklineGroups().size(), 1);
        QVERIFY(tools->apply(QStringLiteral("calcQuickTable")).isEmpty()); QCOMPARE(book->sheetAt(0).tables().size(), 1);
        QTemporaryDir directory; const auto path = directory.filePath(QStringLiteral("analysis.xlsx")); QString error;
        QVERIFY2(scene.doc->save(path, &error), qPrintable(error)); QQO_VERIFY_XLSX_SCHEMA(path);
        Calc::Workbook opened; QVERIFY2(Calc::IO::readXlsxFile(path, &opened, &error), qPrintable(error));
        QCOMPARE(opened.sheetAt(0).condFormats().size(), 1); QCOMPARE(opened.charts.size(), 1);
        QCOMPARE(opened.sheetAt(0).sparklineGroups().size(), 1); QCOMPARE(opened.sheetAt(0).tables().size(), 1);
    }
    void choicesFollowTextAndNumericData()
    {
        Scene scene; QVERIFY2(scene.ready(), qPrintable(scene.error));
        scene.doc->applyInputs({{{0, 0}, QStringLiteral("Alpha")}, {{1, 0}, QStringLiteral("Beta")}}, QStringLiteral("Text fixture"));
        scene.grid->setCursorCell(0, 0); scene.grid->setCursorCell(1, 0, true);
        auto groups = scene.host.quickAnalysis()->groups();
        const auto formatting = groups.first().toMap().value(QStringLiteral("actions")).toList();
        QVERIFY(formatting.contains(QStringLiteral("calcQuickDuplicates"))); QVERIFY(!formatting.contains(QStringLiteral("calcQuickDataBars")));
        for (int row = 0; row < 6; ++row) scene.doc->applyInput({row, 0}, QString::number(row + 1));
        scene.grid->setCursorCell(0, 0); scene.grid->setCursorCell(5, 0, true);
        groups = scene.host.quickAnalysis()->groups();
        const auto charts = groups.at(1).toMap().value(QStringLiteral("actions")).toList();
        QVERIFY(charts.contains(QStringLiteral("calcQuickHistogram"))); QVERIFY(charts.contains(QStringLiteral("calcQuickBoxWhisker")));
        QVERIFY(groups.first().toMap().value(QStringLiteral("actions")).toList().contains(QStringLiteral("calcQuickDataBars")));
    }
    void menuButtonPopoverAndEveryCategoryAtBothWidths()
    {
        for (int width : {1280, 520}) {
            Scene scene(QSize(width, 1000)); QVERIFY2(scene.ready(), qPrintable(scene.error)); QVERIFY(QTest::qWaitForWindowExposed(scene.window)); data(scene);
            auto *button = scene.item(QStringLiteral("quickAnalysisButton")); QVERIFY(button); QTRY_VERIFY(button->isVisible());
            trigger(scene, ActionId::kCalcQuickAnalysis); QVERIFY(dialogOpened(scene, "quickAnalysisPopover"));
            auto *group = scene.window->findChild<QObject *>(QStringLiteral("quickAnalysisGroup")); QVERIFY(group);
            for (int i = 0; i < 5; ++i) {
                QVERIFY(group->setProperty("currentIndex", i)); QTest::qWait(50);
                if (i == 0 || i == 2) grab(scene, QStringLiteral("M113_quick_%1_%2").arg(i == 0 ? "formatting" : "totals").arg(width));
                const auto choices = scene.host.quickAnalysis()->groups().at(i).toMap().value(QStringLiteral("actions")).toList();
                for (const auto &choice : choices) {
                    const auto name = QStringLiteral("quickAnalysis_") + choice.toString();
                    // Repeater delegates belong to the visual tree; QObject
                    // parenting can remain with the delegate component.
                    QTRY_VERIFY2(scene.item(name) && scene.item(name)->isVisible(), qPrintable(choice.toString()));
                    auto *item = scene.item(name);
                    const auto position = item->mapToScene(QPointF());
                    auto *panel = scene.window->findChild<QObject *>(QStringLiteral("quickAnalysisPopover")); QVERIFY(panel);
                    const qreal right = panel->property("x").toReal() + panel->property("width").toReal();
                    const qreal bottom = panel->property("y").toReal() + panel->property("height").toReal();
                    QVERIFY2(position.x() >= panel->property("x").toReal() - 1 && position.x() + item->width() <= right + 1,
                             qPrintable(QStringLiteral("%1 extends horizontally beyond the popover").arg(choice.toString())));
                    QVERIFY2(position.y() >= panel->property("y").toReal() - 1 && position.y() + item->height() <= bottom + 1,
                             qPrintable(QStringLiteral("%1 extends vertically beyond the popover").arg(choice.toString())));
                }
                if (i == 0) {
                    QVERIFY(scene.host.quickAnalysis()->preview(QStringLiteral("calcQuickColorScale")).isEmpty());
                    grab(scene, QStringLiteral("M113_quick_preview_%1").arg(width));
                    scene.host.quickAnalysis()->clearPreview();
                }
            }
            auto *panel = scene.window->findChild<QObject *>(QStringLiteral("quickAnalysisPopover")); QVERIFY(panel);
            QVERIFY(QMetaObject::invokeMethod(panel, "close")); QVERIFY(dialogClosed(scene, "quickAnalysisPopover"));
            QVERIFY(!scene.grid->hasVisualPreview());
            scene.grid->setCursorCell(0, 0); QVERIFY(!scene.host.quickAnalysis()->available());
            QVERIFY(!scene.host.actions()->entry(QString::fromLatin1(ActionId::kCalcQuickAnalysis))->isEnabled());
        }
    }
};
CALC_TEST_MAIN(CalcQuickAnalysisUiTest)
#include "tst_calc_quick_analysis_ui.moc"
