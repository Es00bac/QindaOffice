// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_m78_support.h"
#include "image_geometry.h"
#include "xlsx_bridge.h"
#include "calc_io/calc_io_schema.h"
#include <QUndoStack>
#include <QPainter>
using namespace CalcTest;
using namespace CalcTest::M78;
namespace Calc = QindaOffice::Calc;

namespace {
QUuid insert(Scene &scene, int row = 3, int col = 1)
{
    QTemporaryDir dir;
    QImage image(160, 100, QImage::Format_RGB32); image.fill(QColor("#238244"));
    { QPainter p(&image); p.fillRect(80, 0, 80, 100, QColor("#edbf20")); }
    const QString path = dir.filePath(QStringLiteral("picture.png"));
    if (!image.save(path)) return {};
    const int before = scene.doc->workbook()->images.size();
    scene.grid->setCursorCell(row, col); scene.host.insertImageChosen(QUrl::fromLocalFile(path));
    return scene.doc->workbook()->images.size() == before + 1 ? scene.doc->workbook()->images.last().id : QUuid();
}
bool emitValue(QObject *item, const QVariant &argument)
{
    if (!item) return false;
    const auto *meta = item->metaObject();
    for (int i = meta->methodCount() - 1; i >= 0; --i) {
        const auto method = meta->method(i);
        if (method.name() != "valueModified" || method.parameterCount() != 1) continue;
        const auto type = method.parameterMetaType(0);
        if (type.id() == QMetaType::QVariant) return method.invoke(item, Qt::DirectConnection, Q_ARG(QVariant, argument));
        QVariant value = argument;
        if (!value.convert(type)) return false;
        return method.invoke(item, Qt::DirectConnection, QGenericArgument(type.name(), value.constData()));
    }
    return false;
}
QPoint inWindow(Scene &scene, const QPointF &point) { return scene.grid->mapToScene(point).toPoint(); }
void drag(Scene &scene, const QPoint &from, const QPoint &delta, Qt::KeyboardModifiers modifiers = Qt::NoModifier)
{
    QTest::mousePress(scene.window, Qt::LeftButton, modifiers, from);
    QTest::mouseMove(scene.window, from + delta / 2);
    QTest::mouseMove(scene.window, from + delta);
    QTest::mouseRelease(scene.window, Qt::LeftButton, modifiers, from + delta);
}
}

class CalcPictureEditUiTest : public QObject {
    Q_OBJECT
private slots:
    void init() { QTest::failOnWarning(QRegularExpression(QStringLiteral(".*PictureFormatDialog.*(TypeError|ReferenceError).*"))); }
    void selectMoveResizeDeleteAndNudge()
    {
        Scene scene(QSize(1280, 1000)); QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        const auto id = insert(scene); QVERIFY(!id.isNull()); QCOMPARE(scene.grid->selectedPicture(), id);
        QVERIFY(scene.host.ribbonContexts().contains(QStringLiteral("picture")));
        scene.doc->applyInput({3, 1}, QStringLiteral("Keep this cell"));
        scene.grid->selectPicture({});
        const auto initial = scene.grid->pictureItemRect(id);
        QTest::mouseClick(scene.window, Qt::LeftButton, Qt::NoModifier, inWindow(scene, initial.center()));
        QCOMPARE(scene.grid->selectedPicture(), id);
        const int steps = scene.doc->undoStack()->count();
        drag(scene, inWindow(scene, scene.grid->pictureItemRect(id).center()), {100, 40});
        QCOMPARE(scene.doc->undoStack()->count(), steps + 1);
        const auto moved = scene.grid->pictureItemRect(id);
        QCOMPARE(moved.topLeft(), initial.topLeft() + QPointF(100, 40));
        QCOMPARE(moved.size(), initial.size());
        drag(scene, inWindow(scene, scene.grid->pictureHandle(4)), {80, 50});
        QCOMPARE(scene.doc->undoStack()->count(), steps + 2);
        const auto resized = scene.grid->pictureItemRect(id);
        QCOMPARE(resized.width(), 240.0); QCOMPARE(resized.height(), 150.0);
        scene.doc->undoStack()->undo(); QCOMPARE(scene.grid->pictureItemRect(id).size(), moved.size());
        scene.doc->undoStack()->redo(); QCOMPARE(scene.grid->pictureItemRect(id).size(), resized.size());
        scene.grid->forceActiveFocus(); QTRY_VERIFY(scene.grid->hasActiveFocus());
        QTest::keyClick(scene.window, Qt::Key_Right);
        QCOMPARE(scene.grid->pictureItemRect(id).x(), resized.x() + 1);
        QTest::keyClick(scene.window, Qt::Key_X); // never begin editing the cell beneath a picture
        QTest::keyClick(scene.window, Qt::Key_Delete);
        QVERIFY(scene.doc->workbook()->images.isEmpty());
        QCOMPARE(scene.doc->workbook()->cellValue(0, 3, 1), Calc::Value(QStringLiteral("Keep this cell")));
        QVERIFY(scene.grid->selectedPicture().isNull());
        scene.doc->undoStack()->undo(); QCOMPARE(scene.doc->workbook()->images.first().id, id);
        scene.grid->selectPicture(id); QTest::keyClick(scene.window, Qt::Key_Escape);
        QVERIFY(scene.grid->selectedPicture().isNull());
        scene.grid->selectPicture(id); scene.grid->setCursorCell(0, 0); QVERIFY(scene.grid->selectedPicture().isNull());
    }

    void moveAtZoomWithFrozenAndScrolledPanes()
    {
        Scene scene(QSize(1280, 1000)); QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        scene.doc->applyInput({50, 10}, QStringLiteral("Extent"));
        const auto id = insert(scene, 10, 3); scene.doc->setFreeze(1, 1);
        scene.grid->setZoom(1.5); scene.grid->setScrollX(100); scene.grid->setScrollY(50);
        QTest::qWait(50);
        const auto before = Calc::imageFrame(scene.doc->workbook()->images.first(), scene.doc->workbook()->sheetAt(0));
        drag(scene, inWindow(scene, scene.grid->pictureItemRect(id).center()), {90, 60});
        const auto after = Calc::imageFrame(scene.doc->workbook()->images.first(), scene.doc->workbook()->sheetAt(0));
        QCOMPARE(after, before.translated(60, 40));
    }

    void rotateAndResizeOnRotatedAxes()
    {
        Scene scene(QSize(1280, 1000)); QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window)); const auto id = insert(scene);
        const auto frame = scene.grid->pictureItemRect(id); const auto handle = scene.grid->pictureHandle(8);
        const QPointF end(frame.center().x() + frame.height() / 2 + 24, frame.center().y());
        const int count = scene.doc->undoStack()->count();
        drag(scene, inWindow(scene, handle), inWindow(scene, end) - inWindow(scene, handle));
        QCOMPARE(scene.doc->undoStack()->count(), count + 1);
        QVERIFY(qAbs(scene.doc->workbook()->images.first().rotation - 90) < 0.01);
        const QPointF fixedCorner = scene.grid->pictureHandle(0);
        drag(scene, inWindow(scene, scene.grid->pictureHandle(4)), {-50, 80});
        QCOMPARE(scene.doc->undoStack()->count(), count + 2);
        const auto size = scene.grid->pictureItemRect(id).size();
        QVERIFY(qAbs(size.width() - 240) < 0.01); QVERIFY(qAbs(size.height() - 150) < 0.01);
        QVERIFY(QLineF(scene.grid->pictureHandle(0), fixedCorner).length() < 0.01);
    }

    void protectionValidationAndStableIdentity()
    {
        Scene scene; QVERIFY2(scene.ready(), qPrintable(scene.error));
        const auto first = insert(scene), second = insert(scene, 10, 3); QVERIFY(!first.isNull()); QVERIFY(!second.isNull());
        scene.grid->forceActiveFocus(); QTRY_VERIFY(scene.grid->hasActiveFocus());
        QTest::keyClick(scene.window, Qt::Key_Tab); QCOMPARE(scene.grid->selectedPicture(), first);
        QTest::keyClick(scene.window, Qt::Key_Backtab); QCOMPARE(scene.grid->selectedPicture(), second);
        scene.grid->selectPicture(second); QVERIFY(scene.doc->deletePicture(first));
        QCOMPARE(scene.grid->selectedPicture(), second); QCOMPARE(scene.doc->pictureIndex(second), 0);
        const auto before = scene.doc->recoverySnapshot(); const int count = scene.doc->undoStack()->count(); QString error;
        QVERIFY(!scene.doc->updatePicture(second, {{QStringLiteral("width"), -1}}, &error)); QVERIFY(!error.isEmpty());
        QVERIFY(!scene.doc->updatePicture(second, {{QStringLiteral("cropLeft"), 0.6}, {QStringLiteral("cropRight"), 0.6}}, &error));
        QCOMPARE(scene.doc->recoverySnapshot(), before); QCOMPARE(scene.doc->undoStack()->count(), count);
        auto &sheet = scene.doc->workbook()->sheetAt(0); auto protection = sheet.protection(); protection.objects = true; sheet.setProtection(protection);
        QVERIFY(!scene.doc->updatePicture(second, {{QStringLiteral("rotation"), 90}}, &error));
        QVERIFY(!scene.doc->deletePicture(second, &error));
        sheet.setProtection({}); QVERIFY(scene.doc->updatePicture(second, {{QStringLiteral("locked"), false}}, &error));
        sheet.setProtection(protection); QVERIFY(scene.doc->updatePicture(second, {{QStringLiteral("rotation"), 90}}, &error));
        QCOMPARE(scene.doc->workbook()->images.first().rotation, 90.0);
        scene.doc->undoStack()->undo(); QCOMPARE(scene.doc->workbook()->images.first().rotation, 0.0);
        scene.grid->refreshAll();
        QVERIFY(!scene.host.actions()->entry(QStringLiteral("editCopyAction"))->isEnabled());
        scene.grid->selectPicture({}); QVERIFY(scene.host.actions()->entry(QStringLiteral("editCopyAction"))->isEnabled());
        auto &currentSheet = scene.doc->workbook()->sheetAt(0); // Undo replaced the earlier Sheet object.
        currentSheet.setProtection({}); currentSheet.setChartSheet(true); scene.grid->refreshAll();
        QVERIFY(!scene.host.actions()->entry(QStringLiteral("insertImageAction"))->isEnabled());
        const auto chartSheetBefore = scene.doc->recoverySnapshot();
        QVERIFY(!scene.doc->addImageFromFile(QStringLiteral("unused.png"), 0, 0));
        QCOMPARE(scene.doc->recoverySnapshot(), chartSheetBefore);
    }

    void staleDragAndDialogCannotOverwriteEdits()
    {
        Scene scene(QSize(1280, 1000)); QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window)); const auto id = insert(scene);
        const auto point = inWindow(scene, scene.grid->pictureItemRect(id).center());
        QTest::mousePress(scene.window, Qt::LeftButton, Qt::NoModifier, point);
        QTest::mouseMove(scene.window, point + QPoint(50, 30));
        QVERIFY(scene.doc->updatePicture(id, {{QStringLiteral("rotation"), 90}}));
        const auto before = scene.doc->recoverySnapshot();
        QTest::mouseRelease(scene.window, Qt::LeftButton, Qt::NoModifier, point + QPoint(100, 40));
        QCOMPARE(scene.doc->recoverySnapshot(), before);
        const auto state = scene.host.pictureTools()->beginFormat(); QVERIFY(!state.isEmpty());
        QVERIFY(scene.doc->updatePicture(id, {{QStringLiteral("cropLeft"), 0.2}}));
        const auto edited = scene.doc->recoverySnapshot();
        QVERIFY(!scene.host.pictureTools()->apply(id, {{QStringLiteral("width"), 300}}).isEmpty());
        QCOMPARE(scene.doc->recoverySnapshot(), edited);
        scene.host.pictureTools()->beginFormat();
        auto &sheet = scene.doc->workbook()->sheetAt(0);
        sheet.setColumnWidth(0, sheet.columnWidth(0) + 20);
        QVERIFY(!scene.host.pictureTools()->apply(id, {{QStringLiteral("width"), 250}}).isEmpty());
    }

    void formatDialogAndRibbon_data()
    {
        QTest::addColumn<int>("width"); QTest::newRow("wide") << 1280; QTest::newRow("narrow") << 520;
    }
    void formatDialogAndRibbon()
    {
        QFETCH(int, width);
        Scene scene(QSize(width, 1000)); QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window)); const auto id = insert(scene);
        scene.item(QStringLiteral("officeRibbon"))->setProperty("currentTabId", QStringLiteral("pictureFormat"));
        QTest::qWait(150); grab(scene, QStringLiteral("M109-picture-tools-%1").arg(width));
        trigger(scene, "calcPictureFormatAction"); QVERIFY(dialogOpened(scene, "pictureFormatDialog"));
        auto *dialog = popup(scene, "pictureFormatDialog"); QVERIFY(dialog);
        const int count = scene.doc->undoStack()->count();
        auto *widthField = scene.item(QStringLiteral("picture_width")); QVERIFY(widthField);
        QVERIFY(qAbs(widthField->property("value").toDouble() - 160 * 2.54 / 96) < 1e-9);
        QVERIFY(emitValue(widthField, 6.35)); // cm -> 240 px; aspect lock -> 150 px
        auto changes = dialog->property("changes").toMap();
        QVERIFY(qAbs(changes.value(QStringLiteral("width")).toDouble() - 240) < 1e-9);
        QVERIFY(qAbs(changes.value(QStringLiteral("height")).toDouble() - 150) < 1e-9);
        changes.insert(QStringLiteral("rotation"), 30); changes.insert(QStringLiteral("cropLeft"), 0.125);
        changes.insert(QStringLiteral("placement"), 1); changes.insert(QStringLiteral("name"), QStringLiteral("A cropped logo"));
        changes.insert(QStringLiteral("description"), QStringLiteral("A green and yellow logo"));
        dialog->setProperty("changes", changes);
        QVERIFY(qAbs(widthField->property("value").toDouble() - 6.35) < 1e-9);
        QVERIFY(qAbs(scene.item(QStringLiteral("picture_height"))->property("value").toDouble() - 150 * 2.54 / 96) < 1e-9);
        grab(scene, QStringLiteral("M109-picture-size-%1").arg(width));
        dialog->setProperty("tab", 1);
        QCOMPARE(scene.item(QStringLiteral("picture_cropLeft"))->property("value").toDouble(), 12.5);
        grab(scene, QStringLiteral("M109-picture-crop-%1").arg(width));
        dialog->setProperty("tab", 2); grab(scene, QStringLiteral("M109-picture-properties-%1").arg(width));
        QVERIFY(answer(scene, "pictureFormatDialog", true));
        QCOMPARE(scene.doc->undoStack()->count(), count + 1);
        const auto &image = scene.doc->workbook()->images.first();
        QCOMPARE(image.rotation, 30.0); QCOMPARE(image.cropLeft, 0.125); QCOMPARE(image.info.name, QStringLiteral("A cropped logo"));
        QCOMPARE(image.placement, Calc::ImageSpec::Placement::MoveAndSize);
        QCOMPARE(Calc::imageFrame(image, scene.doc->workbook()->sheetAt(0)).size(), QSizeF(240, 150));
        scene.doc->undoStack()->undo(); QCOMPARE(scene.doc->workbook()->images.first().rotation, 0.0);
        scene.doc->undoStack()->redo();
        trigger(scene, "calcPictureFlipHorizontalAction"); QVERIFY(scene.doc->workbook()->images.first().flipH);
        trigger(scene, "calcPictureRotateRightAction"); QCOMPARE(scene.doc->workbook()->images.first().rotation, 120.0);
        trigger(scene, "calcPictureResetCropAction"); QCOMPARE(scene.doc->workbook()->images.first().cropLeft, 0.0);
        QTemporaryDir dir; const auto path = dir.filePath(QStringLiteral("edited.xlsx")); QString error;
        QVERIFY2(scene.doc->save(path, &error), qPrintable(error)); QQO_VERIFY_XLSX_SCHEMA(path);
        Calc::Workbook back; QVERIFY2(Calc::IO::readXlsxFile(path, &back, &error), qPrintable(error));
        QCOMPARE(back.images.first().rotation, 120.0); QVERIFY(back.images.first().flipH);
        QCOMPARE(back.images.first().info.description, QStringLiteral("A green and yellow logo"));
        QCOMPARE(scene.grid->selectedPicture(), id);
    }
};
CALC_TEST_MAIN(CalcPictureEditUiTest)
#include "tst_calc_picture_edit_ui.moc"
