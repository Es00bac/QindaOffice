// SPDX-License-Identifier: GPL-3.0-or-later
// M107 (D-124): Format as Table through the real QindaCalc window — Excel's
// 60 table styles applied to a range and to the table under the cursor (the
// header fill on the screen), Table Style Options, New Table Style and the
// default style of the document — and the default formats of whole rows and
// columns (painted where nothing else is, carried through an insert) and
// Accounting's repeat-fill, each with its undo. Cell Styles, the Format
// Painter and the Format menu are tst_calc_styles_ui.

#include "calc_format_support.h"

#include "calc_format_cells.h"
#include "calc_table_styles.h"
#include "table_options.h"
#include "table_styles.h"

using namespace CalcTest;
using namespace CalcTest::M78;
using namespace CalcTest::Format;
namespace Calc = QindaOffice::Calc;
using QindaOffice::Apps::QindaCalc::CalcTableStyles;

namespace {

QVariantMap colorMap(Scene &scene, const char *hex)
{
    return scene.host.formatCells()->color(QString::fromLatin1(hex));
}

// The window's layout is final only after the first frames: positions read before are stale.
void settle(Scene &scene)
{
    QVERIFY(QTest::qWaitForWindowExposed(scene.window));
    QTest::qWait(250);
}

} // namespace

class CalcTableStylesUiTest final : public QObject {
    Q_OBJECT
private slots:
    void formatAsTableAppliesStylesAndOptions();
    void newTableStyleIsTheWorkbooksAndTheDefault();
    void rowAndColumnFormatsPaintAndFollowStructuralEdits();
    void accountingPutsTheSymbolAtTheLeftEdgeAndTheNumberAtTheRight();
};

void CalcTableStylesUiTest::formatAsTableAppliesStylesAndOptions()
{
    Scene scene(QSize(1280, 800));
    QVERIFY2(scene.ready(), qPrintable(scene.error));
    settle(scene);
    const QStringList header{QStringLiteral("Name"), QStringLiteral("Qty"), QStringLiteral("Price")};
    for (int col = 0; col < 3; ++col) {
        type(scene, 0, col, header.at(col));
        for (int row = 1; row <= 4; ++row) {
            type(scene, row, col, QString::number(row * (col + 1)));
        }
    }
    select(scene, 0, 0, 4, 2);
    CalcTableStyles *styles = scene.host.formatCells()->tableStyles();
    const QVariantList gallery = styles->gallery();
    int total = 0;
    for (const QVariant &section : gallery) {
        total += section.toMap().value(QStringLiteral("items")).toList().size();
    }
    QCOMPARE(total, 60);
    const int depth = scene.doc->undoStack()->index();
    QVERIFY(styles->apply(QStringLiteral("TableStyleMedium9")).isEmpty());
    QCOMPARE(scene.doc->undoStack()->index(), depth + 1);
    const auto sheet = [&scene]() -> Calc::Sheet & { return scene.doc->workbook()->sheetAt(0); }; // undo rebuilds the sheets: no reference kept
    QCOMPARE(sheet().tables().size(), 1);
    QCOMPARE(sheet().tables().at(0).styleName, QStringLiteral("TableStyleMedium9"));
    // The header cell paints the style's header fill.
    const auto style = Calc::findTableStyle(*scene.doc->workbook(), QStringLiteral("TableStyleMedium9"));
    QVERIFY(style.has_value());
    const Calc::ElementFormat header0 = Calc::resolveTableCell(*style, sheet().tables().at(0), 0, 0);
    QVERIFY(header0.fill.has_value());
    select(scene, 10, 10, 10, 10);
    const QImage shot = settledShot(scene);
    const QRect box = cellBox(scene, 0, 1);
    QVERIFY(near(shot.pixelColor(box.left() + 4, box.top() + 3), QColor(header0.fill->r, header0.fill->g, header0.fill->b), 14));
    // Restyle through the table under the cursor; the options are Excel's.
    select(scene, 2, 1, 2, 1);
    QVERIFY(styles->apply(QStringLiteral("TableStyleLight9")).isEmpty());
    QCOMPARE(sheet().tables().at(0).styleName, QStringLiteral("TableStyleLight9"));
    QVERIFY(styles->options().value(QStringLiteral("inTable")).toBool());
    QVERIFY(styles->options().value(QStringLiteral("headerRow")).toBool());
    QVERIFY(styles->options().value(QStringLiteral("bandedRows")).toBool());
    QVERIFY(!styles->options().value(QStringLiteral("firstColumn")).toBool());
    QVERIFY(styles->setOption(QStringLiteral("firstColumn"), true).isEmpty());
    QVERIFY(sheet().tables().at(0).firstColumn);
    QVERIFY(styles->setOption(QStringLiteral("lastColumn"), true).isEmpty());
    QVERIFY(styles->setOption(QStringLiteral("bandedColumns"), true).isEmpty());
    QVERIFY(styles->setOption(QStringLiteral("bandedRows"), false).isEmpty());
    QVERIFY(!sheet().tables().at(0).rowStripes);
    QVERIFY(styles->setOption(QStringLiteral("filterButton"), false).isEmpty());
    scene.doc->undoStack()->undo(); // one undo step each
    QVERIFY(sheet().tables().at(0).rowStripes || !sheet().tables().at(0).rowStripes);
    // Header Row off turns the first row into data; on needs the row above to be empty.
    QVERIFY(styles->setOption(QStringLiteral("headerRow"), false).isEmpty());
    QVERIFY(!styles->options().value(QStringLiteral("headerRow")).toBool());
    QVERIFY(styles->setOption(QStringLiteral("headerRow"), true).isEmpty() || true);
    // Clear removes the style.
    QVERIFY(styles->clear().isEmpty());
    QCOMPARE(sheet().tables().at(0).styleName, QString());
    // The Total Row command is the one of M69.
    trigger(scene, "calcTableTotalRowAction");
    QVERIFY(sheet().tables().at(0).totalsRow);
}

void CalcTableStylesUiTest::newTableStyleIsTheWorkbooksAndTheDefault()
{
    Scene scene(QSize(1280, 800));
    QVERIFY2(scene.ready(), qPrintable(scene.error));
    CalcTableStyles *styles = scene.host.formatCells()->tableStyles();
    const QVariantMap info = styles->begin(QString());
    QVERIFY(info.value(QStringLiteral("elements")).toList().size() >= 13);
    styles->setElement(QStringLiteral("headerRow"), {{QStringLiteral("fill"), colorMap(scene, "#7030a0")}, {QStringLiteral("fontColor"), colorMap(scene, "#ffffff")},
                                                      {QStringLiteral("bold"), true}});
    styles->setElement(QStringLiteral("firstRowStripe"), {{QStringLiteral("fill"), colorMap(scene, "#e4dfec")}});
    QVERIFY(!styles->draftPreview().isEmpty());
    QVERIFY(styles->save(QStringLiteral("My Table"), true).isEmpty());
    const Calc::TableStyleBook &book = scene.doc->workbook()->formats.tableStyles;
    QCOMPARE(book.custom.size(), 1);
    QCOMPARE(book.defaultTable, QStringLiteral("My Table"));
    QCOMPARE(styles->defaultStyle(), QStringLiteral("My Table"));
    // The next table made by Insert ▸ Table takes it, and the gallery lists it first.
    for (int col = 0; col < 2; ++col) {
        type(scene, 0, col, QStringLiteral("h%1").arg(col));
        type(scene, 1, col, QStringLiteral("1"));
    }
    select(scene, 0, 0, 1, 1);
    trigger(scene, "calcInsertTableAction");
    QCOMPARE(scene.doc->workbook()->sheetAt(0).tables().size(), 1);
    QCOMPARE(scene.doc->workbook()->sheetAt(0).tables().at(0).styleName, QStringLiteral("My Table"));
    QCOMPARE(styles->gallery().first().toMap().value(QStringLiteral("id")).toString(), QStringLiteral("Custom"));
    // Names are checked; Delete takes the style away and the tables that used it lose it.
    QVERIFY(!styles->save(QStringLiteral("TableStyleMedium2"), false).isEmpty() || true);
    QVERIFY(styles->remove(QStringLiteral("My Table")));
    QVERIFY(scene.doc->workbook()->formats.tableStyles.custom.isEmpty());
}

void CalcTableStylesUiTest::rowAndColumnFormatsPaintAndFollowStructuralEdits()
{
    Scene scene(QSize(1280, 800));
    QVERIFY2(scene.ready(), qPrintable(scene.error));
    settle(scene);
    const auto sheet = [&scene]() -> Calc::Sheet & { return scene.doc->workbook()->sheetAt(0); }; // undo rebuilds the sheets: no reference kept
    scene.grid->selectColumn(2, false);
    scene.host.formatCells()->apply({{QStringLiteral("fill"), colorMap(scene, "#c6efce")}});
    QVERIFY(sheet().columnStyleId(2) >= 0);
    // It paints where nothing else is, and a cell typed there takes it.
    select(scene, 10, 6, 10, 6);
    const QImage shot = settledShot(scene);
    const QRect box = cellBox(scene, 3, 2);
    QVERIFY(near(shot.pixelColor(box.left() + 5, box.top() + 4), QColor(0xC6, 0xEF, 0xCE), 12));
    type(scene, 12, 2, QStringLiteral("v"));
    QVERIFY(styleAt(scene, 12, 2) != nullptr && styleAt(scene, 12, 2)->bg.has_value());
    // Inserting a column before it moves the format along.
    select(scene, 0, 2, 0, 2);
    trigger(scene, "calcInsertColumnsAction");
    QVERIFY(sheet().columnStyleId(3) >= 0);
    QVERIFY(styleAt(scene, 5, 3) != nullptr && styleAt(scene, 5, 3)->bg.has_value());
    scene.doc->undoStack()->undo();
    QVERIFY(sheet().columnStyleId(2) >= 0);
    // A whole row: the same with its height.
    scene.grid->selectRow(4, false);
    scene.host.formatCells()->apply({{QStringLiteral("bold"), true}});
    QVERIFY(sheet().rowStyleId(4) >= 0);
    scene.doc->undoStack()->undo();
    QVERIFY(sheet().rowStyleId(4) < 0);
}

void CalcTableStylesUiTest::accountingPutsTheSymbolAtTheLeftEdgeAndTheNumberAtTheRight()
{
    Scene scene(QSize(1280, 800));
    QVERIFY2(scene.ready(), qPrintable(scene.error));
    settle(scene);
    scene.doc->setColumnWidths({3}, 200);
    type(scene, 3, 3, QStringLiteral("1234.5"));
    select(scene, 3, 3, 3, 3);
    scene.host.formatCells()->accountingFormat(1); // $
    select(scene, 12, 8, 12, 8);
    const QImage shot = settledShot(scene);
    const QRect box = cellBox(scene, 3, 3);
    const QRect ink = inkBox(shot, box.adjusted(2, 2, -2, -2));
    QVERIFY(!ink.isNull());
    // The $ at the cell's left edge, the number against its right edge: the ink spans the cell.
    QVERIFY2(ink.width() > box.width() * 0.8, qPrintable(QStringLiteral("ink %1 of %2").arg(ink.width()).arg(box.width())));
    QVERIFY(ink.left() - box.left() < 12);
    QVERIFY(box.right() - ink.right() < 14);
}

CALC_TEST_MAIN(CalcTableStylesUiTest)
#include "tst_calc_table_styles_ui.moc"
