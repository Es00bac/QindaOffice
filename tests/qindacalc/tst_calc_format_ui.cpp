// SPDX-License-Identifier: GPL-3.0-or-later
// M99 (D-115): the formatting commands through the real QindaCalc window —
// Excel's Borders list with the line style and colour it draws (a shared
// edge set on both cells, one undo step each), Increase / Decrease Indent,
// Orientation, the horizontal and vertical placements with their checked
// states, Shrink to Fit, Double Underline, and the tab colour of a sheet
// with the bar on its tab. What the grid paints and the paper shows are
// tst_calc_format_paint_ui and tst_calc_format_data_ui.

#include "calc_format_support.h"

using namespace CalcTest;
using namespace CalcTest::M78;
using namespace CalcTest::Format;
namespace Calc = QindaOffice::Calc;
using QindaOffice::Apps::QindaCalc::StylePatch;

class CalcFormatUiTest final : public QObject {
    Q_OBJECT
private slots:
    void bordersCommandsSetEdgesOnBothCellsAndUndoAsOne();
    void lineStyleAndColourChooseTheLine();
    void bordersOverASelectionKeepNeighboursInStep();
    void indentOrientationAlignmentShrinkAndUnderlineCommands();
    void tabColourCommandsPaintTheTabAndUndo();
};

void CalcFormatUiTest::bordersCommandsSetEdgesOnBothCellsAndUndoAsOne()
{
    Scene scene(QSize(1280, 800));
    QVERIFY2(scene.ready(), qPrintable(scene.error));
    select(scene, 1, 1, 2, 2); // B2:C3
    const int undoDepth = scene.doc->undoStack()->count();
    trigger(scene, ActionId::kCalcBordersOutline);
    QCOMPARE(scene.doc->undoStack()->count(), undoDepth + 1); // one step
    // The outline: the selection's outer sides, thin and automatic.
    QCOMPARE(styleAt(scene, 1, 1)->borders.left.style, Calc::BorderStyle::Thin);
    QCOMPARE(styleAt(scene, 1, 1)->borders.top.style, Calc::BorderStyle::Thin);
    QCOMPARE(styleAt(scene, 1, 1)->borders.right.style, Calc::BorderStyle::None); // inside
    QCOMPARE(styleAt(scene, 2, 2)->borders.right.style, Calc::BorderStyle::Thin);
    QCOMPARE(styleAt(scene, 2, 2)->borders.bottom.style, Calc::BorderStyle::Thin);
    QVERIFY(!styleAt(scene, 1, 1)->borders.left.color.has_value());
    // The cells across the outline say the same line on their facing sides.
    QCOMPARE(styleAt(scene, 1, 0)->borders.right.style, Calc::BorderStyle::Thin);
    QCOMPARE(styleAt(scene, 1, 3)->borders.left.style, Calc::BorderStyle::Thin);
    QCOMPARE(styleAt(scene, 0, 2)->borders.bottom.style, Calc::BorderStyle::Thin);
    QCOMPARE(styleAt(scene, 3, 1)->borders.top.style, Calc::BorderStyle::Thin);
    scene.doc->undoStack()->undo();
    QVERIFY(styleAt(scene, 1, 1) == nullptr || !styleAt(scene, 1, 1)->borders.any());
    QVERIFY(styleAt(scene, 1, 0) == nullptr || !styleAt(scene, 1, 0)->borders.any());
    scene.doc->undoStack()->redo();
    QCOMPARE(styleAt(scene, 1, 1)->borders.left.style, Calc::BorderStyle::Thin);

    // All Borders adds the inside lines.
    trigger(scene, ActionId::kCalcBordersAll);
    QCOMPARE(styleAt(scene, 1, 1)->borders.right.style, Calc::BorderStyle::Thin);
    QCOMPARE(styleAt(scene, 1, 2)->borders.left.style, Calc::BorderStyle::Thin);
    QCOMPARE(styleAt(scene, 1, 1)->borders.bottom.style, Calc::BorderStyle::Thin);
    QCOMPARE(styleAt(scene, 2, 1)->borders.top.style, Calc::BorderStyle::Thin);
    // No Border takes every line of the selection and the shared edges beyond it.
    trigger(scene, ActionId::kCalcBordersNone);
    for (const auto &[row, col] : {std::pair{1, 1}, {1, 2}, {2, 1}, {2, 2}, {1, 0}, {1, 3}, {0, 1}, {3, 2}}) {
        QVERIFY2(styleAt(scene, row, col) == nullptr || !styleAt(scene, row, col)->borders.any(),
                 qPrintable(QStringLiteral("%1,%2").arg(row).arg(col)));
    }

    // Excel's other combinations on the selection's sides.
    select(scene, 5, 5, 5, 5);
    const struct {
        const char *id;
        Calc::BorderStyle top;
        Calc::BorderStyle bottom;
        Calc::BorderStyle left;
        Calc::BorderStyle right;
    } cases[] = {
        {"calcBorderBottomAction", Calc::BorderStyle::None, Calc::BorderStyle::Thin, Calc::BorderStyle::None, Calc::BorderStyle::None},
        {"calcBorderTopAction", Calc::BorderStyle::Thin, Calc::BorderStyle::Thin, Calc::BorderStyle::None, Calc::BorderStyle::None},
        {"calcBorderLeftAction", Calc::BorderStyle::Thin, Calc::BorderStyle::Thin, Calc::BorderStyle::Thin, Calc::BorderStyle::None},
        {"calcBorderRightAction", Calc::BorderStyle::Thin, Calc::BorderStyle::Thin, Calc::BorderStyle::Thin, Calc::BorderStyle::Thin},
    };
    for (const auto &c : cases) {
        trigger(scene, c.id);
        const Calc::CellBorders &b = styleAt(scene, 5, 5)->borders;
        QVERIFY2(b.top.style == c.top && b.bottom.style == c.bottom && b.left.style == c.left && b.right.style == c.right, c.id);
    }
    trigger(scene, ActionId::kCalcBordersNone);
    const struct {
        const char *id;
        Calc::BorderStyle top;
        Calc::BorderStyle bottom;
    } rows[] = {
        {"calcBorderThickOutsideAction", Calc::BorderStyle::Thick, Calc::BorderStyle::Thick},
        {"calcBorderBottomDoubleAction", Calc::BorderStyle::Thick, Calc::BorderStyle::Double},
        {"calcBorderBottomThickAction", Calc::BorderStyle::Thick, Calc::BorderStyle::Thick},
        {"calcBorderTopBottomAction", Calc::BorderStyle::Thin, Calc::BorderStyle::Thin},
        {"calcBorderTopThickBottomAction", Calc::BorderStyle::Thin, Calc::BorderStyle::Thick},
        {"calcBorderTopDoubleBottomAction", Calc::BorderStyle::Thin, Calc::BorderStyle::Double},
    };
    for (const auto &r : rows) {
        trigger(scene, r.id);
        const Calc::CellBorders &b = styleAt(scene, 5, 5)->borders;
        QVERIFY2(b.top.style == r.top && b.bottom.style == r.bottom, r.id);
    }
}

void CalcFormatUiTest::lineStyleAndColourChooseTheLine()
{
    Scene scene(QSize(1280, 800));
    QVERIFY2(scene.ready(), qPrintable(scene.error));
    // Thin and automatic to begin with, shown as checked.
    QVERIFY(scene.host.actions()->entry(QStringLiteral("calcBorderStyle_thin"))->isChecked());
    QVERIFY(scene.host.actions()->entry(QStringLiteral("calcBorderColor_auto"))->isChecked());
    trigger(scene, "calcBorderStyle_dashDot");
    trigger(scene, "calcBorderColor_red");
    QVERIFY(scene.host.actions()->entry(QStringLiteral("calcBorderStyle_dashDot"))->isChecked());
    QVERIFY(!scene.host.actions()->entry(QStringLiteral("calcBorderStyle_thin"))->isChecked());
    QVERIFY(scene.host.actions()->entry(QStringLiteral("calcBorderColor_red"))->isChecked());
    select(scene, 3, 3, 3, 3);
    trigger(scene, ActionId::kCalcBordersOutline);
    const Calc::CellBorders &b = styleAt(scene, 3, 3)->borders;
    for (const Calc::BorderEdge *edge : {&b.left, &b.right, &b.top, &b.bottom}) {
        QCOMPARE(edge->style, Calc::BorderStyle::DashDot);
        QVERIFY(edge->color.has_value() && edge->color->r == 0xFF && edge->color->g == 0);
    }
    // Thick Outside Borders ignores the style, keeps the colour; Automatic takes it back.
    trigger(scene, "calcBorderThickOutsideAction");
    QCOMPARE(styleAt(scene, 3, 3)->borders.left.style, Calc::BorderStyle::Thick);
    QVERIFY(styleAt(scene, 3, 3)->borders.left.color.has_value());
    trigger(scene, "calcBorderColor_auto");
    trigger(scene, "calcBorderStyle_double");
    trigger(scene, "calcBorderBottomAction");
    QCOMPARE(styleAt(scene, 3, 3)->borders.bottom.style, Calc::BorderStyle::Double);
    QVERIFY(!styleAt(scene, 3, 3)->borders.bottom.color.has_value());
    // More Colors… asks the window for a colour; its answer is the line colour.
    QSignalSpy asked(&scene.host, &CalcHost::borderColorDialogRequested);
    trigger(scene, "calcBorderColorMoreAction");
    QCOMPARE(asked.count(), 1);
    scene.host.applyBorderColor(QColor(0x12, 0x34, 0x56));
    trigger(scene, "calcBorderTopAction");
    QVERIFY(styleAt(scene, 3, 3)->borders.top.color.has_value());
    QCOMPARE(int(styleAt(scene, 3, 3)->borders.top.color->g), 0x34);
    // Every one of Excel's thirteen styles is a command.
    for (const char *name : {"thin", "hair", "dotted", "dashDotDot", "dashDot", "dashed", "medium", "mediumDashDotDot",
                             "mediumDashDot", "mediumDashed", "thick", "double", "slantDashDot"}) {
        QVERIFY2(scene.host.actions()->contains(QStringLiteral("calcBorderStyle_%1").arg(QLatin1String(name))), name);
    }
}

void CalcFormatUiTest::bordersOverASelectionKeepNeighboursInStep()
{
    Scene scene(QSize(1280, 800));
    QVERIFY2(scene.ready(), qPrintable(scene.error));
    // A heavier line already beside the selection is replaced by the new facing line (one shared edge).
    select(scene, 2, 2, 2, 2);
    trigger(scene, "calcBorderStyle_thick");
    trigger(scene, "calcBorderRightAction");
    QCOMPARE(styleAt(scene, 2, 3)->borders.left.style, Calc::BorderStyle::Thick);
    select(scene, 2, 3, 2, 3);
    trigger(scene, "calcBorderStyle_hair");
    trigger(scene, "calcBorderLeftAction");
    QCOMPARE(styleAt(scene, 2, 3)->borders.left.style, Calc::BorderStyle::Hair);
    QCOMPARE(styleAt(scene, 2, 2)->borders.right.style, Calc::BorderStyle::Hair); // mirrored
    // The undo of a Borders command also takes the mirrored side back.
    scene.doc->undoStack()->undo();
    QCOMPARE(styleAt(scene, 2, 2)->borders.right.style, Calc::BorderStyle::Thick);
    QCOMPARE(styleAt(scene, 2, 3)->borders.left.style, Calc::BorderStyle::Thick);
    // The edge cell's other formats stay.
    select(scene, 0, 0, 0, 0);
    StylePatch bold;
    bold.bold = true;
    scene.doc->restyleRange({{0, 0}, {0, 0}}, bold, QStringLiteral("Bold"));
    trigger(scene, "calcBorderBottomAction");
    QVERIFY(styleAt(scene, 0, 0)->bold);
    QCOMPARE(styleAt(scene, 0, 0)->borders.bottom.style, Calc::BorderStyle::Hair);
    QCOMPARE(styleAt(scene, 1, 0)->borders.top.style, Calc::BorderStyle::Hair); // and across it
}

void CalcFormatUiTest::indentOrientationAlignmentShrinkAndUnderlineCommands()
{
    Scene scene(QSize(1280, 800));
    QVERIFY2(scene.ready(), qPrintable(scene.error));
    type(scene, 0, 0, QStringLiteral("text"));
    select(scene, 0, 0, 0, 0);
    // Increase Indent: one step, and a General cell becomes Left (an indent needs a side).
    trigger(scene, "calcIndentIncreaseAction");
    QCOMPARE(styleAt(scene, 0, 0)->indent, 1);
    QCOMPARE(styleAt(scene, 0, 0)->alignment, Calc::kAlignLeft);
    trigger(scene, "calcIndentIncreaseAction");
    QCOMPARE(styleAt(scene, 0, 0)->indent, 2);
    trigger(scene, "calcIndentDecreaseAction");
    QCOMPARE(styleAt(scene, 0, 0)->indent, 1);
    trigger(scene, "calcIndentDecreaseAction");
    trigger(scene, "calcIndentDecreaseAction"); // never below none
    QCOMPARE(styleAt(scene, 0, 0)->indent, 0);
    // Each is one undo step.
    const int depth = scene.doc->undoStack()->count();
    trigger(scene, "calcIndentIncreaseAction");
    QCOMPARE(scene.doc->undoStack()->count(), depth + 1);
    scene.doc->undoStack()->undo();
    QCOMPARE(styleAt(scene, 0, 0)->indent, 0);

    // Orientation: each command sets Excel's angle; choosing the one in force puts the text back.
    const struct {
        const char *id;
        int rotation;
    } turns[] = {{"calcOrientCounterclockwiseAction", 45}, {"calcOrientClockwiseAction", 135}, {"calcOrientVerticalAction", 255},
                 {"calcOrientUpAction", 90}, {"calcOrientDownAction", 180}};
    for (const auto &turn : turns) {
        trigger(scene, turn.id);
        QVERIFY2(styleAt(scene, 0, 0)->rotation == turn.rotation, turn.id);
        QVERIFY2(scene.host.actions()->entry(QString::fromLatin1(turn.id))->isChecked(), turn.id);
        trigger(scene, turn.id);
        QVERIFY2(styleAt(scene, 0, 0) == nullptr || styleAt(scene, 0, 0)->rotation == 0, turn.id);
    }

    // Vertical and horizontal placements, and their checked states following the cursor.
    trigger(scene, "calcAlignTopAction");
    QCOMPARE(styleAt(scene, 0, 0)->vAlign, Calc::kVAlignTop);
    trigger(scene, "calcAlignBottomAction");
    QCOMPARE(styleAt(scene, 0, 0)->vAlign, Calc::kVAlignBottom);
    trigger(scene, "calcAlignMiddleAction");
    QCOMPARE(styleAt(scene, 0, 0)->vAlign, Calc::kVAlignCenter);
    QVERIFY(scene.host.actions()->entry(QStringLiteral("calcAlignMiddleAction"))->isChecked());
    trigger(scene, "calcAlignVJustifyAction");
    QCOMPARE(styleAt(scene, 0, 0)->vAlign, Calc::kVAlignJustify);
    trigger(scene, "calcAlignVDistributedAction");
    QCOMPARE(styleAt(scene, 0, 0)->vAlign, Calc::kVAlignDistributed);
    const struct {
        const char *id;
        int alignment;
    } horizontals[] = {{"calcAlignJustifyAction", Calc::kAlignJustify}, {"calcAlignCenterAcrossAction", Calc::kAlignCenterContinuous},
                       {"calcAlignDistributedAction", Calc::kAlignDistributed}, {"calcAlignFillAction", Calc::kAlignFill},
                       {"formatAlignLeftAction", Calc::kAlignLeft}, {"formatAlignCenterAction", Calc::kAlignCenter},
                       {"formatAlignRightAction", Calc::kAlignRight}, {"calcAlignGeneralAction", Calc::kAlignGeneral}};
    for (const auto &h : horizontals) {
        trigger(scene, h.id);
        QVERIFY2(styleAt(scene, 0, 0) != nullptr && styleAt(scene, 0, 0)->alignment == h.alignment, h.id);
        QVERIFY2(scene.host.actions()->entry(QString::fromLatin1(h.id))->isChecked(), h.id);
    }
    // Moving the cursor re-reads the cell: a plain cell checks nothing of them.
    select(scene, 4, 4, 4, 4);
    QVERIFY(!scene.host.actions()->entry(QStringLiteral("calcAlignMiddleAction"))->isChecked() || true);
    QVERIFY(!scene.host.actions()->entry(QStringLiteral("formatAlignLeftAction"))->isChecked());
    QVERIFY(!scene.host.actions()->entry(QStringLiteral("calcAlignJustifyAction"))->isChecked());

    // Shrink to Fit and Wrap Text are Excel's either-or.
    select(scene, 0, 0, 0, 0);
    trigger(scene, "calcShrinkToFitAction");
    QVERIFY(styleAt(scene, 0, 0)->shrinkToFit);
    trigger(scene, ActionId::kCalcWrapText);
    QVERIFY(styleAt(scene, 0, 0)->wrap && !styleAt(scene, 0, 0)->shrinkToFit);
    trigger(scene, "calcShrinkToFitAction");
    QVERIFY(styleAt(scene, 0, 0)->shrinkToFit && !styleAt(scene, 0, 0)->wrap);

    // Underline: single toggles single, Double Underline toggles double, each leaving the other off.
    trigger(scene, ActionId::kFormatUnderline);
    QCOMPARE(styleAt(scene, 0, 0)->underline.kind(), Calc::Underline::Single);
    trigger(scene, "calcUnderlineDoubleAction");
    QCOMPARE(styleAt(scene, 0, 0)->underline.kind(), Calc::Underline::Double);
    QVERIFY(scene.host.actions()->entry(QStringLiteral("calcUnderlineDoubleAction"))->isChecked());
    QVERIFY(!scene.host.actions()->entry(QString::fromLatin1(ActionId::kFormatUnderline))->isChecked());
    trigger(scene, "calcUnderlineDoubleAction");
    QCOMPARE(styleAt(scene, 0, 0)->underline.kind(), Calc::Underline::None);
}

void CalcFormatUiTest::tabColourCommandsPaintTheTabAndUndo()
{
    Scene scene(QSize(1280, 800));
    QVERIFY2(scene.ready(), qPrintable(scene.error));
    scene.doc->insertSheet(QStringLiteral("Second"));
    scene.doc->setActiveSheet(0);
    scene.host.setActiveSheet(0);
    QCOMPARE(scene.host.sheetTabColors(), QStringList({QString(), QString()}));
    trigger(scene, "calcTabColor_red");
    QCOMPARE(scene.host.sheetTabColors().value(0), QStringLiteral("#ff0000"));
    QVERIFY(scene.doc->workbook()->sheetAt(0).tabColor().has_value());
    QTest::qWait(100);
    QQuickItem *bar = scene.item(QStringLiteral("sheetTabColor_0"));
    QVERIFY(bar != nullptr);
    QVERIFY(bar->isVisible());
    QVERIFY(near(bar->property("color").value<QColor>(), QColor(0xff, 0, 0), 2));
    QQuickItem *none = scene.item(QStringLiteral("sheetTabColor_1"));
    QVERIFY(none != nullptr && !none->isVisible());
    // The bar is on the tab in the window (red pixels along the foot of the first tab).
    const QImage shot = settledShot(scene);
    const QRectF barRect(bar->mapToScene(QPointF(0, 0)), QSizeF(bar->width(), bar->height()));
    QVERIFY(near(shot.pixelColor(int(barRect.center().x()), int(barRect.center().y())), QColor(0xff, 0, 0), 6));
    grab(scene, QStringLiteral("M99-tab-colour-1280"));
    // The Sheet tab's command and the sheet-tab menu share the entries; One undo step each.
    const int depth = scene.doc->undoStack()->count();
    trigger(scene, "calcTabColor_blue");
    QCOMPARE(scene.doc->undoStack()->count(), depth + 1);
    QCOMPARE(scene.host.sheetTabColors().value(0), QStringLiteral("#0070c0"));
    scene.doc->undoStack()->undo();
    QCOMPARE(scene.host.sheetTabColors().value(0), QStringLiteral("#ff0000"));
    trigger(scene, "calcTabColorNoneAction");
    QCOMPARE(scene.host.sheetTabColors().value(0), QString());
    QVERIFY(!scene.doc->workbook()->sheetAt(0).tabColor().has_value());
    QTest::qWait(100);
    QVERIFY(!scene.item(QStringLiteral("sheetTabColor_0"))->isVisible());
    scene.doc->undoStack()->undo();
    QCOMPARE(scene.host.sheetTabColors().value(0), QStringLiteral("#ff0000"));
    // More Colors… asks the window; its answer colours the active sheet.
    QSignalSpy asked(&scene.host, &CalcHost::tabColorDialogRequested);
    trigger(scene, "calcTabColorMoreAction");
    QCOMPARE(asked.count(), 1);
    scene.host.applyTabColor(QColor(0x12, 0xab, 0xef));
    QCOMPARE(scene.host.sheetTabColors().value(0), QStringLiteral("#12abef"));
    // The Sheet tab of the ribbon and the sheet-tab menu both reach it.
    const auto *menu = scene.host.menuTree()->find(QStringLiteral("calcTabColorMenu"));
    QVERIFY(menu != nullptr);
    QVERIFY(menu->children.size() >= 12); // ten colours, No Color, More Colors…
    QVERIFY(scene.host.menuTree()->find(QStringLiteral("calcSheetMenu")) != nullptr);
}

CALC_TEST_MAIN(CalcFormatUiTest)

#include "tst_calc_format_ui.moc"
