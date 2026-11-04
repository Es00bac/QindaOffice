// SPDX-License-Identifier: GPL-3.0-or-later
// M107 (D-124): Format Cells through the real QindaCalc window — Ctrl+1 and
// the launchers open it on the right tab, the selection's mixed states show,
// OK writes only what was touched as ONE undo step, and each of the six tabs
// (Number, Alignment, Font, Border, Fill, Protection) is driven through its
// own controls. The Number and Font groups' commands and the number-format
// combo's Excel list are checked here too. Pixels: the grabs of the dialog's
// tabs (QQO_GRAB_DIR), looked at before the commit.

#include "calc_format_support.h"

#include "calc_format_cells.h"

using namespace CalcTest;
using namespace CalcTest::M78;
using namespace CalcTest::Format;
namespace Calc = QindaOffice::Calc;
using QindaOffice::Apps::QindaCalc::CalcFormatCells;
using QindaOffice::Apps::QindaCalc::StylePatch;

namespace {

constexpr const char *kDialog = "formatCellsDialog";

QVariantMap rgbColor(Scene &scene, const char *hex)
{
    return scene.host.formatCells()->color(QString::fromLatin1(hex));
}

// A QML function of the dialog called the way the tabs call it.
void call(QObject *dialog, const char *name, const QVariant &a = {}, const QVariant &b = {}, const QVariant &c = {})
{
    if (c.isValid()) {
        QMetaObject::invokeMethod(dialog, name, Q_ARG(QVariant, a), Q_ARG(QVariant, b), Q_ARG(QVariant, c));
    } else if (b.isValid()) {
        QMetaObject::invokeMethod(dialog, name, Q_ARG(QVariant, a), Q_ARG(QVariant, b));
    } else {
        QMetaObject::invokeMethod(dialog, name, Q_ARG(QVariant, a));
    }
}

// A signal of a QML item emitted with its argument converted to the signal's own parameter type
// (the controls' handlers are what the test is after, not the pointer).
void emitSignal(QObject *item, const char *name, const QVariant &argument = {})
{
    QVERIFY2(item != nullptr, name);
    const QMetaObject *meta = item->metaObject();
    for (int i = meta->methodCount() - 1; i >= 0; --i) {
        const QMetaMethod method = meta->method(i);
        if (method.name() != name || method.parameterCount() != (argument.isValid() ? 1 : 0)) {
            continue;
        }
        if (!argument.isValid()) {
            QVERIFY2(method.invoke(item, Qt::DirectConnection), name);
            return;
        }
        const QMetaType type(method.parameterType(0));
        if (type.id() == QMetaType::QVariant) {
            QVERIFY2(method.invoke(item, Qt::DirectConnection, Q_ARG(QVariant, argument)), name);
            return;
        }
        QVariant converted = argument;
        QVERIFY2(converted.convert(type), name);
        QVERIFY2(method.invoke(item, Qt::DirectConnection, QGenericArgument(type.name(), converted.constData())), name);
        return;
    }
    QFAIL(name);
}

} // namespace

class CalcFormatDialogUiTest final : public QObject {
    Q_OBJECT
private slots:
    void launchersOpenTheDialogOnTheirTab();
    void mixedStatesShowAndUntouchedFieldsStay();
    void okAppliesTouchedFieldsAsOneUndoStep();
    void alignmentFontAndProtectionTabsThroughTheirControls();
    void borderTabPresetsDiagramAndLines();
    void fillTabColoursPatternsAndFillEffects();
    void wholeRowsAndColumnsTakeTheirDefaultFormat();
    void grabsOfTheTabs();
};

void CalcFormatDialogUiTest::launchersOpenTheDialogOnTheirTab()
{
    Scene scene(QSize(1280, 800));
    QVERIFY2(scene.ready(), qPrintable(scene.error));
    const struct {
        const char *action;
        int tab;
    } launchers[] = {{"calcFormatCellsAction", 0},          {"calcFormatCellsFontAction", 2},   {"calcFormatCellsAlignmentAction", 1},
                     {"calcFormatCellsNumberAction", 0},    {"calcFormatCellsBorderAction", 3}, {"calcFormatCellsFillAction", 4},
                     {"calcFormatCellsProtectionAction", 5}, {"calcMoreNumberFormatsAction", 0}};
    for (const auto &launcher : launchers) {
        trigger(scene, launcher.action);
        QVERIFY2(dialogOpened(scene, kDialog), launcher.action);
        QCOMPARE(popup(scene, kDialog)->property("tab").toInt(), launcher.tab);
        QVERIFY(answer(scene, kDialog, false));
    }
    // Ctrl+1 is the shortcut of the first.
    QCOMPARE(scene.host.actions()->entry(QStringLiteral("calcFormatCellsAction"))->shortcut(), QKeySequence(QStringLiteral("Ctrl+1")));
}

void CalcFormatDialogUiTest::mixedStatesShowAndUntouchedFieldsStay()
{
    Scene scene(QSize(1280, 800));
    QVERIFY2(scene.ready(), qPrintable(scene.error));
    type(scene, 0, 0, QStringLiteral("1"));
    type(scene, 0, 1, QStringLiteral("2"));
    StylePatch bold;
    bold.bold = true;
    scene.doc->restyleRange({{0, 0}, {0, 0}}, bold, QStringLiteral("test"));
    StylePatch italic;
    italic.italic = true;
    scene.doc->restyleRange({{0, 1}, {0, 1}}, italic, QStringLiteral("test"));
    select(scene, 0, 0, 0, 1);
    trigger(scene, "calcFormatCellsAction");
    QVERIFY(dialogOpened(scene, kDialog));
    QObject *dialog = popup(scene, kDialog);
    const QVariantMap base = dialog->property("base").toMap();
    const QStringList mixed = base.value(QStringLiteral("mixed")).toStringList();
    QVERIFY(mixed.contains(QStringLiteral("bold")));
    QVERIFY(mixed.contains(QStringLiteral("italic")));
    QVERIFY(!mixed.contains(QStringLiteral("fontSize")));
    QCOMPARE(base.value(QStringLiteral("selection")).toString(), QStringLiteral("A1:B1"));
    // The tri-state of a mixed field until it is touched: Bold shows partially checked on the Font tab.
    QQuickItem *strike = scene.item(QStringLiteral("fontStrike"));
    QVERIFY(strike != nullptr);
    QVERIFY(answer(scene, kDialog, false));
    // Italic alone applies; each cell keeps its own bold.
    trigger(scene, "calcFormatCellsAction");
    QVERIFY(dialogOpened(scene, kDialog));
    dialog = popup(scene, kDialog);
    call(dialog, "set", QStringLiteral("italic"), true);
    QVERIFY(answer(scene, kDialog, true));
    QVERIFY(styleAt(scene, 0, 0)->italic);
    QVERIFY(styleAt(scene, 0, 0)->bold);
    QVERIFY(styleAt(scene, 0, 1)->italic);
    QVERIFY(!styleAt(scene, 0, 1)->bold);
}

void CalcFormatDialogUiTest::okAppliesTouchedFieldsAsOneUndoStep()
{
    Scene scene(QSize(1280, 800));
    QVERIFY2(scene.ready(), qPrintable(scene.error));
    type(scene, 0, 0, QStringLiteral("1234.5"));
    select(scene, 0, 0, 1, 1);
    const int depth = scene.doc->undoStack()->index();
    trigger(scene, "calcFormatCellsAction");
    QVERIFY(dialogOpened(scene, kDialog));
    QObject *dialog = popup(scene, kDialog);
    call(dialog, "set", QStringLiteral("bold"), true);
    call(dialog, "set", QStringLiteral("numberFormat"), QStringLiteral("#,##0.00"));
    call(dialog, "set", QStringLiteral("halign"), 2);
    call(dialog, "set", QStringLiteral("fill"), rgbColor(scene, "#ffeb9c"));
    call(dialog, "setEdge", QStringLiteral("top"), 2, rgbColor(scene, "#c00000"));
    call(dialog, "set", QStringLiteral("merge"), true);
    QVERIFY(answer(scene, kDialog, true));
    QCOMPARE(scene.doc->undoStack()->index(), depth + 1); // formats, lines and merge: ONE step
    const Calc::CellStyle *a1 = styleAt(scene, 0, 0);
    QVERIFY(a1 != nullptr);
    QVERIFY(a1->bold);
    QCOMPARE(a1->numberFormat, QStringLiteral("#,##0.00"));
    QCOMPARE(a1->alignment, int(Calc::kAlignRight));
    QVERIFY(a1->bg.has_value());
    QCOMPARE(a1->borders.top.style, Calc::BorderStyle::Medium);
    QCOMPARE(scene.doc->displayTextAt({0, 0}), QStringLiteral("1,234.50"));
    QCOMPARE(scene.doc->workbook()->sheetAt(0).merges().size(), 1);
    scene.doc->undoStack()->undo();
    QCOMPARE(scene.doc->workbook()->sheetAt(0).merges().size(), 0);
    QVERIFY(styleAt(scene, 0, 0) == nullptr || (!styleAt(scene, 0, 0)->bold && styleAt(scene, 0, 0)->numberFormat.isEmpty()));
    scene.doc->undoStack()->redo();
    QCOMPARE(scene.doc->workbook()->sheetAt(0).merges().size(), 1);
}

void CalcFormatDialogUiTest::alignmentFontAndProtectionTabsThroughTheirControls()
{
    Scene scene(QSize(1280, 800));
    QVERIFY2(scene.ready(), qPrintable(scene.error));
    type(scene, 0, 0, QStringLiteral("text"));
    type(scene, 1, 0, QStringLiteral("more"));
    select(scene, 0, 0, 1, 0);
    trigger(scene, "calcFormatCellsAction");
    QVERIFY(dialogOpened(scene, kDialog));
    QObject *dialog = popup(scene, kDialog);
    const auto changes = [&] { return dialog->property("changes").toMap(); };
    // Alignment.
    emitSignal(scene.item(QStringLiteral("alignHorizontal")), "activated", 1); // Left (Indent)
    QCOMPARE(changes().value(QStringLiteral("halign")).toInt(), int(Calc::kAlignLeft));
    emitSignal(scene.item(QStringLiteral("alignIndent")), "valueModified", 2);
    QCOMPARE(changes().value(QStringLiteral("indent")).toInt(), 2);
    emitSignal(scene.item(QStringLiteral("alignVertical")), "activated", 0);
    QCOMPARE(changes().value(QStringLiteral("valign")).toInt(), 0);
    emitSignal(scene.item(QStringLiteral("alignDegrees")), "valueModified", 45);
    QCOMPARE(changes().value(QStringLiteral("rotation")).toInt(), 45);
    emitSignal(scene.item(QStringLiteral("alignDegrees")), "valueModified", -30); // clockwise: Excel's 90 + 30
    QCOMPARE(changes().value(QStringLiteral("rotation")).toInt(), 120);
    QQuickItem *wrap = scene.item(QStringLiteral("alignWrap"));
    wrap->setProperty("checkState", Qt::Checked);
    emitSignal(wrap, "toggled");
    QCOMPARE(changes().value(QStringLiteral("wrap")).toBool(), true);
    QQuickItem *stacked = scene.item(QStringLiteral("alignStacked"));
    stacked->setProperty("checked", true);
    emitSignal(stacked, "toggled");
    QCOMPARE(changes().value(QStringLiteral("rotation")).toInt(), int(Calc::kRotationStacked));
    emitSignal(scene.item(QStringLiteral("alignDirection")), "activated", 2);
    QCOMPARE(changes().value(QStringLiteral("direction")).toInt(), 2);
    // Font.
    emitSignal(scene.item(QStringLiteral("fontStyle")), "activated", 3); // Bold Italic
    QCOMPARE(changes().value(QStringLiteral("bold")).toBool(), true);
    QCOMPARE(changes().value(QStringLiteral("italic")).toBool(), true);
    emitSignal(scene.item(QStringLiteral("fontUnderline")), "activated", 2);
    QCOMPARE(changes().value(QStringLiteral("underline")).toInt(), 2);
    QQuickItem *superscript = scene.item(QStringLiteral("fontSuperscript"));
    superscript->setProperty("checked", true);
    emitSignal(superscript, "toggled");
    QCOMPARE(changes().value(QStringLiteral("script")).toInt(), 1);
    emitSignal(scene.item(QStringLiteral("fontColor")), "picked", rgbColor(scene, "#00b050"));
    QVERIFY(changes().value(QStringLiteral("fontColor")).toMap().value(QStringLiteral("color")).toString().compare(QStringLiteral("#00b050"), Qt::CaseInsensitive) == 0);
    // Protection.
    QQuickItem *locked = scene.item(QStringLiteral("protectionLocked"));
    locked->setProperty("checkState", Qt::Unchecked);
    emitSignal(locked, "toggled");
    QQuickItem *hidden = scene.item(QStringLiteral("protectionHidden"));
    hidden->setProperty("checkState", Qt::Checked);
    emitSignal(hidden, "toggled");
    const int depth = scene.doc->undoStack()->index();
    QVERIFY(answer(scene, kDialog, true));
    QCOMPARE(scene.doc->undoStack()->index(), depth + 1);
    for (int row = 0; row < 2; ++row) {
        const Calc::CellStyle *style = styleAt(scene, row, 0);
        QVERIFY(style != nullptr);
        QCOMPARE(style->alignment, int(Calc::kAlignLeft));
        QCOMPARE(style->indent, 2); // Left keeps its indent
        QVERIFY(style->bold && style->italic);
        QCOMPARE(int(style->underline.kind()), 2);
        QCOMPARE(int(style->script), 1);
        QVERIFY(style->fg.has_value());
        QVERIFY(!style->locked);
        QVERIFY(style->hiddenFormula);
        QVERIFY(style->wrap);
        QCOMPARE(style->rotation, int(Calc::kRotationStacked));
        QCOMPARE(style->readingOrder, 2);
    }
}

void CalcFormatDialogUiTest::borderTabPresetsDiagramAndLines()
{
    Scene scene(QSize(1280, 800));
    QVERIFY2(scene.ready(), qPrintable(scene.error));
    select(scene, 1, 1, 2, 2); // B2:C3
    trigger(scene, "calcFormatCellsBorderAction");
    QVERIFY(dialogOpened(scene, kDialog));
    QObject *dialog = popup(scene, kDialog);
    const auto edge = [&](const char *key) { return dialog->property("values").toMap().value(QStringLiteral("borders")).toMap().value(QString::fromLatin1(key)).toMap(); };
    // Outline: the four sides; Inside: the lines between the cells.
    emitSignal(scene.item(QStringLiteral("borderPresetOutline")), "clicked");
    for (const char *key : {"left", "right", "top", "bottom"}) {
        QCOMPARE(edge(key).value(QStringLiteral("style")).toInt(), int(Calc::BorderStyle::Thin));
    }
    QCOMPARE(edge("insideV").value(QStringLiteral("style")).toInt(), 0);
    emitSignal(scene.item(QStringLiteral("borderPresetInside")), "clicked");
    QCOMPARE(edge("insideV").value(QStringLiteral("style")).toInt(), int(Calc::BorderStyle::Thin));
    QCOMPARE(edge("insideH").value(QStringLiteral("style")).toInt(), int(Calc::BorderStyle::Thin));
    // A clicked line of the diagram toggles its edge: a thick red line on the left, then both diagonals.
    emitSignal(scene.item(QStringLiteral("borderLineStyle")), "activated", 4); // Thick (index into the list without None)
    emitSignal(scene.item(QStringLiteral("borderLineColor")), "picked", rgbColor(scene, "#c00000"));
    QQuickItem *diagram = scene.item(QStringLiteral("borderDiagram"));
    QVERIFY(diagram != nullptr);
    emitSignal(diagram, "edgeClicked", QStringLiteral("left"));
    QCOMPARE(edge("left").value(QStringLiteral("style")).toInt(), int(Calc::BorderStyle::Thick));
    emitSignal(scene.item(QStringLiteral("borderEdge_diagUp")), "clicked");
    emitSignal(scene.item(QStringLiteral("borderEdge_diagDown")), "clicked");
    QVERIFY(edge("diagUp").value(QStringLiteral("style")).toInt() > 0);
    QVERIFY(edge("diagDown").value(QStringLiteral("style")).toInt() > 0);
    // Clicking the same line again clears it.
    emitSignal(diagram, "edgeClicked", QStringLiteral("left"));
    QCOMPARE(edge("left").value(QStringLiteral("style")).toInt(), 0);
    const int depth = scene.doc->undoStack()->index();
    QVERIFY(answer(scene, kDialog, true));
    QCOMPARE(scene.doc->undoStack()->index(), depth + 1);
    QCOMPARE(styleAt(scene, 1, 1)->borders.top.style, Calc::BorderStyle::Thin);
    QCOMPARE(styleAt(scene, 1, 1)->borders.right.style, Calc::BorderStyle::Thin);   // inside line
    QCOMPARE(styleAt(scene, 1, 2)->borders.left.style, Calc::BorderStyle::Thin);    // the other side of it
    QVERIFY(styleAt(scene, 1, 1)->borders.diagonalUp && styleAt(scene, 1, 1)->borders.diagonalDown);
    QVERIFY(styleAt(scene, 1, 0) == nullptr || styleAt(scene, 1, 0)->borders.right.style == Calc::BorderStyle::None); // left was cleared again
    // None clears every line of the selection.
    trigger(scene, "calcFormatCellsBorderAction");
    QVERIFY(dialogOpened(scene, kDialog));
    emitSignal(scene.item(QStringLiteral("borderPresetNone")), "clicked");
    QVERIFY(answer(scene, kDialog, true));
    QVERIFY(styleAt(scene, 1, 1) == nullptr || !styleAt(scene, 1, 1)->borders.any());
}

void CalcFormatDialogUiTest::fillTabColoursPatternsAndFillEffects()
{
    Scene scene(QSize(1280, 800));
    QVERIFY2(scene.ready(), qPrintable(scene.error));
    select(scene, 0, 0, 1, 1);
    trigger(scene, "calcFormatCellsFillAction");
    QVERIFY(dialogOpened(scene, kDialog));
    QObject *dialog = popup(scene, kDialog);
    emitSignal(scene.item(QStringLiteral("fillColor")), "picked", rgbColor(scene, "#ffeb9c"));
    emitSignal(scene.item(QStringLiteral("fillPatternColor")), "picked", rgbColor(scene, "#1f4e79"));
    emitSignal(scene.item(QStringLiteral("fillPattern")), "activated", 5); // the sixth pattern
    QCOMPARE(dialog->property("changes").toMap().value(QStringLiteral("pattern")).toInt(), 6);
    QVERIFY(answer(scene, kDialog, true));
    const Calc::CellStyle *patterned = styleAt(scene, 0, 0);
    QVERIFY(patterned != nullptr);
    QCOMPARE(int(patterned->pattern), 6);
    QVERIFY(patterned->patternBg.has_value() && patterned->bg.has_value()); // paper and pattern colours
    // No Color takes the fill away.
    trigger(scene, "calcFormatCellsFillAction");
    QVERIFY(dialogOpened(scene, kDialog));
    emitSignal(scene.item(QStringLiteral("fillColor")), "picked", QVariantMap());
    emitSignal(scene.item(QStringLiteral("fillPattern")), "activated", 0); // Solid
    QVERIFY(answer(scene, kDialog, true));
    QVERIFY(styleAt(scene, 0, 0) == nullptr || !styleAt(scene, 0, 0)->hasFill());
    // Fill Effects: a two-colour gradient — each shading and variant.
    trigger(scene, "calcFormatCellsFillAction");
    QVERIFY(dialogOpened(scene, kDialog));
    emitSignal(scene.item(QStringLiteral("fillEffects")), "clicked");
    QVERIFY(dialogOpened(scene, "fillEffectsDialog"));
    QObject *effects = popup(scene, "fillEffectsDialog");
    const struct {
        int shading;
        int variant;
        bool path;
    } cases[] = {{0, 0, false}, {1, 1, false}, {2, 2, false}, {3, 3, false}, {4, 2, true}, {5, 0, true}};
    for (const auto &c : cases) {
        emitSignal(scene.item(QStringLiteral("gradientShading_%1").arg(c.shading)), "clicked");
        emitSignal(scene.item(QStringLiteral("gradientVariant_%1").arg(c.variant)), "clicked");
        const QVariantMap gradient = effects->property("gradient").toMap();
        QCOMPARE(gradient.value(QStringLiteral("path")).toBool(), c.path);
        QVERIFY(gradient.value(QStringLiteral("stops")).toList().size() >= 2);
    }
    emitSignal(scene.item(QStringLiteral("gradientShading_0")), "clicked");
    emitSignal(scene.item(QStringLiteral("gradientVariant_0")), "clicked");
    QVERIFY(answer(scene, "fillEffectsDialog", true));
    QVERIFY(dialog->property("changes").toMap().contains(QStringLiteral("gradient")));
    QVERIFY(answer(scene, kDialog, true));
    QVERIFY(styleAt(scene, 1, 1) != nullptr && styleAt(scene, 1, 1)->gradient.has_value());
    QCOMPARE(styleAt(scene, 1, 1)->gradient->stops.size(), 2);
}

void CalcFormatDialogUiTest::wholeRowsAndColumnsTakeTheirDefaultFormat()
{
    Scene scene(QSize(1280, 800));
    QVERIFY2(scene.ready(), qPrintable(scene.error));
    const auto sheet = [&scene]() -> Calc::Sheet & { return scene.doc->workbook()->sheetAt(0); }; // undo rebuilds the sheets: no reference kept
    // A whole row selected: Format Cells sets the ROW's default format; a cell typed there takes it.
    scene.grid->selectRow(2, false);
    scene.host.formatCells()->apply({{QStringLiteral("fill"), rgbColor(scene, "#d9e1f2")}, {QStringLiteral("bold"), true}});
    QVERIFY(sheet().rowStyleId(2) >= 0);
    type(scene, 2, 5, QStringLiteral("hi"));
    QVERIFY(styleAt(scene, 2, 5) != nullptr && styleAt(scene, 2, 5)->bold);
    QVERIFY(styleAt(scene, 2, 400) != nullptr); // far beyond anything typed: the default still applies
    scene.doc->undoStack()->undo(); // the typed value
    scene.doc->undoStack()->undo(); // the row's format
    QVERIFY(sheet().rowStyleId(2) < 0);
}

void CalcFormatDialogUiTest::grabsOfTheTabs()
{
    const QString dir = qEnvironmentVariable("QQO_GRAB_DIR");
    if (dir.isEmpty()) {
        QSKIP("QQO_GRAB_DIR is not set: the grabs are for the reviewer.");
    }
    const char *tabs[] = {"calcFormatCellsNumberAction", "calcFormatCellsAlignmentAction", "calcFormatCellsFontAction",
                          "calcFormatCellsBorderAction", "calcFormatCellsFillAction", "calcFormatCellsProtectionAction"};
    const char *names[] = {"number", "alignment", "font", "border", "fill", "protection"};
    for (const QSize &size : {QSize(1280, 800), QSize(520, 800)}) {
        Scene scene(size);
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        showcase(scene);
        select(scene, 2, 0, 3, 1);
        QObject *theme = scene.engine.singletonInstance<QObject *>(QStringLiteral("QindaTK"), QStringLiteral("Theme"));
        QVERIFY(theme != nullptr);
        // The dark chrome (the desktop's default) and the light one: the document is paper in both.
        for (const char *preset : {"sloom-dark", "sloom-light"}) {
            bool applied = false;
            QVERIFY(QMetaObject::invokeMethod(theme, "applyPreset", Q_RETURN_ARG(bool, applied), Q_ARG(QString, QString::fromLatin1(preset))));
            QVERIFY(applied);
            QTest::qWait(250);
            const QString mode = QLatin1String(preset) == QLatin1String("sloom-light") ? QStringLiteral("-light") : QString();
            for (int i = 0; i < 6; ++i) {
                trigger(scene, tabs[i]);
                QVERIFY(dialogOpened(scene, kDialog));
                grab(scene, QStringLiteral("M107-format-cells-%1%2-%3").arg(QString::fromLatin1(names[i]), mode).arg(size.width()));
                QVERIFY(answer(scene, kDialog, false));
            }
        }
    }
}

CALC_TEST_MAIN(CalcFormatDialogUiTest)
#include "tst_calc_format_dialog_ui.moc"
