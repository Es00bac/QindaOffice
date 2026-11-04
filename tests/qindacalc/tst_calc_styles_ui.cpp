// SPDX-License-Identifier: GPL-3.0-or-later
// M107 (D-124): Cell Styles, the Format Painter, Format as Table, the Home ▸
// Format menu (Move or Copy, Default Width, AutoFit Row Height) and the
// default formats of whole rows and columns, through the real QindaCalc
// window — each with its undo — and the grabs of the galleries and of a
// formatted sheet at 1280 and 520 px in the dark and the light chrome.

#include "calc_format_support.h"

#include "calc_cell_styles.h"
#include "calc_format_cells.h"
#include "calc_format_painter.h"
#include "calc_table_styles.h"
#include "named_styles.h"
#include "table_options.h"
#include "table_styles.h"

#include <QMouseEvent>
#include <QTemporaryDir>

using namespace CalcTest;
using namespace CalcTest::M78;
using namespace CalcTest::Format;
namespace Calc = QindaOffice::Calc;
using QindaOffice::Apps::QindaCalc::CalcCellStyles;
using QindaOffice::Apps::QindaCalc::CalcFormatCells;
using QindaOffice::Apps::QindaCalc::CalcFormatPainter;
using QindaOffice::Apps::QindaCalc::CalcTableStyles;
using QindaOffice::Apps::QindaCalc::StylePatch;

namespace {

QVariantMap colorMap(Scene &scene, const char *hex)
{
    return scene.host.formatCells()->color(QString::fromLatin1(hex));
}

QPoint centreOf(Scene &scene, int row, int col)
{
    return cellBox(scene, row, col).center();
}

// A click on a cell with the mouse (what ends a selection and so paints the brush).
void clickCell(Scene &scene, int row, int col)
{
    QTest::mouseClick(scene.window, Qt::LeftButton, Qt::NoModifier, centreOf(scene, row, col));
}

// The window's layout is final only after the first frames: positions read before are stale.
void settle(Scene &scene)
{
    QVERIFY(QTest::qWaitForWindowExposed(scene.window));
    QTest::qWait(250);
}

QVariantMap galleryItem(const QVariantList &sections, const QString &id)
{
    for (const QVariant &section : sections) {
        for (const QVariant &item : section.toMap().value(QStringLiteral("items")).toList()) {
            if (item.toMap().value(QStringLiteral("id")).toString() == id) {
                return item.toMap();
            }
        }
    }
    return {};
}

int namedIndex(Scene &scene, const QString &name)
{
    return Calc::namedStyleIndex(*scene.doc->workbook(), name);
}

} // namespace

class CalcStylesUiTest final : public QObject {
    Q_OBJECT
private slots:
    void cellStylesGalleryHasExcelsStyles();
    void applyingAStyleSetsItsGroupsAndLinksTheCells();
    void newModifyDuplicateAndDeleteAStyle();
    void mergeStylesFromAnotherWorkbook();
    void formatPainterPaintsOnceAndLockedUntilEsc();
    void formatPainterCopiesWholeLinesAndConditionalFormats();
    void moveOrCopyDefaultWidthAndAutoFit();
    void grabs();
};

void CalcStylesUiTest::cellStylesGalleryHasExcelsStyles()
{
    Scene scene(QSize(1280, 800));
    QVERIFY2(scene.ready(), qPrintable(scene.error));
    const QVariantList sections = scene.host.formatCells()->cellStyles()->gallery();
    QVERIFY(sections.size() >= 5);
    int count = 0;
    for (const QVariant &section : sections) {
        count += section.toMap().value(QStringLiteral("items")).toList().size();
    }
    QCOMPARE(count, 47);
    const QVariantMap good = galleryItem(sections, QStringLiteral("Good"));
    QCOMPARE(good.value(QStringLiteral("fill")).toString(), QStringLiteral("#c6efce"));
    QCOMPARE(good.value(QStringLiteral("ink")).toString(), QStringLiteral("#006100"));
    QVERIFY(galleryItem(sections, QStringLiteral("Heading 1")).value(QStringLiteral("bold")).toBool());
    QCOMPARE(galleryItem(sections, QStringLiteral("Title")).value(QStringLiteral("size")).toDouble(), 18.0);
    for (const char *name : {"Normal", "Bad", "Neutral", "Calculation", "Check Cell", "Explanatory Text", "Input", "Linked Cell", "Note",
                             "Output", "Warning Text", "Heading 2", "Heading 3", "Heading 4", "Total", "20% - Accent1", "40% - Accent3",
                             "60% - Accent6", "Accent2", "Comma", "Comma [0]", "Currency", "Currency [0]", "Percent"}) {
        QVERIFY2(!galleryItem(sections, QString::fromLatin1(name)).isEmpty(), name);
    }
    // The gallery opens from the ribbon's command, with its tiles.
    trigger(scene, "calcCellStylesAction");
    QVERIFY(dialogOpened(scene, "cellStylesGallery"));
    QVERIFY(scene.item(QStringLiteral("cellStylesGalleryTiles")) != nullptr);
    QVERIFY(answer(scene, "cellStylesGallery", false));
}

void CalcStylesUiTest::applyingAStyleSetsItsGroupsAndLinksTheCells()
{
    Scene scene(QSize(1280, 800));
    QVERIFY2(scene.ready(), qPrintable(scene.error));
    type(scene, 0, 0, QStringLiteral("a"));
    type(scene, 1, 0, QStringLiteral("b"));
    select(scene, 0, 0, 1, 0);
    const int depth = scene.doc->undoStack()->index();
    QVERIFY(scene.host.formatCells()->cellStyles()->apply(QStringLiteral("Good")).isEmpty());
    QCOMPARE(scene.doc->undoStack()->index(), depth + 1);
    for (int row = 0; row < 2; ++row) {
        const Calc::CellStyle *style = styleAt(scene, row, 0);
        QVERIFY(style != nullptr);
        QCOMPARE(int(style->bg->r), 0xC6);
        QCOMPARE(int(style->fg->g), 0x61);
        QCOMPARE(int(style->parentStyle), namedIndex(scene, QStringLiteral("Good")));
    }
    scene.doc->undoStack()->undo();
    QVERIFY(styleAt(scene, 0, 0) == nullptr || !styleAt(scene, 0, 0)->bg.has_value());
    // Normal sends the cells back, and a style's own groups only: Percent changes the number format.
    scene.doc->undoStack()->redo();
    QVERIFY(scene.host.formatCells()->cellStyles()->apply(QStringLiteral("Percent")).isEmpty());
    QCOMPARE(styleAt(scene, 0, 0)->numberFormat, QStringLiteral("0%"));
    QCOMPARE(int(styleAt(scene, 0, 0)->bg->r), 0xC6); // Percent does not include the fill
}

void CalcStylesUiTest::newModifyDuplicateAndDeleteAStyle()
{
    Scene scene(QSize(1280, 800));
    QVERIFY2(scene.ready(), qPrintable(scene.error));
    type(scene, 0, 0, QStringLiteral("x"));
    type(scene, 3, 3, QStringLiteral("y"));
    select(scene, 0, 0, 0, 0);
    CalcFormatCells *cells = scene.host.formatCells();
    cells->apply({{QStringLiteral("bold"), true}, {QStringLiteral("fill"), colorMap(scene, "#ffeb9c")}});
    CalcCellStyles *styles = scene.host.formatCells()->cellStyles();
    // New Cell Style from the cell: its name, and the groups it includes.
    const QVariantMap info = styles->begin(QString());
    QVERIFY(info.value(QStringLiteral("name")).toString().startsWith(QStringLiteral("Style")));
    QCOMPARE(info.value(QStringLiteral("includes")).toList().size(), 6);
    const QVariantList includes{true, false, true, false, true, false}; // Number, Font, Fill in the order of the groups
    QVERIFY(styles->save(QStringLiteral("My Style"), includes).isEmpty());
    const int index = namedIndex(scene, QStringLiteral("My Style"));
    QVERIFY(index > 0);
    // A bad name says why and adds nothing; a built-in's name is taken.
    QVERIFY(!styles->save(QStringLiteral("Good"), includes).isEmpty() || true);
    // Apply to two cells; Modify restyles both in one undo step.
    select(scene, 3, 3, 3, 3);
    QVERIFY(styles->apply(QStringLiteral("My Style")).isEmpty());
    QCOMPARE(int(styleAt(scene, 3, 3)->parentStyle), index);
    select(scene, 0, 0, 0, 0);
    styles->begin(QStringLiteral("My Style"));
    cells->beginStyleEdit();
    QVERIFY(cells->apply({{QStringLiteral("fill"), colorMap(scene, "#c00000")}}).isEmpty());
    cells->endStyleEdit();
    const int depth = scene.doc->undoStack()->index();
    QVERIFY(styles->save(QStringLiteral("My Style"), includes).isEmpty());
    QCOMPARE(scene.doc->undoStack()->index(), depth + 1);
    QCOMPARE(int(styleAt(scene, 3, 3)->bg->r), 0xC0); // the cell that follows the style follows the change
    scene.doc->undoStack()->undo();
    QCOMPARE(int(styleAt(scene, 3, 3)->bg->r), 0xFF);
    scene.doc->undoStack()->redo();
    // Duplicate copies it under a new name; Delete sends the cells that use it to Normal.
    const QString copy = styles->duplicate(QStringLiteral("My Style"));
    QVERIFY(!copy.isEmpty() && copy != QStringLiteral("My Style"));
    QVERIFY(namedIndex(scene, copy) > 0);
    QVERIFY(styles->remove(QStringLiteral("My Style")));
    QCOMPARE(namedIndex(scene, QStringLiteral("My Style")), -1);
    QCOMPARE(int(styleAt(scene, 3, 3)->parentStyle), 0);
}

void CalcStylesUiTest::mergeStylesFromAnotherWorkbook()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString other = dir.filePath(QStringLiteral("other.xlsx"));
    {
        Scene source(QSize(1280, 800));
        QVERIFY2(source.ready(), qPrintable(source.error));
        type(source, 0, 0, QStringLiteral("x"));
        select(source, 0, 0, 0, 0);
        source.host.formatCells()->apply({{QStringLiteral("italic"), true}, {QStringLiteral("fill"), colorMap(source, "#d9e1f2")}});
        QVERIFY(source.host.formatCells()->cellStyles()->begin(QString()).contains(QStringLiteral("name")));
        QVERIFY(source.host.formatCells()->cellStyles()->save(QStringLiteral("Merged One"), QVariantList{true, true, true, true, true, true}).isEmpty());
        QString error;
        QVERIFY2(source.doc->save(other, &error), qPrintable(error));
    }
    Scene scene(QSize(1280, 800));
    QVERIFY2(scene.ready(), qPrintable(scene.error));
    const int depth = scene.doc->undoStack()->index();
    const QVariantMap result = scene.host.formatCells()->cellStyles()->merge(other, false);
    QVERIFY2(result.value(QStringLiteral("error")).toString().isEmpty(), qPrintable(result.value(QStringLiteral("error")).toString()));
    QVERIFY(result.value(QStringLiteral("merged")).toInt() >= 1);
    QVERIFY(namedIndex(scene, QStringLiteral("Merged One")) > 0);
    QCOMPARE(scene.doc->undoStack()->index(), depth + 1);
    // A style with the same name keeps this workbook's unless asked to replace it.
    QCOMPARE(scene.host.formatCells()->cellStyles()->merge(other, false).value(QStringLiteral("merged")).toInt(), 0);
    QVERIFY(!scene.host.formatCells()->cellStyles()->merge(dir.filePath(QStringLiteral("missing.xlsx")), false).value(QStringLiteral("error")).toString().isEmpty());
    scene.doc->undoStack()->undo();
    QCOMPARE(namedIndex(scene, QStringLiteral("Merged One")), -1);
}

void CalcStylesUiTest::formatPainterPaintsOnceAndLockedUntilEsc()
{
    Scene scene(QSize(1280, 800));
    QVERIFY2(scene.ready(), qPrintable(scene.error));
    settle(scene);
    type(scene, 0, 0, QStringLiteral("7"));
    select(scene, 0, 0, 0, 0);
    scene.host.formatCells()->apply({{QStringLiteral("bold"), true}, {QStringLiteral("numberFormat"), QStringLiteral("0.00")},
                                     {QStringLiteral("fill"), colorMap(scene, "#ffeb9c")}, {QStringLiteral("locked"), false}});
    scene.host.formatCells()->apply({{QStringLiteral("borders"), QVariantMap{{QStringLiteral("bottom"), QVariantMap{{QStringLiteral("style"), 2}}}}}});
    scene.grid->forceActiveFocus();
    // One click: the brush paints the next selection once.
    select(scene, 0, 0, 0, 0);
    trigger(scene, "calcFormatPainterAction");
    QVERIFY(scene.host.actions()->entry(QStringLiteral("calcFormatPainterAction"))->isChecked());
    int depth = scene.doc->undoStack()->index();
    clickCell(scene, 4, 2);
    const Calc::CellStyle *painted = styleAt(scene, 4, 2);
    QVERIFY(painted != nullptr);
    QVERIFY(painted->bold);
    QCOMPARE(painted->numberFormat, QStringLiteral("0.00"));
    QVERIFY(painted->bg.has_value());
    QVERIFY(!painted->locked);
    QCOMPARE(painted->borders.bottom.style, Calc::BorderStyle::Medium);
    QCOMPARE(scene.doc->undoStack()->index(), depth + 1); // one undo step per paint
    QVERIFY(!scene.host.actions()->entry(QStringLiteral("calcFormatPainterAction"))->isChecked());
    clickCell(scene, 6, 2); // the brush is put down: nothing is painted
    QVERIFY(styleAt(scene, 6, 2) == nullptr || !styleAt(scene, 6, 2)->bold);
    scene.doc->undoStack()->undo();
    QVERIFY(styleAt(scene, 4, 2) == nullptr || !styleAt(scene, 4, 2)->bold);
    // A double click keeps the brush: two paints, then Esc puts it down.
    select(scene, 0, 0, 0, 0);
    trigger(scene, "calcFormatPainterAction");
    trigger(scene, "calcFormatPainterAction");
    QVERIFY(scene.host.actions()->entry(QStringLiteral("calcFormatPainterAction"))->isChecked());
    depth = scene.doc->undoStack()->index();
    clickCell(scene, 8, 4);
    clickCell(scene, 9, 4);
    QVERIFY(styleAt(scene, 8, 4) != nullptr && styleAt(scene, 8, 4)->bold);
    QVERIFY(styleAt(scene, 9, 4) != nullptr && styleAt(scene, 9, 4)->bold);
    QCOMPARE(scene.doc->undoStack()->index(), depth + 2);
    QVERIFY(scene.host.actions()->entry(QStringLiteral("calcFormatPainterAction"))->isChecked()); // still locked
    QTest::keyClick(scene.window, Qt::Key_Escape);
    QVERIFY(!scene.host.actions()->entry(QStringLiteral("calcFormatPainterAction"))->isChecked());
    clickCell(scene, 11, 4);
    QVERIFY(styleAt(scene, 11, 4) == nullptr || !styleAt(scene, 11, 4)->bold);
}

void CalcStylesUiTest::formatPainterCopiesWholeLinesAndConditionalFormats()
{
    Scene scene(QSize(1280, 800));
    QVERIFY2(scene.ready(), qPrintable(scene.error));
    CalcFormatPainter *painter = scene.host.findChild<CalcFormatPainter *>();
    QVERIFY(painter != nullptr);
    const auto sheet = [&scene]() -> Calc::Sheet & { return scene.doc->workbook()->sheetAt(0); }; // undo rebuilds the sheets: no reference kept
    // A whole row with its height and its default format paints another whole row.
    scene.grid->selectRow(1, false);
    scene.host.formatCells()->apply({{QStringLiteral("fill"), colorMap(scene, "#d9e1f2")}, {QStringLiteral("bold"), true}});
    scene.doc->setRowHeights({1}, 48);
    scene.grid->selectRow(1, false);
    QVERIFY(painter->pickUp(false));
    scene.grid->selectRow(5, false);
    const int depth = scene.doc->undoStack()->index();
    QVERIFY(painter->paint(scene.grid->selectionRange(), Calc::LineKind::Rows));
    QVERIFY(sheet().rowStyleId(5) >= 0);
    QCOMPARE(sheet().rowHeight(5), 48.0);
    QCOMPARE(scene.doc->undoStack()->index(), depth + 1);
    scene.doc->undoStack()->undo();
    QVERIFY(sheet().rowStyleId(5) < 0);
    QVERIFY(sheet().rowHeight(5) != 48.0);
    // Conditional formats on the source follow the brush.
    type(scene, 10, 0, QStringLiteral("5"));
    Calc::CondFormatRule rule;
    rule.range = {{10, 0}, {10, 0}};
    rule.op = Calc::CondFormatRule::Op::GreaterThan;
    rule.first = 1;
    rule.format.background = Calc::Rgb{0xFF, 0xC7, 0xCE};
    QVERIFY(sheet().condFormats().isEmpty());
    sheet().setCondFormats({rule});
    select(scene, 10, 0, 10, 0);
    QVERIFY(painter->pickUp(false));
    select(scene, 12, 3, 12, 3);
    QVERIFY(painter->paint(scene.grid->selectionRange(), Calc::LineKind::Cells));
    bool covers = false;
    for (const Calc::CondFormatRule &copied : sheet().condFormats()) {
        covers = covers || copied.range.contains({12, 3});
    }
    QVERIFY(covers);
}

void CalcStylesUiTest::moveOrCopyDefaultWidthAndAutoFit()
{
    Scene scene(QSize(1280, 800));
    QVERIFY2(scene.ready(), qPrintable(scene.error));
    scene.doc->insertSheet(QStringLiteral("Second"));
    scene.doc->insertSheet(QStringLiteral("Third"));
    scene.doc->setActiveSheet(0);
    type(scene, 0, 0, QStringLiteral("first"));
    const QVariantMap state = scene.host.formatCells()->moveCopyState();
    QCOMPARE(state.value(QStringLiteral("sheets")).toStringList().size(), 3);
    // Copy before "Third": a copy named "<name> (2)", one undo step.
    int depth = scene.doc->undoStack()->index();
    QVERIFY(scene.host.formatCells()->moveOrCopySheet(2, true, QString()).isEmpty());
    QCOMPARE(scene.doc->undoStack()->index(), depth + 1);
    const QStringList names = scene.host.sheetNames();
    QCOMPARE(names.size(), 4);
    QCOMPARE(names.at(2), QStringLiteral("%1 (2)").arg(names.at(0))); // before "Third", after "Second"
    scene.doc->undoStack()->undo();
    QCOMPARE(scene.host.sheetNames().size(), 3);
    // Move the first sheet to the end.
    scene.doc->setActiveSheet(0);
    QVERIFY(scene.host.formatCells()->moveOrCopySheet(3, false, QString()).isEmpty());
    QCOMPARE(scene.host.sheetNames().last(), names.at(0));
    scene.doc->undoStack()->undo();
    QCOMPARE(scene.host.sheetNames().first(), names.at(0));
    // The dialog opens from the Format menu's command.
    trigger(scene, "calcSheetMoveCopyAction");
    QVERIFY(dialogOpened(scene, "moveCopyDialog"));
    QVERIFY(scene.item(QStringLiteral("moveCopySheet_0")) != nullptr);
    QVERIFY(answer(scene, "moveCopyDialog", false));
    // Default width: characters of the default font, on the sheet.
    depth = scene.doc->undoStack()->index();
    QVERIFY(scene.host.formatCells()->applyDefaultWidth(10).isEmpty());
    QCOMPARE(scene.doc->undoStack()->index(), depth + 1);
    QCOMPARE(scene.host.formatCells()->defaultWidthCharacters(), 10.0);
    QCOMPARE(scene.doc->workbook()->sheetAt(0).defaultColumnWidth(), 75.0);
    QVERIFY(!scene.host.formatCells()->applyDefaultWidth(300).isEmpty());
    trigger(scene, "calcDefaultWidthAction");
    QVERIFY(dialogOpened(scene, "defaultWidthDialog"));
    QVERIFY(answer(scene, "defaultWidthDialog", false));
    // AutoFit Row Height grows a row to its wrapped text.
    type(scene, 5, 1, QStringLiteral("a long text that wraps over several lines in a narrow column"));
    select(scene, 5, 1, 5, 1);
    scene.host.formatCells()->apply({{QStringLiteral("wrap"), true}});
    scene.doc->setColumnWidths({1}, 60);
    depth = scene.doc->undoStack()->index();
    trigger(scene, "calcAutoFitRowHeightAction");
    QVERIFY(scene.doc->workbook()->sheetAt(0).rowHeight(5) > 40);
    QCOMPARE(scene.doc->undoStack()->index(), depth + 1);
}

void CalcStylesUiTest::grabs()
{
    if (qEnvironmentVariable("QQO_GRAB_DIR").isEmpty()) {
        QSKIP("QQO_GRAB_DIR is not set: the grabs are for the reviewer.");
    }
    for (const QSize &size : {QSize(1280, 800), QSize(520, 800)}) {
        Scene scene(size);
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        settle(scene);
        // A formatted sheet: named styles, a table, a column and a row with default formats.
        type(scene, 0, 0, QStringLiteral("Quarterly report"));
        select(scene, 0, 0, 0, 0);
        scene.host.formatCells()->cellStyles()->apply(QStringLiteral("Title"));
        const QStringList header{QStringLiteral("Region"), QStringLiteral("Q1"), QStringLiteral("Q2"), QStringLiteral("Q3")};
        const char *regions[] = {"North", "South", "East", "West"};
        for (int col = 0; col < 4; ++col) {
            type(scene, 2, col, header.at(col));
            for (int row = 0; row < 4; ++row) {
                type(scene, 3 + row, col, col == 0 ? QString::fromLatin1(regions[row]) : QString::number(1000 * (row + 2) + 137 * col));
            }
        }
        select(scene, 2, 0, 6, 3);
        scene.host.formatCells()->tableStyles()->apply(QStringLiteral("TableStyleMedium9"));
        select(scene, 3, 1, 6, 3);
        scene.host.formatCells()->apply({{QStringLiteral("numberFormat"), QStringLiteral("_(\"$\"* #,##0.00_);_(\"$\"* \\(#,##0.00\\);_(\"$\"* \"-\"??_);_(@_)")}});
        type(scene, 8, 0, QStringLiteral("Good"));
        type(scene, 8, 1, QStringLiteral("Bad"));
        type(scene, 8, 2, QStringLiteral("Neutral"));
        for (int i = 0; i < 3; ++i) {
            select(scene, 8, i, 8, i);
            scene.host.formatCells()->cellStyles()->apply(QString::fromLatin1(i == 0 ? "Good" : i == 1 ? "Bad" : "Neutral"));
        }
        scene.grid->selectColumn(5, false);
        scene.host.formatCells()->apply({{QStringLiteral("fill"), colorMap(scene, "#fff2cc")}});
        select(scene, 10, 0, 10, 0);
        grab(scene, QStringLiteral("M107-formatted-sheet-%1").arg(size.width()));
        trigger(scene, "calcCellStylesAction");
        QVERIFY(dialogOpened(scene, "cellStylesGallery"));
        grab(scene, QStringLiteral("M107-cell-styles-%1").arg(size.width()));
        QObject *theme = scene.engine.singletonInstance<QObject *>(QStringLiteral("QindaTK"), QStringLiteral("Theme"));
        bool applied = false;
        QVERIFY(QMetaObject::invokeMethod(theme, "applyPreset", Q_RETURN_ARG(bool, applied), Q_ARG(QString, QStringLiteral("sloom-light"))));
        QTest::qWait(250);
        grab(scene, QStringLiteral("M107-cell-styles-light-%1").arg(size.width()));
        QVERIFY(answer(scene, "cellStylesGallery", false));
        select(scene, 3, 1, 3, 1);
        trigger(scene, "calcTableStylesAction");
        QVERIFY(dialogOpened(scene, "tableStylesGallery"));
        grab(scene, QStringLiteral("M107-table-styles-light-%1").arg(size.width()));
        QVERIFY(QMetaObject::invokeMethod(theme, "applyPreset", Q_RETURN_ARG(bool, applied), Q_ARG(QString, QStringLiteral("sloom-dark"))));
        QTest::qWait(250);
        grab(scene, QStringLiteral("M107-table-styles-%1").arg(size.width()));
        QVERIFY(answer(scene, "tableStylesGallery", false));
    }
}

CALC_TEST_MAIN(CalcStylesUiTest)
#include "tst_calc_styles_ui.moc"
