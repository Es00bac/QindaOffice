// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_io/calc_io_schema.h"
#include "calc_m78_support.h"
#include "qindacalc/src/calc_format_cells.h"
#include "qindacalc/src/calc_format_painter.h"
#include "xlsx_bridge.h"
#include <QSignalSpy>
#include <limits>
using namespace CalcTest;
using namespace CalcTest::M78;
namespace Calc = QindaOffice::Calc;
namespace App = QindaOffice::Apps::QindaCalc;
namespace Transfer = QindaOffice::CalcTransfer;
namespace
{
void seed(App::SpreadsheetDocument &doc)
{
    doc.workbook()->addSheet(QStringLiteral("Second"));
    doc.workbook()->addSheet(QStringLiteral("Untouched"));
    doc.setSheetGroup({0, 1});
    doc.undoStack()->clear();
}
Calc::CellStyle styleAt(const Calc::Workbook &book, int sheet, Calc::CellAddr at)
{
    const auto *s = book.style(book.sheetAt(sheet).styleIdAt(at));
    return s ? *s : Calc::CellStyle{};
}
} // namespace
class PainterTransactionsTest : public QObject
{
    Q_OBJECT
  private slots:
    void lateTargetsRefuseAllAndKeepHistory_data()
    {
        QTest::addColumn<int>("command");
        for (int i = 0; i < 8; ++i)
            QTest::newRow(qPrintable(QString::number(i))) << i;
    }
    void lateTargetsRefuseAllAndKeepHistory()
    {
        QFETCH(int, command);
        App::SpreadsheetDocument doc;
        seed(doc);
        auto &book = *doc.workbook();
        Calc::CellStyle bold;
        bold.bold = true;
        book.sheetAt(0).setStyleIdAt({0, 0}, book.addStyle(bold));
        book.sheetAt(0).setRowHeight(0, 44);
        book.sheetAt(0).setColumnWidth(0, 144);
        auto &later = book.sheetAt(1);
        auto p = later.protection();
        p.enabled = command < 5;
        p.formatCells = command == 0;
        p.formatRows = command == 1;
        p.formatColumns = command == 2 || command == 3;
        later.setProtection(p);
        if (command == 4)
        {
            Calc::CellStyle unlocked;
            unlocked.locked = false;
            later.setStyleIdAt({2, 0}, book.addStyle(unlocked));
        }
        if (command == 5)
            later.addMerge({{2, 0}, {2, 1}});
        if (command == 6)
        {
            Calc::KeptRule kept;
            kept.ranges = {{{2, 0}, {2, 0}}};
            later.setKeptRules({kept});
        }
        if (command == 7)
            for (int row = 0; row < 1000; ++row)
                later.setRowStyleId(row, 0);
        const auto kind = command == 1                   ? Calc::LineKind::Rows
                          : command == 2 || command == 7 ? Calc::LineKind::Columns
                                                         : Calc::LineKind::Cells;
        const auto brush = Transfer::captureFormatBrush(book, 0, {{0, 0}, {0, 0}}, kind);
        QVERIFY(brush);
        const auto before = doc.recoverySnapshot();
        QSignalSpy changed(&doc, &App::SpreadsheetDocument::contentChanged);
        QSignalSpy denied(&doc, &App::SpreadsheetDocument::editRefused);
        QString error;
        if (command == 3)
            QVERIFY(!doc.setDefaultColumnWidth(175, &error));
        else
            QVERIFY(!doc.paintFormats(*brush,
                                      command == 7 ? QList<Calc::CellRange>{{{0, 0}, {0, 4999}}}
                                                   : QList<Calc::CellRange>{{{2, 0}, {2, 0}}},
                                      kind, &error));
        QVERIFY(!error.isEmpty());
        QCOMPARE(doc.recoverySnapshot(), before);
        QCOMPARE(doc.undoStack()->count(), 0);
        QCOMPARE(changed.size(), 0);
        QCOMPARE(denied.size(), 1);
        QVERIFY(!doc.isDirty());
        QCOMPARE(doc.activeSheet(), 0);
    }
    void defaultWidthUsesFullGroupAndFiniteInput()
    {
        Scene scene(QSize(1280, 760));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        seed(*scene.doc);
        auto &book = *scene.doc->workbook();
        book.sheetAt(0).setColumnWidth(1'000'000 % Calc::Sheet::kMaxCols, 777);
        book.sheetAt(1).setColumnWidth(2, 166);
        QCOMPARE(scene.host.formatCells()->defaultWidthCharacters(), 13.0);
        QSignalSpy changed(scene.doc, &App::SpreadsheetDocument::contentChanged);
        QVERIFY(scene.host.formatCells()->applyDefaultWidth(10).isEmpty());
        QCOMPARE(changed.size(), 1);
        QCOMPARE(scene.doc->undoStack()->count(), 1);
        for (int s = 0; s < 2; ++s)
            QCOMPARE(book.sheetAt(s).defaultColumnWidth(), 75.0);
        QCOMPARE(book.sheetAt(2).defaultColumnWidth(), 0.0);
        QCOMPARE(book.sheetAt(0).columnWidth(1'000'000 % Calc::Sheet::kMaxCols), 777.0);
        QCOMPARE(book.sheetAt(1).columnWidth(2), 166.0);
        QVERIFY(scene.host.formatCells()->applyDefaultWidth(10).isEmpty());
        QCOMPARE(scene.doc->undoStack()->count(), 1);
        for (const auto bad :
             {std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::infinity(), -1.0, 256.0})
            QVERIFY(!scene.host.formatCells()->applyDefaultWidth(bad).isEmpty());
        auto p = book.sheetAt(1).protection();
        p.enabled = true;
        p.formatColumns = false;
        book.sheetAt(1).setProtection(p);
        QVERIFY(scene.host.formatCells()->applyDefaultWidth(12).isEmpty());
        for (int s = 0; s < 2; ++s)
            QCOMPARE(book.sheetAt(s).defaultColumnWidth(), 89.0);
        scene.doc->undoStack()->undo();
        for (int s = 0; s < 2; ++s)
            QCOMPARE(book.sheetAt(s).defaultColumnWidth(), 75.0);
        scene.doc->undoStack()->redo();
        QTemporaryDir dir;
        QString error;
        const auto path = dir.filePath(QStringLiteral("widths.xlsx"));
        QVERIFY2(scene.doc->save(path, &error), qPrintable(error));
        QQO_VERIFY_XLSX_SCHEMA(path);
        Calc::Workbook back;
        QVERIFY2(Calc::IO::readXlsxFile(path, &back, &error), qPrintable(error));
        for (int s = 0; s < 2; ++s)
            QCOMPARE(back.sheetAt(s).defaultColumnWidth(), 89.0);
        // A rejected source must undo ActionEntry's automatic checked toggle.
        scene.grid->setSelectionAreas({{{0, 0}, {0, 0}}, {{2, 2}, {2, 2}}});
        const auto before = scene.doc->recoverySnapshot();
        trigger(scene, "calcFormatPainterAction");
        auto *painter = scene.host.findChild<App::CalcFormatPainter *>();
        QVERIFY(painter && !painter->armed());
        QVERIFY(!scene.host.actions()->entry(QStringLiteral("calcFormatPainterAction"))->isChecked());
        QCOMPARE(scene.doc->recoverySnapshot(), before);
    }
    void paintGroupThroughRealWindow_data()
    {
        QTest::addColumn<int>("width");
        QTest::newRow("wide") << 1280;
        QTest::newRow("narrow") << 520;
    }
    void paintGroupThroughRealWindow()
    {
        QFETCH(int, width);
        Scene scene(QSize(width, 760));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        seed(*scene.doc);
        auto &book = *scene.doc->workbook();
        Calc::CellStyle bold;
        bold.bold = true;
        bold.bg = Calc::StyleColor(Calc::Rgb{255, 235, 156});
        book.sheetAt(0).setStyleIdAt({0, 0}, book.addStyle(bold));
        book.sheetAt(0).addMerge({{0, 0}, {0, 1}});
        book.setCellValue(0, {0, 0}, Calc::Value(QStringLiteral("Brush")));
        const QList<Calc::CellRange> targets{{{3, 0}, {4, 1}}, {{6, 2}, {7, 3}}};
        for (int s = 0; s < 2; ++s)
        {
            book.setCellValue(s, {3, 0}, Calc::Value(7.0 + s));
            book.setCellValue(s, {6, 2}, Calc::Value(9.0 + s));
            book.sheetAt(s).setCommentAt({3, 0}, {QStringLiteral("Author"), QStringLiteral("Keep this note")});
            Calc::ValidationRule validation;
            validation.range = {{3, 0}, {3, 0}};
            validation.min = 1;
            validation.max = 20;
            book.sheetAt(s).setValidations({validation});
        }
        scene.grid->setSelectionAreas({{{0, 0}, {1, 1}}});
        auto *painter = scene.host.findChild<App::CalcFormatPainter *>();
        QVERIFY(painter);
        trigger(scene, "calcFormatPainterAction");
        trigger(scene, "calcFormatPainterAction");
        QVERIFY(painter->armed() && painter->locked());
        scene.grid->setSelectionAreas(targets);
        QSignalSpy changed(scene.doc, &App::SpreadsheetDocument::contentChanged);
        emit scene.grid->selectionReleased(scene.grid->selectionRange());
        QCOMPARE(changed.size(), 1);
        QCOMPARE(scene.doc->undoStack()->count(), 1);
        for (int s = 0; s < 2; ++s)
        {
            QVERIFY(styleAt(book, s, {3, 0}).bold);
            QVERIFY(styleAt(book, s, {6, 2}).bold);
            QVERIFY(book.sheetAt(s).mergeCovering({3, 1}));
            QVERIFY(book.sheetAt(s).mergeCovering({6, 3}));
            QCOMPARE(book.cellValue(s, 3, 0), Calc::Value(7.0 + s));
            QCOMPARE(book.cellValue(s, 6, 2), Calc::Value(9.0 + s));
            QVERIFY(book.sheetAt(s).commentAt({3, 0}));
            QCOMPARE(book.sheetAt(s).validations().size(), 1);
        }
        QVERIFY(book.sheetAt(2).styleIds().isEmpty());
        scene.doc->undoStack()->undo();
        QVERIFY(!book.sheetAt(1).mergeCovering({3, 0}));
        scene.doc->undoStack()->redo();
        QVERIFY(book.sheetAt(1).mergeCovering({3, 0}));
        QVERIFY(painter->armed() && painter->locked());
        QTest::keyClick(scene.window, Qt::Key_Escape);
        QVERIFY(!painter->armed());
        grab(scene, QStringLiteral("M107-group-painter-%1").arg(width));
    }
    void heldNamedBrushSurvivesDefinitionUndoAndIndexReuse()
    {
        App::SpreadsheetDocument doc;
        seed(doc);
        doc.setSheetGroup({});
        auto &book = *doc.workbook();
        Calc::NamedStyle named;
        named.name = QStringLiteral("Captured");
        named.format.bold = true;
        QVERIFY(doc.createNamedStyleAreas({{{0, 0}, {0, 0}}}, Calc::LineKind::Cells, named).isEmpty());
        const auto brush = Transfer::captureFormatBrush(book, 0, {{0, 0}, {0, 0}}, Calc::LineKind::Cells);
        QVERIFY(brush);
        doc.undoStack()->undo();
        QVERIFY(book.formats.namedStyles.isEmpty());
        named.name = QStringLiteral("Replacement");
        named.format.bold = false;
        named.format.italic = true;
        QVERIFY(doc.createNamedStyleAreas({{{0, 1}, {0, 1}}}, Calc::LineKind::Cells, named).isEmpty());
        QCOMPARE(Calc::namedStyleIndex(book, QStringLiteral("Replacement")), 1);
        doc.setSheetGroup({0, 1});
        QVERIFY(doc.paintFormats(*brush, {{{3, 0}, {3, 0}}}, Calc::LineKind::Cells));
        const auto captured = Calc::namedStyleIndex(book, QStringLiteral("Captured"));
        QVERIFY(captured > 1);
        for (int s = 0; s < 2; ++s)
        {
            const auto style = styleAt(book, s, {3, 0});
            QVERIFY(style.bold);
            QCOMPARE(style.parentStyle, captured);
        }
        doc.undoStack()->undo();
        QCOMPARE(Calc::namedStyleIndex(book, QStringLiteral("Captured")), -1);
        doc.undoStack()->redo();
        QTemporaryDir dir;
        QString error;
        const auto path = dir.filePath(QStringLiteral("named-brush.xlsx"));
        QVERIFY2(doc.save(path, &error), qPrintable(error));
        QQO_VERIFY_XLSX_SCHEMA(path);
        Calc::Workbook back;
        QVERIFY2(Calc::IO::readXlsxFile(path, &back, &error), qPrintable(error));
        for (int s = 0; s < 2; ++s)
        {
            const auto style = styleAt(back, s, {3, 0});
            QVERIFY(style.bold);
            QCOMPARE(back.formats.namedStyles.at(style.parentStyle).name, QStringLiteral("Captured"));
        }
    }
};
CALC_TEST_MAIN(PainterTransactionsTest)
#include "tst_calc_painter_transactions.moc"
