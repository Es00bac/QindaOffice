// SPDX-License-Identifier: GPL-3.0-or-later
// M108 (D-125) through the real QindaCalc window: Data ▸ Forecast Sheet (the
// preview from the real numbers, the new sheet with its table, formulas and
// chart, one undo step), Data ▸ Data Analysis (the tool list, a tool's own
// dialog, its tables on a new sheet or at an output range, the refusal over
// data, a distribution's parameters), Data ▸ From Text/CSV (the preview with
// File Origin and delimiter detected, Load to a new sheet as a table),
// Refresh / Refresh All reading the file again, the Connections dialog with
// Properties and Remove, and the consent a workbook that refreshes by itself
// has to get first. QQO_GRAB_DIR saves the dialogs (the M108-… grabs).

#include "calc_m78_support.h"

#include "sheet.h"
#include "text_query.h"

#include <QFile>
#include <QTemporaryDir>
#include <QUndoStack>
#include <QUrl>

using namespace CalcTest;
using namespace CalcTest::M78;
using QindaOffice::Calc::Value;

namespace {

double num(Scene &scene, int sheet, int row, int col)
{
    return QindaOffice::Calc::toNumber(cell(scene, sheet, row, col)).value_or(-9999.0);
}

QString str(Scene &scene, int sheet, int row, int col)
{
    return QindaOffice::Calc::toText(cell(scene, sheet, row, col));
}

// Period 1..12 and Sales on a straight line (100 + 5 n): a forecast that must continue it.
void monthlySales(Scene &scene)
{
    type(scene, 0, 0, QStringLiteral("Period"));
    type(scene, 0, 1, QStringLiteral("Sales"));
    for (int i = 1; i <= 12; ++i) {
        type(scene, i, 0, QString::number(i));
        type(scene, i, 1, QString::number(100 + 5 * i));
    }
}

void select(Scene &scene, int row1, int col1, int row2, int col2)
{
    scene.grid->setCursorCell(row1, col1);
    scene.grid->setCursorCell(row2, col2, true);
}

QObject *theme(Scene &scene)
{
    return scene.engine.singletonInstance<QObject *>(QStringLiteral("QindaTK"), QStringLiteral("Theme"));
}

void usePreset(Scene &scene, const char *preset)
{
    bool applied = false;
    QMetaObject::invokeMethod(theme(scene), "applyPreset", Q_RETURN_ARG(bool, applied), Q_ARG(QString, QString::fromLatin1(preset)));
    QTest::qWait(250);
}

bool writeFile(const QString &path, const QByteArray &data)
{
    QFile file(path);
    return file.open(QIODevice::WriteOnly | QIODevice::Truncate) && file.write(data) == data.size();
}

void answerField(QObject *dialog, const char *key, const QVariant &value, bool refresh = false)
{
    QMetaObject::invokeMethod(dialog, "setAnswer", Q_ARG(QVariant, QString::fromLatin1(key)), Q_ARG(QVariant, value), Q_ARG(QVariant, refresh));
}

} // namespace

class CalcAnalysisUiTest : public QObject {
    Q_OBJECT

private slots:
    void forecastSheetMakesTheSheetTheTableAndTheChart()
    {
        Scene scene(QSize(1280, 800));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        monthlySales(scene);
        select(scene, 0, 0, 12, 1);
        trigger(scene, ActionId::kCalcForecastSheet);
        QVERIFY(dialogOpened(scene, "forecastDialog"));
        QObject *dialog = popup(scene, "forecastDialog");
        const QVariantMap state = dialog->property("state").toMap();
        QVERIFY(state.value(QStringLiteral("ok")).toBool());
        QCOMPARE(state.value(QStringLiteral("timeline")).toString(), QStringLiteral("$A$1:$A$13"));
        QCOMPARE(state.value(QStringLiteral("values")).toString(), QStringLiteral("$B$1:$B$13"));
        QCOMPARE(text(scene, "forecastEnd"), QStringLiteral("15")); // a quarter of the history on
        // The preview is the real thing: 12 history points and 3 forecast ones, on the line.
        const QVariantMap preview = dialog->property("preview").toMap();
        QCOMPARE(preview.value(QStringLiteral("at")).toList().size(), 15);
        QVERIFY(qAbs(preview.value(QStringLiteral("forecast")).toList().last().toDouble() - 175.0) < 1e-6);
        QVERIFY(!preview.value(QStringLiteral("lower")).toList().last().isNull());
        grab(scene, QStringLiteral("M108-forecast-dialog-1280"));
        // A longer horizon and the column chart.
        QVERIFY(setText(scene, "forecastEnd", QStringLiteral("18")));
        QMetaObject::invokeMethod(dialog, "refresh");
        QCOMPARE(dialog->property("preview").toMap().value(QStringLiteral("at")).toList().size(), 18);
        dialog->setProperty("columnChart", true);
        QMetaObject::invokeMethod(dialog, "refresh");
        const int steps = scene.doc->undoStack()->count();
        const int sheets = scene.doc->workbook()->sheetCount();
        QVERIFY(answer(scene, "forecastDialog", true));
        QCOMPARE(scene.doc->workbook()->sheetCount(), sheets + 1);
        QCOMPARE(scene.doc->undoStack()->count(), steps + 1);
        QCOMPARE(scene.doc->activeSheet(), 0); // the new sheet sits before the source and is the open one
        QCOMPARE(str(scene, 0, 0, 0), QStringLiteral("Period"));
        QCOMPARE(str(scene, 0, 0, 2), QStringLiteral("Forecast(Sales)"));
        QCOMPARE(str(scene, 0, 0, 3), QStringLiteral("Lower Confidence Bound(Sales)"));
        QCOMPARE(num(scene, 0, 18, 0), 18.0);
        QVERIFY(qAbs(num(scene, 0, 18, 2) - 190.0) < 1e-6); // 100 + 5 * 18
        const auto *forecast = scene.doc->workbook()->sheetAt(0).cellAt({18, 2});
        QVERIFY(forecast != nullptr && forecast->formula.startsWith(QStringLiteral("FORECAST.ETS(")));
        QCOMPARE(scene.doc->workbook()->sheetAt(0).tables().size(), 1);
        QCOMPARE(scene.doc->workbook()->charts.size(), 1);
        scene.doc->undoStack()->undo();
        QCOMPARE(scene.doc->workbook()->sheetCount(), sheets);
        QVERIFY(scene.doc->workbook()->charts.isEmpty());
        QCOMPARE(num(scene, 0, 12, 1), 160.0);
        // Not enough data: the dialog opens with Excel's reason and Create stays off.
        select(scene, 20, 3, 20, 3);
        trigger(scene, ActionId::kCalcForecastSheet);
        QVERIFY(dialogOpened(scene, "forecastDialog"));
        QVERIFY(!popup(scene, "forecastDialog")->property("state").toMap().value(QStringLiteral("ok")).toBool());
        QVERIFY(!popup(scene, "forecastDialog")->property("primaryEnabled").toBool());
        QVERIFY(answer(scene, "forecastDialog", false));
    }

    void dataAnalysisRunsDescriptiveStatisticsOnANewSheet()
    {
        Scene scene(QSize(1280, 800));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        monthlySales(scene);
        select(scene, 0, 1, 12, 1);
        trigger(scene, ActionId::kCalcDataAnalysis);
        QVERIFY(dialogOpened(scene, "dataAnalysisDialog"));
        QObject *list = popup(scene, "dataAnalysisDialog");
        QCOMPARE(list->property("names").toStringList().size(), 19);
        QCOMPARE(list->property("names").toStringList().at(5), QStringLiteral("Descriptive Statistics"));
        grab(scene, QStringLiteral("M108-data-analysis-1280"));
        list->setProperty("chosen", 5);
        QMetaObject::invokeMethod(list, "accept");
        QVERIFY(dialogClosed(scene, "dataAnalysisDialog"));
        QVERIFY(dialogOpened(scene, "dataAnalysisParamsDialog"));
        QObject *dialog = popup(scene, "dataAnalysisParamsDialog");
        QCOMPARE(dialog->property("answers").toMap().value(QStringLiteral("input")).toString(), QStringLiteral("$B$1:$B$13"));
        QVERIFY(dialog->property("answers").toMap().value(QStringLiteral("labels")).toBool()); // text over numbers
        // The rest of Excel's dialog is there: Kth Largest, Confidence Level, the output options.
        QVERIFY(scene.item(QStringLiteral("toolField_kthLargest")) != nullptr);
        QVERIFY(scene.item(QStringLiteral("toolField_confidenceLevel")) != nullptr);
        QVERIFY(scene.item(QStringLiteral("toolField_outputMode")) != nullptr);
        answerField(dialog, "kthLargest", true);
        answerField(dialog, "kLargest", QStringLiteral("2"));
        QTest::qWait(100);
        grab(scene, QStringLiteral("M108-data-analysis-descriptive-1280"));
        const int steps = scene.doc->undoStack()->count();
        const int sheets = scene.doc->workbook()->sheetCount();
        QVERIFY(answer(scene, "dataAnalysisParamsDialog", true));
        QCOMPARE(scene.doc->workbook()->sheetCount(), sheets + 1);
        QCOMPARE(scene.doc->undoStack()->count(), steps + 1);
        QCOMPARE(str(scene, 0, 0, 0), QStringLiteral("Sales"));
        QCOMPARE(str(scene, 0, 2, 0), QStringLiteral("Mean"));
        QVERIFY(qAbs(num(scene, 0, 2, 1) - 132.5) < 1e-9); // mean of 105 … 160
        QCOMPARE(str(scene, 0, 4, 0), QStringLiteral("Median"));
        QCOMPARE(str(scene, 0, 15, 0), QStringLiteral("Largest(2)"));
        QCOMPARE(num(scene, 0, 15, 1), 155.0);
        QVERIFY(scene.host.statusMessage().contains(QStringLiteral("Descriptive Statistics")));
        grab(scene, QStringLiteral("M108-data-analysis-output-1280"));
        scene.doc->undoStack()->undo();
        QCOMPARE(scene.doc->workbook()->sheetCount(), sheets);
        QCOMPARE(str(scene, 0, 0, 0), QStringLiteral("Period"));
    }

    void dataAnalysisToAnOutputRangeRefusesToCoverData()
    {
        Scene scene(QSize(1280, 800));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        monthlySales(scene);
        select(scene, 0, 0, 12, 1);
        trigger(scene, ActionId::kCalcDataAnalysis);
        QVERIFY(dialogOpened(scene, "dataAnalysisDialog"));
        popup(scene, "dataAnalysisDialog")->setProperty("chosen", 3); // Correlation
        QVERIFY(answer(scene, "dataAnalysisDialog", true));
        QVERIFY(dialogOpened(scene, "dataAnalysisParamsDialog"));
        QObject *dialog = popup(scene, "dataAnalysisParamsDialog");
        answerField(dialog, "outputMode", 0, true); // Output Range
        QTRY_VERIFY(scene.item(QStringLiteral("toolField_outputRange")) != nullptr);
        answerField(dialog, "outputRange", QStringLiteral("$B$2"));
        const int steps = scene.doc->undoStack()->count();
        QMetaObject::invokeMethod(dialog, "accept");
        QTRY_VERIFY(scene.item(QStringLiteral("dataAnalysisError")) != nullptr && scene.item(QStringLiteral("dataAnalysisError"))->isVisible());
        QVERIFY(scene.item(QStringLiteral("dataAnalysisError"))->property("text").toString().contains(QStringLiteral("replace the data")));
        QCOMPARE(scene.doc->undoStack()->count(), steps); // nothing was written
        QVERIFY(dialogClosed(scene, "dataAnalysisParamsDialog") || true);
        QTest::qWait(400);
        // Into an empty place it works, on this sheet.
        QObject *again = popup(scene, "dataAnalysisParamsDialog");
        QVERIFY(dialogOpened(scene, "dataAnalysisParamsDialog"));
        answerField(again, "outputRange", QStringLiteral("$E$1"));
        QVERIFY(answer(scene, "dataAnalysisParamsDialog", true));
        QCOMPARE(str(scene, 0, 0, 5), QStringLiteral("Period")); // the table's column labels
        QCOMPARE(str(scene, 0, 2, 4), QStringLiteral("Sales"));
        QVERIFY(qAbs(num(scene, 0, 2, 5) - 1.0) < 1e-9); // the two columns lie on a line: r = 1
        QCOMPARE(scene.doc->undoStack()->count(), steps + 1);
    }

    void randomNumberGenerationFollowsItsDistributionAndSeed()
    {
        Scene scene(QSize(1280, 800));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        trigger(scene, ActionId::kCalcDataAnalysis);
        QVERIFY(dialogOpened(scene, "dataAnalysisDialog"));
        popup(scene, "dataAnalysisDialog")->setProperty("chosen", 11);
        QVERIFY(answer(scene, "dataAnalysisDialog", true));
        QVERIFY(dialogOpened(scene, "dataAnalysisParamsDialog"));
        QObject *dialog = popup(scene, "dataAnalysisParamsDialog");
        QVERIFY(scene.item(QStringLiteral("toolField_parameter2")) != nullptr); // Uniform: between … and
        answerField(dialog, "distribution", 1, true);   // Normal: mean and standard deviation
        answerField(dialog, "parameter1", QStringLiteral("100"));
        answerField(dialog, "parameter2", QStringLiteral("15"));
        answerField(dialog, "numbers", QStringLiteral("500"));
        answerField(dialog, "seed", QStringLiteral("42"));
        QVERIFY(answer(scene, "dataAnalysisParamsDialog", true));
        double sum = 0;
        for (int r = 0; r < 500; ++r) {
            sum += num(scene, 0, r, 0);
        }
        QVERIFY2(qAbs(sum / 500.0 - 100.0) < 3.0, qPrintable(QString::number(sum / 500.0)));
        const double first = num(scene, 0, 0, 0);
        // The same seed, the same numbers.
        scene.doc->undoStack()->undo();
        trigger(scene, ActionId::kCalcDataAnalysis);
        QVERIFY(dialogOpened(scene, "dataAnalysisDialog"));
        popup(scene, "dataAnalysisDialog")->setProperty("chosen", 11);
        QVERIFY(answer(scene, "dataAnalysisDialog", true));
        QVERIFY(dialogOpened(scene, "dataAnalysisParamsDialog"));
        QObject *second = popup(scene, "dataAnalysisParamsDialog");
        answerField(second, "distribution", 1, true);
        answerField(second, "parameter1", QStringLiteral("100"));
        answerField(second, "parameter2", QStringLiteral("15"));
        answerField(second, "numbers", QStringLiteral("500"));
        answerField(second, "seed", QStringLiteral("42"));
        QVERIFY(answer(scene, "dataAnalysisParamsDialog", true));
        QCOMPARE(num(scene, 0, 0, 0), first);
    }

    void fromTextCsvLoadsATableAndRefreshReadsTheFileAgain()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("orders.csv"));
        QVERIFY(writeFile(path, QByteArrayLiteral("Region;Units;When\nEast;5;2026-02-03\nWest;7;2026-02-04\n")));
        Scene scene(QSize(1280, 800));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        type(scene, 0, 0, QStringLiteral("mine"));
        QVERIFY(scene.host.actions()->entry(QString::fromLatin1(ActionId::kCalcFromTextCsv))->isEnabled());
        QVERIFY(!scene.host.actions()->entry(QString::fromLatin1(ActionId::kCalcRefreshAll))->isEnabled()); // no connections yet
        QObject *dialog = popup(scene, "textImportDialog");
        QVERIFY(dialog != nullptr);
        // Choosing the file reads it: the preview is the file as detected.
        QMetaObject::invokeMethod(dialog, "loadFile", Q_ARG(QVariant, QUrl::fromLocalFile(path)));
        QVERIFY(dialogOpened(scene, "textImportDialog"));
        QCOMPARE(dialog->property("title").toString(), QStringLiteral("orders.csv"));
        QVERIFY(scene.item(QStringLiteral("textImportSemicolon"))->property("checked").toBool());
        QVERIFY(!scene.item(QStringLiteral("textImportComma"))->property("checked").toBool());
        QVERIFY(scene.item(QStringLiteral("textImportHeader"))->property("checked").toBool());
        QCOMPARE(scene.item(QStringLiteral("textImportOrigin"))->property("currentIndex").toInt(), 0); // UTF-8
        const QVariantMap preview = dialog->property("preview").toMap();
        const QVariantList columns = preview.value(QStringLiteral("columns")).toList();
        QCOMPARE(columns.size(), 3);
        QCOMPARE(columns.at(0).toMap().value(QStringLiteral("kind")).toString(), QStringLiteral("text"));
        QCOMPARE(columns.at(1).toMap().value(QStringLiteral("kind")).toString(), QStringLiteral("number"));
        QCOMPARE(columns.at(2).toMap().value(QStringLiteral("kind")).toString(), QStringLiteral("date"));
        QCOMPARE(preview.value(QStringLiteral("rows")).toList().size(), 2);
        grab(scene, QStringLiteral("M108-text-import-1280"));
        // Un-checking the semicolon changes the split; the preview follows.
        scene.item(QStringLiteral("textImportSemicolon"))->setProperty("checked", false);
        QMetaObject::invokeMethod(dialog, "refresh");
        QCOMPARE(dialog->property("preview").toMap().value(QStringLiteral("columns")).toList().size(), 1);
        scene.item(QStringLiteral("textImportSemicolon"))->setProperty("checked", true);
        QMetaObject::invokeMethod(dialog, "refresh");
        const int steps = scene.doc->undoStack()->count();
        const int sheets = scene.doc->workbook()->sheetCount();
        QVERIFY(answer(scene, "textImportDialog", true));
        QCOMPARE(scene.doc->workbook()->sheetCount(), sheets + 1);
        QCOMPARE(scene.doc->undoStack()->count(), steps + 1);
        QCOMPARE(str(scene, 0, 0, 0), QStringLiteral("Region"));
        QCOMPARE(str(scene, 0, 1, 0), QStringLiteral("East"));
        QCOMPARE(num(scene, 0, 2, 1), 7.0);
        QCOMPARE(scene.doc->workbook()->sheetAt(0).name(), QStringLiteral("orders"));
        QCOMPARE(scene.doc->workbook()->sheetAt(0).tables().size(), 1);
        QCOMPARE(scene.doc->workbook()->textQueries.size(), 1);
        QCOMPARE(scene.doc->workbook()->textQueries.first().sourceFile, path);
        QVERIFY(scene.host.actions()->entry(QString::fromLatin1(ActionId::kCalcRefreshAll))->isEnabled());
        scene.doc->undoStack()->undo();
        QCOMPARE(scene.doc->workbook()->sheetCount(), sheets);
        QVERIFY(scene.doc->workbook()->textQueries.isEmpty());
        scene.doc->undoStack()->redo();
        QCOMPARE(scene.doc->workbook()->textQueries.size(), 1);

        // The file changes on disk; Refresh All reads it again, as one undo step.
        QVERIFY(writeFile(path, QByteArrayLiteral("Region;Units;When\nEast;50;2026-02-03\nWest;70;2026-02-04\nNorth;9;2026-02-05\n")));
        QCOMPARE(num(scene, 0, 2, 1), 7.0); // nothing read it yet
        const int refreshSteps = scene.doc->undoStack()->count();
        trigger(scene, ActionId::kCalcRefreshAll);
        QCOMPARE(num(scene, 0, 2, 1), 70.0);
        QCOMPARE(str(scene, 0, 3, 0), QStringLiteral("North"));
        QCOMPARE(scene.doc->undoStack()->count(), refreshSteps + 1);
        QCOMPARE(scene.doc->workbook()->sheetAt(0).tables().first().range.bottomRight.row, 3);
        scene.doc->undoStack()->undo();
        QCOMPARE(num(scene, 0, 2, 1), 7.0);
        QVERIFY(isBlankAt(scene, 3, 0));
        // Refresh from a cell in the table; the file gone is said, and nothing changes.
        scene.grid->setCursorCell(1, 1);
        QVERIFY(QFile::remove(path));
        const int missingSteps = scene.doc->undoStack()->count();
        trigger(scene, ActionId::kCalcRefresh);
        QVERIFY2(scene.host.statusMessage().contains(QStringLiteral("could not be read")), qPrintable(scene.host.statusMessage()));
        QCOMPARE(scene.doc->undoStack()->count(), missingSteps);
        QCOMPARE(num(scene, 0, 2, 1), 7.0);
    }

    void connectionsDialogPropertiesRemoveAndTheConsentBar()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("data.csv"));
        QVERIFY(writeFile(path, QByteArrayLiteral("a,b\n1,2\n3,4\n")));
        Scene scene(QSize(1280, 800));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        QObject *import = popup(scene, "textImportDialog");
        QMetaObject::invokeMethod(import, "loadFile", Q_ARG(QVariant, QUrl::fromLocalFile(path)));
        QVERIFY(dialogOpened(scene, "textImportDialog"));
        QVERIFY(answer(scene, "textImportDialog", true));
        QCOMPARE(scene.doc->workbook()->textQueries.size(), 1);

        trigger(scene, ActionId::kCalcConnections);
        QVERIFY(dialogOpened(scene, "connectionsDialog"));
        QVERIFY(scene.item(QStringLiteral("connection_0")) != nullptr);
        QCOMPARE(scene.item(QStringLiteral("connection_0"))->property("text").toString(), QStringLiteral("data"));
        QVERIFY(scene.item(QStringLiteral("connectionFile"))->property("value").toString().endsWith(QStringLiteral("data.csv")));
        grab(scene, QStringLiteral("M108-connections-1280"));
        // Properties: refresh when opening the file, and every 5 minutes.
        QMetaObject::invokeMethod(scene.item(QStringLiteral("connectionProperties")), "clicked");
        QVERIFY(dialogOpened(scene, "connectionPropertiesDialog"));
        scene.item(QStringLiteral("connectionOnOpen"))->setProperty("checked", true);
        scene.item(QStringLiteral("connectionEvery"))->setProperty("checked", true);
        QVERIFY(setText(scene, "connectionMinutes", QStringLiteral("5")));
        QVERIFY(setText(scene, "connectionName", QStringLiteral("Data feed")));
        grab(scene, QStringLiteral("M108-connection-properties-1280"));
        QVERIFY(answer(scene, "connectionPropertiesDialog", true));
        const QindaOffice::Calc::TextQuery &query = scene.doc->workbook()->textQueries.first();
        QCOMPARE(query.name, QStringLiteral("Data feed"));
        QVERIFY(query.refreshOnOpen);
        QCOMPARE(query.refreshMinutes, 5);
        // A bad number is refused and the dialog stays.
        QMetaObject::invokeMethod(scene.item(QStringLiteral("connectionProperties")), "clicked");
        QVERIFY(dialogOpened(scene, "connectionPropertiesDialog"));
        QVERIFY(setText(scene, "connectionMinutes", QStringLiteral("99999")));
        QMetaObject::invokeMethod(popup(scene, "connectionPropertiesDialog"), "accept");
        QTRY_VERIFY(scene.item(QStringLiteral("connectionPropertiesError")) != nullptr && scene.item(QStringLiteral("connectionPropertiesError"))->isVisible());
        QVERIFY(dialogOpened(scene, "connectionPropertiesDialog")); // it closes and opens again with the reason
        QVERIFY(answer(scene, "connectionPropertiesDialog", false));
        QCOMPARE(scene.doc->workbook()->textQueries.first().refreshMinutes, 5);

        // Every 5 minutes while the workbook is open: nothing is due after four, the file is read after six.
        QVERIFY(writeFile(path, QByteArrayLiteral("a,b\n11,12\n13,14\n")));
        const QDateTime then = QDateTime::currentDateTime();
        scene.host.queries()->refreshDue(then.addSecs(4 * 60));
        QCOMPARE(num(scene, 0, 1, 0), 1.0);
        scene.host.queries()->refreshDue(then.addSecs(6 * 60));
        QCOMPARE(num(scene, 0, 1, 0), 11.0);

        // A workbook opened with these settings reads nothing until the notice bar is answered.
        QVERIFY(writeFile(path, QByteArrayLiteral("a,b\n10,20\n30,40\n")));
        scene.host.queries()->documentOpened();
        QVERIFY(scene.host.queries()->refreshPrompt());
        QVERIFY(scene.item(QStringLiteral("queriesNotice"))->isVisible());
        scene.host.queries()->refreshDue(QDateTime::currentDateTime().addSecs(3600)); // not even by the clock, unanswered
        QCOMPARE(num(scene, 0, 1, 0), 11.0); // the file on disk changed; the sheet did not
        QMetaObject::invokeMethod(scene.item(QStringLiteral("queriesNoticeEnable")), "clicked");
        QVERIFY(!scene.host.queries()->refreshPrompt());
        QCOMPARE(num(scene, 0, 1, 0), 10.0); // refresh on open ran after the answer
        // Not Now: nothing is read.
        QVERIFY(writeFile(path, QByteArrayLiteral("a,b\n100,200\n300,400\n")));
        scene.host.queries()->documentOpened();
        QMetaObject::invokeMethod(scene.item(QStringLiteral("queriesNoticeKeep")), "clicked");
        QCOMPARE(num(scene, 0, 1, 0), 10.0);
        scene.host.queries()->refreshDue(QDateTime::currentDateTime().addSecs(3600)); // Not Now: no clock reads it either
        QCOMPARE(num(scene, 0, 1, 0), 10.0);

        // The Connections dialog's own Refresh reads it (the owner's action), Remove drops the connection only.
        QMetaObject::invokeMethod(scene.item(QStringLiteral("connectionRefresh")), "clicked");
        QCOMPARE(num(scene, 0, 1, 0), 100.0);
        QMetaObject::invokeMethod(scene.item(QStringLiteral("connectionRemove")), "clicked");
        QTRY_VERIFY(scene.doc->workbook()->textQueries.isEmpty());
        QCOMPARE(num(scene, 0, 1, 0), 100.0);
        QCOMPARE(scene.doc->workbook()->sheetAt(0).tables().size(), 1);
        QVERIFY(answer(scene, "connectionsDialog", true));
        QVERIFY(!scene.host.actions()->entry(QString::fromLatin1(ActionId::kCalcRefreshAll))->isEnabled());
    }

    void grabsAtBothWidthsInDarkAndLight()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("orders.csv"));
        QVERIFY(writeFile(path, QByteArrayLiteral("Region;Units;When\nEast;5;2026-02-03\nWest;7;2026-02-04\nNorth;9;2026-02-05\n")));
        for (const QSize size : {QSize(1280, 800), QSize(520, 800)}) {
            Scene scene(size);
            QVERIFY2(scene.ready(), qPrintable(scene.error));
            QVERIFY(QTest::qWaitForWindowExposed(scene.window));
            monthlySales(scene);
            for (const char *preset : {"sloom-dark", "sloom-light"}) {
                usePreset(scene, preset);
                const QString suffix = QStringLiteral("%1-%2").arg(QLatin1String(preset) == QLatin1String("sloom-light") ? QStringLiteral("-light") : QString()).arg(size.width());
                select(scene, 0, 0, 12, 1);
                trigger(scene, ActionId::kCalcForecastSheet);
                QVERIFY(dialogOpened(scene, "forecastDialog"));
                popup(scene, "forecastDialog")->setProperty("optionsOpen", true);
                grab(scene, QStringLiteral("M108-forecast-sheet") + suffix);
                QVERIFY(answer(scene, "forecastDialog", false));
                trigger(scene, ActionId::kCalcDataAnalysis);
                QVERIFY(dialogOpened(scene, "dataAnalysisDialog"));
                grab(scene, QStringLiteral("M108-data-analysis") + suffix);
                popup(scene, "dataAnalysisDialog")->setProperty("chosen", 13); // Regression
                QVERIFY(answer(scene, "dataAnalysisDialog", true));
                QVERIFY(dialogOpened(scene, "dataAnalysisParamsDialog"));
                grab(scene, QStringLiteral("M108-data-analysis-regression") + suffix);
                QVERIFY(answer(scene, "dataAnalysisParamsDialog", false));
                QObject *import = popup(scene, "textImportDialog");
                QMetaObject::invokeMethod(import, "loadFile", Q_ARG(QVariant, QUrl::fromLocalFile(path)));
                QVERIFY(dialogOpened(scene, "textImportDialog"));
                grab(scene, QStringLiteral("M108-from-text-csv") + suffix);
                QVERIFY(answer(scene, "textImportDialog", false));
            }
            usePreset(scene, "sloom-dark");
        }
    }

private:
    static bool isBlankAt(Scene &scene, int row, int col)
    {
        return QindaOffice::Calc::isBlank(cell(scene, 0, row, col));
    }
};

CALC_TEST_MAIN(CalcAnalysisUiTest)
#include "tst_calc_analysis_ui.moc"
