// SPDX-License-Identifier: GPL-3.0-or-later
#include "xlsx_bridge.h"
#include "xlsx_chart_anchor.h"
#include "drawing_geometry.h"
#include "chart_data.h"
#include "chart_copy.h"
#include "structure.h"
#include "chart_anchor_fixture.h"
#include "calc_io_schema.h"
#include "xl_chart_support.h"
#include <QGuiApplication>
#include <QTemporaryDir>
#include <QtTest>
#include <cmath>
using namespace QindaOffice;
using namespace QindaOffice::Calc;
namespace {
bool close(const QRectF &a, const QRectF &b)
{
    return std::abs(a.x()-b.x()) < 0.001 && std::abs(a.y()-b.y()) < 0.001
        && std::abs(a.width()-b.width()) < 0.001 && std::abs(a.height()-b.height()) < 0.001;
}
}
class ChartAnchorIoTest : public QObject {
    Q_OBJECT
private slots:
    void producerAnchorsAndAlternativesRoundTrip()
    {
        QTemporaryDir dir; const auto input = dir.filePath(QStringLiteral("source.xlsx"));
        QFile file(input); QVERIFY(file.open(QIODevice::WriteOnly)); file.write(ChartAnchorFixture::fixture().build()); file.close();
        QQO_VERIFY_XLSX_SCHEMA(input);
        Workbook book; QString error; QVERIFY2(IO::readXlsxFile(input, &book, &error), qPrintable(error));
        QCOMPARE(book.charts.size(), 7); QCOMPARE(book.images.size(), 0);
        const QList<DrawingAnchor::Placement> modes{DrawingAnchor::Placement::Move, DrawingAnchor::Placement::MoveAndSize, DrawingAnchor::Placement::Move,
            DrawingAnchor::Placement::Free, DrawingAnchor::Placement::Free, DrawingAnchor::Placement::Move, DrawingAnchor::Placement::Move};
        QList<QRectF> before;
        for (int i = 0; i < book.charts.size(); ++i) {
            const auto &chart = book.charts[i]; QCOMPARE(chart.placement, modes[i]); QCOMPARE(chart.sourceObject, i); QCOMPARE(chart.part->sourceObject, i);
            QCOMPARE(chart.offsetX, i == 4 ? chart.offsetX : 9526 / 9525.0);
            QVERIFY(chart.lockAspect); QVERIFY(!chart.locked); QVERIFY(!chart.printable); QCOMPARE(chart.info.name, QStringLiteral("Distribution"));
            before.append(drawingFrame(chart, book.sheetAt(0))); QVERIFY(Chart::Ex::isChart(*chart.part->tree));
        }
        QVERIFY(std::abs(book.charts[0].widthPx - 1905001 / 9525.0) < 1e-8); // nested xfrm/ext=0 must not win
        QCOMPARE(book.charts[4].absoluteX, 1234567 / 9525.0);
        book.sheetAt(0).setColumnWidth(0, book.sheetAt(0).columnWidth(0) + 10);
        book.sheetAt(0).setColumnWidth(3, book.sheetAt(0).columnWidth(3) + 30);
        applyStructureEdit(book, {StructureOp::InsertRows, 0, 1, 2});
        for (int i = 0; i < book.charts.size(); ++i) {
            const auto actual = drawingFrame(book.charts[i], book.sheetAt(0));
            const bool free = modes[i] == DrawingAnchor::Placement::Free;
            const QRectF expected(before[i].x() + (free ? 0 : 10), before[i].y() + (free ? 0 : 40), before[i].width() + (i == 1 ? 30 : 0), before[i].height());
            QVERIFY2(close(actual, expected), qPrintable(QString::number(i))); before[i] = actual;
        }
        book.charts[5].placement = DrawingAnchor::Placement::Free; book.charts[5].lockAspect = false; book.charts[5].locked = true; book.charts[5].printable = true;
        QVERIFY(setDrawingFrame(book.charts[5], book.sheetAt(0), QRectF(33.25, 44.5, 333.125, 222.75))); book.charts[5].geometryEdited = true;
        before[5] = drawingFrame(book.charts[5], book.sheetAt(0));
        for (int pass = 0; pass < 2; ++pass) {
            const auto path = dir.filePath(QStringLiteral("saved%1.xlsx").arg(pass));
            QVERIFY2(IO::writeXlsxFile(book, path, &error), qPrintable(error)); QQO_VERIFY_XLSX_SCHEMA(path);
            const auto package = Ooxml::Package::load(path, &error); QVERIFY(package); QVERIFY(XlChartSupport::brokenRelationships(*package).isEmpty());
            Workbook back; QVERIFY2(IO::readXlsxFile(path, &back, &error), qPrintable(error)); QCOMPARE(back.charts.size(), 7); QCOMPARE(back.images.size(), 0);
            for (int i = 0; i < back.charts.size(); ++i) QVERIFY2(close(drawingFrame(back.charts[i], back.sheetAt(0)), before[i]), qPrintable(QString::number(i)));
            QVERIFY(!back.charts[5].lockAspect); QVERIFY(back.charts[5].locked); QVERIFY(back.charts[5].printable);
            const auto drawing = package->xml(QStringLiteral("xl/drawings/drawing1.xml")); QVERIFY(drawing);
            const auto *fallback = drawing->elements()[5]->child(QStringLiteral("http://schemas.openxmlformats.org/markup-compatibility/2006"), u"Fallback"); QVERIFY(fallback);
            QCOMPARE(fallback->elements()[0]->name, QStringLiteral("absoluteAnchor"));
            book = std::move(back);
        }
    }
    void editAsSurvivesInteriorDimensionChanges()
    {
        QTemporaryDir dir; const auto input = dir.filePath(QStringLiteral("source.xlsx"));
        QFile file(input); QVERIFY(file.open(QIODevice::WriteOnly)); file.write(ChartAnchorFixture::fixture().build()); file.close();
        Workbook book; QString error; QVERIFY2(IO::readXlsxFile(input, &book, &error), qPrintable(error));
        QList<QRectF> before; for (const auto &chart : book.charts) before.append(drawingFrame(chart, book.sheetAt(0)));
        // Only an interior column changes: fixed-size and absolute frames
        // compare equal to sourceFrame, but source two-cell markers no longer do.
        book.sheetAt(0).setColumnWidth(3, book.sheetAt(0).columnWidth(3) + 31);
        const auto saved = dir.filePath(QStringLiteral("dimensions.xlsx")); QVERIFY2(IO::writeXlsxFile(book, saved, &error), qPrintable(error)); QQO_VERIFY_XLSX_SCHEMA(saved);
        Workbook back; QVERIFY2(IO::readXlsxFile(saved, &back, &error), qPrintable(error)); QCOMPARE(back.charts.size(), 7);
        for (int i = 0; i < back.charts.size(); ++i) {
            auto expected = before[i]; if (i == 1) expected.setWidth(expected.width() + 31);
            QVERIFY2(close(drawingFrame(back.charts[i], back.sheetAt(0)), expected), qPrintable(QString::number(i)));
        }
    }

    void newlyAuthoredPlacements()
    {
        Workbook book; book.addSheet(QStringLiteral("Data"));
        for (int i = 0; i < 5; ++i) book.setCellInput(0, {i, 0}, QString::number(i + 1));
        const CellRange range{{0, 0}, {4, 0}};
        for (auto mode : {DrawingAnchor::Placement::Move, DrawingAnchor::Placement::MoveAndSize, DrawingAnchor::Placement::Free}) {
            auto chart = makeChart(book, QStringLiteral("histogram"), 0, range, guessChartLayout(book, 0, range, QStringLiteral("histogram")), {}, 8, 2);
            chart.placement = mode; chart.hidden = true; chart.locked = false; chart.printable = false; chart.lockAspect = true;
            QVERIFY(setDrawingFrame(chart, book.sheetAt(0), QRectF(71.25, 163.5, 332.125, 211.75))); book.charts.append(chart);
        }
        QTemporaryDir dir; const auto path = dir.filePath(QStringLiteral("created.xlsx")); QString error;
        QVERIFY2(IO::writeXlsxFile(book, path, &error), qPrintable(error)); QQO_VERIFY_XLSX_SCHEMA(path);
        Workbook back; QVERIFY2(IO::readXlsxFile(path, &back, &error), qPrintable(error)); QCOMPARE(back.charts.size(), 3);
        for (int i = 0; i < 3; ++i) {
            QCOMPARE(back.charts[i].placement, book.charts[i].placement); QVERIFY(back.charts[i].hidden); QVERIFY(back.charts[i].lockAspect);
            QVERIFY(!back.charts[i].locked); QVERIFY(!back.charts[i].printable);
            QVERIFY(close(drawingFrame(back.charts[i], back.sheetAt(0)), drawingFrame(book.charts[i], book.sheetAt(0))));
        }
    }
    void copiedFramesRetainHyperlinksAndLocks()
    {
        QTemporaryDir dir; const auto input = dir.filePath(QStringLiteral("source.xlsx"));
        QFile file(input); QVERIFY(file.open(QIODevice::WriteOnly)); file.write(ChartAnchorFixture::fixture().build()); file.close();
        Workbook book; QString error; QVERIFY2(IO::readXlsxFile(input, &book, &error), qPrintable(error));
        book.addSheet(QStringLiteral("Copy")); QCOMPARE(copySheetCharts(book, 0, 1), 7);
        const auto saved = dir.filePath(QStringLiteral("copy.xlsx")); QVERIFY2(IO::writeXlsxFile(book, saved, &error), qPrintable(error)); QQO_VERIFY_XLSX_SCHEMA(saved);
        const auto package = Ooxml::Package::load(saved, &error); QVERIFY(package);
        const auto rel = package->firstOfType(QStringLiteral("xl/worksheets/sheet2.xml"), QindaOffice::Test::officeRel("drawing")); QVERIFY(rel);
        const auto part = package->targetPart(QStringLiteral("xl/worksheets/sheet2.xml"), *rel); const auto drawing = package->xml(part); QVERIFY(drawing);
        int count = 0;
        for (const auto *anchor : drawing->elements()) {
            const auto view = IO::findChartAnchor(*anchor); if (!view) continue; ++count;
            const auto *link = view.frame->descendant(Ooxml::Ns::A, u"hlinkClick"); QVERIFY(link);
            const auto target = package->relationship(part, link->attribute(Ooxml::Ns::R, u"id")); QVERIFY(target); QVERIFY(target->external);
            QCOMPARE(target->target, QStringLiteral("https://example.org/chart"));
            QCOMPARE(view.frame->descendant(Ooxml::Ns::A, u"graphicFrameLocks")->attr(u"noMove"), QStringLiteral("1"));
        }
        QCOMPARE(count, 7); QVERIFY(XlChartSupport::brokenRelationships(*package).isEmpty());
        Workbook back; QVERIFY2(IO::readXlsxFile(saved, &back, &error), qPrintable(error)); QCOMPARE(back.charts.size(), 14); QCOMPARE(back.images.size(), 0);
    }

    void missingCopiedAssetsRefuseAtomically_data()
    {
        QTest::addColumn<bool>("frameRelationship");
        QTest::newRow("frame-relationship") << true;
        QTest::newRow("missing-related-part") << false;
    }
    void missingCopiedAssetsRefuseAtomically()
    {
        QFETCH(bool, frameRelationship);
        auto fixture = ChartAnchorFixture::fixture();
        if (frameRelationship) fixture.parts[0].rels.removeIf([](const auto &rel) { return rel.id == u"link"; });
        else fixture.parts[1].rels.append({QStringLiteral("missing"), QindaOffice::Test::officeRel("image"), QStringLiteral("odd/media/missing.png")});
        QTemporaryDir dir; const auto input = dir.filePath(QStringLiteral("source.xlsx"));
        QFile file(input); QVERIFY(file.open(QIODevice::WriteOnly)); file.write(fixture.build()); file.close();
        Workbook book; QString error; QVERIFY2(IO::readXlsxFile(input, &book, &error), qPrintable(error));
        book.addSheet(QStringLiteral("Copy")); QCOMPARE(copySheetCharts(book, 0, 1), 7);
        const auto saved = dir.filePath(QStringLiteral("existing.xlsx")); const QByteArray original("existing workbook bytes");
        QFile target(saved); QVERIFY(target.open(QIODevice::WriteOnly)); QCOMPARE(target.write(original), original.size()); target.close();
        QVERIFY(!IO::writeXlsxFile(book, saved, &error)); QVERIFY2(error.contains(QStringLiteral("asset"), Qt::CaseInsensitive), qPrintable(error));
        QCOMPARE(XlChartSupport::fileBytes(saved), original);
    }

    void groupedChartsAreNeverExtracted()
    {
        const auto xml = Ooxml::parseXml(ChartAnchorFixture::drawing(ChartAnchorFixture::anchor("oneCellAnchor", "<s:grpSp>" + ChartAnchorFixture::frame(1) + "</s:grpSp>")));
        QVERIFY(xml); QVERIFY(!IO::findChartAnchor(*xml->elements()[0]));
    }
};
int main(int argc, char **argv) { qputenv("QT_QPA_PLATFORM", "offscreen"); QGuiApplication app(argc, argv); ChartAnchorIoTest test; return QTest::qExec(&test, argc, argv); }
#include "tst_calc_io_chart_anchors.moc"
