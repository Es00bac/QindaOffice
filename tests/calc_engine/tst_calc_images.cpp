// SPDX-License-Identifier: GPL-3.0-or-later
#include "image_geometry.h"
#include "image_paint.h"
#include "line_edits.h"
#include "structure.h"
#include "workbook.h"
#include <QImage>
#include <QPainter>
#include <QtTest>
#include <limits>
using namespace QindaOffice::Calc;

class CalcImagesTest : public QObject {
    Q_OBJECT
private slots:
    void sparseGeometryAndPlacement()
    {
        Workbook book; auto &sheet = book.addSheet(QStringLiteral("Pictures"));
        sheet.setColumnWidth(0, 100); sheet.setRowHeight(0, 30);
        auto outline = sheet.outline(); outline.rows[2].hidden = true; outline.cols[2].hidden = true; sheet.setOutline(outline);
        const QSet<qint32> filtered{1, 2};
        QCOMPARE(imageAxisPosition(sheet, 3, true, filtered), 30.0); // manually hidden and filtered counted once
        QCOMPARE(imageAxisPosition(sheet, 16383, false), 100.0 + 16381 * sheet.standardColumnWidth());
        ImageSpec picture;
        const QRectF original(110.25, 35.5, 200.125, 101.75);
        QVERIFY(setImageFrame(picture, sheet, original, filtered));
        QCOMPARE(imageFrame(picture, sheet, {}, filtered), original);
        QCOMPARE(picture.anchorRow, 3);
        picture.placement = ImageSpec::Placement::MoveAndSize;
        QCOMPARE(imageFrame(picture, sheet, {}, filtered), original);
        book.images.append(picture);
        picture.id = QUuid::createUuid(); picture.placement = ImageSpec::Placement::Move; book.images.append(picture);
        picture.id = QUuid::createUuid(); picture.placement = ImageSpec::Placement::Free; book.images.append(picture);
        const auto before = imageFrame(book.images[0], sheet, {}, filtered);
        sheet.setRowHeight(4, 60);
        QCOMPARE(imageFrame(book.images[0], sheet, {}, filtered).height(), before.height() + 40);
        QCOMPARE(imageFrame(book.images[1], sheet, {}, filtered).height(), original.height());
        QCOMPARE(imageFrame(book.images[2], sheet, {}, filtered), original);
        const int endRow = book.images[0].endRow;
        applyStructureEdit(book, {StructureOp::InsertRows, 0, 4, 2});
        QCOMPARE(book.images[0].endRow, endRow + 2);
        QCOMPARE(book.images[0].anchorRow, 3);
        QCOMPARE(book.images[1].anchorRow, 3);
        QCOMPARE(imageFrame(book.images[2], sheet), original);
        const auto unchanged = picture;
        QVERIFY(!setImageFrame(picture, sheet, QRectF(0, 0, std::numeric_limits<double>::infinity(), 20)));
        QVERIFY(picture == unchanged);
        QVERIFY(!setImageFrame(picture, sheet, QRectF(-1, 0, 20, 20)));
        QVERIFY(picture == unchanged);
    }

    void edgeMarkerPreventsOverflow()
    {
        Workbook book; book.addSheet(QStringLiteral("Pictures"));
        ImageSpec image; image.placement = ImageSpec::Placement::MoveAndSize;
        image.anchorRow = 0; image.endRow = Sheet::kMaxRows - 1; image.endCol = 2;
        book.images.append(image);
        QString error;
        QVERIFY(!planLineEdits(book, 0, {{{1, 0}, {1, Sheet::kMaxCols - 1}}}, true, true, false, &error));
        QVERIFY(!error.isEmpty());
        book.images[0].placement = ImageSpec::Placement::Free;
        QVERIFY(planLineEdits(book, 0, {{{1, 0}, {1, Sheet::kMaxCols - 1}}}, true, true, false, &error));
    }

    void blockEditsAndCutMoveBothPictureCorners()
    {
        Workbook book; book.addSheet(QStringLiteral("Pictures")); book.addSheet(QStringLiteral("Target"));
        ImageSpec image; image.placement = ImageSpec::Placement::MoveAndSize;
        image.anchorRow = 2; image.anchorCol = 1; image.endRow = 8; image.endCol = 4;
        book.images.append(image);
        CellMove move{0, {{2, 1}, {2, 1}}, {3, 2}};
        QVERIFY(cellMoveRefusal(book, move).isEmpty()); applyCellMove(book, move);
        QCOMPARE(book.images[0].anchorRow, 3); QCOMPARE(book.images[0].anchorCol, 2);
        QCOMPARE(book.images[0].endRow, 9); QCOMPARE(book.images[0].endCol, 5);
        move = {0, {{3, 2}, {3, 2}}, {6, 3}, 1};
        QVERIFY(cellMoveRefusal(book, move).isEmpty()); applyCellMove(book, move);
        QCOMPARE(book.images[0].sheet, 1); QCOMPARE(book.images[0].endRow, 12); QCOMPARE(book.images[0].endCol, 6);
        const CellShiftEdit erase{1, {{9, 3}, {13, 6}}, CellShiftKind::DeleteUp};
        QVERIFY(cellShiftRefusal(book, erase).isEmpty()); applyCellShift(book, erase);
        QCOMPARE(book.images[0].endRow, 9); QCOMPARE(book.images[0].anchorRow, 6);
        book.images[0].endRow = Sheet::kMaxRows - 1;
        move = {1, {{6, 3}, {6, 3}}, {7, 3}, 0};
        QVERIFY(!cellMoveRefusal(book, move).isEmpty());
        const CellShiftEdit insert{1, {{8, 6}, {8, 6}}, CellShiftKind::InsertDown};
        QVERIFY(!cellShiftRefusal(book, insert).isEmpty());
    }

    void cropFlipRotationAndTransparentExtension()
    {
        QImage input(40, 20, QImage::Format_ARGB32); input.fill(Qt::red);
        { QPainter p(&input); p.fillRect(20, 0, 20, 20, Qt::blue); }
        ImageSpec spec;
        const auto draw = [&] {
            QImage out(100, 100, QImage::Format_ARGB32); out.fill(Qt::white);
            QPainter p(&out); paintImage(p, spec, QRectF(20, 30, 60, 40), input); return out;
        };
        spec.cropLeft = 0.5;
        QCOMPARE(draw().pixelColor(25, 50), QColor(Qt::blue));
        spec.cropLeft = 0; spec.flipH = true;
        QCOMPARE(draw().pixelColor(25, 50), QColor(Qt::blue));
        QCOMPARE(draw().pixelColor(75, 50), QColor(Qt::red));
        spec.flipH = false; spec.rotation = 90;
        QCOMPARE(draw().pixelColor(50, 25), QColor(Qt::red));
        QCOMPARE(draw().pixelColor(50, 75), QColor(Qt::blue));
        QCOMPARE(imagePaintBounds(spec, QRectF(20, 30, 60, 40)), QRectF(30, 20, 40, 60));
        spec.rotation = 0; spec.cropLeft = -1;
        QCOMPARE(draw().pixelColor(30, 50), QColor(Qt::white));
        QCOMPARE(draw().pixelColor(55, 50), QColor(Qt::red));
        spec.hidden = true;
        QCOMPARE(draw().pixelColor(55, 50), QColor(Qt::white));
    }
};
QTEST_GUILESS_MAIN(CalcImagesTest)
#include "tst_calc_images.moc"
