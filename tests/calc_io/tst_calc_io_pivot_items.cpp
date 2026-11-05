// SPDX-License-Identifier: GPL-3.0-or-later
#include "xlsx_bridge.h"
#include "calc_io_schema.h"
#include "carry_inspect.h"
#include "pivot_fixtures.h"
#include "calc_engine/pivot_fixture.h"
#include "pivot_cache.h"
#include "pivot_items.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>

using namespace PivotTest;
using QindaOffice::Ooxml::Package;
namespace Fixture = QindaOffice::Test;

namespace {
Fixture::ExcelWorkbook calculatedBook()
{
    auto book = Fixture::regionsByProductBook();
    const int label = int(book.sharedStrings.size());
    book.sharedStrings.append(QByteArrayLiteral("<t>Forecast</t>"));
    const QByteArray forecast = "<row r=\"8\"><c r=\"A8\" t=\"s\"><v>" + QByteArray::number(label)
        + "</v></c><c r=\"B8\"><v>27</v></c><c r=\"C8\"><v>60</v></c><c r=\"D8\"><v>87</v></c></row>";
    book.sheets[1].sheetData.replace(Fixture::PivotXml::row(8, {"s:Grand Total", "n:30", "n:50", "n:80"}),
        forecast + Fixture::PivotXml::row(9, {"s:Grand Total", "n:57", "n:110", "n:167"}));
    for (auto &part : book.parts) {
        if (part.name.contains(QStringLiteral("pivotCacheDefinition"))) {
            part.data.replace("<sharedItems count=\"3\"><s v=\"East\"/><s v=\"West\"/><s v=\"North\"/>",
                "<sharedItems count=\"4\"><s v=\"East\"/><s v=\"West\"/><s v=\"North\"/><s v=\"Forecast\" f=\"1\"/>");
            part.data.replace("</cacheFields>", QByteArrayLiteral("</cacheFields><calculatedItems count=\"2\">"
                "<calculatedItem formula=\"East*1.5\"><pivotArea cacheIndex=\"1\" outline=\"0\" fieldPosition=\"0\">"
                "<references count=\"1\"><reference field=\"0\" count=\"1\"><x v=\"3\"/></reference></references></pivotArea></calculatedItem>"
                "<calculatedItem field=\"3\" formula=\"East*2\"><pivotArea field=\"3\" cacheIndex=\"1\" outline=\"0\" fieldPosition=\"0\">"
                "<references count=\"2\"><reference field=\"0\" count=\"1\"><x v=\"3\"/></reference>"
                "<reference field=\"1\" count=\"1\"><x v=\"1\"/></reference></references></pivotArea></calculatedItem></calculatedItems>"));
        } else if (part.name.contains(QStringLiteral("pivotTable1.xml"))) {
            part.data.replace("ref=\"A3:D8\"", "ref=\"A3:D9\"");
            part.data.replace("<items count=\"4\"><item x=\"0\"/><item x=\"2\"/><item x=\"1\"/><item t=\"default\"/>",
                "<items count=\"5\"><item x=\"0\"/><item x=\"2\"/><item x=\"1\"/><item x=\"3\" f=\"1\"/><item t=\"default\"/>");
            part.data.replace("<rowItems count=\"4\"><i><x/></i><i><x v=\"1\"/></i><i><x v=\"2\"/></i>",
                "<rowItems count=\"5\"><i><x/></i><i><x v=\"1\"/></i><i><x v=\"2\"/></i><i><x v=\"3\"/></i>");
        }
    }
    return book;
}
}

class CalcIoPivotItemsTest : public QObject {
    Q_OBJECT
private slots:
    void nativeRulesAreEditableAndPreserved()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("calculated-items.xlsx"));
        const auto fixture = calculatedBook();
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(fixture.build());
        file.close();
        QQO_VERIFY_XLSX_SCHEMA(path);
        Workbook book;
        QString error;
        QStringList warnings;
        QVERIFY2(IO::readXlsxFile(path, &book, &error, &warnings), qPrintable(error));
        QVERIFY2(pivot(book, {1, 0}).modelled, qPrintable(warnings.join(QLatin1Char('\n'))));
        QCOMPARE(cacheOf(book, {1, 0}).calculatedItems.size(), 2);
        QCOMPARE(cacheOf(book, {1, 0}).fields.at(0).calculated, QSet<qint32>{3});
        QCOMPARE(pivot(book, {1, 0}).result->valuesAt(0, 0)->first(), Value(167.0));
        const QString untouched = dir.filePath(QStringLiteral("untouched.xlsx"));
        QVERIFY2(IO::writeXlsxFile(book, untouched, &error), qPrintable(error));
        QQO_VERIFY_XLSX_SCHEMA(untouched);
        const auto originalPackage = Package::load(path, &error);
        const auto keptPackage = Package::load(untouched, &error);
        QVERIFY(originalPackage && keptPackage);
        for (const QString &part : {QStringLiteral("xl/pivotCache/pivotCacheDefinition1.xml"),
                                    QStringLiteral("xl/pivotTables/pivotTable1.xml")})
            QCOMPARE(keptPackage->data(part), originalPackage->data(part));
        QVERIFY2(setPivotCalculatedItem(book, {1, 0}, 0, 3, QStringLiteral("Plan"), QStringLiteral("East*2"), &error), qPrintable(error));
        const QString edited = dir.filePath(QStringLiteral("edited.xlsx"));
        QVERIFY2(IO::writeXlsxFile(book, edited, &error), qPrintable(error));
        QQO_VERIFY_XLSX_SCHEMA(edited);
        Workbook reopened;
        warnings.clear();
        QVERIFY2(IO::readXlsxFile(edited, &reopened, &error, &warnings), qPrintable(error));
        QVERIFY2(pivot(reopened, {1, 0}).modelled, qPrintable(warnings.join(QLatin1Char('\n'))));
        QCOMPARE(pivot(reopened, {1, 0}).result->valuesAt(0, 0)->first(), Value(176.0));
        QCOMPARE(cacheOf(reopened, {1, 0}).calculatedItems.last().dataField, 3);
        QCOMPARE(pivotItemCaption(cacheOf(reopened, {1, 0}), 0, 3), QStringLiteral("Plan"));
        QVERIFY(removePivotCalculatedItem(reopened, {1, 0}, 0, 3, &error));
        const QString removed = dir.filePath(QStringLiteral("removed.xlsx"));
        QVERIFY(IO::writeXlsxFile(reopened, removed, &error));
        QQO_VERIFY_XLSX_SCHEMA(removed);
        Workbook deleted;
        QVERIFY(IO::readXlsxFile(removed, &deleted, &error));
        QVERIFY(cacheOf(deleted, {1, 0}).calculatedItems.isEmpty());
        QVERIFY(cacheOf(deleted, {1, 0}).fields.at(0).calculated.isEmpty());
        QCOMPARE(pivot(deleted, {1, 0}).result->valuesAt(0, 0)->first(), Value(80.0));
    }

    void newlyAuthoredRulesRoundTrip()
    {
        Workbook book;
        fillSales(book);
        const auto ref = makePivot(book);
        QVERIFY(change(book, ref, [](PivotTable &p, const PivotCache &cache) {
            pivotPlaceField(p, cache, 0, PivotArea::Rows);
            pivotPlaceField(p, cache, 1, PivotArea::Columns);
            pivotPlaceField(p, cache, 3, PivotArea::Values);
        }));
        QString error;
        QVERIFY2(setPivotCalculatedItem(book, ref, 0, -1, QStringLiteral("Projected"), QStringLiteral("East+West"), &error), qPrintable(error));
        QVERIFY(setPivotItemRule(book, ref, {{0, {3}, true}, {1, {1}, true}}, 3, QStringLiteral("East*2"), &error));
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("authored-items.xlsx"));
        QVERIFY2(IO::writeXlsxFile(book, path, &error), qPrintable(error));
        QQO_VERIFY_XLSX_SCHEMA(path);
        const auto package = Package::load(path, &error);
        QVERIFY(package);
        QVERIFY(Fixture::brokenWiring(*package).isEmpty());
        Workbook reopened;
        QStringList warnings;
        QVERIFY2(IO::readXlsxFile(path, &reopened, &error, &warnings), qPrintable(error));
        QVERIFY2(pivot(reopened, ref).modelled, qPrintable(warnings.join(QLatin1Char('\n'))));
        QCOMPARE(pivot(reopened, ref).result->valuesAt(0, 0)->first(), Value(165.0));
        QCOMPARE(cacheOf(reopened, ref).calculatedItems, cacheOf(book, ref).calculatedItems);
        const QString artifacts = qEnvironmentVariable("QQO_GRAB_DIR");
        if (!artifacts.isEmpty()) {
            QVERIFY(QDir().mkpath(artifacts));
            const QString destination = QDir(artifacts).filePath(QStringLiteral("authored-items.xlsx"));
            QFile::remove(destination);
            QVERIFY(QFile::copy(path, destination));
        }
    }
};
QTEST_GUILESS_MAIN(CalcIoPivotItemsTest)
#include "tst_calc_io_pivot_items.moc"
