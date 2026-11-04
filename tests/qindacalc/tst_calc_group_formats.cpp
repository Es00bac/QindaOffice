// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_io/calc_io_schema.h"
#include "calc_m78_support.h"
#include "qindacalc/src/calc_cell_styles.h"
#include "qindacalc/src/calc_format_cells.h"
#include "qindacalc/src/calc_format_plan.h"
#include "xlsx_bridge.h"
#include <QSignalSpy>
using namespace CalcTest;
using namespace CalcTest::M78;
namespace Calc = QindaOffice::Calc;
namespace App = QindaOffice::Apps::QindaCalc;
namespace
{
void seed(App::SpreadsheetDocument &doc)
{
    auto &book = *doc.workbook();
    book.addSheet(QStringLiteral("Second"));
    book.addSheet(QStringLiteral("Untouched"));
    book.setCellValue(0, {0, 0}, Calc::Value(1.25));
    book.setCellValue(1, {0, 0}, Calc::Value(9.1234));
    book.setCellValue(0, {2, 2}, Calc::Value(4.0));
    book.setCellValue(1, {2, 2}, Calc::Value(5.12));
    doc.setSheetGroup({0, 1});
    doc.undoStack()->clear();
}
Calc::CellStyle styleAt(const Calc::Workbook &book, int sheet, Calc::CellAddr at)
{
    const auto *style = book.style(book.sheetAt(sheet).styleIdAt(at));
    return style ? *style : Calc::CellStyle{};
}
const QList<Calc::CellRange> areas{{{0, 0}, {0, 1}}, {{2, 2}, {2, 3}}};
QVariantMap changes()
{
    return {
        {QStringLiteral("bold"), true},
        {QStringLiteral("numberFormat"), QStringLiteral("0.00")},
        {QStringLiteral("borders"), QVariantMap{{QStringLiteral("top"), QVariantMap{{QStringLiteral("style"), 2}}}}},
        {QStringLiteral("merge"), true}};
}
} // namespace
class CalcGroupFormatsTest : public QObject
{
    Q_OBJECT
  private slots:
    void lateProtectionRefusesBeforeAnyFormat_data()
    {
        QTest::addColumn<int>("command");
        for (int i = 0; i < 7; ++i)
            QTest::newRow(qPrintable(QString::number(i))) << i;
    }
    void lateProtectionRefusesBeforeAnyFormat()
    {
        QFETCH(int, command);
        Scene scene(QSize(1280, 760));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        seed(*scene.doc);
        scene.grid->setSelectionAreas(areas);
        auto p = scene.doc->workbook()->sheetAt(1).protection();
        p.enabled = true;
        scene.doc->workbook()->sheetAt(1).setProtection(p);
        const auto before = scene.doc->recoverySnapshot();
        QSignalSpy changed(scene.doc, &App::SpreadsheetDocument::contentChanged);
        QSignalSpy denied(scene.doc, &App::SpreadsheetDocument::editRefused);
        auto *formats = scene.host.formatCells();
        switch (command)
        {
        case 0:
            QVERIFY(!formats->apply(changes()).isEmpty());
            break;
        case 1:
            trigger(scene, "calcIncreaseDecimalAction");
            break;
        case 2:
            trigger(scene, "calcIncreaseFontSizeAction");
            break;
        case 3:
            QVERIFY(!formats->cellStyles()->apply(QStringLiteral("Good")).isEmpty());
            break;
        case 4:
            formats->cellStyles()->begin({});
            QVERIFY(!formats->cellStyles()
                         ->save(QStringLiteral("Group style"), {true, true, true, true, true, true})
                         .isEmpty());
            break;
        case 5:
            scene.doc->mergeAreas(areas, true);
            break;
        case 6:
            scene.doc->mergeAreas(areas, false);
            break;
        }
        QCOMPARE(scene.doc->recoverySnapshot(), before);
        QCOMPARE(scene.doc->undoStack()->count(), 0);
        QCOMPARE(changed.size(), 0);
        QCOMPARE(denied.size(), 1);
        QVERIFY(!scene.doc->isDirty());
        QCOMPARE(scene.doc->activeSheet(), 0);
    }
    void combinedDialogEditsEveryAreaAndSheet_data()
    {
        QTest::addColumn<int>("width");
        QTest::newRow("wide") << 1280;
        QTest::newRow("narrow") << 520;
    }
    void combinedDialogEditsEveryAreaAndSheet()
    {
        QFETCH(int, width);
        Scene scene(QSize(width, 760));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        seed(*scene.doc);
        scene.grid->setSelectionAreas(areas);
        trigger(scene, "calcFormatCellsAction");
        QVERIFY(dialogOpened(scene, "formatCellsDialog"));
        auto *dialog = popup(scene, "formatCellsDialog");
        const auto fields = changes();
        for (auto it = fields.cbegin(); it != fields.cend(); ++it)
            QVERIFY(QMetaObject::invokeMethod(dialog, "set", Q_ARG(QVariant, it.key()), Q_ARG(QVariant, it.value())));
        QSignalSpy changed(scene.doc, &App::SpreadsheetDocument::contentChanged);
        QVERIFY(answer(scene, "formatCellsDialog", true));
        QCOMPARE(changed.size(), 1);
        QCOMPARE(scene.doc->undoStack()->count(), 1);
        auto &book = *scene.doc->workbook();
        for (int s = 0; s < 2; ++s)
        {
            QCOMPARE(book.sheetAt(s).merges(), areas);
            for (const auto &area : areas)
            {
                const auto style = styleAt(book, s, area.topLeft);
                QVERIFY(style.bold);
                QCOMPARE(style.numberFormat, QStringLiteral("0.00"));
                QCOMPARE(style.borders.top.style, Calc::BorderStyle::Medium);
            }
            QVERIFY(!styleAt(book, s, {1, 0}).bold);
        }
        QVERIFY(book.sheetAt(2).merges().isEmpty());
        QVERIFY(book.sheetAt(2).styleIds().isEmpty());
        scene.doc->undoStack()->undo();
        for (int s = 0; s < 2; ++s)
        {
            QVERIFY(book.sheetAt(s).merges().isEmpty());
            QVERIFY(!styleAt(book, s, {0, 0}).bold);
        }
        scene.doc->undoStack()->redo();
        QCOMPARE(book.sheetAt(1).merges(), areas);
        grab(scene, QStringLiteral("M107-group-format-%1").arg(width));
        // Unmerge intersects the middle of a merge, not only its corners.
        scene.doc->mergeCells({{5, 0}, {8, 3}});
        scene.doc->mergeAreas({{{6, 1}, {6, 2}}}, false);
        for (int s = 0; s < 2; ++s)
            QCOMPARE(book.sheetAt(s).merges(), areas);
    }
    void unmergeActionSeesLaterGroupedSheets()
    {
        Scene scene(QSize(1280, 760));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        seed(*scene.doc);
        auto &book = *scene.doc->workbook();
        book.sheetAt(1).addMerge({{5, 0}, {8, 3}});
        scene.grid->setSelectionAreas({{{6, 1}, {6, 1}}});
        trigger(scene, ActionId::kCalcUnmergeCells);
        QVERIFY(book.sheetAt(1).merges().isEmpty());
        QCOMPARE(scene.doc->undoStack()->count(), 1);
        scene.doc->undoStack()->undo();
        QCOMPARE(book.sheetAt(1).merges().size(), 1);
        QVERIFY(book.sheetAt(0).merges().isEmpty());
    }
    void adjustmentsReadEachSheetsValuesAndTouchOverlapsOnce()
    {
        Scene scene(QSize(1280, 760));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        seed(*scene.doc);
        auto &book = *scene.doc->workbook();
        scene.grid->setSelectionAreas({{{0, 0}, {0, 1}}, {{0, 1}, {0, 2}}, {{2, 2}, {2, 2}}});
        trigger(scene, "calcIncreaseDecimalAction");
        QCOMPARE(styleAt(book, 0, {0, 0}).numberFormat, QStringLiteral("0.000"));
        QCOMPARE(styleAt(book, 1, {0, 0}).numberFormat, QStringLiteral("0.00000"));
        QCOMPARE(styleAt(book, 0, {2, 2}).numberFormat, QStringLiteral("0.0"));
        QCOMPARE(styleAt(book, 1, {2, 2}).numberFormat, QStringLiteral("0.000"));
        QCOMPARE(styleAt(book, 1, {0, 1}).numberFormat, QStringLiteral("0.0"));
        QCOMPARE(scene.doc->undoStack()->count(), 1);
        trigger(scene, "calcIncreaseFontSizeAction");
        for (int s = 0; s < 2; ++s)
            QCOMPARE(styleAt(book, s, {0, 1}).fontSize, 12.0);
        QCOMPARE(scene.doc->undoStack()->count(), 2);
        scene.doc->undoStack()->undo();
        QCOMPARE(styleAt(book, 1, {0, 1}).fontSize, 0.0);
        QCOMPARE(styleAt(book, 1, {0, 0}).numberFormat, QStringLiteral("0.00000"));
    }
    void wholeSheetValueFormatsStaySparseAndRoundTrip()
    {
        Scene scene(QSize(1280, 760));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        seed(*scene.doc);
        auto &book = *scene.doc->workbook();
        Calc::CellStyle large;
        large.fontSize = 20;
        large.numberFormat = QStringLiteral("0.00");
        const auto id = book.addStyle(large);
        for (int s = 0; s < 2; ++s)
        {
            book.sheetAt(s).setRowStyleId(4, id);
            book.sheetAt(s).setColumnStyleId(3, id);
            book.setCellValue(s, {900000, 15000}, Calc::Value(7.123));
        }
        scene.grid->setSelectionAreas({{{0, 0}, {Calc::Sheet::kMaxRows - 1, Calc::Sheet::kMaxCols - 1}}});
        trigger(scene, "calcIncreaseDecimalAction");
        for (int s = 0; s < 2; ++s)
        {
            QCOMPARE(styleAt(book, s, {900000, 15000}).numberFormat, QStringLiteral("0.0000"));
            QCOMPARE(styleAt(book, s, {4, 100}).numberFormat, QStringLiteral("0.000"));
            QCOMPARE(styleAt(book, s, {900001, 15000}).numberFormat, QStringLiteral("0.0"));
            QVERIFY(book.sheetAt(s).styleIds().size() < 20);
            QCOMPARE(book.sheetAt(s).columnStyleIds().size(), Calc::Sheet::kMaxCols);
        }
        QTemporaryDir dir;
        QString error;
        const auto path = dir.filePath(QStringLiteral("formats.xlsx"));
        QVERIFY2(scene.doc->save(path, &error), qPrintable(error));
        QQO_VERIFY_XLSX_SCHEMA(path);
        Calc::Workbook back;
        QVERIFY2(Calc::IO::readXlsxFile(path, &back, &error), qPrintable(error));
        QCOMPARE(styleAt(back, 1, {0, 0}).numberFormat, QStringLiteral("0.00000"));
        QCOMPARE(styleAt(back, 1, {900001, 15000}).numberFormat, QStringLiteral("0.0"));
        const auto second = dir.filePath(QStringLiteral("formats-again.xlsx"));
        QVERIFY2(Calc::IO::writeXlsxFile(back, second, &error), qPrintable(error));
        QQO_VERIFY_XLSX_SCHEMA(second);
        scene.doc->undoStack()->undo();
        QCOMPARE(styleAt(book, 1, {0, 0}).numberFormat, QStringLiteral("General"));
        QCOMPARE(book.sheetAt(1).columnStyleIds().size(), 1);
        scene.doc->undoStack()->redo();
        QCOMPARE(styleAt(book, 1, {0, 0}).numberFormat, QStringLiteral("0.00000"));
    }
    void lateExpansionRefusesCombinedEditAndNewStyle()
    {
        App::SpreadsheetDocument doc;
        seed(doc);
        auto &book = *doc.workbook();
        // Only the later sheet has enough column defaults to make this row
        // edit exceed the explicit crossing limit.
        for (int col = 0; col < 1000; ++col)
            book.sheetAt(1).setColumnStyleId(col, 0);
        const QList<Calc::CellRange> rows{{{0, 0}, {4999, 0}}};
        const auto before = doc.recoverySnapshot();
        App::CellFormatEdit edit;
        edit.style = [](const Calc::Sheet &, Calc::CellStyle *s, qint32, qint32) { s->bold = true; };
        edit.merge = true;
        QString error;
        QVERIFY(!doc.editCellFormats(rows, Calc::LineKind::Rows, edit, QStringLiteral("Formats"), &error));
        QVERIFY(!error.isEmpty());
        QCOMPARE(doc.recoverySnapshot(), before);
        Calc::NamedStyle named;
        named.name = QStringLiteral("Never added");
        QVERIFY(!doc.createNamedStyleAreas(rows, Calc::LineKind::Rows, named).isEmpty());
        QCOMPARE(doc.recoverySnapshot(), before);
        QCOMPARE(doc.undoStack()->count(), 0);
        // A border refusal must precede style and merge writes on every sheet.
        edit.borders = App::BorderPlan{};
        edit.borders->clearAll = true;
        const QList<Calc::CellRange> huge{{{0, 0}, {Calc::Sheet::kMaxRows - 1, Calc::Sheet::kMaxCols - 1}}};
        QVERIFY(!doc.editCellFormats(huge, Calc::LineKind::Cells, edit, QStringLiteral("Borders"), &error));
        QCOMPARE(doc.recoverySnapshot(), before);
    }
    void permittedFormattingKeepsCellLocksAndFutureLineDefaults()
    {
        App::SpreadsheetDocument doc;
        seed(doc);
        auto &book = *doc.workbook();
        auto protection = book.sheetAt(1).protection();
        protection.enabled = true;
        protection.formatCells = false;
        book.sheetAt(1).setProtection(protection);
        Calc::CellStyle original;
        original.italic = true;
        book.sheetAt(1).setColumnStyleId(3, book.addStyle(original));
        Calc::NamedStyle font;
        font.name = QStringLiteral("Font only");
        font.includes = Calc::groupBit(Calc::StyleGroup::Font);
        font.format.bold = true;
        const QList<Calc::CellRange> rows{{{4, 0}, {4, 0}}, {{8, 0}, {8, 0}}};
        QVERIFY(doc.createNamedStyleAreas(rows, Calc::LineKind::Rows, font).isEmpty());
        for (int s = 0; s < 2; ++s)
        {
            QVERIFY(styleAt(book, s, {4, 15000}).bold);
            QVERIFY(styleAt(book, s, {8, 3}).bold);
            QVERIFY(styleAt(book, s, {4, 15000}).locked);
            QVERIFY(!styleAt(book, s, {5, 15000}).bold);
            book.setCellValue(s, {4, 15000}, Calc::Value(3.0));
            QVERIFY(styleAt(book, s, {4, 15000}).bold);
        }
        const auto before = doc.recoverySnapshot();
        App::CellFormatEdit edit;
        edit.style = [](const Calc::Sheet &, Calc::CellStyle *s, qint32, qint32) { s->locked = false; };
        edit.touchesProtection = true;
        QVERIFY(!doc.editCellFormats(rows, Calc::LineKind::Rows, edit, QStringLiteral("Unlock")));
        QCOMPARE(doc.recoverySnapshot(), before);
        QVERIFY(!doc.applyNamedStyleAreas(rows, Calc::LineKind::Rows, QStringLiteral("Normal")).isEmpty());
        QCOMPARE(doc.recoverySnapshot(), before);
        QCOMPARE(doc.undoStack()->count(), 1);
    }
    void normalUsesTheStoredDefinitionOnItsFirstApplication()
    {
        App::SpreadsheetDocument doc;
        seed(doc);
        auto &book = *doc.workbook();
        QVERIFY(book.formats.namedStyles.isEmpty());
        QVERIFY(doc.applyNamedStyleAreas(areas, Calc::LineKind::Cells, QStringLiteral("Normal")).isEmpty());
        for (int s = 0; s < 2; ++s)
            QCOMPARE(styleAt(book, s, {0, 0}).vAlign, int(Calc::kVAlignBottom));
        QCOMPARE(book.formats.namedStyles.size(), 1);
        QCOMPARE(doc.undoStack()->count(), 1);
        doc.undoStack()->undo();
        QVERIFY(book.formats.namedStyles.isEmpty());
    }
    void namedStylesAndTabColoursHaveOneGroupUndo()
    {
        Scene scene(QSize(1280, 760));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        seed(*scene.doc);
        auto &book = *scene.doc->workbook();
        scene.grid->setSelectionAreas(areas);
        auto *styles = scene.host.formatCells()->cellStyles();
        QVERIFY(styles->apply(QStringLiteral("Good")).isEmpty());
        const int good = Calc::namedStyleIndex(book, QStringLiteral("Good"));
        QVERIFY(good >= 0);
        for (int s = 0; s < 2; ++s)
            for (const auto &area : areas)
                QCOMPARE(styleAt(book, s, area.topLeft).parentStyle, good);
        QCOMPARE(scene.doc->undoStack()->count(), 1);
        scene.doc->undoStack()->undo();
        QCOMPARE(Calc::namedStyleIndex(book, QStringLiteral("Good")), -1);
        scene.doc->undoStack()->redo();
        styles->begin({});
        QVERIFY(styles->save(QStringLiteral("Grouped custom"), {true, true, true, true, true, true}).isEmpty());
        const int custom = Calc::namedStyleIndex(book, QStringLiteral("Grouped custom"));
        for (int s = 0; s < 2; ++s)
            QCOMPARE(styleAt(book, s, {2, 2}).parentStyle, custom);
        QCOMPARE(scene.doc->undoStack()->count(), 2);
        scene.doc->undoStack()->undo();
        QCOMPARE(Calc::namedStyleIndex(book, QStringLiteral("Grouped custom")), -1);
        scene.doc->undoStack()->redo();
        const Calc::StyleColor red(Calc::Rgb{255, 0, 0});
        book.sheetAt(0).setTabColor(red); // an already-matching active tab must not skip its peers
        scene.host.applyTabColor(QColor(Qt::red));
        QCOMPARE(book.sheetAt(1).tabColor(), std::optional(red));
        QVERIFY(!book.sheetAt(2).tabColor());
        QCOMPARE(scene.doc->undoStack()->count(), 3);
        scene.doc->undoStack()->undo();
        QCOMPARE(book.sheetAt(0).tabColor(), std::optional(red));
        QVERIFY(!book.sheetAt(1).tabColor());
        scene.doc->undoStack()->redo();
        scene.doc->setSheetTabColor(2, red);
        QCOMPARE(book.sheetAt(2).tabColor(), std::optional(red));
        trigger(scene, "calcTabColorNoneAction");
        QVERIFY(!book.sheetAt(0).tabColor());
        QVERIFY(!book.sheetAt(1).tabColor());
        QCOMPARE(book.sheetAt(2).tabColor(), std::optional(red));
        book.protection.lockStructure = true;
        const auto before = scene.doc->recoverySnapshot();
        const auto depth = scene.doc->undoStack()->count();
        scene.host.applyTabColor(QColor(Qt::red));
        QCOMPARE(scene.doc->recoverySnapshot(), before);
        QCOMPARE(scene.doc->undoStack()->count(), depth);
    }
};
CALC_TEST_MAIN(CalcGroupFormatsTest)
#include "tst_calc_group_formats.moc"
