// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_m78_support.h"
#include "qindacalc/src/calc_recovery.h"
#include "chart_data.h"
#include <QBuffer>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QUndoStack>
using namespace CalcTest;
using namespace CalcTest::M78;
namespace Calc = QindaOffice::Calc;
namespace App = QindaOffice::Apps::QindaCalc;
namespace {
Calc::ImageSpec picture()
{
    QImage image(2, 2, QImage::Format_RGB32);
    image.fill(Qt::white);
    QByteArray bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, "PNG");
    Calc::ImageSpec spec;
    spec.bytes = QSharedPointer<const QByteArray>::create(bytes);
    spec.anchorRow = 3;
    spec.anchorCol = 3;
    spec.widthPx = spec.heightPx = 20;
    spec.info = {QStringLiteral("Map"), QStringLiteral("Regional offices"), QStringLiteral("North and South offices."), false, true, false};
    return spec;
}
void populate(Scene &scene)
{
    type(scene, 0, 0, QStringLiteral("Region"));
    type(scene, 0, 1, QStringLiteral("Sales"));
    type(scene, 1, 0, QStringLiteral("North"));
    type(scene, 1, 1, QStringLiteral("10"));
    scene.doc->editWorkbook(QStringLiteral("Add accessible objects"), [&](Calc::Workbook &book, qint32 *) {
        book.images.append(picture());
        const Calc::CellRange range{{0, 0}, {1, 1}};
        auto chart = Calc::makeChart(book, QStringLiteral("column.clustered"), 0, range,
            Calc::guessChartLayout(book, 0, range, QStringLiteral("column.clustered")), QStringLiteral("Sales"), 5, 0);
        chart.info = {QStringLiteral("Sales comparison"), {}, QStringLiteral("North has sales of ten."), false, true, false};
        book.charts.append(chart);
        return QString();
    }, false);
}
QByteArray oldMetadataPayload(const App::SpreadsheetDocument &doc)
{
    auto root = QJsonDocument::fromJson(App::snapshotToJson(App::takeSnapshot(*doc.workbook(), doc.activeSheet()))).object();
    for (const auto &key : {QStringLiteral("images"), QStringLiteral("charts")}) {
        auto objects = root.value(key).toArray();
        for (int i = 0; i < objects.size(); ++i) {
            auto object = objects.at(i).toObject();
            object.remove(QStringLiteral("info"));
            object.remove(QStringLiteral("sourceSheet"));
            object.remove(QStringLiteral("sourceObject"));
            objects[i] = object;
        }
        root.insert(key, objects);
    }
    return QJsonDocument(root).toJson(QJsonDocument::Compact);
}
}
class CalcAccessibilityUiTest : public QObject {
    Q_OBJECT
private slots:
    void drawingMetadataSurvivesUndoAndNativeRecovery()
    {
        Scene scene;
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        populate(scene);
        const auto imageInfo = scene.doc->workbook()->images.first().info;
        const auto chartInfo = scene.doc->workbook()->charts.first().info;
        scene.doc->editWorkbook(QStringLiteral("Edit alt text"), [](Calc::Workbook &book, qint32 *) {
            auto &image = book.images.first().info;
            image.title.clear();
            image.description.clear();
            image.decorative = true;
            image.edited = true;
            book.charts.first().info.description = QStringLiteral("Corrected chart description");
            book.charts.first().info.edited = true;
            return QString();
        }, false);
        scene.doc->undoStack()->undo();
        QVERIFY(scene.doc->workbook()->images.first().info == imageInfo);
        QVERIFY(scene.doc->workbook()->charts.first().info == chartInfo);
        scene.doc->undoStack()->redo();
        const auto editedImage = scene.doc->workbook()->images.first().info;
        const auto editedChart = scene.doc->workbook()->charts.first().info;
        App::SpreadsheetDocument recovered;
        QString error;
        QVERIFY2(recovered.loadRecovery(scene.doc->recoverySnapshot(), &error), qPrintable(error));
        QVERIFY(recovered.workbook()->images.first().info == editedImage);
        QVERIFY(recovered.workbook()->charts.first().info == editedChart);
        QVERIFY(recovered.workbook()->images.first().info.description.isEmpty());
        QVERIFY(recovered.workbook()->images.first().info.decorative);
    }
    void oldRecoveryHydratesRetainedAltTextWithoutMovingAnchorsTwice()
    {
        Scene scene;
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        populate(scene);
        QTemporaryDir dir;
        QString error;
        const auto path = dir.filePath(QStringLiteral("source.xlsx"));
        QVERIFY2(scene.doc->save(path, &error), qPrintable(error));
        App::SpreadsheetDocument loaded;
        QVERIFY2(loaded.load(path, &error), qPrintable(error));
        const auto imageInfo = loaded.workbook()->images.first().info;
        const auto chartInfo = loaded.workbook()->charts.first().info;
        loaded.insertRows(0, 2);
        App::SpreadsheetDocument recovered;
        QVERIFY2(recovered.loadRecovery(oldMetadataPayload(loaded), &error), qPrintable(error));
        QVERIFY(recovered.workbook()->images.first().info == imageInfo);
        QVERIFY(recovered.workbook()->charts.first().info == chartInfo);
        QCOMPARE(recovered.workbook()->images.first().anchorRow, 5);
        QCOMPARE(recovered.workbook()->charts.first().anchorRow, 7);
        QVERIFY(!recovered.workbook()->images.first().sourceSheet.isEmpty());
        // A current journal owns its explicit blank/decorative edits, even
        // though the older description still exists in its carried package.
        loaded.editWorkbook(QStringLiteral("Mark decorative"), [](Calc::Workbook &book, qint32 *) {
            book.images.first().info.title.clear();
            book.images.first().info.description.clear();
            book.images.first().info.decorative = true;
            book.images.first().info.edited = true;
            return QString();
        }, false);
        App::SpreadsheetDocument current;
        QVERIFY2(current.loadRecovery(loaded.recoverySnapshot(), &error), qPrintable(error));
        QVERIFY(current.workbook()->images.first().info == loaded.workbook()->images.first().info);
        QVERIFY(current.workbook()->images.first().info.description.isEmpty());
    }
};
CALC_TEST_MAIN(CalcAccessibilityUiTest)
#include "tst_calc_accessibility_ui.moc"
