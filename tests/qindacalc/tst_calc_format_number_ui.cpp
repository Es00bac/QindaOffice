// SPDX-License-Identifier: GPL-3.0-or-later
// M107 (D-124): Format Cells ▸ Number through the real QindaCalc window — each
// of the twelve categories writes the code Excel writes for it (decimal places,
// 1000 separator, symbol, type) with the live Sample, Custom's Type field is
// validated by the engine's number-format parser (the dialog says why and comes
// back; Delete takes a code the workbook added away) — and the Number and Font
// groups' commands (Percent, Comma, Accounting with its currencies, Increase and
// Decrease Decimal, Increase and Decrease Font Size) with the number-format
// combo's Excel list. The other five tabs are tst_calc_format_dialog_ui.

#include "calc_format_support.h"

#include "calc_format_cells.h"

using namespace CalcTest;
using namespace CalcTest::M78;
using namespace CalcTest::Format;
namespace Calc = QindaOffice::Calc;
using QindaOffice::Apps::QindaCalc::CalcFormatCells;

namespace {

constexpr const char *kDialog = "formatCellsDialog";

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

class CalcFormatNumberUiTest final : public QObject {
    Q_OBJECT
private slots:
    void numberTabCategoriesWriteExcelsCodes();
    void customTypeIsValidatedByTheEngine();
    void numberAndFontGroupCommands();
};

void CalcFormatNumberUiTest::numberTabCategoriesWriteExcelsCodes()
{
    Scene scene(QSize(1280, 800));
    QVERIFY2(scene.ready(), qPrintable(scene.error));
    type(scene, 0, 0, QStringLiteral("-1234.567"));
    select(scene, 0, 0, 0, 0);
    trigger(scene, "calcFormatCellsNumberAction");
    QVERIFY(dialogOpened(scene, kDialog));
    QObject *dialog = popup(scene, kDialog);
    CalcFormatCells *cells = scene.host.formatCells();
    // Every category row exists on the tab; the sample follows the code.
    const QVariantList categories = cells->categories();
    QCOMPARE(categories.size(), 12);
    for (const QVariant &category : categories) {
        QVERIFY2(scene.item(QStringLiteral("numberCategory_") + category.toMap().value(QStringLiteral("label")).toString()) != nullptr,
                 qPrintable(category.toMap().value(QStringLiteral("label")).toString()));
    }
    const auto choose = [&](const char *label) {
        QQuickItem *row = scene.item(QStringLiteral("numberCategory_") + QString::fromLatin1(label));
        QVERIFY2(row != nullptr, label);
        QMetaObject::invokeMethod(row, "clicked");
    };
    choose("Number");
    QCOMPARE(dialog->property("changes").toMap().value(QStringLiteral("numberFormat")).toString(), QStringLiteral("0.00"));
    QCOMPARE(text(scene, "numberSample"), QStringLiteral("-1234.57"));
    // Thousands separator, decimals and the red-parentheses style.
    QQuickItem *thousands = scene.item(QStringLiteral("numberThousands"));
    QVERIFY(thousands != nullptr);
    thousands->setProperty("checked", true);
    emitSignal(thousands, "toggled");
    QCOMPARE(dialog->property("changes").toMap().value(QStringLiteral("numberFormat")).toString(), QStringLiteral("#,##0.00"));
    QCOMPARE(text(scene, "numberSample"), QStringLiteral("-1,234.57"));
    emitSignal(scene.item(QStringLiteral("numberDecimals")), "valueModified", 0);
    QCOMPARE(text(scene, "numberSample"), QStringLiteral("-1,235"));
    choose("Currency");
    QVERIFY(dialog->property("changes").toMap().value(QStringLiteral("numberFormat")).toString().contains(QLatin1Char('$')));
    choose("Percentage");
    QCOMPARE(dialog->property("changes").toMap().value(QStringLiteral("numberFormat")).toString(), QStringLiteral("0.00%"));
    choose("Scientific");
    QCOMPARE(dialog->property("changes").toMap().value(QStringLiteral("numberFormat")).toString(), QStringLiteral("0.00E+00"));
    choose("Text");
    QCOMPARE(dialog->property("changes").toMap().value(QStringLiteral("numberFormat")).toString(), QStringLiteral("@"));
    choose("Accounting");
    QVERIFY(dialog->property("changes").toMap().value(QStringLiteral("numberFormat")).toString().startsWith(QStringLiteral("_(")));
    choose("Fraction");
    QCOMPARE(dialog->property("changes").toMap().value(QStringLiteral("numberFormat")).toString(), QStringLiteral("# ?/?"));
    choose("Special");
    QVERIFY(!dialog->property("changes").toMap().value(QStringLiteral("numberFormat")).toString().isEmpty());
    choose("General");
    QCOMPARE(dialog->property("changes").toMap().value(QStringLiteral("numberFormat")).toString(), QStringLiteral("General"));
    // Date: a type from the list that is not one of the combo's entries, then the cell shows it.
    choose("Date");
    QQuickItem *type3 = scene.item(QStringLiteral("numberType_3"));
    QVERIFY(type3 != nullptr);
    emitSignal(type3, "clicked");
    QVERIFY(answer(scene, kDialog, true));
    QVERIFY(styleAt(scene, 0, 0) != nullptr);
    QVERIFY(scene.host.formatCells()->numberFormatLabel() == QStringLiteral("Date"));
    QCOMPARE(scene.host.cellNumberFormatIndex(), -1); // not one of the combo's entries, so it shows its category
}

void CalcFormatNumberUiTest::customTypeIsValidatedByTheEngine()
{
    Scene scene(QSize(1280, 800));
    QVERIFY2(scene.ready(), qPrintable(scene.error));
    type(scene, 0, 0, QStringLiteral("5"));
    select(scene, 0, 0, 0, 0);
    CalcFormatCells *cells = scene.host.formatCells();
    QVERIFY(cells->numberProblem(QStringLiteral("0.0.0")).isEmpty() == false);
    QVERIFY(cells->numberProblem(QStringLiteral("#,##0.00;[Red]-#,##0.00")).isEmpty());
    // A refused code changes nothing and says why.
    const int depth = scene.doc->undoStack()->index();
    QVariantMap bad{{QStringLiteral("numberFormat"), QStringLiteral("0.0.0")}};
    QVERIFY(!cells->apply(bad).isEmpty());
    QCOMPARE(scene.doc->undoStack()->index(), depth);
    // An accepted custom code is used by the cell and listed with Delete available.
    QVariantMap good{{QStringLiteral("numberFormat"), QStringLiteral("0.000\"x\"")}};
    QVERIFY(cells->apply(good).isEmpty());
    QCOMPARE(scene.doc->displayTextAt({0, 0}), QStringLiteral("5.000x"));
    QVERIFY(cells->customCodes().contains(QStringLiteral("0.000\"x\"")));
    QVERIFY(cells->codeIsDeletable(QStringLiteral("0.000\"x\"")));
    QVERIFY(!cells->codeIsDeletable(QStringLiteral("0.00")));
    // Delete: the cells that use it show General, in one undo step.
    const int before = scene.doc->undoStack()->index();
    cells->deleteCustomCode(QStringLiteral("0.000\"x\""));
    QCOMPARE(scene.doc->undoStack()->index(), before + 1);
    QCOMPARE(scene.doc->displayTextAt({0, 0}), QStringLiteral("5"));
    scene.doc->undoStack()->undo();
    QCOMPARE(scene.doc->displayTextAt({0, 0}), QStringLiteral("5.000x"));
    // Typing into the Custom tab's Type field validates live.
    trigger(scene, "calcFormatCellsNumberAction");
    QVERIFY(dialogOpened(scene, kDialog));
    QObject *dialog = popup(scene, kDialog);
    QQuickItem *row = scene.item(QStringLiteral("numberCategory_Custom"));
    QVERIFY(row != nullptr);
    emitSignal(row, "clicked");
    QQuickItem *field = scene.item(QStringLiteral("numberCustomType"));
    QVERIFY(field != nullptr);
    field->setProperty("text", QStringLiteral("0.0.0"));
    emitSignal(field, "textEdited");
    QQuickItem *problem = scene.item(QStringLiteral("numberCustomProblem"));
    QVERIFY(problem != nullptr && problem->isVisible());
    // OK on a bad code: the dialog says why and comes back.
    QMetaObject::invokeMethod(dialog, "accept");
    QVERIFY(QTest::qWaitFor([&] { return !dialog->property("error").toString().isEmpty(); }, 3000));
    QVERIFY(QTest::qWaitFor([&] { return dialog->property("opened").toBool(); }, 3000));
    QVERIFY(answer(scene, kDialog, false));
}

void CalcFormatNumberUiTest::numberAndFontGroupCommands()
{
    Scene scene(QSize(1280, 800));
    QVERIFY2(scene.ready(), qPrintable(scene.error));
    type(scene, 0, 0, QStringLiteral("0.256"));
    select(scene, 0, 0, 0, 0);
    // Excel's number-format list.
    const QVariantList list = scene.host.numberFormats();
    QStringList labels;
    for (const QVariant &entry : list) {
        labels.append(entry.toMap().value(QStringLiteral("label")).toString());
    }
    QCOMPARE(labels, (QStringList{QStringLiteral("General"), QStringLiteral("Number"), QStringLiteral("Currency"), QStringLiteral("Accounting"),
                                  QStringLiteral("Short Date"), QStringLiteral("Long Date"), QStringLiteral("Time"), QStringLiteral("Percentage"),
                                  QStringLiteral("Fraction"), QStringLiteral("Scientific"), QStringLiteral("Text"),
                                  QStringLiteral("More Number Formats…")}));
    trigger(scene, "calcPercentStyleAction");
    QCOMPARE(scene.doc->displayTextAt({0, 0}), QStringLiteral("26%"));
    scene.doc->undoStack()->undo();
    trigger(scene, "calcIncreaseDecimalAction"); // General starts from the places it shows (3)
    QCOMPARE(scene.doc->displayTextAt({0, 0}), QStringLiteral("0.2560"));
    scene.doc->undoStack()->undo();
    trigger(scene, "calcDecreaseDecimalAction");
    QCOMPARE(scene.doc->displayTextAt({0, 0}), QStringLiteral("0.26"));
    scene.doc->undoStack()->undo();
    scene.host.applyNumberFormat(1); // Number: 0.00
    QCOMPARE(scene.doc->displayTextAt({0, 0}), QStringLiteral("0.26"));
    trigger(scene, "calcIncreaseDecimalAction");
    QCOMPARE(scene.doc->displayTextAt({0, 0}), QStringLiteral("0.256"));
    trigger(scene, "calcDecreaseDecimalAction");
    trigger(scene, "calcDecreaseDecimalAction");
    QCOMPARE(scene.doc->displayTextAt({0, 0}), QStringLiteral("0.3"));
    trigger(scene, "calcCommaStyleAction");
    QCOMPARE(scene.doc->displayTextAt({0, 0}).trimmed(), QStringLiteral("0.26")); // Comma Style: #,##0.00 in accounting spacing
    trigger(scene, "calcAccountingFormatAction");
    QVERIFY(scene.doc->displayTextAt({0, 0}).contains(QLatin1Char('$')));
    QVERIFY(scene.doc->displayTextAt({0, 0}).contains(QStringLiteral("0.26")));
    trigger(scene, "calcAccountingSymbol_6"); // £
    QVERIFY(scene.doc->displayTextAt({0, 0}).contains(QChar(0x00A3)));
    // The combo shows a format outside its list by category.
    scene.host.formatCells()->apply({{QStringLiteral("numberFormat"), QStringLiteral("0.000\"x\"")}});
    QCOMPARE(scene.host.formatCells()->numberFormatLabel(), QStringLiteral("Custom"));
    QCOMPARE(scene.host.cellNumberFormatIndex(), -1);
    // Font size steps through Excel's list.
    scene.host.applyFontSize(QStringLiteral("11"));
    trigger(scene, "calcIncreaseFontSizeAction");
    QCOMPARE(scene.host.cellFontSize(), QStringLiteral("12"));
    trigger(scene, "calcIncreaseFontSizeAction");
    QCOMPARE(scene.host.cellFontSize(), QStringLiteral("14"));
    trigger(scene, "calcDecreaseFontSizeAction");
    trigger(scene, "calcDecreaseFontSizeAction");
    QCOMPARE(scene.host.cellFontSize(), QStringLiteral("11"));
}

CALC_TEST_MAIN(CalcFormatNumberUiTest)
#include "tst_calc_format_number_ui.moc"
