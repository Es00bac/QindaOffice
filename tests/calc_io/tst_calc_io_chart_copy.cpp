// SPDX-License-Identifier: GPL-3.0-or-later
#include "chart_copy.h"
#include "chart_data.h"
#include "chart_ex.h"
#include "chart_xml.h"
#include "structure.h"
#include "xlsx_bridge.h"
#include "calc_io_schema.h"
#include "m69_fixtures.h"
#include "xl_chart_support.h"
#include <QBuffer>
#include <QGuiApplication>
#include <QTemporaryDir>
#include <QtTest>

using namespace QindaOffice;
using namespace QindaOffice::Calc;

class ChartCopyIoTest : public QObject {
    Q_OBJECT
private slots:
    void copyWithAssets_data()
    {
        QTest::addColumn<QString>("kind"); QTest::addColumn<bool>("chartSheet");
        QTest::newRow("classic-sheet") << QStringLiteral("column.clustered") << false;
        QTest::newRow("native-sheet") << QStringLiteral("histogram") << false;
        QTest::newRow("classic-chart-sheet") << QStringLiteral("column.clustered") << true;
        QTest::newRow("native-chart-sheet") << QStringLiteral("histogram") << true;
    }
    void copyWithAssets()
    {
        QFETCH(QString, kind); QFETCH(bool, chartSheet);
        QTemporaryDir dir; QString error;
        Workbook book; book.addSheet(QStringLiteral("Data"));
        book.setCellInput(0, {0, 0}, QStringLiteral("Sample"));
        for (int row = 1; row <= 4; ++row) book.setCellInput(0, {row, 0}, QString::number(row));
        const CellRange range{{0, 0}, {4, 0}};
        book.charts.append(makeChart(book, kind, 0, range, guessChartLayout(book, 0, range, kind), QStringLiteral("Source chart"), 7, 1));
        const QString plain = dir.filePath(QStringLiteral("plain.xlsx"));
        QVERIFY2(IO::writeXlsxFile(book, plain, &error), qPrintable(error));
        const auto original = Ooxml::Package::load(plain, &error); QVERIFY2(original, qPrintable(error));
        QString chartPart;
        for (const auto &name : original->partNames()) if (original->contentType(name).contains(QStringLiteral("chart+xml")) || original->contentType(name).contains(QStringLiteral("chartex+xml"))) chartPart = name;
        QVERIFY(!chartPart.isEmpty());
        auto tree = original->xml(chartPart); QVERIFY(tree);
        const QString ns = tree->ns;
        auto shape = std::make_shared<Ooxml::XmlElement>(ns, QStringLiteral("spPr"));
        auto fill = Chart::Xml::makeA(QStringLiteral("blipFill")); auto blip = Chart::Xml::makeA(QStringLiteral("blip"));
        blip->setAttribute(Chart::Xml::nsR(), QStringLiteral("embed"), QStringLiteral("rIdPhoto")); fill->appendElement(blip);
        auto stretch = Chart::Xml::makeA(QStringLiteral("stretch")); stretch->appendElement(Chart::Xml::makeA(QStringLiteral("fillRect"))); fill->appendElement(stretch); shape->appendElement(fill);
        if (Chart::Ex::isChart(*tree)) Chart::Ex::put(*tree, QStringLiteral("spPr"), shape); else Chart::Xml::replaceChild(*tree, QStringLiteral("spPr"), shape);
        QImage image(4, 4, QImage::Format_RGB32); image.fill(Qt::blue); QByteArray png; QBuffer buffer(&png); QVERIFY(buffer.open(QIODevice::WriteOnly)); QVERIFY(image.save(&buffer, "PNG"));
        Ooxml::PackageWriter source;
        QStringList owners{QString()}; owners.append(original->partNames());
        for (const auto &owner : owners) {
            if (!owner.isEmpty() && owner != u"[Content_Types].xml" && !owner.endsWith(QLatin1String(".rels")))
                source.addPart(owner, owner == chartPart ? Ooxml::serializeDocument(*tree) : original->data(owner), original->contentType(owner));
            for (const auto &rel : original->relationships(owner)) source.addRelationshipWithId(owner, rel.id, rel.type, rel.external ? rel.target : original->targetPart(owner, rel), rel.external);
        }
        source.addPart(QStringLiteral("xl/media/chart-photo.png"), png, QStringLiteral("image/png"));
        source.addRelationshipWithId(chartPart, QStringLiteral("rIdPhoto"), Test::officeRel("image"), QStringLiteral("xl/media/chart-photo.png"));
        source.addPart(QStringLiteral("xl/charts/source-style.xml"), Test::kChartStyle, QStringLiteral("application/vnd.ms-office.chartstyle+xml"));
        source.addRelationshipWithId(chartPart, QStringLiteral("rIdStyle"), QStringLiteral("http://schemas.microsoft.com/office/2011/relationships/chartStyle"), QStringLiteral("xl/charts/source-style.xml"));
        const QString imported = dir.filePath(QStringLiteral("source.xlsx")); QVERIFY2(source.save(imported, &error), qPrintable(error));
        Workbook loaded; QVERIFY2(IO::readXlsxFile(imported, &loaded, &error), qPrintable(error)); QCOMPARE(loaded.charts.size(), 1);
        const auto cells = loaded.sheetAt(0).cells(); const auto styles = loaded.sheetAt(0).styleIds();
        QVERIFY(insertSheetAt(loaded, 1, QStringLiteral("Copy")));
        loaded.sheetAt(1).replaceContents(cells, styles, {}, {}, {});
        QCOMPARE(copySheetCharts(loaded, 0, 1), 1); loaded.setCellInput(1, {1, 0}, QStringLiteral("99"));
        if (chartSheet) { loaded.addSheet(QStringLiteral("Chart")); loaded.sheetAt(2).setChartSheet(true); loaded.charts[1].sheet = 2; }
        const QString saved = dir.filePath(QStringLiteral("copied.xlsx")); QVERIFY2(IO::writeXlsxFile(loaded, saved, &error), qPrintable(error));
        QQO_VERIFY_XLSX_SCHEMA(saved);
        QFile savedFile(saved); QVERIFY(savedFile.open(QIODevice::ReadOnly)); const auto savedBytes = savedFile.readAll(); savedFile.close();
        const auto carried = loaded.source.carried; loaded.source.carried.clear();
        QVERIFY(!IO::writeXlsxFile(loaded, saved, &error)); QVERIFY(error.contains(QStringLiteral("assets")));
        QVERIFY(savedFile.open(QIODevice::ReadOnly)); QCOMPARE(savedFile.readAll(), savedBytes); savedFile.close(); loaded.source.carried = carried;
        const auto output = Ooxml::Package::load(saved, &error); QVERIFY2(output, qPrintable(error));
        QVERIFY2(XlChartSupport::brokenRelationships(*output).isEmpty(), qPrintable(XlChartSupport::brokenRelationships(*output)));
        int charts = 0;
        for (const auto &name : output->partNames()) {
            if (output->contentType(name) != original->contentType(chartPart)) continue;
            ++charts;
            const auto copied = output->xml(name); QVERIFY(copied);
            const auto *photo = copied->descendant(Chart::Xml::nsA(), u"blip"); QVERIFY(photo);
            const auto imageRel = output->relationship(name, photo->attribute(Chart::Xml::nsR(), u"embed")); QVERIFY(imageRel);
            QCOMPARE(output->data(output->targetPart(name, *imageRel)), png);
            bool styleFound = false;
            for (const auto &rel : output->relationships(name)) if (rel.type.endsWith(QLatin1String("/chartStyle"))) {
                styleFound = true; QCOMPARE(output->data(output->targetPart(name, rel)), Test::kChartStyle);
            }
            QVERIFY(styleFound);
        }
        QCOMPARE(charts, 2);
        Workbook reopened; QVERIFY2(IO::readXlsxFile(saved, &reopened, &error), qPrintable(error)); QCOMPARE(reopened.charts.size(), 2);
        QCOMPARE(chartModel(reopened.charts[0], reopened).series.first().values.first(), 1.0);
        QCOMPARE(chartModel(reopened.charts[1], reopened).series.first().values.first(), 99.0);
    }
};
int main(int argc, char **argv) { qputenv("QT_QPA_PLATFORM", "offscreen"); QGuiApplication app(argc, argv); ChartCopyIoTest test; return QTest::qExec(&test, argc, argv); }
#include "tst_calc_io_chart_copy.moc"
