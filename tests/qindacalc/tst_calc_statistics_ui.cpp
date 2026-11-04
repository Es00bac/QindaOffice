// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_m78_support.h"
#include "qindacalc/src/calc_review.h"
#include "comment_threads.h"
#include <QUndoStack>
using namespace CalcTest;
using namespace CalcTest::M78;
namespace Calc = QindaOffice::Calc;
namespace {
QVariantMap row(const QVariantMap &state, const char *key)
{
    for (const auto &item : state.value(QStringLiteral("rows")).toList())
        if (item.toMap().value(QStringLiteral("key")).toString() == QLatin1String(key)) return item.toMap();
    return {};
}
QVariantMap state(Scene &scene, int sheet = -1) { return scene.host.review()->statisticsState(sheet); }
qint64 count(const QVariantMap &state, const char *key, bool workbook = false)
{
    return row(state, key).value(workbook ? QStringLiteral("workbookValue") : QStringLiteral("sheetValue")).toLongLong();
}
}
class CalcStatisticsUiTest : public QObject {
    Q_OBJECT
private slots:
    void liveWorkbookCountsIncludeHiddenAndChartSheetsWithoutEditing()
    {
        Scene scene;
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        type(scene, 0, 0, QStringLiteral("Header"));
        type(scene, 1, 0, QStringLiteral("=1+2"));
        scene.doc->insertSheet(QStringLiteral("Hidden"));
        scene.host.setActiveSheet(1);
        type(scene, 5, 2, QStringLiteral("Other"));
        auto &book = *scene.doc->workbook();
        book.sheetAt(1).setHidden(true);
        book.addSheet(QStringLiteral("Chart"));
        book.sheetAt(2).setChartSheet(true);
        Calc::ChartSpec chart;
        chart.sheet = 2;
        book.charts.append(chart);
        scene.host.setActiveSheet(0);
        const auto before = scene.doc->recoverySnapshot();
        const int undo = scene.doc->undoStack()->index();
        const auto first = state(scene);
        QCOMPARE(count(first, "cells"), 2);
        QCOMPARE(count(first, "cells", true), 3);
        QCOMPARE(count(first, "formulas", true), 1);
        QCOMPARE(count(first, "sheets", true), 3);
        QCOMPARE(count(first, "charts", true), 1);
        QCOMPARE(row(first, "lastCell").value(QStringLiteral("sheet")).toString(), QStringLiteral("A2"));
        const auto hidden = state(scene, 1);
        QCOMPARE(count(hidden, "cells"), 1);
        QCOMPARE(row(hidden, "lastCell").value(QStringLiteral("sheet")).toString(), QStringLiteral("C6"));
        QVERIFY(hidden.value(QStringLiteral("sheets")).toList().at(1).toMap().value(QStringLiteral("label")).toString().contains(QStringLiteral("hidden")));
        const auto chartStats = state(scene, 2);
        QCOMPARE(count(chartStats, "cells"), 0);
        QCOMPARE(count(chartStats, "charts"), 1);
        QCOMPARE(row(chartStats, "lastCell").value(QStringLiteral("sheet")).toString(), QStringLiteral("—"));
        QCOMPARE(scene.doc->activeSheet(), 0);
        QCOMPARE(scene.doc->undoStack()->index(), undo);
        QCOMPARE(scene.doc->recoverySnapshot(), before);
        type(scene, 3, 3, QStringLiteral("More"));
        QCOMPARE(count(state(scene), "cells", true), 4);
        scene.doc->undoStack()->undo();
        QCOMPARE(count(state(scene), "cells", true), 3);
        scene.doc->undoStack()->redo();
        QCOMPARE(count(state(scene), "cells", true), 4);
    }
    void macrosAreParsedWithoutConsentOrExecutionAndUnknownIsHonest()
    {
        Scene scene;
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        auto &vba = scene.doc->workbook()->vba;
        vba.state = Calc::WorkbookVba::State::Editable;
        vba.modules = {{QStringLiteral("Module1"), Calc::VbaModuleSource::Kind::Standard,
            QStringLiteral("Public Sub Listed()\nRange(\"A1\").Value = 99\nEnd Sub\n"
                "Private Sub PrivateMacro()\nEnd Sub\n"
                "Public Sub NeedsArgument(value As Long)\nEnd Sub\n"
                "Public Sub OptionalArgument(Optional value As Long = 0)\nEnd Sub\n"
                "Public Function Udf() As Long\nUdf = 1\nEnd Function")},
            {QStringLiteral("Class1"), Calc::VbaModuleSource::Kind::Class, QStringLiteral("Public Sub ClassMacro()\nEnd Sub")}};
        const int undo = scene.doc->undoStack()->index();
        const auto editable = state(scene);
        QCOMPARE(count(editable, "macros", true), 2);
        QVERIFY(row(editable, "macros").value(QStringLiteral("workbookComplete")).toBool());
        QVERIFY(Calc::isBlank(cell(scene, 0, 0, 0)));
        QCOMPARE(scene.doc->undoStack()->index(), undo);
        vba.modules.append({QStringLiteral("Broken"), Calc::VbaModuleSource::Kind::Standard, QStringLiteral("Sub Bad(\n")});
        const auto partial = state(scene);
        QVERIFY(!row(partial, "macros").value(QStringLiteral("workbookComplete")).toBool());
        QCOMPARE(row(partial, "macros").value(QStringLiteral("workbook")).toString(), QStringLiteral("At least 2"));
        QVERIFY(!partial.value(QStringLiteral("warnings")).toStringList().isEmpty());
        vba.state = Calc::WorkbookVba::State::Unreadable;
        QCOMPARE(row(state(scene), "macros").value(QStringLiteral("workbook")).toString(), QStringLiteral("Unknown"));
        QCOMPARE(scene.doc->undoStack()->index(), undo);
    }
    void keyboardDialogUpdatesAfterEditUndoAndSelection()
    {
        Scene scene;
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        type(scene, 0, 0, QStringLiteral("One"));
        scene.doc->insertSheet(QStringLiteral("Other"));
        scene.host.setActiveSheet(0);
        scene.grid->forceActiveFocus();
        QTest::keyClick(scene.window, Qt::Key_G, Qt::ControlModifier | Qt::ShiftModifier);
        QVERIFY(dialogOpened(scene, "workbookStatisticsDialog"));
        QCOMPARE(text(scene, "statisticSheet_cells"), QStringLiteral("1"));
        type(scene, 1, 0, QStringLiteral("Two"));
        QTRY_COMPARE(text(scene, "statisticSheet_cells"), QStringLiteral("2"));
        scene.doc->undoStack()->undo();
        QTRY_COMPARE(text(scene, "statisticSheet_cells"), QStringLiteral("1"));
        auto *selector = scene.item(QStringLiteral("statisticsSheet"));
        QVERIFY(selector);
        QVERIFY(QMetaObject::invokeMethod(selector, "activated", Q_ARG(int, 1)));
        QCOMPARE(scene.doc->activeSheet(), 0);
        QTRY_COMPARE(text(scene, "statisticSheet_cells"), QStringLiteral("0"));
        QCOMPARE(text(scene, "statisticWorkbook_cells"), QStringLiteral("1"));
        QVERIFY(answer(scene, "workbookStatisticsDialog", true));
        trigger(scene, ActionId::kCalcWorkbookStatistics);
        QVERIFY(dialogOpened(scene, "workbookStatisticsDialog"));
        QCOMPARE(text(scene, "statisticSheet_cells"), QStringLiteral("1"));
    }
    void dialogPixels_data()
    {
        QTest::addColumn<int>("width");
        QTest::addColumn<QString>("preset");
        for (const auto &preset : {QStringLiteral("sloom-dark"), QStringLiteral("sloom-light")})
            for (int width : {1280, 520}) QTest::newRow(qPrintable(preset + QString::number(width))) << width << preset;
    }
    void dialogPixels()
    {
        QFETCH(int, width);
        QFETCH(QString, preset);
        Scene scene(QSize(width, 900));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        auto *theme = scene.engine.singletonInstance<QObject *>(QStringLiteral("QindaTK"), QStringLiteral("Theme"));
        bool applied = false;
        QVERIFY(QMetaObject::invokeMethod(theme, "applyPreset", Q_RETURN_ARG(bool, applied), Q_ARG(QString, preset)));
        QVERIFY(applied);
        type(scene, 0, 0, QStringLiteral("Quarter"));
        type(scene, 1, 0, QStringLiteral("=1+2"));
        scene.doc->setComment({2, 0}, {QStringLiteral("Owner"), QStringLiteral("A note")});
        QCOMPARE(scene.host.review()->post({}, QStringLiteral("A conversation"), QStringLiteral("Planner")).value(QStringLiteral("error")).toString(), QString());
        scene.host.spreadsheetDocument()->workbook()->vba.state = Calc::WorkbookVba::State::Unreadable;
        trigger(scene, ActionId::kCalcWorkbookStatistics);
        QVERIFY(dialogOpened(scene, "workbookStatisticsDialog"));
        auto *last = scene.item(QStringLiteral("statisticWorkbook_macros"));
        QVERIFY(last && last->isVisible());
        grab(scene, QStringLiteral("M111-statistics-%1-%2").arg(preset).arg(width));
        auto *scroll = scene.item(QStringLiteral("statisticsScroll"));
        QVERIFY(scroll);
        // Make the definitions and unknown-count explanation inspectable too.
        QVERIFY(scroll->setProperty("contentY", qMax(0.0, scroll->property("contentHeight").toDouble() - scroll->property("viewportHeight").toDouble())));
        grab(scene, QStringLiteral("M111-statistics-definitions-%1-%2").arg(preset).arg(width));
    }
};
CALC_TEST_MAIN(CalcStatisticsUiTest)
#include "tst_calc_statistics_ui.moc"
