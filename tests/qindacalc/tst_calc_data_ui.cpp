// SPDX-License-Identifier: GPL-3.0-or-later
// M108 (D-125) through the real QindaCalc window: Data ▸ Sort (levels, one
// undo step), the AutoFilter dropdown (the checklist with Search, Custom
// AutoFilter, Top 10, Clear, the status bar's count), Advanced Filter,
// Subtotal with its outline and Remove All, Auto Outline, Clear Outline and
// Outline Settings. QQO_GRAB_DIR saves the dialogs at 1280 and 520, dark and
// light (the M108-… grabs).

#include "calc_m78_support.h"

#include "filter_apply.h"
#include "sheet.h"
#include "text_query.h"
#include "xlsx_bridge.h"
#include "calc_io/calc_io_schema.h"
#include "workbook.h"

#include <QUndoStack>

using namespace CalcTest;
using namespace CalcTest::M78;
using QindaOffice::Calc::Value;

namespace {

// Region / Product / Units, five rows under a header, sorted by Region (what Subtotal wants).
void sales(Scene &scene)
{
    const QStringList header{QStringLiteral("Region"), QStringLiteral("Product"), QStringLiteral("Units")};
    const QList<QStringList> rows{{QStringLiteral("East"), QStringLiteral("Nut"), QStringLiteral("3")},
                                  {QStringLiteral("East"), QStringLiteral("Bolt"), QStringLiteral("1")},
                                  {QStringLiteral("West"), QStringLiteral("Nut"), QStringLiteral("8")},
                                  {QStringLiteral("West"), QStringLiteral("Bolt"), QStringLiteral("5")},
                                  {QStringLiteral("West"), QStringLiteral("Bolt"), QStringLiteral("2")}};
    for (int c = 0; c < header.size(); ++c) {
        type(scene, 0, c, header.at(c));
    }
    for (int r = 0; r < rows.size(); ++r) {
        for (int c = 0; c < 3; ++c) {
            type(scene, r + 1, c, rows.at(r).at(c));
        }
    }
}

void verifySelectedFilterFile(Scene &scene)
{
    using namespace QindaOffice::Calc;
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("selection-filter.xlsx"));
    QString error;
    QVERIFY2(IO::writeXlsxFile(*scene.doc->workbook(), path, &error), qPrintable(error));
    QQO_VERIFY_XLSX_SCHEMA(path);
    Workbook back;
    QVERIFY2(IO::readXlsxFile(path, &back, &error), qPrintable(error));
    const AutoFilter &original = scene.doc->workbook()->sheetAt(0).autoFilter();
    const AutoFilter &saved = back.sheetAt(0).autoFilter();
    QCOMPARE(saved.active, original.active);
    QCOMPARE(saved.range, original.range);
    QCOMPARE(back.sheetAt(0).filteredOutRows(), scene.doc->workbook()->sheetAt(0).filteredOutRows());
    for (auto it = original.columns.cbegin(); it != original.columns.cend(); ++it) {
        QVERIFY(saved.columns.contains(it.key()));
        const auto &roundTrip = saved.columns[it.key()];
        QCOMPARE(roundTrip.kind, it->kind);
        QCOMPARE(roundTrip.values, it->values);
        QCOMPARE(roundTrip.iconSet, it->iconSet);
        QCOMPARE(roundTrip.iconId, it->iconId);
        QCOMPARE(roundTrip.cellColor, it->cellColor);
        QVERIFY(roundTrip.color == it->color);
    }
}

QString str(Scene &scene, int row, int col)
{
    return QindaOffice::Calc::toText(cell(scene, 0, row, col));
}

double num(Scene &scene, int row, int col)
{
    return QindaOffice::Calc::toNumber(cell(scene, 0, row, col)).value_or(-9999.0);
}

QVariantMap level(int key, bool descending = false)
{
    return {{QStringLiteral("key"), key}, {QStringLiteral("by"), QStringLiteral("value")}, {QStringLiteral("descending"), descending},
            {QStringLiteral("customList"), QVariantList()}, {QStringLiteral("color"), QString()}, {QStringLiteral("iconSet"), QString()},
            {QStringLiteral("iconId"), 0}};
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

// Opens the AutoFilter dropdown of a header cell and waits for it.
QObject *openFilterMenu(Scene &scene, int column)
{
    scene.grid->filterButtonClicked(0, column, 90 + 80 * column, 56);
    QObject *menu = popup(scene, "calcFilterMenu");
    if (menu == nullptr || !QTest::qWaitFor([menu] { return menu->property("opened").toBool(); })) {
        return nullptr;
    }
    QTest::qWait(250);
    return menu;
}

void select(Scene &scene, int row1, int col1, int row2, int col2)
{
    scene.grid->setCursorCell(row1, col1);
    scene.grid->setCursorCell(row2, col2, true);
}

} // namespace

class CalcDataUiTest : public QObject {
    Q_OBJECT

private slots:
    void sortDialogSortsOnTwoLevelsInOneUndoStep()
    {
        Scene scene(QSize(1280, 800));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        sales(scene);
        select(scene, 0, 0, 5, 2);
        trigger(scene, ActionId::kCalcSortCustom);
        QVERIFY(dialogOpened(scene, "sortDialog"));
        QObject *dialog = popup(scene, "sortDialog");
        QVERIFY(dialog->property("hasHeader").toBool()); // text over numbers: headers
        QCOMPARE(dialog->property("levels").toList().size(), 1);
        // Region A to Z, then Units largest to smallest.
        dialog->setProperty("levels", QVariantList{level(0), level(2, true)});
        QTest::qWait(150);
        const int steps = scene.doc->undoStack()->count();
        QVERIFY(answer(scene, "sortDialog", true));
        const QStringList regions{QStringLiteral("East"), QStringLiteral("East"), QStringLiteral("West"), QStringLiteral("West"), QStringLiteral("West")};
        const QList<double> units{3, 1, 8, 5, 2};
        for (int r = 0; r < 5; ++r) {
            QCOMPARE(str(scene, r + 1, 0), regions.at(r));
            QCOMPARE(num(scene, r + 1, 2), units.at(r));
        }
        QCOMPARE(str(scene, 0, 0), QStringLiteral("Region")); // the header stayed
        QCOMPARE(scene.doc->undoStack()->count(), steps + 1);
        scene.doc->undoStack()->undo();
        QCOMPARE(num(scene, 1, 2), 3.0);
        QCOMPARE(str(scene, 3, 1), QStringLiteral("Nut"));
        QCOMPARE(num(scene, 5, 2), 2.0);
        // Sorting on a column of numbers largest to smallest alone, from the ribbon's Sort A to Z command.
        select(scene, 0, 0, 5, 2);
        scene.grid->setCursorCell(1, 0);
        trigger(scene, ActionId::kCalcSortAscending);
        QCOMPARE(str(scene, 1, 0), QStringLiteral("East"));
    }

    void selectedCellFiltersUseTheCorrectRangeAndUndoTogether()
    {
        using namespace QindaOffice::Calc;
        Scene scene;
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        sales(scene);
        scene.grid->setCursorCell(1, 0);
        const int before = scene.doc->undoStack()->index();
        trigger(scene, ActionId::kCalcFilterSelectedValue);
        QCOMPARE(scene.doc->undoStack()->index(), before + 1);
        QVERIFY(scene.doc->workbook()->sheetAt(0).autoFilter().active);
        QCOMPARE(scene.doc->workbook()->sheetAt(0).filteredOutRows(), (QSet<qint32>{3, 4, 5}));
        verifySelectedFilterFile(scene);
        scene.doc->undoStack()->undo();
        QVERIFY(!scene.doc->workbook()->sheetAt(0).autoFilter().active);
        QVERIFY(scene.doc->workbook()->sheetAt(0).filteredOutRows().isEmpty());
        // The selected colour is the one painted by a conditional format.
        CondFormatRule rule;
        rule.range = {{1, 2}, {5, 2}};
        rule.op = CondFormatRule::Op::GreaterThan;
        rule.first = 5;
        rule.format.background = Rgb{255, 0, 0};
        scene.doc->setCondFormats({rule});
        scene.grid->setCursorCell(3, 2);
        trigger(scene, ActionId::kCalcFilterSelectedFill);
        QCOMPARE(scene.doc->workbook()->sheetAt(0).filteredOutRows(), (QSet<qint32>{1, 2, 4, 5}));
        verifySelectedFilterFile(scene);
        scene.doc->undoStack()->undo();
        scene.grid->setCursorCell(1, 2); // No Fill selects the complementary rows
        trigger(scene, ActionId::kCalcFilterSelectedFill);
        QCOMPARE(scene.doc->workbook()->sheetAt(0).filteredOutRows(), (QSet<qint32>{3}));
        scene.doc->undoStack()->undo();
        CellStyle font;
        font.fg = Rgb{255, 0, 0};
        const auto fontId = scene.doc->workbook()->addStyle(font);
        scene.doc->workbook()->sheetAt(0).setStyleIdAt({1, 0}, fontId);
        scene.doc->workbook()->sheetAt(0).setStyleIdAt({3, 0}, fontId);
        scene.grid->setCursorCell(1, 0);
        trigger(scene, ActionId::kCalcFilterSelectedFont);
        QCOMPARE(scene.doc->workbook()->sheetAt(0).filteredOutRows(), (QSet<qint32>{2, 4, 5}));
        verifySelectedFilterFile(scene);
        scene.doc->undoStack()->undo();
        trigger(scene, ActionId::kCalcFilterSelectedIcon); // No Icon is an explicit criterion
        QVERIFY(scene.doc->workbook()->sheetAt(0).filteredOutRows().isEmpty());
        QCOMPARE(scene.doc->workbook()->sheetAt(0).autoFilter().columns.first().iconSet, QStringLiteral("3Arrows"));
        QCOMPARE(scene.doc->workbook()->sheetAt(0).autoFilter().columns.first().iconId, -1);
        verifySelectedFilterFile(scene);
        scene.doc->undoStack()->undo();
        // Protected sheets cannot acquire a new AutoFilter through this command.
        SheetProtection protection;
        protection.enabled = true;
        scene.doc->workbook()->sheetAt(0).setProtection(protection);
        const int protectedIndex = scene.doc->undoStack()->index();
        trigger(scene, ActionId::kCalcFilterSelectedValue);
        QCOMPARE(scene.doc->undoStack()->index(), protectedIndex);
        QVERIFY(!scene.doc->workbook()->sheetAt(0).autoFilter().active);
    }

    void selectionFilterMenu_data()
    {
        QTest::addColumn<int>("width");
        QTest::addColumn<QString>("preset");
        QTest::newRow("dark-wide") << 1280 << QStringLiteral("sloom-dark");
        QTest::newRow("dark-narrow") << 520 << QStringLiteral("sloom-dark");
        QTest::newRow("light-wide") << 1280 << QStringLiteral("sloom-light");
        QTest::newRow("light-narrow") << 520 << QStringLiteral("sloom-light");
    }

    void selectionFilterMenu()
    {
        QFETCH(int, width);
        QFETCH(QString, preset);
        Scene scene(QSize(width, 800));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        usePreset(scene, preset.toLatin1().constData());
        sales(scene);
        scene.grid->setCursorCell(1, 0);
        QQuickItem *button = scene.item(QStringLiteral("ribbonAction_sortFilterMenu"));
        QVERIFY(button != nullptr && button->isVisible());
        QTest::mouseClick(scene.window, Qt::LeftButton, Qt::NoModifier,
                          button->mapToScene(QPointF(button->width() / 2, button->height() / 2)).toPoint());
        for (const char *id : {ActionId::kCalcFilterSelectedValue, ActionId::kCalcFilterSelectedFill,
                               ActionId::kCalcFilterSelectedFont, ActionId::kCalcFilterSelectedIcon}) {
            const QString name = QStringLiteral("ribbonMenuItem_") + QString::fromLatin1(id);
            QTRY_VERIFY(scene.window->findChild<QObject *>(name) != nullptr);
            QObject *entry = scene.window->findChild<QObject *>(name);
            QVERIFY(entry->property("visible").toBool());
            QVERIFY(entry->property("enabled").toBool());
        }
        grab(scene, QStringLiteral("selection-filter-%1-%2").arg(preset).arg(width));
        auto *value = scene.window->findChild<QQuickItem *>(QStringLiteral("ribbonMenuItem_calcFilterSelectedValueAction"));
        QVERIFY(value != nullptr);
        QTest::mouseClick(scene.window, Qt::LeftButton, Qt::NoModifier,
                          value->mapToScene(QPointF(value->width() / 2, value->height() / 2)).toPoint());
        QCOMPARE(scene.doc->workbook()->sheetAt(0).filteredOutRows(), (QSet<qint32>{3, 4, 5}));
    }

    void selectedCellFilterBelongsToItsTable()
    {
        using namespace QindaOffice::Calc;
        Scene scene;
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        sales(scene);
        type(scene, 9, 0, QStringLiteral("Region"));
        type(scene, 10, 0, QStringLiteral("South"));
        type(scene, 11, 0, QStringLiteral("North"));
        TableSpec first;
        first.name = QStringLiteral("Sales");
        first.range = {{0, 0}, {5, 2}};
        TableSpec second;
        second.name = QStringLiteral("Regions");
        second.range = {{9, 0}, {11, 0}};
        scene.doc->workbook()->sheetAt(0).setTables({first, second});
        scene.grid->setCursorCell(10, 0);
        const int before = scene.doc->undoStack()->index();
        trigger(scene, ActionId::kCalcFilterSelectedValue);
        const auto &sheet = scene.doc->workbook()->sheetAt(0);
        QVERIFY(!sheet.autoFilter().active);
        QVERIFY(sheet.tables().first().filter.columns.isEmpty());
        QCOMPARE(sheet.tables().last().filter.columns.first().values, (QStringList{QStringLiteral("South")}));
        QCOMPARE(sheet.filteredOutRows(), (QSet<qint32>{11}));
        QCOMPARE(scene.doc->undoStack()->index(), before + 1);
        scene.doc->undoStack()->undo();
        QVERIFY(scene.doc->workbook()->sheetAt(0).tables().last().filter.columns.isEmpty());
        QVERIFY(scene.doc->workbook()->sheetAt(0).filteredOutRows().isEmpty());
    }

    void autoFilterDropdownFiltersAndCounts()
    {
        Scene scene(QSize(1280, 800));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        sales(scene);
        scene.grid->setCursorCell(0, 0);
        trigger(scene, ActionId::kCalcAutoFilter);
        QVERIFY(scene.doc->workbook()->sheetAt(0).autoFilter().active);
        // The sheets are rebuilt by undo: read them through the document each time.
        struct SheetNow {
            Scene &scene;
            QSet<qint32> filteredOutRows() const { return scene.doc->workbook()->sheetAt(0).filteredOutRows(); }
        } sheet{scene};

        // The checklist: search narrows to "East" and OK filters.
        QObject *menu = openFilterMenu(scene, 0);
        QVERIFY(menu != nullptr);
        QCOMPARE(menu->property("column").toInt(), 0);
        QVERIFY(scene.item(QStringLiteral("calcFilterSortAscending")) != nullptr);
        grab(scene, QStringLiteral("M108-filter-menu-1280"));
        QObject *list = scene.item(QStringLiteral("calcFilterValues"));
        QVERIFY(list != nullptr);
        const int steps = scene.doc->undoStack()->count();
        QMetaObject::invokeMethod(list, "search", Q_ARG(QVariant, QStringLiteral("East")));
        QMetaObject::invokeMethod(scene.item(QStringLiteral("calcFilterOk")), "clicked");
        QTRY_COMPARE(sheet.filteredOutRows(), (QSet<qint32>{3, 4, 5}));
        QVERIFY2(scene.host.statusInfo().contains(QStringLiteral("2 of 5 records found")), qPrintable(scene.host.statusInfo()));
        QCOMPARE(scene.doc->undoStack()->count(), steps + 1);
        scene.doc->undoStack()->undo();
        QVERIFY(sheet.filteredOutRows().isEmpty());
        scene.doc->undoStack()->redo();
        QCOMPARE(sheet.filteredOutRows().size(), 3);

        // Text Filters ▸ Contains… opens the Custom AutoFilter on the Product column.
        trigger(scene, ActionId::kCalcFilterClear);
        QVERIFY(sheet.filteredOutRows().isEmpty());
        QObject *productMenu = openFilterMenu(scene, 1);
        QVERIFY(productMenu != nullptr);
        QMetaObject::invokeMethod(productMenu, "dialogRequested", Q_ARG(QString, QStringLiteral("custom")), Q_ARG(int, 1), Q_ARG(int, 10));
        QVERIFY(dialogOpened(scene, "customFilterDialog"));
        QCOMPARE(scene.item(QStringLiteral("customFilterOp1"))->property("currentIndex").toInt(), 10); // Contains
        QVERIFY(setText(scene, "customFilterValue1", QStringLiteral("olt")));
        grab(scene, QStringLiteral("M108-custom-autofilter-1280"));
        QVERIFY(answer(scene, "customFilterDialog", true));
        QCOMPARE(sheet.filteredOutRows(), (QSet<qint32>{1, 3})); // the Nut rows
        QVERIFY2(scene.host.statusInfo().contains(QStringLiteral("3 of 5")), qPrintable(scene.host.statusInfo()));

        // Top 10 on the Units column: the top two numbers, with Product's filter still on (they AND).
        trigger(scene, ActionId::kCalcFilterClear);
        QObject *unitsMenu = openFilterMenu(scene, 2);
        QVERIFY(unitsMenu != nullptr);
        QMetaObject::invokeMethod(unitsMenu, "dialogRequested", Q_ARG(QString, QStringLiteral("top10")), Q_ARG(int, 2), Q_ARG(int, 0));
        QVERIFY(dialogOpened(scene, "top10FilterDialog"));
        scene.item(QStringLiteral("top10Count"))->setProperty("value", 2);
        QVERIFY(answer(scene, "top10FilterDialog", true));
        QCOMPARE(sheet.filteredOutRows(), (QSet<qint32>{1, 2, 5})); // 8 and 5 stay
        // A typed value does not re-filter (rows are marked when the filter is applied, as in Excel); Reapply does.
        type(scene, 1, 2, QStringLiteral("9"));
        QCOMPARE(sheet.filteredOutRows(), (QSet<qint32>{1, 2, 5}));
        trigger(scene, ActionId::kCalcFilterReapply);
        QCOMPARE(sheet.filteredOutRows(), (QSet<qint32>{2, 4, 5})); // the top two are now 9 and 8
        trigger(scene, ActionId::kCalcFilterClear);
        QVERIFY(sheet.filteredOutRows().isEmpty());
    }

    void advancedFilterFiltersInPlaceByACriteriaRange()
    {
        Scene scene(QSize(1280, 800));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        sales(scene);
        type(scene, 0, 4, QStringLiteral("Region"));
        type(scene, 1, 4, QStringLiteral("West"));
        type(scene, 0, 5, QStringLiteral("Units"));
        type(scene, 1, 5, QStringLiteral(">4"));
        scene.grid->setCursorCell(0, 0);
        trigger(scene, ActionId::kCalcAdvancedFilter);
        QVERIFY(dialogOpened(scene, "advancedFilterDialog"));
        QObject *dialog = popup(scene, "advancedFilterDialog");
        QCOMPARE(text(scene, "advancedFilterList"), QStringLiteral("$A$1:$C$6"));
        QVERIFY(setText(scene, "advancedFilterCriteria", QStringLiteral("$E$1:$F$2")));
        grab(scene, QStringLiteral("M108-advanced-filter-1280"));
        const int steps = scene.doc->undoStack()->count();
        QMetaObject::invokeMethod(dialog, "accept");
        QVERIFY(dialogClosed(scene, "advancedFilterDialog"));
        struct SheetNow {
            Scene &scene;
            QSet<qint32> filteredOutRows() const { return scene.doc->workbook()->sheetAt(0).filteredOutRows(); }
        } sheet{scene};
        QCOMPARE(sheet.filteredOutRows(), (QSet<qint32>{1, 2, 5})); // West and more than 4: rows 8 and 5
        QCOMPARE(scene.doc->undoStack()->count(), steps + 1);
        // _FilterDatabase and Criteria are defined as Excel does.
        QVERIFY(scene.doc->workbook()->definedNames().size() >= 1);
        scene.doc->undoStack()->undo();
        QVERIFY(sheet.filteredOutRows().isEmpty());
        // A criteria range that is not a range is refused and the dialog stays.
        trigger(scene, ActionId::kCalcAdvancedFilter);
        QVERIFY(dialogOpened(scene, "advancedFilterDialog"));
        QVERIFY(setText(scene, "advancedFilterCriteria", QStringLiteral("nonsense")));
        QMetaObject::invokeMethod(popup(scene, "advancedFilterDialog"), "accept");
        QTRY_VERIFY(scene.item(QStringLiteral("advancedFilterError")) != nullptr && scene.item(QStringLiteral("advancedFilterError"))->isVisible());
        QVERIFY(dialogOpened(scene, "advancedFilterDialog")); // it closes and opens again with the reason
        QVERIFY(answer(scene, "advancedFilterDialog", false));
    }

    void subtotalInsertsRowsWithAnOutlineAndRemoveAllTakesThemOut()
    {
        Scene scene(QSize(1280, 800));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        sales(scene);
        scene.grid->setCursorCell(0, 0);
        trigger(scene, ActionId::kCalcSubtotal);
        QVERIFY(dialogOpened(scene, "subtotalDialog"));
        QObject *dialog = popup(scene, "subtotalDialog");
        QCOMPARE(dialog->property("state").toMap().value(QStringLiteral("list")).toString(), QStringLiteral("$A$1:$C$6"));
        QCOMPARE(dialog->property("picked").toList(), QVariantList{2}); // the last column of numbers
        grab(scene, QStringLiteral("M108-subtotal-1280"));
        const int steps = scene.doc->undoStack()->count();
        QVERIFY(answer(scene, "subtotalDialog", true));
        QCOMPARE(scene.doc->undoStack()->count(), steps + 1);
        QCOMPARE(str(scene, 3, 0), QStringLiteral("East Total"));
        QCOMPARE(num(scene, 3, 2), 4.0);
        QCOMPARE(str(scene, 7, 0), QStringLiteral("West Total"));
        QCOMPARE(num(scene, 7, 2), 15.0);
        QCOMPARE(str(scene, 8, 0), QStringLiteral("Grand Total"));
        QCOMPARE(num(scene, 8, 2), 19.0);
        QVERIFY(scene.doc->workbook()->sheetAt(0).cellAt({3, 2})->formula.startsWith(QStringLiteral("SUBTOTAL(9,")));
        // The outline: details at level 2, the totals at 1, the grand total at 0 (the 1 2 3 buttons).
        const auto &rows = scene.doc->workbook()->sheetAt(0).outline().lines(QindaOffice::Calc::OutlineAxis::Rows);
        QCOMPARE(rows.value(1).level, 2);
        QCOMPARE(rows.value(3).level, 1);
        QVERIFY(rows.value(8).level == 0);
        grab(scene, QStringLiteral("M108-subtotal-outline-1280"));
        // The 2 button hides the details; the totals still add up.
        const int afterSubtotal = scene.doc->undoStack()->index();
        scene.host.showOutlineLevel(true, 2);
        QVERIFY(scene.doc->workbook()->sheetAt(0).isRowHidden(1));
        QCOMPARE(num(scene, 8, 2), 19.0);
        scene.host.showOutlineLevel(true, 3);
        // The Subtotal is ONE undo step: back past the two level changes, then undo it; redo restores it.
        scene.doc->undoStack()->setIndex(afterSubtotal);
        scene.doc->undoStack()->undo();
        QCOMPARE(str(scene, 3, 0), QStringLiteral("West"));
        QCOMPARE(num(scene, 5, 2), 2.0);
        scene.doc->undoStack()->redo();
        QCOMPARE(str(scene, 3, 0), QStringLiteral("East Total"));
        // Remove All.
        trigger(scene, ActionId::kCalcSubtotal);
        QVERIFY(dialogOpened(scene, "subtotalDialog"));
        QMetaObject::invokeMethod(popup(scene, "subtotalDialog"), "tertiary");
        QVERIFY(answer(scene, "subtotalDialog", false));
        QCOMPARE(str(scene, 3, 0), QStringLiteral("West"));
        QCOMPARE(num(scene, 1, 2), 3.0);
        QVERIFY(scene.doc->workbook()->sheetAt(0).outline().lines(QindaOffice::Calc::OutlineAxis::Rows).isEmpty());
    }

    void autoOutlineClearOutlineAndSettings()
    {
        Scene scene(QSize(1280, 800));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        for (int r = 0; r < 3; ++r) {
            type(scene, r, 0, QString::number(r + 1));
        }
        type(scene, 3, 0, QStringLiteral("=SUM(A1:A3)"));
        for (int r = 4; r < 7; ++r) {
            type(scene, r, 0, QString::number(r));
        }
        type(scene, 7, 0, QStringLiteral("=SUM(A5:A7)"));
        type(scene, 8, 0, QStringLiteral("=A4+A8"));
        scene.grid->setCursorCell(0, 0);
        const int steps = scene.doc->undoStack()->count();
        trigger(scene, ActionId::kCalcAutoOutline);
        QCOMPARE(scene.doc->undoStack()->count(), steps + 1);
        const auto rows = [&] { return scene.doc->workbook()->sheetAt(0).outline().lines(QindaOffice::Calc::OutlineAxis::Rows); };
        // A grand total over the two subtotals nests them: details 2, subtotals 1, the grand total 0.
        QCOMPARE(rows().value(0).level, 2);
        QCOMPARE(rows().value(2).level, 2);
        QCOMPARE(rows().value(4).level, 2);
        QCOMPARE(rows().value(3).level, 1);
        QCOMPARE(rows().value(7).level, 1);
        QCOMPARE(rows().value(8).level, 0);
        QVERIFY2(scene.host.statusMessage().contains(QStringLiteral("3 group")), qPrintable(scene.host.statusMessage()));
        trigger(scene, ActionId::kCalcClearOutline);
        QVERIFY(rows().isEmpty());
        scene.doc->undoStack()->undo();
        QCOMPARE(rows().value(0).level, 2);
        // Settings: the summary rows above their details.
        trigger(scene, ActionId::kCalcOutlineSettings);
        QVERIFY(dialogOpened(scene, "outlineSettingsDialog"));
        QVERIFY(scene.doc->workbook()->sheetAt(0).outline().summaryBelow);
        scene.item(QStringLiteral("outlineSummaryBelow"))->setProperty("checked", false);
        grab(scene, QStringLiteral("M108-outline-settings-1280"));
        QVERIFY(answer(scene, "outlineSettingsDialog", true));
        QVERIFY(!scene.doc->workbook()->sheetAt(0).outline().summaryBelow);
    }

    void recoveryCarriesTheFiltersTheSortStateAndTheTextQueries()
    {
        Scene scene(QSize(1280, 800));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        sales(scene);
        using namespace QindaOffice::Calc;
        Workbook &book = *scene.doc->workbook();
        AutoFilter filter;
        filter.range = {{0, 0}, {5, 2}};
        filter.active = true;
        filter.columns.insert(1, customFilter({FilterCustom::Op::Equal, QStringLiteral("*olt*")}));
        filter.columns.insert(2, top10Filter(true, false, 2));
        SortState sort;
        sort.ref = {{1, 0}, {5, 2}};
        SortCondition by;
        by.ref = {{1, 2}, {5, 2}};
        by.descending = true;
        sort.conditions.append(by);
        filter.sortState = sort;
        book.sheetAt(0).setAutoFilter(filter);
        applyFilters(book, 0);
        TextQuery query;
        query.name = QStringLiteral("feed");
        query.description = QStringLiteral("the feed");
        query.sourceFile = QStringLiteral("/x/feed.csv");
        query.format.comma = false;
        query.format.semicolon = true;
        query.format.codePage = 1252;
        query.refreshOnOpen = true;
        query.refreshMinutes = 7;
        query.fieldTypes = {QStringLiteral("general"), QStringLiteral("text")};
        QVERIFY(importTextQuery(book, 0, {10, 0}, QStringLiteral("a;b\n1;2\n"), query).error.isEmpty());
        const QByteArray payload = scene.doc->recoverySnapshot();
        SpreadsheetDocument restored;
        QString error;
        QVERIFY2(restored.loadRecovery(payload, &error), qPrintable(error));
        const Sheet &back = restored.workbook()->sheetAt(0);
        QCOMPARE(back.autoFilter().columns, book.sheetAt(0).autoFilter().columns);
        QVERIFY(back.autoFilter().sortState.has_value());
        QCOMPARE(back.autoFilter().sortState->conditions.size(), 1);
        QVERIFY(back.autoFilter().sortState->conditions.first().descending);
        QCOMPARE(back.filteredOutRows(), book.sheetAt(0).filteredOutRows());
        QVERIFY(!back.filteredOutRows().isEmpty());
        QCOMPARE(restored.workbook()->textQueries.size(), 1);
        QCOMPARE(restored.workbook()->textQueries.first(), book.textQueries.first());
        QCOMPARE(restored.workbook()->textQueries.first().refreshMinutes, 7);
        QCOMPARE(back.tables().size(), 1);
        QCOMPARE(back.tables().first().queryId, book.textQueries.first().id);
    }

    void theDataTabHoldsEveryNewCommandAtBothWidths()
    {
        const QList<const char *> ids{ActionId::kCalcSortCustom,     ActionId::kCalcFilterClear,   ActionId::kCalcFilterReapply,
                                      ActionId::kCalcAdvancedFilter, ActionId::kCalcSubtotal,      ActionId::kCalcOutlineSettings,
                                      ActionId::kCalcForecastSheet,  ActionId::kCalcDataAnalysis,  ActionId::kCalcFromTextCsv,
                                      ActionId::kCalcConnections};
        for (const int width : {1280, 520}) {
            Scene scene(QSize(width, 700));
            QVERIFY2(scene.ready(), qPrintable(scene.error));
            QVERIFY(QTest::qWaitForWindowExposed(scene.window));
            QQuickItem *ribbon = scene.item(QStringLiteral("officeRibbon"));
            QVERIFY(ribbon != nullptr);
            QVariant ok;
            QMetaObject::invokeMethod(ribbon, "activateTab", Q_RETURN_ARG(QVariant, ok), Q_ARG(QVariant, QStringLiteral("data")));
            QVERIFY(ok.toBool());
            QTest::qWait(300);
            for (const char *id : ids) {
                QQuickItem *button = findItem(ribbon, QStringLiteral("ribbonAction_") + QString::fromLatin1(id));
                QVERIFY2(button != nullptr && button->isVisible(), id);
                QVERIFY2(button->mapToItem(ribbon, QPointF(button->width(), 0)).x() <= ribbon->width() + 1, id); // inside the strip: wrapped, not clipped
                QVERIFY2(scene.host.actions()->entry(QString::fromLatin1(id)) != nullptr, id);
            }
            grab(scene, QStringLiteral("M108-ribbon-data-%1").arg(width));
        }
    }

    void datasetGrabsAtBothWidthsInDarkAndLight()
    {
        for (const QSize size : {QSize(1280, 800), QSize(520, 800)}) {
            Scene scene(size);
            QVERIFY2(scene.ready(), qPrintable(scene.error));
            QVERIFY(QTest::qWaitForWindowExposed(scene.window));
            sales(scene);
            scene.grid->setCursorCell(0, 0);
            trigger(scene, ActionId::kCalcAutoFilter);
            for (const char *preset : {"sloom-dark", "sloom-light"}) {
                usePreset(scene, preset);
                const QString suffix = QStringLiteral("%1%2").arg(QLatin1String(preset) == QLatin1String("sloom-light") ? QStringLiteral("-light") : QString()).arg(QStringLiteral("-%1").arg(size.width()));
                select(scene, 0, 0, 5, 2);
                trigger(scene, ActionId::kCalcSortCustom);
                QVERIFY(dialogOpened(scene, "sortDialog"));
                grab(scene, QStringLiteral("M108-sort-dialog") + suffix);
                QVERIFY(answer(scene, "sortDialog", false));
                QVERIFY(openFilterMenu(scene, 0) != nullptr);
                grab(scene, QStringLiteral("M108-filter-menu") + suffix);
                QMetaObject::invokeMethod(popup(scene, "calcFilterMenu"), "close");
                QTest::qWait(300);
                trigger(scene, ActionId::kCalcSubtotal);
                QVERIFY(dialogOpened(scene, "subtotalDialog"));
                grab(scene, QStringLiteral("M108-subtotal-dialog") + suffix);
                QVERIFY(answer(scene, "subtotalDialog", false));
            }
            usePreset(scene, "sloom-dark");
        }
    }
};

CALC_TEST_MAIN(CalcDataUiTest)
#include "tst_calc_data_ui.moc"
