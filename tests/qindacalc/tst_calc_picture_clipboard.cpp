// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_m78_support.h"
#include "calc_picture_clipboard.h"
#include "calc_clipboard.h"
#include "image_geometry.h"
#include "calc_io/calc_io_schema.h"
#include "xlsx_bridge.h"
#include <QBuffer>
#include <QClipboard>
#include <QMimeData>
#include <QUndoStack>
using namespace CalcTest;
using namespace CalcTest::M78;
using namespace QindaOffice::Apps::QindaCalc;
namespace Calc = QindaOffice::Calc;
namespace {
QUuid addPicture(SpreadsheetDocument &doc)
{
    QImage image(120, 80, QImage::Format_ARGB32); image.fill(QColor("#db7926"));
    QByteArray png; QBuffer buffer(&png); buffer.open(QIODevice::WriteOnly); image.save(&buffer, "PNG");
    Calc::ImageSpec spec; spec.bytes = QSharedPointer<const QByteArray>::create(png);
    spec.widthPx = 240; spec.heightPx = 160; spec.cropLeft = 0.1; spec.rotation = 30; spec.flipH = true;
    spec.info.name = QStringLiteral("Test picture"); spec.info.description = QStringLiteral("Orange rectangle"); spec.info.initialized = true;
    doc.workbook()->images.append(spec); return spec.id;
}
QMimeData *cloneClipboard()
{
    const auto *old = QGuiApplication::clipboard()->mimeData(); auto *out = new QMimeData;
    for (const auto &format : old->formats()) out->setData(format, old->data(format));
    if (old->hasImage()) out->setImageData(old->imageData());
    return out;
}
}
class CalcPictureClipboardTest : public QObject {
    Q_OBJECT
private slots:
    void cleanup() { QGuiApplication::clipboard()->clear(); }
    void copyRetainsEditablePictureAndUndo()
    {
        SpreadsheetDocument source, target; const auto original = addPicture(source); QString error;
        QVERIFY2(copyPictureToClipboard(&source, original, false, &error), qPrintable(error));
        const auto *mime = QGuiApplication::clipboard()->mimeData();
        QVERIFY(mime->hasFormat(QString::fromLatin1(pictureMimeType()))); QVERIFY(mime->hasImage()); QVERIFY(mime->hasFormat(QStringLiteral("image/png")));
        source.updatePicture(original, {{QStringLiteral("rotation"), 90}}); // copy is detached
        target.workbook()->setCellInput(0, {2, 3}, QStringLiteral("Keep underneath"));
        const auto pasted = pastePictureFromClipboard(&target, {2, 3}, &error); QVERIFY2(!pasted.isNull(), qPrintable(error));
        QVERIFY(pasted != original); QCOMPARE(source.workbook()->images.size(), 1); QCOMPARE(target.workbook()->images.size(), 1);
        QCOMPARE(target.workbook()->images.first().rotation, 30.0); QCOMPARE(target.workbook()->images.first().cropLeft, 0.1);
        QVERIFY(target.workbook()->images.first().flipH); QCOMPARE(target.workbook()->images.first().anchorRow, 2); QCOMPARE(target.workbook()->images.first().anchorCol, 3);
        QCOMPARE(target.workbook()->cellValue(0, 2, 3), Calc::Value(QStringLiteral("Keep underneath")));
        QCOMPARE(target.undoStack()->count(), 1); QVERIFY(target.isDirty());
        target.undoStack()->undo(); QVERIFY(target.workbook()->images.isEmpty()); QVERIFY(!target.isDirty()); QVERIFY(target.workbook()->source.carried.isEmpty());
        target.undoStack()->redo(); QCOMPARE(target.workbook()->images.first().id, pasted);
        QTemporaryDir dir; const auto path = dir.filePath(QStringLiteral("pasted.xlsx"));
        QVERIFY2(target.save(path, &error), qPrintable(error)); QQO_VERIFY_XLSX_SCHEMA(path);
        SpreadsheetDocument back; QVERIFY2(back.load(path, &error), qPrintable(error));
        QCOMPARE(back.workbook()->images.size(), 1); QCOMPARE(back.workbook()->images.first().rotation, 30.0);
        QCOMPARE(back.workbook()->images.first().info.description, QStringLiteral("Orange rectangle"));
        SpreadsheetDocument recovered; QVERIFY2(recovered.loadRecovery(target.recoverySnapshot(), &error), qPrintable(error));
        QCOMPARE(recovered.workbook()->images.first().id, pasted);
    }
    void sameWorkbookCutMovesOnceAcrossSheets()
    {
        SpreadsheetDocument doc; const auto id = addPicture(doc); doc.workbook()->addSheet(QStringLiteral("Other")); QString error;
        QVERIFY(copyPictureToClipboard(&doc, id, true, &error)); QCOMPARE(doc.workbook()->images.size(), 1); QCOMPARE(doc.undoStack()->count(), 0);
        doc.setActiveSheet(1);
        QCOMPARE(pastePictureFromClipboard(&doc, {10, 4}, &error), id);
        QCOMPARE(doc.workbook()->images.size(), 1); QCOMPARE(doc.workbook()->images.first().sheet, 1); QCOMPARE(doc.undoStack()->count(), 1);
        QVERIFY(!clipboardHasPicture(QGuiApplication::clipboard()->mimeData()));
        doc.undoStack()->undo(); QCOMPARE(doc.workbook()->images.first().sheet, 0); QCOMPARE(doc.workbook()->images.first().id, id);
        doc.undoStack()->redo(); QCOMPARE(doc.workbook()->images.first().sheet, 1);
    }
    void crossWindowCutPreparesBothUndoHistoriesBeforeNotifying()
    {
        SpreadsheetDocument source, target; const auto id = addPicture(source); QString error;
        QVERIFY(copyPictureToClipboard(&source, id, true, &error));
        bool observed = false;
        const auto connection = connect(&source, &SpreadsheetDocument::contentChanged, &source, [&] {
            observed = true;
            QCOMPARE(source.workbook()->images.size(), 0); QCOMPARE(target.workbook()->images.size(), 1);
            QCOMPARE(source.undoStack()->count(), 1); QCOMPARE(target.undoStack()->count(), 1);
            target.applyInput({0, 0}, QStringLiteral("Observer edit"));
        });
        const auto moved = pastePictureFromClipboard(&target, {4, 5}, &error); QVERIFY2(!moved.isNull(), qPrintable(error));
        disconnect(connection); QVERIFY(observed); QCOMPARE(target.undoStack()->count(), 2);
        target.undoStack()->undo(); QCOMPARE(target.workbook()->images.size(), 1); QVERIFY(Calc::isBlank(target.workbook()->cellValue(0, 0, 0)));
        target.undoStack()->undo(); QVERIFY(target.workbook()->images.isEmpty());
        source.undoStack()->undo(); QCOMPARE(source.workbook()->images.first().id, id);
        source.undoStack()->redo(); QVERIFY(source.workbook()->images.isEmpty());
        target.undoStack()->redo(); QCOMPARE(target.workbook()->images.first().id, moved);
    }
    void protectedAndStaleCutsDoNotDeleteAnything()
    {
        SpreadsheetDocument source, target; const auto id = addPicture(source); QString error;
        Calc::SheetProtection protection; protection.objects = true;
        source.workbook()->sheetAt(0).setProtection(protection);
        QVERIFY(!copyPictureToClipboard(&source, id, true, &error));
        QVERIFY(copyPictureToClipboard(&source, id, false, &error)); // copying a protected object is safe
        source.workbook()->sheetAt(0).setProtection({});
        QVERIFY(copyPictureToClipboard(&source, id, true, &error));
        target.workbook()->sheetAt(0).setProtection(protection);
        QVERIFY(pastePictureFromClipboard(&target, {0, 0}, &error).isNull());
        QCOMPARE(source.workbook()->images.size(), 1); QVERIFY(target.workbook()->images.isEmpty()); QCOMPARE(source.undoStack()->count(), 0);
        target.workbook()->sheetAt(0).setProtection({});
        source.workbook()->images.first().rotation = 45; // guard even an unsignalled stale identity
        QVERIFY(pastePictureFromClipboard(&target, {0, 0}, &error).isNull()); QCOMPARE(source.workbook()->images.size(), 1);
        QVERIFY(copyPictureToClipboard(&source, id, true, &error));
        auto *forged = cloneClipboard(); forged->setData(QString::fromLatin1(pictureMimeType()), QByteArrayLiteral("changed"));
        QGuiApplication::clipboard()->setMimeData(forged);
        QVERIFY(pastePictureFromClipboard(&target, {0, 0}, &error).isNull()); QCOMPARE(source.workbook()->images.size(), 1);
        QVERIFY(copyPictureToClipboard(&source, id, true, &error));
        source.applyInput({0, 0}, QStringLiteral("Cancel cut")); // edit demotes the captured payload to a copy
        QVERIFY(!pastePictureFromClipboard(&target, {0, 0}, &error).isNull()); QCOMPARE(source.workbook()->images.size(), 1);
    }
    void externalRasterAndCancelledOrForeignCut()
    {
        SpreadsheetDocument doc; QString error;
        auto *mime = new QMimeData; QImage image(20, 30, QImage::Format_RGB32); image.fill(Qt::blue); mime->setImageData(image);
        QGuiApplication::clipboard()->setMimeData(mime);
        const auto id = pastePictureFromClipboard(&doc, {1, 1}, &error); QVERIFY2(!id.isNull(), qPrintable(error));
        QCOMPARE(doc.workbook()->images.first().widthPx, 20.0); QCOMPARE(doc.workbook()->images.first().heightPx, 30.0);
        QVERIFY(copyPictureToClipboard(&doc, id, true, &error)); auto *foreign = cloneClipboard();
        cancelPendingPictureCut(); QVERIFY(!pastePictureFromClipboard(&doc, {2, 2}, &error).isNull()); QCOMPARE(doc.workbook()->images.size(), 2);
        QGuiApplication::clipboard()->setMimeData(foreign);
        QVERIFY(pastePictureFromClipboard(&doc, {3, 3}, &error).isNull()); QCOMPARE(doc.workbook()->images.size(), 2);
    }
    void foreignSpreadsheetCellsTakePrecedenceOverTheirImagePreview()
    {
        SpreadsheetDocument doc;
        auto *mime = new QMimeData; QImage image(20, 30, QImage::Format_RGB32); image.fill(Qt::blue); mime->setImageData(image);
        mime->setHtml(QStringLiteral("<html><table><tr><td>42</td><td>Keep editable</td></tr></table></html>"));
        QGuiApplication::clipboard()->setMimeData(mime);
        QVERIFY(!clipboardHasPicture(mime));
        QVERIFY(pasteClipboardAt(&doc, {0, 0}));
        QCOMPARE(doc.workbook()->cellValue(0, 0, 0), Calc::Value(42.0));
        QCOMPARE(doc.workbook()->cellValue(0, 0, 1), Calc::Value(QStringLiteral("Keep editable")));
        QVERIFY(doc.workbook()->images.isEmpty());
    }
    void menuActionsOperateOnTheSelectedPicture_data()
    {
        QTest::addColumn<int>("width"); QTest::newRow("wide") << 1280; QTest::newRow("narrow") << 520;
    }
    void menuActionsOperateOnTheSelectedPicture()
    {
        QFETCH(int, width);
        Scene scene(QSize(width, 1000)); QVERIFY2(scene.ready(), qPrintable(scene.error));
        const auto id = addPicture(*scene.doc); scene.doc->notifyContentChanged(); scene.grid->selectPicture(id);
        trigger(scene, ActionId::kEditCopy); QVERIFY(clipboardHasPicture(QGuiApplication::clipboard()->mimeData()));
        scene.grid->setCursorCell(8, 2); trigger(scene, ActionId::kEditPaste);
        QCOMPARE(scene.doc->workbook()->images.size(), 2); QCOMPARE(scene.grid->selectedPicture(), scene.doc->workbook()->images.last().id);
        PasteOptions values; values.what = PasteWhat::Values;
        QVERIFY(!scene.host.editing()->pasteWith(values).isEmpty());
        trigger(scene, ActionId::kEditCut); scene.grid->forceActiveFocus(); QTest::keyClick(scene.window, Qt::Key_Escape);
        scene.grid->setCursorCell(12, 3); trigger(scene, ActionId::kEditPaste); QCOMPARE(scene.doc->workbook()->images.size(), 3);
        grab(scene, QStringLiteral("M109-picture-clipboard-%1").arg(width));
    }
};
CALC_TEST_MAIN(CalcPictureClipboardTest)
#include "tst_calc_picture_clipboard.moc"
