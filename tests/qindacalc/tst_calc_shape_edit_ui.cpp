// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_m78_support.h"
#include "drawing_doc.h"
#include "drawing_geometry.h"
#include "xlsx_bridge.h"
#include "calc_io/calc_io_schema.h"
#include <QUndoStack>
#include <QFile>
#include <QClipboard>
#include <QMimeData>
using namespace CalcTest;
using namespace CalcTest::M78;
namespace Calc = QindaOffice::Calc;
namespace Drawing = QindaOffice::Drawing;
namespace {
QPoint inWindow(Scene &scene, const QPointF &point) { return scene.grid->mapToScene(point).toPoint(); }
void drag(Scene &scene, const QPointF &from, const QPoint &delta)
{
    const auto at = inWindow(scene, from);
    QTest::mousePress(scene.window, Qt::LeftButton, Qt::NoModifier, at);
    QTest::mouseMove(scene.window, at + delta / 2); QTest::mouseMove(scene.window, at + delta);
    QTest::mouseRelease(scene.window, Qt::LeftButton, Qt::NoModifier, at + delta);
}
}
class CalcShapeEditUiTest : public QObject {
    Q_OBJECT
private slots:
    void init() { QTest::failOnWarning(QRegularExpression(QStringLiteral(".*Shape.*(TypeError|ReferenceError).*"))); }
    void moveResizeAndKeyboardPreserveCells()
    {
        Scene scene(QSize(1280, 1000)); QVERIFY2(scene.ready(), qPrintable(scene.error)); QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        scene.grid->setCursorCell(3, 2); scene.doc->applyInput({3, 2}, QStringLiteral("Keep the cell"));
        auto *tools = scene.host.shapeTools(); QVERIFY(tools->insert(QStringLiteral("roundRect")).isEmpty());
        const auto id = tools->current(); QVERIFY(!id.isNull()); QVERIFY(scene.host.ribbonContexts().contains(QStringLiteral("shape")));
        const auto before = scene.grid->shapeItemRect(id); const int steps = scene.doc->undoStack()->count();
        drag(scene, before.center(), {80, 30}); QCOMPARE(scene.grid->shapeItemRect(id).topLeft(), before.topLeft() + QPointF(80, 30));
        QCOMPARE(scene.doc->undoStack()->count(), steps + 1);
        const auto moved = scene.grid->shapeItemRect(id);
        drag(scene, scene.grid->shapeHandle(4), {60, 30}); QCOMPARE(scene.grid->shapeItemRect(id).size(), moved.size() + QSizeF(60, 30));
        scene.doc->undoStack()->undo(); QCOMPARE(scene.grid->shapeItemRect(id).size(), moved.size()); scene.doc->undoStack()->redo();
        scene.grid->forceActiveFocus(); QTRY_VERIFY(scene.grid->hasActiveFocus());
        const auto resized = scene.grid->shapeItemRect(id); QTest::keyClick(scene.window, Qt::Key_Right);
        QCOMPARE(scene.grid->shapeItemRect(id).x(), resized.x() + 1);
        QTest::keyClick(scene.window, Qt::Key_Delete); QVERIFY(scene.doc->workbook()->shapes.isEmpty());
        QCOMPARE(scene.doc->workbook()->cellValue(0, 3, 2), Calc::Value(QStringLiteral("Keep the cell")));
        scene.doc->undoStack()->undo(); QCOMPARE(scene.doc->workbook()->shapes.first().id, id);
    }
    void nativeTextAndDialogs_data()
    {
        QTest::addColumn<int>("width"); QTest::newRow("wide") << 1280; QTest::newRow("narrow") << 520;
    }
    void nativeTextAndDialogs()
    {
        QFETCH(int, width);
        Scene scene(QSize(width, 1000)); QVERIFY2(scene.ready(), qPrintable(scene.error)); QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        scene.grid->setCursorCell(2, 1);
        trigger(scene, QindaOffice::Quick::ActionId::kCalcInsertShape); QVERIFY(dialogOpened(scene, "shapeInsertDialog"));
        QVERIFY(scene.item(QStringLiteral("shapeInsertPreview")));
        grab(scene, QStringLiteral("D153-shape-insert-%1").arg(width));
        QVERIFY(QMetaObject::invokeMethod(popup(scene, "shapeInsertDialog"), "accept"));
        QTRY_COMPARE(scene.doc->workbook()->shapes.size(), 1); auto *tools = scene.host.shapeTools(); const auto id = tools->current();
        QTRY_VERIFY(!popup(scene, "shapeInsertDialog")->property("visible").toBool());
        QSignalSpy activated(scene.grid, &SpreadsheetItem::shapeActivated);
        QCOMPARE(scene.grid->shapeAt(scene.grid->shapeItemRect(id).center().x(), scene.grid->shapeItemRect(id).center().y()), id);
        QTest::mouseDClick(scene.window, Qt::LeftButton, Qt::NoModifier, inWindow(scene, scene.grid->shapeItemRect(id).center()));
        QTRY_COMPARE(activated.count(), 1);
        QTRY_VERIFY(tools->textEditing()); auto *editor = scene.item(QStringLiteral("calcShapeTextEditor")); QVERIFY(editor);
        QTRY_VERIFY(editor->hasActiveFocus()); for (const char ch : QByteArray("Hello shape")) QTest::keyClick(scene.window, ch);
        QVERIFY(tools->editorHtml().contains(QStringLiteral("Hello shape")));
        QCOMPARE(Drawing::Doc(scene.doc->workbook()->shapes.first().part).plainText(), QString()); // staged until commit
        QVERIFY(tools->formatText({{QStringLiteral("bold"), true}}, 0, 5).isEmpty());
        // A toolbar action without explicit offsets must use the native
        // selection retained while the TextEdit reloads its rich text.
        QVERIFY(tools->formatText({{QStringLiteral("italic"), true}}).isEmpty());
        QVERIFY(tools->undoText()); QVERIFY(tools->undoText(true));
        grab(scene, QStringLiteral("D153-shape-text-%1").arg(width));
        // Saving while focus remains in the editor commits the native draft.
        QTemporaryDir dir; const auto path = dir.filePath(QStringLiteral("shape.xlsx"));
        scene.host.saveAsPathChosen(QUrl::fromLocalFile(path), QStringLiteral("Excel Workbook (*.xlsx)"));
        QTRY_VERIFY(QFile::exists(path)); QVERIFY(!tools->textEditing()); QQO_VERIFY_XLSX_SCHEMA(path);
        QCOMPARE(Drawing::Doc(scene.doc->workbook()->shapes.first().part).plainText(), QStringLiteral("Hello shape"));
        const auto look = Drawing::Doc(scene.doc->workbook()->shapes.first().part).read();
        QVERIFY(look.text.first().runs.first().bold); QVERIFY(!look.text.first().runs.last().bold);
        QVERIFY(look.text.first().runs.first().italic); QVERIFY(!look.text.first().runs.last().italic);
        trigger(scene, QindaOffice::Quick::ActionId::kCalcShapeFormat); QVERIFY(dialogOpened(scene, "shapeFormatDialog"));
        grab(scene, QStringLiteral("D153-shape-format-%1").arg(width));
        auto *dialog = popup(scene, "shapeFormatDialog"); QVERIFY(dialog->setProperty("tab", 2));
        QTRY_VERIFY(scene.item(QStringLiteral("shape_width"))->isVisible());
        QVERIFY(scene.item(QStringLiteral("shape_width"))->property("value").toDouble() > 0);
        for (int tab = 1; tab < 4; ++tab) {
            QVERIFY(dialog->setProperty("tab", tab));
            grab(scene, QStringLiteral("D153-shape-format-tab%1-%2").arg(tab).arg(width));
        }
        QVERIFY(QMetaObject::invokeMethod(dialog, "reject"));
        QTRY_VERIFY(!dialog->property("opened").toBool());
        const auto state = tools->beginFormat(); QVERIFY(!state.isEmpty());
        QVERIFY(tools->apply(id, {{QStringLiteral("rotation"), 35}, {QStringLiteral("width"), 250}}).isEmpty());
        const auto edited = scene.doc->recoverySnapshot();
        QVERIFY(!tools->apply(id, {{QStringLiteral("rotation"), 90}}).isEmpty()); QCOMPARE(scene.doc->recoverySnapshot(), edited);
        grab(scene, QStringLiteral("D153-shape-edited-%1").arg(width));
    }
    void textRefusalAndSoftBreaks()
    {
        Scene scene(QSize(1280, 1000)); QVERIFY2(scene.ready(), qPrintable(scene.error)); QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        auto *tools = scene.host.shapeTools(); QVERIFY(tools->insert(QStringLiteral("rect"), true).isEmpty());
        QTRY_VERIFY(tools->textEditing()); tools->editText(QStringLiteral("One\u2028Two\nThree")); QVERIFY(tools->finishText(true));
        const auto id = tools->current(); QVERIFY(tools->beginText());
        auto *editor = scene.item(QStringLiteral("calcShapeTextEditor")); QVERIFY(editor); tools->updateEditor(editor);
        QVERIFY(tools->finishText(true)); QCOMPARE(Drawing::Doc(scene.doc->workbook()->shapes.first().part).plainText(), QStringLiteral("One\u2028Two\nThree"));
        QVERIFY(tools->beginText()); tools->editText(QStringLiteral("Stale draft"));
        scene.doc->updateShape(id, {{QStringLiteral("rotation"), 12}});
        const auto before = scene.doc->recoverySnapshot(); QVERIFY(!tools->finishText(true)); QCOMPARE(scene.doc->recoverySnapshot(), before);
        QVERIFY(tools->finishText(false));
        auto protection = scene.doc->workbook()->sheetAt(0).protection(); protection.enabled = true; protection.objects = true;
        scene.doc->workbook()->sheetAt(0).setProtection(protection); QVERIFY(!tools->beginText());
    }
};
CALC_TEST_MAIN(CalcShapeEditUiTest)
#include "tst_calc_shape_edit_ui.moc"
