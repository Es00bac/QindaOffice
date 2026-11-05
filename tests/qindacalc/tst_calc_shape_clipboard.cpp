// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_m78_support.h"
#include "calc_shape_clipboard.h"
#include "calc_clipboard.h"
#include "drawing_geometry.h"
#include "shape_paint.h"
#include "calc_io/calc_io_schema.h"
#include "xlsx_bridge.h"
#include "drawing_doc.h"
#include "ooxml_namespaces.h"
#include "calc_picture_clipboard.h"
#include <QClipboard>
#include <QMimeData>
#include <QUndoStack>
#include <QPainter>
using namespace CalcTest;
using namespace CalcTest::M78;
using namespace QindaOffice::Apps::QindaCalc;
namespace Calc = QindaOffice::Calc;
namespace Drawing = QindaOffice::Drawing;
namespace Ooxml = QindaOffice::Ooxml;
namespace {
QUuid addShape(SpreadsheetDocument &doc)
{
    auto native = Drawing::Doc::create(QStringLiteral("roundRect"), true);
    if (!native.apply({{QStringLiteral("text"), QStringLiteral("Native label")}}, nullptr)) return {};
    if (!native.apply({{QStringLiteral("rangeStart"), 0}, {QStringLiteral("rangeEnd"), 6}, {QStringLiteral("bold"), true}}, nullptr)) return {};
    Calc::ShapeSpec spec; spec.part = native.part(); spec.widthPx = 240; spec.heightPx = 160; spec.rotation = 30; spec.flipH = true;
    spec.info.name = QStringLiteral("Editable label"); spec.info.description = QStringLiteral("Native rich text"); spec.info.initialized = true;
    doc.workbook()->shapes.append(spec); return spec.id;
}
QMimeData *cloneClipboard()
{
    const auto *old = QGuiApplication::clipboard()->mimeData(); auto *out = new QMimeData;
    for (const auto &format : old->formats()) out->setData(format, old->data(format));
    if (old->hasImage()) out->setImageData(old->imageData());
    return out;
}
}
class CalcShapeClipboardTest : public QObject {
    Q_OBJECT
private slots:
    void cleanup() { QGuiApplication::clipboard()->clear(); }
    void flippedShapesKeepReadableText()
    {
        SpreadsheetDocument doc; addShape(doc); auto shape = doc.workbook()->shapes.first();
        const auto paint = [](const Calc::ShapeSpec &spec) {
            QImage image(360, 240, QImage::Format_ARGB32_Premultiplied); image.fill(Qt::transparent);
            QPainter painter(&image); Calc::paintShape(painter, spec, QRectF(60, 40, 240, 160)); return image;
        };
        for (const auto rotation : {0.0, 30.0}) {
            shape.rotation = rotation; shape.flipH = false; shape.flipV = false;
            const auto original = paint(shape); QVERIFY(original != QImage());
            for (int flags = 1; flags < 4; ++flags) {
                shape.flipH = flags & 1; shape.flipV = flags & 2;
                QCOMPARE(paint(shape), original); // no-fill text box: identical glyph direction/position
            }
        }
    }
    void copyRetainsEditableShapeAndUndo()
    {
        SpreadsheetDocument source, target; const auto original = addShape(source); QString error;
        QVERIFY2(copyShapeToClipboard(&source, original, false, &error), qPrintable(error));
        const auto *mime = QGuiApplication::clipboard()->mimeData();
        QVERIFY(mime->hasFormat(QString::fromLatin1(shapeMimeType()))); QVERIFY(mime->hasImage()); QVERIFY(mime->hasFormat(QStringLiteral("image/png"))); QVERIFY(!clipboardHasPicture(mime));
        QCOMPARE(mime->text(), QStringLiteral("Native label"));
        source.updateShape(original, {{QStringLiteral("rotation"), 90}}); // copy is detached
        target.workbook()->setCellInput(0, {2, 3}, QStringLiteral("Keep underneath"));
        const auto pasted = pasteShapeFromClipboard(&target, {2, 3}, &error); QVERIFY2(!pasted.isNull(), qPrintable(error));
        QVERIFY(pasted != original); QCOMPARE(source.workbook()->shapes.size(), 1); QCOMPARE(target.workbook()->shapes.size(), 1);
        QCOMPARE(target.workbook()->shapes.first().rotation, 30.0);
        QVERIFY(target.workbook()->shapes.first().flipH);
        const auto look = Drawing::Doc(target.workbook()->shapes.first().part).read();
        QCOMPARE(Drawing::Doc(target.workbook()->shapes.first().part).plainText(), QStringLiteral("Native label"));
        QVERIFY(look.text.first().runs.first().bold); QVERIFY(!look.text.first().runs.last().bold);
        QVERIFY(target.workbook()->images.isEmpty()); QCOMPARE(target.workbook()->shapes.first().anchorRow, 2); QCOMPARE(target.workbook()->shapes.first().anchorCol, 3);
        QCOMPARE(target.workbook()->cellValue(0, 2, 3), Calc::Value(QStringLiteral("Keep underneath")));
        QCOMPARE(target.undoStack()->count(), 1); QVERIFY(target.isDirty());
        target.undoStack()->undo(); QVERIFY(target.workbook()->shapes.isEmpty()); QVERIFY(!target.isDirty()); QVERIFY(target.workbook()->source.carried.isEmpty());
        target.undoStack()->redo(); QCOMPARE(target.workbook()->shapes.first().id, pasted);
        QTemporaryDir dir; const auto path = dir.filePath(QStringLiteral("pasted.xlsx"));
        QVERIFY2(target.save(path, &error), qPrintable(error)); QQO_VERIFY_XLSX_SCHEMA(path);
        SpreadsheetDocument back; QVERIFY2(back.load(path, &error), qPrintable(error));
        QCOMPARE(back.workbook()->shapes.size(), 1); QCOMPARE(back.workbook()->shapes.first().rotation, 30.0);
        QCOMPARE(back.workbook()->shapes.first().info.description, QStringLiteral("Native rich text"));
        SpreadsheetDocument recovered; QVERIFY2(recovered.loadRecovery(target.recoverySnapshot(), &error), qPrintable(error));
        QCOMPARE(recovered.workbook()->shapes.first().id, pasted);
    }
    void sameWorkbookCutMovesOnceAcrossSheets()
    {
        SpreadsheetDocument doc; const auto id = addShape(doc); doc.workbook()->addSheet(QStringLiteral("Other")); QString error;
        QVERIFY(copyShapeToClipboard(&doc, id, true, &error)); QCOMPARE(doc.workbook()->shapes.size(), 1); QCOMPARE(doc.undoStack()->count(), 0);
        doc.setActiveSheet(1);
        QCOMPARE(pasteShapeFromClipboard(&doc, {10, 4}, &error), id);
        QCOMPARE(doc.workbook()->shapes.size(), 1); QCOMPARE(doc.workbook()->shapes.first().sheet, 1); QCOMPARE(doc.undoStack()->count(), 1);
        QVERIFY(!clipboardHasShape(QGuiApplication::clipboard()->mimeData()));
        doc.undoStack()->undo(); QCOMPARE(doc.workbook()->shapes.first().sheet, 0); QCOMPARE(doc.workbook()->shapes.first().id, id);
        doc.undoStack()->redo(); QCOMPARE(doc.workbook()->shapes.first().sheet, 1);
    }
    void crossWindowCutPreparesBothUndoHistoriesBeforeNotifying()
    {
        SpreadsheetDocument source, target; const auto id = addShape(source); QString error;
        QVERIFY(copyShapeToClipboard(&source, id, true, &error));
        bool observed = false;
        const auto connection = connect(&source, &SpreadsheetDocument::contentChanged, &source, [&] {
            observed = true;
            QCOMPARE(source.workbook()->shapes.size(), 0); QCOMPARE(target.workbook()->shapes.size(), 1);
            QCOMPARE(source.undoStack()->count(), 1); QCOMPARE(target.undoStack()->count(), 1);
            target.applyInput({0, 0}, QStringLiteral("Observer edit"));
        });
        const auto moved = pasteShapeFromClipboard(&target, {4, 5}, &error); QVERIFY2(!moved.isNull(), qPrintable(error));
        disconnect(connection); QVERIFY(observed); QCOMPARE(target.undoStack()->count(), 2);
        target.undoStack()->undo(); QCOMPARE(target.workbook()->shapes.size(), 1); QVERIFY(Calc::isBlank(target.workbook()->cellValue(0, 0, 0)));
        target.undoStack()->undo(); QVERIFY(target.workbook()->shapes.isEmpty());
        source.undoStack()->undo(); QCOMPARE(source.workbook()->shapes.first().id, id);
        source.undoStack()->redo(); QVERIFY(source.workbook()->shapes.isEmpty());
        target.undoStack()->redo(); QCOMPARE(target.workbook()->shapes.first().id, moved);
    }
    void protectedAndStaleCutsDoNotDeleteAnything()
    {
        SpreadsheetDocument source, target; const auto id = addShape(source); QString error;
        Calc::SheetProtection protection; protection.objects = true;
        source.workbook()->sheetAt(0).setProtection(protection);
        QVERIFY(!copyShapeToClipboard(&source, id, true, &error));
        QVERIFY(copyShapeToClipboard(&source, id, false, &error)); // copying a protected object is safe
        source.workbook()->sheetAt(0).setProtection({});
        QVERIFY(copyShapeToClipboard(&source, id, true, &error));
        target.workbook()->sheetAt(0).setProtection(protection);
        QVERIFY(pasteShapeFromClipboard(&target, {0, 0}, &error).isNull());
        QCOMPARE(source.workbook()->shapes.size(), 1); QVERIFY(target.workbook()->shapes.isEmpty()); QCOMPARE(source.undoStack()->count(), 0);
        target.workbook()->sheetAt(0).setProtection({});
        QVERIFY(pasteShapeFromClipboard(&target, {Calc::Sheet::kMaxRows - 1, Calc::Sheet::kMaxCols - 1}, &error).isNull());
        QCOMPARE(source.workbook()->shapes.size(), 1);
        source.workbook()->shapes.first().rotation = 45; // guard even an unsignalled stale identity
        QVERIFY(pasteShapeFromClipboard(&target, {0, 0}, &error).isNull()); QCOMPARE(source.workbook()->shapes.size(), 1);
        QVERIFY(copyShapeToClipboard(&source, id, true, &error));
        auto *forged = cloneClipboard(); forged->setData(QString::fromLatin1(shapeMimeType()), QByteArrayLiteral("changed"));
        QGuiApplication::clipboard()->setMimeData(forged);
        QVERIFY(pasteShapeFromClipboard(&target, {0, 0}, &error).isNull()); QCOMPARE(source.workbook()->shapes.size(), 1);
        QVERIFY(copyShapeToClipboard(&source, id, true, &error));
        source.applyInput({0, 0}, QStringLiteral("Cancel cut")); // edit demotes the captured payload to a copy
        QVERIFY(!pasteShapeFromClipboard(&target, {0, 0}, &error).isNull()); QCOMPARE(source.workbook()->shapes.size(), 1);
    }
    void cancelledDestroyedAndLockedCuts()
    {
        SpreadsheetDocument doc; const auto id = addShape(doc); QString error;
        QVERIFY(copyShapeToClipboard(&doc, id, true, &error)); auto *foreign = cloneClipboard();
        cancelPendingShapeCut(); QVERIFY(!pasteShapeFromClipboard(&doc, {2, 2}, &error).isNull()); QCOMPARE(doc.workbook()->shapes.size(), 2);
        QGuiApplication::clipboard()->setMimeData(foreign);
        QVERIFY(pasteShapeFromClipboard(&doc, {3, 3}, &error).isNull()); QCOMPARE(doc.workbook()->shapes.size(), 2);
        { SpreadsheetDocument source; QVERIFY(copyShapeToClipboard(&source, addShape(source), true, &error)); }
        QVERIFY2(!pasteShapeFromClipboard(&doc, {0, 0}, &error).isNull(), qPrintable(error));
        auto part = std::make_shared<Drawing::Part>(*doc.workbook()->shapes.first().part); part->tree = part->tree->clone();
        auto *control = part->tree->child(part->tree->ns, u"nvSpPr")->child(part->tree->ns, u"cNvSpPr");
        auto *locks = control->child(Ooxml::Ns::A, u"spLocks");
        if (!locks) locks = &control->appendElement(QString::fromUtf16(Ooxml::Ns::A), QStringLiteral("spLocks"));
        locks->setAttribute({}, QStringLiteral("noMove"), QStringLiteral("1")); doc.workbook()->shapes.first().part = part;
        QVERIFY(!copyShapeToClipboard(&doc, id, true, &error)); QVERIFY(copyShapeToClipboard(&doc, id, false, &error));
    }
    void menuActionsOperateOnTheSelectedShape_data()
    {
        QTest::addColumn<int>("width"); QTest::newRow("wide") << 1280; QTest::newRow("narrow") << 520;
    }
    void menuActionsOperateOnTheSelectedShape()
    {
        QFETCH(int, width);
        Scene scene(QSize(width, 1000)); QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        const auto id = addShape(*scene.doc); scene.doc->notifyContentChanged(); scene.grid->selectShape(id);
        trigger(scene, ActionId::kEditCopy); QVERIFY(clipboardHasShape(QGuiApplication::clipboard()->mimeData()));
        scene.grid->setCursorCell(8, 2); trigger(scene, ActionId::kEditPaste);
        QCOMPARE(scene.doc->workbook()->shapes.size(), 2); QCOMPARE(scene.grid->selectedShape(), scene.doc->workbook()->shapes.last().id);
        PasteOptions values; values.what = PasteWhat::Values;
        QVERIFY(!scene.host.editing()->pasteWith(values).isEmpty());
        trigger(scene, ActionId::kEditCut); scene.grid->forceActiveFocus(); QTest::keyClick(scene.window, Qt::Key_Escape);
        scene.grid->setCursorCell(12, 3); trigger(scene, ActionId::kEditPaste); QCOMPARE(scene.doc->workbook()->shapes.size(), 3);
        QVERIFY(scene.doc->workbook()->images.isEmpty());
        auto *tools = scene.host.shapeTools(); QVERIFY(tools->beginText());
        auto *editor = scene.item(QStringLiteral("calcShapeTextEditor")); QVERIFY(editor);
        QVERIFY(QMetaObject::invokeMethod(editor, "select", Q_ARG(int, 0), Q_ARG(int, 6)));
        auto *home = scene.item(QStringLiteral("ribbonTab_home")); QVERIFY(home);
        QTRY_VERIFY(home->width() > 0 && home->height() > 0);
        // Keep the active Home tab; only switch when another tab is selected.
        if (!home->property("checked").toBool())
            QTest::mouseClick(scene.window, Qt::LeftButton, Qt::NoModifier, home->mapToScene(QPointF(home->width() / 2, home->height() / 2)).toPoint());
        QTRY_VERIFY(scene.item(QStringLiteral("ribbonAction_formatItalicAction")));
        auto *italic = scene.item(QStringLiteral("ribbonAction_formatItalicAction")); QVERIFY(italic);
        QTRY_VERIFY(italic->isVisible());
        QTest::mouseClick(scene.window, Qt::LeftButton, Qt::NoModifier, italic->mapToScene(QPointF(italic->width() / 2, italic->height() / 2)).toPoint());
        QVERIFY(tools->textEditing());
        trigger(scene, ActionId::kEditCopy); QCOMPARE(QGuiApplication::clipboard()->text(), QStringLiteral("Native"));
        QVERIFY(!clipboardHasShape(QGuiApplication::clipboard()->mimeData()));
        trigger(scene, ActionId::kEditCut); QCOMPARE(tools->textStyle().value(QStringLiteral("text")).toString(), QStringLiteral(" label"));
        QVERIFY(tools->undoText()); QVERIFY(tools->finishText(true));
        const auto look = Drawing::Doc(scene.doc->workbook()->shapes.last().part).read();
        QVERIFY(look.text.first().runs.first().italic); QVERIFY(!look.text.first().runs.last().italic);
        grab(scene, QStringLiteral("D155-shape-clipboard-%1").arg(width));
    }
};
CALC_TEST_MAIN(CalcShapeClipboardTest)
#include "tst_calc_shape_clipboard.moc"
