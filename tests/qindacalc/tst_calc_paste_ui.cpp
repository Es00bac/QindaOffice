// SPDX-License-Identifier: GPL-3.0-or-later
// M106 (D-123): Paste Special and the Paste gallery — every Paste Special mode
// and operation (skip blanks, transpose, Paste Link), what a copy carries
// (notes, validation, conditional formats, widths, merges, links), the HTML a
// copy puts on the clipboard and the HTML of other programs read back (hand-
// written in LibreOffice's and Excel's shapes), tab-separated text — and the
// window: the Paste gallery, Paste Special's dialog, the floating Paste
// Options button, each with its undo.

#include "calc_paste_support.h"

#include <QClipboard>
#include <QGuiApplication>
#include <QMimeData>
#include <QUndoStack>

using namespace CalcTest;
using namespace CalcTest::M78;
namespace App = QindaOffice::Apps::QindaCalc;
namespace Calc = QindaOffice::Calc;
namespace ActionId = QindaOffice::Quick::ActionId;

using namespace CalcTest::M106Paste;


class CalcPasteUiTest final : public QObject {
    Q_OBJECT

private slots:
    void relativeReferencesFollowAPaste()
    {
        Scene scene;
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        type(scene, 0, 0, QStringLiteral("2"));
        type(scene, 0, 1, QStringLiteral("=A1*10"));
        setStyle(scene, 0, 1, fancy());
        copyRange(scene, 0, 0, 0, 1);
        const int before = scene.doc->undoStack()->count();
        QVERIFY(pasteAt(scene, 2, 0));
        QCOMPARE(scene.doc->undoStack()->count(), before + 1);
        QCOMPARE(input(scene, 2, 1), QStringLiteral("=A3*10"));
        QCOMPARE(shown(scene, 2, 1), QStringLiteral("20"));
        QVERIFY(styleAt(scene, 2, 1) != nullptr && *styleAt(scene, 2, 1) == fancy());
        QVERIFY(pasteAt(scene, 4, 1)); // one column over: the formula's reference moves with it
        QCOMPARE(input(scene, 4, 2), QStringLiteral("=B5*10"));
        scene.doc->undoStack()->undo();
        QVERIFY(scene.doc->workbook()->sheetAt(0).cellAt({4, 2}) == nullptr);
        QCOMPARE(input(scene, 2, 1), QStringLiteral("=A3*10"));
        // A reference pushed off the sheet is #REF!, as Excel's is.
        copyRange(scene, 0, 1, 0, 1);
        QVERIFY(pasteAt(scene, 0, 0));
        QCOMPARE(input(scene, 0, 0), QStringLiteral("=#REF!*10"));
        QVERIFY(Calc::isErr(scene.doc->workbook()->cellValue(0, 0, 0)));
    }

    void cutPastesFormulasAsTheyWere()
    {
        Scene scene;
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        type(scene, 0, 0, QStringLiteral("1"));
        type(scene, 1, 0, QStringLiteral("=A1+1"));
        App::cutRangeToClipboard(scene.doc, {{1, 0}, {1, 0}});
        QCOMPARE(shown(scene, 1, 0), QStringLiteral("2")); // pending, no edit yet
        QVERIFY(App::clipboardIsCut());
        QVERIFY(pasteAt(scene, 4, 2));
        QVERIFY(Calc::isBlank(scene.doc->workbook()->cellValue(0, 1, 0)));
        QVERIFY(!App::clipboardIsCut());
        QCOMPARE(input(scene, 4, 2), QStringLiteral("=A1+1")); // a move keeps its references
        QCOMPARE(shown(scene, 4, 2), QStringLiteral("2"));
    }

    void cutMovesReferencesAndIsOneUndoStep()
    {
        Scene scene;
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        type(scene, 0, 0, QStringLiteral("5"));
        type(scene, 1, 0, QStringLiteral("=A1*2"));
        type(scene, 0, 3, QStringLiteral("=$A$1+A2"));
        scene.doc->insertSheet(QStringLiteral("Other"));
        scene.host.setActiveSheet(1);
        type(scene, 0, 0, QStringLiteral("=Sheet1!A1"));
        scene.host.setActiveSheet(0);
        const int before = scene.doc->undoStack()->index();
        App::cutRangeToClipboard(scene.doc, {{0, 0}, {1, 0}});
        QCOMPARE(scene.doc->undoStack()->index(), before);
        QVERIFY(pasteAt(scene, 4, 1));
        QCOMPARE(shown(scene, 4, 1), QStringLiteral("5"));
        QCOMPARE(input(scene, 5, 1), QStringLiteral("=B5*2"));
        QCOMPARE(input(scene, 0, 3), QStringLiteral("=$B$5+B6"));
        QCOMPARE(QStringLiteral("=") + scene.doc->workbook()->sheetAt(1).cellAt({0, 0})->formula, QStringLiteral("=Sheet1!B5"));
        QCOMPARE(scene.doc->undoStack()->index(), before + 1);
        QVERIFY(!pasteAt(scene, 8, 1)); // consumed once
        scene.doc->undoStack()->undo();
        QCOMPARE(input(scene, 1, 0), QStringLiteral("=A1*2"));
        QCOMPARE(input(scene, 0, 3), QStringLiteral("=$A$1+A2"));
        QCOMPARE(QStringLiteral("=") + scene.doc->workbook()->sheetAt(1).cellAt({0, 0})->formula, QStringLiteral("=Sheet1!A1"));
        scene.doc->undoStack()->redo();
        QCOMPARE(shown(scene, 5, 1), QStringLiteral("10"));
    }

    void cutRefusalCancellationAndSourceInvalidation()
    {
        Scene scene(QSize(1280, 760));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        type(scene, 0, 0, QStringLiteral("5"));
        scene.doc->mergeCells({{4, 2}, {5, 2}});
        const int before = scene.doc->undoStack()->index();
        App::cutRangeToClipboard(scene.doc, {{0, 0}, {0, 0}});
        QString refused;
        QVERIFY(!pasteAt(scene, 5, 2, {}, &refused)); // splits a merge
        QVERIFY(refused.contains(QStringLiteral("merged cells")));
        QVERIFY(App::clipboardIsCut());
        QCOMPARE(shown(scene, 0, 0), QStringLiteral("5"));
        QCOMPARE(scene.doc->undoStack()->index(), before);
        App::PasteOptions values;
        values.what = App::PasteWhat::Values;
        QString why;
        QVERIFY(!pasteAt(scene, 3, 1, values, &why));
        QVERIFY(why.contains(QStringLiteral("Paste Special")));
        QVERIFY(App::clipboardIsCut());
        grab(scene, QStringLiteral("cut-pending-1280"));
        scene.grid->forceActiveFocus();
        QTest::keyClick(scene.window, Qt::Key_Escape);
        QVERIFY(!App::clipboardIsCut());
        QCOMPARE(shown(scene, 0, 0), QStringLiteral("5"));
        App::cutRangeToClipboard(scene.doc, {{0, 0}, {0, 0}});
        type(scene, 0, 0, QStringLiteral("9")); // source coordinates cannot survive another edit
        QVERIFY(!App::clipboardIsCut());
        QVERIFY(pasteAt(scene, 4, 1)); // cancelled cut is only a detached copy
        QCOMPARE(shown(scene, 0, 0), QStringLiteral("9"));
        QCOMPARE(shown(scene, 4, 1), QStringLiteral("5"));
        App::cutRangeToClipboard(scene.doc, {{0, 0}, {0, 0}});
        QGuiApplication::clipboard()->setText(QStringLiteral("external"));
        QVERIFY(!App::clipboardIsCut());
        QCOMPARE(shown(scene, 0, 0), QStringLiteral("9"));
    }

    void pendingCutOutline_data()
    {
        QTest::addColumn<int>("width");
        QTest::addColumn<QString>("preset");
        QTest::newRow("dark-wide") << 1280 << QStringLiteral("sloom-dark");
        QTest::newRow("dark-narrow") << 520 << QStringLiteral("sloom-dark");
        QTest::newRow("light-wide") << 1280 << QStringLiteral("sloom-light");
        QTest::newRow("light-narrow") << 520 << QStringLiteral("sloom-light");
    }

    void pendingCutOutline()
    {
        QFETCH(int, width);
        QFETCH(QString, preset);
        Scene scene(QSize(width, 800));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        QObject *theme = scene.engine.singletonInstance<QObject *>(QStringLiteral("QindaTK"), QStringLiteral("Theme"));
        bool applied = false;
        QVERIFY(theme != nullptr);
        QVERIFY(QMetaObject::invokeMethod(theme, "applyPreset", Q_RETURN_ARG(bool, applied), Q_ARG(QString, preset)));
        QVERIFY(applied);
        type(scene, 0, 0, QStringLiteral("North"));
        type(scene, 0, 1, QStringLiteral("42"));
        type(scene, 1, 0, QStringLiteral("South"));
        type(scene, 1, 1, QStringLiteral("=B1*2"));
        App::cutRangeToClipboard(scene.doc, {{0, 0}, {1, 1}});
        scene.grid->setCursorCell(4, 2); // the source outline stays while choosing a destination
        QCOMPARE(App::pendingCutRange(scene.doc, 0), (Calc::CellRange{{0, 0}, {1, 1}}));
        grab(scene, QStringLiteral("cut-pending-%1-%2").arg(preset).arg(width));
        App::cancelPendingCut();
    }

    void insertCutCellsMovesTheSourceAndReferences()
    {
        Scene scene;
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        type(scene, 0, 0, QStringLiteral("1"));
        type(scene, 1, 0, QStringLiteral("2"));
        type(scene, 2, 0, QStringLiteral("3"));
        type(scene, 3, 0, QStringLiteral("4"));
        type(scene, 0, 2, QStringLiteral("=A3*10"));
        App::cutRangeToClipboard(scene.doc, {{2, 0}, {2, 0}});
        const int before = scene.doc->undoStack()->index();
        const auto outcome = App::pasteClipboardInto(scene.doc, {{0, 0}, {0, 0}}, {}, Calc::CellShiftKind::InsertDown);
        QVERIFY(outcome.ok);
        QCOMPARE(shown(scene, 0, 0), QStringLiteral("3"));
        QCOMPARE(shown(scene, 1, 0), QStringLiteral("1"));
        QCOMPARE(shown(scene, 2, 0), QStringLiteral("2"));
        QCOMPARE(input(scene, 0, 2), QStringLiteral("=A1*10"));
        QCOMPARE(scene.doc->undoStack()->index(), before + 1);
        scene.doc->undoStack()->undo();
        QCOMPARE(shown(scene, 2, 0), QStringLiteral("3"));
        QCOMPARE(input(scene, 0, 2), QStringLiteral("=A3*10"));
    }

    void pasteSpecialContentsAndFormats()
    {
        Scene scene;
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        type(scene, 0, 0, QStringLiteral("5"));
        type(scene, 1, 0, QStringLiteral("=A1*2"));
        setStyle(scene, 0, 0, fancy());
        Calc::CellStyle themed;
        themed.bg = Calc::StyleColor::theme(4, 0.4, rgb(0x8FAADC));
        setStyle(scene, 1, 0, themed);
        copyRange(scene, 0, 0, 1, 0);

        QVERIFY(pasteAt(scene, 0, 2, with(App::PasteWhat::Values)));
        QCOMPARE(shown(scene, 1, 2), QStringLiteral("10"));
        QVERIFY(!scene.doc->workbook()->sheetAt(0).cellAt({1, 2})->hasFormula()); // the result, not the formula
        QVERIFY(styleAt(scene, 0, 2) == nullptr);

        QVERIFY(pasteAt(scene, 0, 3, with(App::PasteWhat::Formulas)));
        QCOMPARE(input(scene, 1, 3), QStringLiteral("=D1*2"));
        QVERIFY(styleAt(scene, 0, 3) == nullptr);

        type(scene, 0, 4, QStringLiteral("99"));
        QVERIFY(pasteAt(scene, 0, 4, with(App::PasteWhat::Formats)));
        QCOMPARE(shown(scene, 0, 4), QStringLiteral("99")); // contents kept
        QVERIFY(styleAt(scene, 0, 4) != nullptr && *styleAt(scene, 0, 4) == fancy());

        QVERIFY(pasteAt(scene, 0, 5, with(App::PasteWhat::ValuesAndNumberFormats)));
        QVERIFY(styleAt(scene, 0, 5) != nullptr);
        QCOMPARE(styleAt(scene, 0, 5)->numberFormat, QStringLiteral("0.00"));
        QVERIFY(!styleAt(scene, 0, 5)->bold && !styleAt(scene, 0, 5)->bg.has_value());
        QVERIFY(pasteAt(scene, 0, 6, with(App::PasteWhat::FormulasAndNumberFormats)));
        QCOMPARE(input(scene, 1, 6), QStringLiteral("=G1*2"));
        QCOMPARE(styleAt(scene, 0, 6)->numberFormat, QStringLiteral("0.00"));
        QVERIFY(!styleAt(scene, 0, 6)->bold);

        QVERIFY(pasteAt(scene, 0, 7, with(App::PasteWhat::ValuesAndSourceFormatting)));
        QVERIFY(styleAt(scene, 0, 7) != nullptr && *styleAt(scene, 0, 7) == fancy());
        QVERIFY(!scene.doc->workbook()->sheetAt(0).cellAt({1, 7})->hasFormula());

        QVERIFY(pasteAt(scene, 0, 8, with(App::PasteWhat::AllExceptBorders)));
        QVERIFY(styleAt(scene, 0, 8)->bold && styleAt(scene, 0, 8)->bg.has_value());
        QVERIFY(!styleAt(scene, 0, 8)->borders.bottom.visible());
        QCOMPARE(input(scene, 1, 8), QStringLiteral("=I1*2"));

        // The theme: All keeps a theme colour's slot; "using Source theme" turns it into the colour it painted.
        QVERIFY(pasteAt(scene, 0, 9, with(App::PasteWhat::All)));
        QVERIFY(styleAt(scene, 1, 9)->bg->kind == Calc::StyleColor::Kind::Theme);
        QVERIFY(pasteAt(scene, 0, 10, with(App::PasteWhat::AllSourceTheme)));
        QVERIFY(styleAt(scene, 1, 10)->bg->kind == Calc::StyleColor::Kind::Rgb);
        QCOMPARE(styleAt(scene, 1, 10)->bg->r, quint8(0x8F));
    }

    void operationsOnTheTargetCells()
    {
        Scene scene;
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        for (int r = 0; r < 4; ++r) {
            type(scene, r, 0, QString::number(r + 1)); // 1 2 3 4
        }
        const auto refill = [&] {
            type(scene, 0, 2, QStringLiteral("10"));
            type(scene, 1, 2, QStringLiteral("20"));
            type(scene, 2, 2, QStringLiteral("text"));
            scene.doc->clearCells({{3, 2}, {3, 2}});
        };
        copyRange(scene, 0, 0, 3, 0);
        refill();
        QVERIFY(pasteAt(scene, 0, 2, operation(App::PasteOperation::Add)));
        QCOMPARE(shown(scene, 0, 2), QStringLiteral("11"));
        QCOMPARE(shown(scene, 1, 2), QStringLiteral("22"));
        QCOMPARE(shown(scene, 2, 2), QStringLiteral("text")); // text is left alone
        QCOMPARE(shown(scene, 3, 2), QStringLiteral("4"));     // an empty cell counts as 0
        refill();
        QVERIFY(pasteAt(scene, 0, 2, operation(App::PasteOperation::Subtract)));
        QCOMPARE(shown(scene, 0, 2), QStringLiteral("9"));
        QCOMPARE(shown(scene, 1, 2), QStringLiteral("18"));
        QCOMPARE(shown(scene, 3, 2), QStringLiteral("-4"));
        refill();
        QVERIFY(pasteAt(scene, 0, 2, operation(App::PasteOperation::Multiply)));
        QCOMPARE(shown(scene, 0, 2), QStringLiteral("10"));
        QCOMPARE(shown(scene, 1, 2), QStringLiteral("40"));
        QVERIFY(scene.doc->workbook()->sheetAt(0).cellAt({3, 2}) == nullptr || Calc::isBlank(scene.doc->workbook()->cellValue(0, 3, 2)));
        refill();
        QVERIFY(pasteAt(scene, 0, 2, operation(App::PasteOperation::Divide)));
        QCOMPARE(shown(scene, 0, 2), QStringLiteral("10"));
        QCOMPARE(shown(scene, 1, 2), QStringLiteral("10"));
        // A formula under the operation keeps being a formula.
        type(scene, 0, 3, QStringLiteral("=C1*2"));
        copyRange(scene, 0, 0, 0, 0);
        QVERIFY(pasteAt(scene, 0, 3, operation(App::PasteOperation::Add)));
        QVERIFY(scene.doc->workbook()->sheetAt(0).cellAt({0, 3})->hasFormula());
        QCOMPARE(shown(scene, 0, 3), QStringLiteral("21")); // (10 * 2) + 1
        // Division by a copied zero is #DIV/0!.
        type(scene, 5, 0, QStringLiteral("0"));
        type(scene, 5, 2, QStringLiteral("8"));
        copyRange(scene, 5, 0, 5, 0);
        QVERIFY(pasteAt(scene, 5, 2, operation(App::PasteOperation::Divide)));
        QVERIFY(Calc::isErr(scene.doc->workbook()->cellValue(0, 5, 2)));
    }

    void skipBlanksAndTranspose()
    {
        Scene scene;
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        type(scene, 0, 0, QStringLiteral("7"));
        type(scene, 2, 0, QStringLiteral("9"));
        for (int r = 0; r < 3; ++r) {
            type(scene, r, 2, QString::number(r + 1));
        }
        copyRange(scene, 0, 0, 2, 0); // 7, (blank), 9
        App::PasteOptions skip = with(App::PasteWhat::Values);
        skip.skipBlanks = true;
        QVERIFY(pasteAt(scene, 0, 2, skip));
        QCOMPARE(shown(scene, 0, 2), QStringLiteral("7"));
        QCOMPARE(shown(scene, 1, 2), QStringLiteral("2")); // kept
        QCOMPARE(shown(scene, 2, 2), QStringLiteral("9"));
        QVERIFY(pasteAt(scene, 0, 2, with(App::PasteWhat::Values))); // without it the blank clears
        QVERIFY(Calc::isBlank(scene.doc->workbook()->cellValue(0, 1, 2)));

        // Transpose: A5:C6 turned over at E5, formulas keep their meaning.
        type(scene, 4, 0, QStringLiteral("a"));
        type(scene, 4, 1, QStringLiteral("b"));
        type(scene, 4, 2, QStringLiteral("c"));
        type(scene, 5, 0, QStringLiteral("1"));
        type(scene, 5, 1, QStringLiteral("2"));
        type(scene, 5, 2, QStringLiteral("=A6+B6"));
        copyRange(scene, 4, 0, 5, 2);
        App::PasteOptions turned;
        turned.transpose = true;
        QVERIFY(pasteAt(scene, 4, 4, turned));
        QCOMPARE(shown(scene, 4, 4), QStringLiteral("a"));
        QCOMPARE(shown(scene, 5, 4), QStringLiteral("b"));
        QCOMPARE(shown(scene, 6, 4), QStringLiteral("c"));
        QCOMPARE(shown(scene, 4, 5), QStringLiteral("1"));
        QCOMPARE(shown(scene, 5, 5), QStringLiteral("2"));
        // Each cell moves by the displacement it has been given, as in a copy: C6 → F7 is (+1 row, +3 columns).
        QCOMPARE(input(scene, 6, 5), QStringLiteral("=D7+E7"));
    }

    void pasteLinkRefersToTheSource()
    {
        Scene scene;
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        type(scene, 0, 0, QStringLiteral("3"));
        type(scene, 1, 0, QStringLiteral("x"));
        copyRange(scene, 0, 0, 1, 0);
        App::PasteOptions link;
        link.link = true;
        QVERIFY(pasteAt(scene, 0, 2, link));
        QCOMPARE(input(scene, 0, 2), QStringLiteral("=Sheet1!$A$1"));
        QCOMPARE(input(scene, 1, 2), QStringLiteral("=Sheet1!$A$2"));
        type(scene, 0, 0, QStringLiteral("30"));
        QCOMPARE(shown(scene, 0, 2), QStringLiteral("30")); // it follows its source
        // Another program's cells have nothing to link to.
        QGuiApplication::clipboard()->setText(QStringLiteral("1\t2"));
        QString why;
        QVERIFY(!pasteAt(scene, 5, 0, link, &why));
        QVERIFY2(why.contains(QStringLiteral("Paste Link")), qPrintable(why));
    }

    void notesValidationConditionalFormatsAndWidths()
    {
        Scene scene;
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        type(scene, 0, 0, QStringLiteral("5"));
        type(scene, 1, 0, QStringLiteral("6"));
        scene.doc->setComment({0, 0}, {QStringLiteral("me"), QStringLiteral("a note")});
        Calc::ValidationRule rule;
        rule.range = {{0, 0}, {1, 0}};
        rule.kind = Calc::ValidationRule::Kind::WholeNumber;
        rule.min = 0;
        rule.max = 10;
        scene.doc->setValidations({rule});
        Calc::CondFormatRule cf;
        cf.range = {{0, 0}, {1, 0}};
        cf.op = Calc::CondFormatRule::Op::GreaterThan;
        cf.first = 5;
        cf.format.background = rgb(0xFF0000);
        scene.doc->setCondFormats({cf});
        scene.doc->setColumnWidths({0}, 150);
        copyRange(scene, 0, 0, 1, 0);

        QVERIFY(pasteAt(scene, 0, 3, with(App::PasteWhat::CommentsAndNotes)));
        const Calc::Sheet &sheet = scene.doc->workbook()->sheetAt(0);
        QVERIFY(sheet.commentAt({0, 3}) != nullptr);
        QCOMPARE(sheet.commentAt({0, 3})->text, QStringLiteral("a note"));
        QVERIFY(Calc::isBlank(scene.doc->workbook()->cellValue(0, 0, 3))); // nothing but the note
        QVERIFY(sheet.validationAt({0, 3}) == nullptr);

        QVERIFY(pasteAt(scene, 0, 4, with(App::PasteWhat::Validation)));
        QVERIFY(sheet.validationAt({0, 4}) != nullptr && sheet.validationAt({1, 4}) != nullptr);
        QVERIFY(sheet.validationAt({2, 4}) == nullptr);
        QVERIFY(Calc::isBlank(scene.doc->workbook()->cellValue(0, 0, 4)));

        // The target's own rule is replaced by All, kept by "merging conditional formats".
        Calc::CondFormatRule mine;
        mine.range = {{0, 5}, {0, 5}};
        mine.op = Calc::CondFormatRule::Op::LessThan;
        mine.first = 1;
        scene.doc->setCondFormats(scene.doc->workbook()->sheetAt(0).condFormats() + QList<Calc::CondFormatRule>{mine});
        QVERIFY(pasteAt(scene, 0, 5, with(App::PasteWhat::AllMergingConditionalFormats)));
        int overF1 = 0;
        for (const Calc::CondFormatRule &r : sheet.condFormats()) {
            overF1 += r.covers({0, 5}) ? 1 : 0;
        }
        QCOMPARE(overF1, 2); // its own and the copied one
        QVERIFY(pasteAt(scene, 0, 5, with(App::PasteWhat::All)));
        overF1 = 0;
        for (const Calc::CondFormatRule &r : sheet.condFormats()) {
            overF1 += r.covers({0, 5}) ? 1 : 0;
        }
        QCOMPARE(overF1, 1); // replaced

        // Widths: only with Column widths, Keep Source Column Widths, or a copy of whole columns.
        QVERIFY(qFuzzyCompare(sheet.columnWidth(6), sheet.columnWidth(40)));
        QVERIFY(pasteAt(scene, 0, 6, with(App::PasteWhat::ColumnWidths)));
        QVERIFY(qFuzzyCompare(sheet.columnWidth(6), 150.0));
        App::PasteOptions keep = with(App::PasteWhat::All);
        keep.keepColumnWidths = true;
        QVERIFY(pasteAt(scene, 0, 7, keep));
        QVERIFY(qFuzzyCompare(sheet.columnWidth(7), 150.0));
        QVERIFY(pasteAt(scene, 0, 8, with(App::PasteWhat::All)));
        QVERIFY(!qFuzzyCompare(sheet.columnWidth(8), 150.0));
    }

    void mergesAndLinksTravelAndTheGuardRefuses()
    {
        Scene scene;
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        type(scene, 0, 0, QStringLiteral("head"));
        type(scene, 1, 0, QStringLiteral("link"));
        scene.doc->mergeCells({{0, 0}, {0, 1}});
        Calc::Hyperlink link;
        link.range = {{1, 0}, {1, 0}};
        link.address = QStringLiteral("https://example.org/x");
        scene.doc->setHyperlink(link.range, link);
        copyRange(scene, 0, 0, 1, 1);
        QVERIFY(pasteAt(scene, 3, 3));
        const Calc::Sheet &sheet = scene.doc->workbook()->sheetAt(0);
        QVERIFY(sheet.mergeCovering({3, 4}) != nullptr);
        QCOMPARE(sheet.mergeCovering({3, 3})->bottomRight.col, qint32(4));
        QVERIFY(sheet.hyperlinkAt({4, 3}) != nullptr);
        QCOMPARE(sheet.hyperlinkAt({4, 3})->address, QStringLiteral("https://example.org/x"));
        // A paste that would cut a merged cell in two is refused, with Excel's words, and changes nothing.
        scene.doc->mergeCells({{8, 8}, {9, 8}});
        const int count = scene.doc->undoStack()->count();
        QString why;
        QVERIFY(!pasteAt(scene, 9, 8, {}, &why));
        QVERIFY2(why.contains(QStringLiteral("merged cells need to be the same size")), qPrintable(why));
        QCOMPARE(scene.doc->undoStack()->count(), count);
    }

    void aSelectionOfWholeBlocksIsFilledWithThem()
    {
        Scene scene;
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        type(scene, 0, 0, QStringLiteral("x"));
        copyRange(scene, 0, 0, 0, 0);
        QVERIFY(App::pasteClipboard(scene.doc, {{2, 2}, {5, 3}}, {})); // one cell fills the whole selection
        for (int r = 2; r <= 5; ++r) {
            QCOMPARE(shown(scene, r, 2), QStringLiteral("x"));
            QCOMPARE(shown(scene, r, 3), QStringLiteral("x"));
        }
        type(scene, 0, 1, QStringLiteral("1"));
        type(scene, 1, 1, QStringLiteral("2"));
        copyRange(scene, 0, 1, 1, 1);
        QVERIFY(App::pasteClipboard(scene.doc, {{8, 0}, {11, 0}}, {})); // two blocks
        QCOMPARE(shown(scene, 8, 0), QStringLiteral("1"));
        QCOMPARE(shown(scene, 9, 0), QStringLiteral("2"));
        QCOMPARE(shown(scene, 10, 0), QStringLiteral("1"));
        QCOMPARE(shown(scene, 11, 0), QStringLiteral("2"));
        QVERIFY(App::pasteClipboard(scene.doc, {{14, 0}, {16, 0}}, {})); // not a multiple: at the top-left only
        QCOMPARE(shown(scene, 14, 0), QStringLiteral("1"));
        QCOMPARE(shown(scene, 15, 0), QStringLiteral("2"));
        QVERIFY(Calc::isBlank(scene.doc->workbook()->cellValue(0, 16, 0)));
    }

    void thePasteGalleryPasteSpecialAndTheOptionsButton()
    {
        Scene scene(QSize(1280, 760));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        type(scene, 0, 0, QStringLiteral("5"));
        type(scene, 1, 0, QStringLiteral("=A1*2"));
        setStyle(scene, 0, 0, fancy());
        scene.grid->setCursorCell(0, 0);
        scene.grid->setCursorCell(1, 0, true);
        trigger(scene, ActionId::kEditCopy);
        // The gallery: every entry exists, is enabled with something to paste, and is in the menu tree's home.
        for (const char *id : {"paste", "formulas", "formulasNumberFormat", "keepSource", "noBorders", "keepWidths", "transpose",
                               "values", "valuesNumberFormat", "valuesSource", "formatting", "link"}) {
            const QString action = QString::fromLatin1(ActionId::kCalcPasteChoicePrefix) + QString::fromLatin1(id);
            QVERIFY2(scene.host.actions()->contains(action), qPrintable(action));
            QVERIFY2(scene.host.actions()->entry(action)->isEnabled(), qPrintable(action));
        }
        QVERIFY(scene.host.actions()->entry(QString::fromLatin1(ActionId::kCalcPasteSpecial))->isEnabled());
        QCOMPARE(scene.host.actions()->entry(QString::fromLatin1(ActionId::kCalcPasteSpecial))->shortcutText(), QStringLiteral("Ctrl+Alt+V"));

        // Ctrl+V: the Paste Options button appears at the corner of what was pasted, and nowhere before.
        QQuickItem *button = scene.item(QStringLiteral("pasteOptionsButton"));
        QVERIFY(button != nullptr);
        QVERIFY(!button->isVisible());
        scene.grid->setCursorCell(0, 2);
        const int before = scene.doc->undoStack()->count();
        trigger(scene, ActionId::kEditPaste);
        QCOMPARE(scene.doc->undoStack()->count(), before + 1);
        QTRY_VERIFY(button->isVisible());
        QCOMPARE(input(scene, 1, 2), QStringLiteral("=C1*2"));
        QVERIFY(styleAt(scene, 0, 2) != nullptr);
        grab(scene, QStringLiteral("M106-paste-options-button-1280"));
        // Its menu makes the same paste again: Values only is one step, not two.
        QVERIFY(scene.host.actions()->entry(QStringLiteral("calcPasteOption_paste"))->isChecked());
        trigger(scene, "calcPasteOption_values");
        QCOMPARE(scene.doc->undoStack()->count(), before + 1);
        QVERIFY(!scene.doc->workbook()->sheetAt(0).cellAt({1, 2})->hasFormula());
        QCOMPARE(shown(scene, 1, 2), QStringLiteral("10"));
        QVERIFY(styleAt(scene, 0, 2) == nullptr);
        QVERIFY(scene.host.actions()->entry(QStringLiteral("calcPasteOption_values"))->isChecked());
        trigger(scene, "calcPasteOption_formatting");
        QVERIFY(styleAt(scene, 0, 2) != nullptr && Calc::isBlank(scene.doc->workbook()->cellValue(0, 0, 2)));
        scene.doc->undoStack()->undo(); // one undo takes the whole paste back
        QVERIFY(Calc::isBlank(scene.doc->workbook()->cellValue(0, 0, 2)) && styleAt(scene, 0, 2) == nullptr);
        QTRY_VERIFY(!button->isVisible());

        // The gallery pastes afresh: Transpose.
        scene.grid->setCursorCell(4, 4);
        trigger(scene, "calcPasteChoice_transpose");
        QCOMPARE(shown(scene, 4, 4), QStringLiteral("5"));
        QCOMPARE(input(scene, 4, 5), QStringLiteral("=F4*2")); // A2 → F5 is (+3 rows, +5 columns)

        // Paste Special's dialog.
        scene.grid->setCursorCell(8, 0);
        trigger(scene, ActionId::kCalcPasteSpecial);
        QVERIFY(dialogOpened(scene, "pasteSpecialDialog"));
        QObject *dialog = popup(scene, "pasteSpecialDialog");
        QCOMPARE(dialog->property("what").toInt(), 0);
        QVERIFY(dialog->property("state").toMap().value(QStringLiteral("canLink")).toBool());
        QQuickItem *add = scene.item(QStringLiteral("pasteSpecialOperation_1"));
        QVERIFY(add != nullptr && add->isEnabled());
        dialog->setProperty("what", 4); // Formats: an operation has nothing to work on
        QTRY_VERIFY(!add->isEnabled());
        dialog->setProperty("what", 3); // Values
        dialog->setProperty("operation", 0);
        grab(scene, QStringLiteral("M106-paste-special-1280"));
        type(scene, 8, 0, QStringLiteral("100"));
        dialog->setProperty("operation", 1); // Add
        QVERIFY(answer(scene, "pasteSpecialDialog", true));
        QCOMPARE(shown(scene, 8, 0), QStringLiteral("105")); // 100 + 5
        QCOMPARE(shown(scene, 9, 0), QStringLiteral("10"));   // blank + 10
        QVERIFY(scene.item(QStringLiteral("pasteOptionsButton")) != nullptr);
        scene.doc->undoStack()->undo();
        QCOMPARE(shown(scene, 8, 0), QStringLiteral("100"));
    }
};

CALC_TEST_MAIN(CalcPasteUiTest)
#include "tst_calc_paste_ui.moc"
