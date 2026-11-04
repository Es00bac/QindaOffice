// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_m78_support.h"
#include "qindacalc/src/calc_recovery.h"
#include "qindacalc/src/calc_review.h"
#include "qindacalc/src/calc_accessibility.h"
#include "chart_data.h"
#include "number_format.h"
#include "table_options.h"
#include <QBuffer>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QUndoStack>
using namespace CalcTest;
using namespace CalcTest::M78;
namespace Calc = QindaOffice::Calc;
namespace App = QindaOffice::Apps::QindaCalc;
namespace {
App::CalcAccessibility *checker(Scene &scene) { return scene.host.review()->accessibility(); }
bool choose(Scene &scene, App::AccessibilityRule rule, const QString &cell = {})
{
    const auto issues = checker(scene)->state().value(QStringLiteral("issues")).toList();
    for (int i = 0; i < issues.size(); ++i) {
        const auto item = issues.at(i).toMap();
        if (item.value(QStringLiteral("rule")).toInt() != int(rule) || (!cell.isEmpty() && item.value(QStringLiteral("cell")).toString() != cell)) continue;
        checker(scene)->selectIssue(i);
        return true;
    }
    return false;
}
QString apply(Scene &scene, const QVariantMap &draft = {}) { return checker(scene)->runCommand(QString::fromLatin1(ActionId::kCalcAccessibilityApply), draft); }
Calc::ImageSpec picture()
{
    QImage image(2, 2, QImage::Format_RGB32);
    image.fill(Qt::white);
    QByteArray bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, "PNG");
    Calc::ImageSpec spec;
    spec.bytes = QSharedPointer<const QByteArray>::create(bytes);
    spec.anchorRow = 3;
    spec.anchorCol = 3;
    spec.widthPx = spec.heightPx = 20;
    spec.info = {QStringLiteral("Map"), QStringLiteral("Regional offices"), QStringLiteral("North and South offices."), false, true, false};
    return spec;
}
void populate(Scene &scene)
{
    type(scene, 0, 0, QStringLiteral("Region"));
    type(scene, 0, 1, QStringLiteral("Sales"));
    type(scene, 1, 0, QStringLiteral("North"));
    type(scene, 1, 1, QStringLiteral("10"));
    scene.doc->editWorkbook(QStringLiteral("Add accessible objects"), [&](Calc::Workbook &book, qint32 *) {
        book.images.append(picture());
        const Calc::CellRange range{{0, 0}, {1, 1}};
        auto chart = Calc::makeChart(book, QStringLiteral("column.clustered"), 0, range,
            Calc::guessChartLayout(book, 0, range, QStringLiteral("column.clustered")), QStringLiteral("Sales"), 5, 0);
        chart.info = {QStringLiteral("Sales comparison"), {}, QStringLiteral("North has sales of ten."), false, true, false};
        book.charts.append(chart);
        return QString();
    }, false);
}
QByteArray oldMetadataPayload(const App::SpreadsheetDocument &doc)
{
    auto root = QJsonDocument::fromJson(App::snapshotToJson(App::takeSnapshot(*doc.workbook(), doc.activeSheet()))).object();
    for (const auto &key : {QStringLiteral("images"), QStringLiteral("charts")}) {
        auto objects = root.value(key).toArray();
        for (int i = 0; i < objects.size(); ++i) {
            auto object = objects.at(i).toObject();
            object.remove(QStringLiteral("info"));
            object.remove(QStringLiteral("sourceSheet"));
            object.remove(QStringLiteral("sourceObject"));
            objects[i] = object;
        }
        root.insert(key, objects);
    }
    return QJsonDocument(root).toJson(QJsonDocument::Compact);
}
}
class CalcAccessibilityUiTest : public QObject {
    Q_OBJECT
private slots:
    void drawingMetadataSurvivesUndoAndNativeRecovery()
    {
        Scene scene;
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        populate(scene);
        const auto imageInfo = scene.doc->workbook()->images.first().info;
        const auto chartInfo = scene.doc->workbook()->charts.first().info;
        scene.doc->editWorkbook(QStringLiteral("Edit alt text"), [](Calc::Workbook &book, qint32 *) {
            auto &image = book.images.first().info;
            image.title.clear();
            image.description.clear();
            image.decorative = true;
            image.edited = true;
            book.charts.first().info.description = QStringLiteral("Corrected chart description");
            book.charts.first().info.edited = true;
            return QString();
        }, false);
        scene.doc->undoStack()->undo();
        QVERIFY(scene.doc->workbook()->images.first().info == imageInfo);
        QVERIFY(scene.doc->workbook()->charts.first().info == chartInfo);
        scene.doc->undoStack()->redo();
        const auto editedImage = scene.doc->workbook()->images.first().info;
        const auto editedChart = scene.doc->workbook()->charts.first().info;
        App::SpreadsheetDocument recovered;
        QString error;
        QVERIFY2(recovered.loadRecovery(scene.doc->recoverySnapshot(), &error), qPrintable(error));
        QVERIFY(recovered.workbook()->images.first().info == editedImage);
        QVERIFY(recovered.workbook()->charts.first().info == editedChart);
        QVERIFY(recovered.workbook()->images.first().info.description.isEmpty());
        QVERIFY(recovered.workbook()->images.first().info.decorative);
    }
    void oldRecoveryHydratesRetainedAltTextWithoutMovingAnchorsTwice()
    {
        Scene scene;
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        populate(scene);
        QTemporaryDir dir;
        QString error;
        const auto path = dir.filePath(QStringLiteral("source.xlsx"));
        QVERIFY2(scene.doc->save(path, &error), qPrintable(error));
        App::SpreadsheetDocument loaded;
        QVERIFY2(loaded.load(path, &error), qPrintable(error));
        const auto imageInfo = loaded.workbook()->images.first().info;
        const auto chartInfo = loaded.workbook()->charts.first().info;
        loaded.insertRows(0, 2);
        App::SpreadsheetDocument recovered;
        QVERIFY2(recovered.loadRecovery(oldMetadataPayload(loaded), &error), qPrintable(error));
        QVERIFY(recovered.workbook()->images.first().info == imageInfo);
        QVERIFY(recovered.workbook()->charts.first().info == chartInfo);
        QCOMPARE(recovered.workbook()->images.first().anchorRow, 5);
        QCOMPARE(recovered.workbook()->charts.first().anchorRow, 7);
        QVERIFY(!recovered.workbook()->images.first().sourceSheet.isEmpty());
        // A current journal owns its explicit blank/decorative edits, even
        // though the older description still exists in its carried package.
        loaded.editWorkbook(QStringLiteral("Mark decorative"), [](Calc::Workbook &book, qint32 *) {
            book.images.first().info.title.clear();
            book.images.first().info.description.clear();
            book.images.first().info.decorative = true;
            book.images.first().info.edited = true;
            return QString();
        }, false);
        App::SpreadsheetDocument current;
        QVERIFY2(current.loadRecovery(loaded.recoverySnapshot(), &error), qPrintable(error));
        QVERIFY(current.workbook()->images.first().info == loaded.workbook()->images.first().info);
        QVERIFY(current.workbook()->images.first().info.description.isEmpty());
    }
    void navigationUsesVisibleSheetIndicesAndStaleFixesCannotWrite()
    {
        Scene scene;
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        populate(scene);
        auto &book = *scene.doc->workbook();
        book.addSheet(QStringLiteral("Hidden"));
        book.sheetAt(1).setHidden(true);
        book.addSheet(QStringLiteral("Target"));
        book.images.first().sheet = 2;
        book.images.first().info.title.clear();
        book.images.first().info.description.clear();
        checker(scene)->begin();
        QVERIFY(choose(scene, App::AccessibilityRule::MissingAlt));
        QCOMPARE(checker(scene)->runCommand(QString::fromLatin1(ActionId::kCalcAccessibilityGoTo)), QString());
        QCOMPARE(scene.doc->activeSheet(), 2);
        QCOMPARE(scene.grid->cursorRow(), 3);
        QCOMPARE(scene.grid->cursorCol(), 3);
        scene.doc->editWorkbook(QStringLiteral("Remove drawing"), [](Calc::Workbook &value, qint32 *) { value.images.clear(); return QString(); }, false);
        const int before = scene.doc->undoStack()->index();
        QVERIFY(!apply(scene, {{QStringLiteral("description"), QStringLiteral("A stale edit")}}).isEmpty());
        QCOMPARE(scene.doc->undoStack()->index(), before);
        QVERIFY(scene.doc->workbook()->images.isEmpty());
        QTRY_VERIFY(!checker(scene)->state().value(QStringLiteral("stale")).toBool());
        QVERIFY(!choose(scene, App::AccessibilityRule::MissingAlt));
    }
    void sheetTableMergeAndNumberFixesAreOneUndoStepEach()
    {
        Scene scene;
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        populate(scene);
        scene.doc->editWorkbook(QStringLiteral("Prepare review"), [](Calc::Workbook &book, qint32 *) {
            book.setCellInput(0, {5, 0}, QStringLiteral("North"));
            book.setCellInput(0, {5, 1}, QStringLiteral("10"));
            book.setCellInput(0, {6, 0}, QStringLiteral("South"));
            book.setCellInput(0, {6, 1}, QStringLiteral("20"));
            Calc::TableSpec table;
            table.name = QStringLiteral("RegionalSales");
            table.range = {{5, 0}, {6, 1}};
            table.headerRow = false;
            table.columnNames = {QStringLiteral("Region"), QStringLiteral("Sales")};
            book.sheetAt(0).setTables({table});
            book.setCellInput(0, {0, 4}, QStringLiteral("Heading"));
            book.sheetAt(0).addMerge({{0, 4}, {0, 5}});
            book.setCellInput(0, {1, 2}, QStringLiteral("-10"));
            Calc::CellStyle number;
            number.numberFormat = QStringLiteral("0.00;[Red]0.00");
            book.sheetAt(0).setStyleIdAt({1, 2}, book.addStyle(number));
            return QString();
        }, false);
        checker(scene)->begin();
        QVERIFY(choose(scene, App::AccessibilityRule::SheetName));
        int before = scene.doc->undoStack()->index();
        QCOMPARE(apply(scene, {{QStringLiteral("name"), QStringLiteral("Quarterly sales")}}), QString());
        QCOMPARE(scene.doc->undoStack()->index(), before + 1);
        QCOMPARE(scene.doc->workbook()->sheetName(0), QStringLiteral("Quarterly sales"));
        QVERIFY(choose(scene, App::AccessibilityRule::TableHeaders));
        before = scene.doc->undoStack()->index();
        QCOMPARE(apply(scene), QString());
        QCOMPARE(scene.doc->undoStack()->index(), before + 1);
        QVERIFY(scene.doc->workbook()->sheetAt(0).tables().first().headerRow);
        QCOMPARE(cell(scene, 0, 5, 0), Calc::Value(QStringLiteral("North")));
        QVERIFY(!choose(scene, App::AccessibilityRule::TableHeaders));
        QVERIFY(choose(scene, App::AccessibilityRule::MergedCells));
        before = scene.doc->undoStack()->index();
        QCOMPARE(apply(scene), QString());
        QCOMPARE(scene.doc->undoStack()->index(), before + 1);
        QVERIFY(scene.doc->workbook()->sheetAt(0).merges().isEmpty());
        QCOMPARE(cell(scene, 0, 0, 4), Calc::Value(QStringLiteral("Heading")));
        QVERIFY(choose(scene, App::AccessibilityRule::NegativeColor, QStringLiteral("C2")));
        before = scene.doc->undoStack()->index();
        QVERIFY(!apply(scene, {{QStringLiteral("format"), QStringLiteral("0.00;[Red]0.00")}}).isEmpty());
        QCOMPARE(scene.doc->undoStack()->index(), before);
        QCOMPARE(apply(scene, {{QStringLiteral("format"), QStringLiteral("0.00;-0.00")}}), QString());
        QCOMPARE(scene.doc->undoStack()->index(), before + 1);
        QVERIFY(!choose(scene, App::AccessibilityRule::NegativeColor));
        scene.doc->undoStack()->undo();
        checker(scene)->refresh();
        QVERIFY(choose(scene, App::AccessibilityRule::NegativeColor));
    }
    void contrastFixHandlesRichTextAndConditionalFormattingWithoutChangingOtherCells()
    {
        Scene scene;
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        type(scene, 0, 0, QStringLiteral("Text A"));
        type(scene, 0, 1, QStringLiteral("Text B"));
        scene.doc->editWorkbook(QStringLiteral("Prepare colors"), [](Calc::Workbook &book, qint32 *) {
            Calc::CondFormatRule rule;
            rule.range = {{0, 0}, {0, 1}};
            rule.op = Calc::CondFormatRule::Op::Expression;
            rule.formula = QStringLiteral("TRUE");
            rule.format.foreground = rule.format.background = Calc::Rgb{255, 255, 255};
            if (!Calc::prepareCondRule(rule)) return QStringLiteral("Invalid test rule");
            book.sheetAt(0).setCondFormats({rule});
            auto rich = std::make_shared<Calc::RichText>();
            Calc::RunFont run;
            run.bold = true;
            run.color = Calc::Rgb{255, 255, 255};
            rich->runs = {{QStringLiteral("Text A"), run}};
            book.setRichText(0, {0, 0}, rich);
            return QString();
        }, false);
        checker(scene)->begin();
        QVERIFY(choose(scene, App::AccessibilityRule::TextContrast, QStringLiteral("A1")));
        const auto before = scene.doc->recoverySnapshot();
        const int undo = scene.doc->undoStack()->index();
        QCOMPARE(apply(scene), QString());
        QCOMPARE(scene.doc->undoStack()->index(), undo + 1);
        const auto &book = *scene.doc->workbook();
        QCOMPARE(book.condFormatFor(0, {0, 0}).foreground.value(), (Calc::Rgb{0, 0, 0}));
        QCOMPARE(book.condFormatFor(0, {0, 1}).foreground.value(), (Calc::Rgb{255, 255, 255}));
        QCOMPARE(book.sheetAt(0).cellAt({0, 0})->rich->runs.first().font.color->rgb(), (Calc::Rgb{0, 0, 0}));
        QVERIFY(book.sheetAt(0).cellAt({0, 0})->rich->runs.first().font.bold.value());
        QVERIFY(!choose(scene, App::AccessibilityRule::TextContrast, QStringLiteral("A1")));
        QVERIFY(choose(scene, App::AccessibilityRule::TextContrast, QStringLiteral("B1")));
        scene.doc->undoStack()->undo();
        checker(scene)->refresh();
        QCOMPARE(scene.doc->recoverySnapshot(), before);
        QVERIFY(choose(scene, App::AccessibilityRule::TextContrast, QStringLiteral("A1")));
    }
    void protectedFixesRefuseAndBlankSheetDeletionKeepsAVisibleSheet()
    {
        Scene scene;
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        populate(scene);
        scene.doc->editWorkbook(QStringLiteral("Protect objects"), [](Calc::Workbook &book, qint32 *) {
            auto &image = book.images.first().info;
            image.title.clear(); image.description.clear();
            auto protection = book.sheetAt(0).protection();
            protection.enabled = protection.objects = true;
            book.sheetAt(0).setProtection(protection);
            book.addSheet(QStringLiteral("Unused"));
            return QString();
        }, true);
        checker(scene)->begin();
        QVERIFY(choose(scene, App::AccessibilityRule::MissingAlt));
        const int undo = scene.doc->undoStack()->index();
        QVERIFY(!apply(scene, {{QStringLiteral("description"), QStringLiteral("Blocked")}}).isEmpty());
        QCOMPARE(scene.doc->undoStack()->index(), undo);
        QVERIFY(scene.doc->workbook()->images.first().info.description.isEmpty());
        QVERIFY(choose(scene, App::AccessibilityRule::BlankSheet));
        QCOMPARE(apply(scene), QString());
        QCOMPARE(scene.doc->workbook()->sheetCount(), 1);
        scene.doc->undoStack()->undo();
        checker(scene)->refresh();
        QCOMPARE(scene.doc->workbook()->sheetCount(), 2);
        scene.doc->editWorkbook(QStringLiteral("Protect structure"), [](Calc::Workbook &book, qint32 *) { book.protection.lockStructure = true; return QString(); }, false);
        checker(scene)->refresh();
        QVERIFY(choose(scene, App::AccessibilityRule::BlankSheet));
        const int protectedUndo = scene.doc->undoStack()->index();
        QVERIFY(!apply(scene).isEmpty());
        QCOMPARE(scene.doc->undoStack()->index(), protectedUndo);
    }
    void checkerDialogPixels_data()
    {
        QTest::addColumn<int>("width");
        QTest::addColumn<QString>("preset");
        for (const auto &preset : {QStringLiteral("sloom-dark"), QStringLiteral("sloom-light")})
            for (int width : {1280, 520}) QTest::newRow(qPrintable(preset + QString::number(width))) << width << preset;
    }
    void emptyResultsAndEmptyObjectListsRemainUsable()
    {
        Scene scene(QSize(520, 900));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        type(scene, 0, 0, QStringLiteral("Readable text"));
        scene.doc->renameSheet(0, QStringLiteral("Sales"));
        trigger(scene, ActionId::kCalcCheckAccessibility);
        QVERIFY(dialogOpened(scene, "accessibilityDialog"));
        QCOMPARE(checker(scene)->state().value(QStringLiteral("issues")).toList().size(), 0);
        QVERIFY(scene.item(QStringLiteral("accessibilityEmpty"))->isVisible());
        QVERIFY(!scene.item(QStringLiteral("accessibilityApply"))->isVisible());
        checker(scene)->selectObject(0);
        QTRY_VERIFY(scene.item(QStringLiteral("accessibilityNoObjects"))->isVisible());
        QVERIFY(!scene.item(QStringLiteral("accessibilityFinding"))->isEnabled());
        QCOMPARE(checker(scene)->runCommand(QString::fromLatin1(ActionId::kCalcAccessibilityRefresh)), QString());
        grab(scene, QStringLiteral("M111-accessibility-empty-520"));
    }
    void pagedFindingsRemainFullyReachableAndReadOnly()
    {
        Scene scene;
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        scene.doc->editWorkbook(QStringLiteral("Prepare many findings"), [](Calc::Workbook &book, qint32 *) {
            book.beginBulkLoad();
            Calc::CellStyle style;
            style.fg = Calc::Rgb{255, 255, 255};
            const auto id = book.addStyle(style);
            for (int row = 0; row < 2005; ++row) {
                book.setCellInput(0, {row, 0}, QStringLiteral("Text"));
                book.sheetAt(0).setStyleIdAt({row, 0}, id);
            }
            book.endBulkLoad();
            return QString();
        }, false);
        const auto before = scene.doc->recoverySnapshot();
        const int undo = scene.doc->undoStack()->index();
        checker(scene)->begin();
        QCOMPARE(checker(scene)->state().value(QStringLiteral("totalFindings")).toInt(), 2006);
        QCOMPARE(checker(scene)->state().value(QStringLiteral("issues")).toList().size(), 2000);
        QCOMPARE(checker(scene)->runCommand(QString::fromLatin1(ActionId::kCalcAccessibilityNext)), QString());
        auto state = checker(scene)->state();
        QCOMPARE(state.value(QStringLiteral("firstFinding")).toInt(), 2001);
        QCOMPARE(state.value(QStringLiteral("lastFinding")).toInt(), 2006);
        QCOMPARE(state.value(QStringLiteral("issues")).toList().size(), 6);
        QVERIFY(!state.value(QStringLiteral("hasNext")).toBool());
        QCOMPARE(checker(scene)->runCommand(QString::fromLatin1(ActionId::kCalcAccessibilityPrevious)), QString());
        QCOMPARE(checker(scene)->state().value(QStringLiteral("firstFinding")).toInt(), 1);
        QCOMPARE(scene.doc->undoStack()->index(), undo);
        QCOMPARE(scene.doc->recoverySnapshot(), before);
        QVERIFY(dialogOpened(scene, "accessibilityDialog"));
        grab(scene, QStringLiteral("M111-accessibility-paged"));
    }
    void checkerDialogPixels()
    {
        QFETCH(int, width);
        QFETCH(QString, preset);
        Scene scene(QSize(width, 900));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        populate(scene);
        scene.doc->workbook()->images.first().info.title.clear();
        scene.doc->workbook()->images.first().info.description.clear();
        auto &book = *scene.doc->workbook();
        book.setCellInput(0, {2, 0}, QStringLiteral("-1234.5"));
        Calc::CellStyle negative;
        negative.numberFormat = QStringLiteral("#,##0.00;[Red]#,##0.00");
        book.sheetAt(0).setStyleIdAt({2, 0}, book.addStyle(negative));
        book.setCellInput(0, {2, 2}, QStringLiteral("Low contrast"));
        Calc::CellStyle faint;
        faint.fg = Calc::Rgb{255, 255, 255};
        book.sheetAt(0).setStyleIdAt({2, 2}, book.addStyle(faint));
        auto *theme = scene.engine.singletonInstance<QObject *>(QStringLiteral("QindaTK"), QStringLiteral("Theme"));
        bool applied = false;
        QVERIFY(QMetaObject::invokeMethod(theme, "applyPreset", Q_RETURN_ARG(bool, applied), Q_ARG(QString, preset)));
        QVERIFY(applied);
        trigger(scene, ActionId::kCalcCheckAccessibility);
        QVERIFY(dialogOpened(scene, "accessibilityDialog"));
        QVERIFY(choose(scene, App::AccessibilityRule::MissingAlt));
        QVERIFY(setText(scene, "accessibilityAltTitle", QStringLiteral("Regional offices")));
        QVERIFY(setText(scene, "accessibilityAltDescription", QStringLiteral("Two offices serve the North and South regions.")));
        grab(scene, QStringLiteral("M111-accessibility-%1-%2").arg(preset).arg(width));
        auto *button = scene.item(QStringLiteral("accessibilityApply"));
        QVERIFY(button && button->isVisible() && button->isEnabled());
        QTest::mouseClick(scene.window, Qt::LeftButton, Qt::NoModifier, button->mapToScene(QPointF(button->width()/2, button->height()/2)).toPoint());
        QTRY_COMPARE(scene.doc->workbook()->images.first().info.description, QStringLiteral("Two offices serve the North and South regions."));
        QVERIFY(!choose(scene, App::AccessibilityRule::MissingAlt));
        checker(scene)->selectObject(1); // chart, then picture in the inventory
        QCOMPARE(checker(scene)->state().value(QStringLiteral("current")).toMap().value(QStringLiteral("description")).toString(), QStringLiteral("Two offices serve the North and South regions."));
        QTRY_COMPARE(text(scene, "accessibilityAltDescription"), QStringLiteral("Two offices serve the North and South regions."));
        QCOMPARE(text(scene, "accessibilityAltTitle"), QStringLiteral("Regional offices"));
        grab(scene, QStringLiteral("M111-accessibility-alt-%1-%2").arg(preset).arg(width));
        QVERIFY(choose(scene, App::AccessibilityRule::NegativeColor, QStringLiteral("A3")));
        QVERIFY(!text(scene, "accessibilityNumberFormat").isEmpty());
        grab(scene, QStringLiteral("M111-accessibility-number-%1-%2").arg(preset).arg(width));
        QVERIFY(choose(scene, App::AccessibilityRule::TextContrast, QStringLiteral("C3")));
        grab(scene, QStringLiteral("M111-accessibility-contrast-%1-%2").arg(preset).arg(width));
    }
};
CALC_TEST_MAIN(CalcAccessibilityUiTest)
#include "tst_calc_accessibility_ui.moc"
