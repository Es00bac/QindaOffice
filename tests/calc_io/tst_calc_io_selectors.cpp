// SPDX-License-Identifier: GPL-3.0-or-later
#include "xlsx_bridge.h"
#include "calc_io_schema.h"
#include "carry_inspect.h"
#include "selector_fixtures.h"
#include "calc_engine/pivot_fixture.h"
#include "selector_author.h"
#include "selector_edit.h"
#include "drawing_geometry.h"
#include "table_edit.h"
#include "pivot_cache.h"
#include <QTemporaryDir>
#include <QDir>
#include <QFile>
using namespace PivotTest;
using QindaOffice::Ooxml::Package;
namespace {
void artifact(const QString &path)
{
    const auto directory = qEnvironmentVariable("QQO_GRAB_DIR");
    if (directory.isEmpty()) return;
    QDir().mkpath(directory);
    const auto destination = QDir(directory).filePath(QFileInfo(path).fileName());
    QFile::remove(destination); QFile::copy(path, destination);
}
SelectorRequest request(const PivotRef &ref, const QString &field, SelectorKind kind = SelectorKind::Slicer)
{
    SelectorRequest out; out.pivot = ref; out.fieldName = field; out.kind = kind;
    out.placement.sheet = ref.sheet; out.placement.anchorCol = 7; out.placement.anchorRow = 2;
    return out;
}
const QindaOffice::Ooxml::XmlElement *find(const QindaOffice::Ooxml::XmlElement &root, const QString &name)
{
    if (root.name == name) return &root;
    for (const auto *child : root.elements()) if (const auto *found = find(*child, name)) return found;
    return nullptr;
}
QString related(const Package &package, const QString &owner, const QString &kind)
{
    for (const auto &rel : package.relationships(owner)) if (rel.type.endsWith(QLatin1Char('/') + kind)) return package.targetPart(owner, rel);
    return {};
}
}
class CalcIoSelectorsTest : public QObject {
    Q_OBJECT
private slots:
    void nativeCacheIdsAndUnknownDrawingMetadataSurviveEdits()
    {
        QTemporaryDir dir; const auto path = dir.filePath(QStringLiteral("native.xlsx"));
        QFile file(path); QVERIFY(file.open(QIODevice::WriteOnly)); file.write(QindaOffice::Test::nativeSlicerBook().build()); file.close();
        QQO_VERIFY_XLSX_SCHEMA(path);
        Workbook book; QString error; QStringList warnings;
        QVERIFY2(IO::readXlsxFile(path, &book, &error, &warnings), qPrintable(error));
        QCOMPARE(book.selectorCaches.size(), 1); QCOMPARE(book.selectorViews.size(), 1);
        QCOMPARE(book.selectorCaches.first().id, QUuid(QStringLiteral("{CA8D448D-53C1-4F10-922A-899C3B240F31}")));
        QCOMPARE(book.selectorViews.first().id, QUuid(QStringLiteral("{A11D2A8E-B6B3-441D-BE56-9BC22E7D14C5}")));
        QVERIFY2(book.selectorCaches.first().modelled, qPrintable(warnings.join(QLatin1Char('\n'))));
        QCOMPARE(book.selectorCaches.first().cacheId, 1);
        QVERIFY(setSelectorSelection(book, book.selectorCaches.first().id, {QStringLiteral("East")}, false, &error));
        book.selectorViews.first().name = QStringLiteral("RenamedView");
        book.selectorViews.first().caption = QStringLiteral("Renamed caption");
        const auto output = dir.filePath(QStringLiteral("native-edited.xlsx")); QVERIFY2(IO::writeXlsxFile(book, output, &error), qPrintable(error));
        QQO_VERIFY_XLSX_SCHEMA(output); artifact(output);
        const auto package = Package::load(output); QVERIFY(package);
        QVERIFY(QindaOffice::Test::brokenWiring(*package).isEmpty());
        const auto viewPart = related(*package, QStringLiteral("xl/worksheets/sheet2.xml"), QStringLiteral("slicer"));
        const auto views = package->xml(viewPart); QVERIFY(views); QCOMPARE(views->elements().size(), 2);
        QVERIFY(package->data(viewPart).contains("OpaqueView")); QVERIFY(package->data(viewPart).contains("preserve=\"view\""));
        const auto drawing = related(*package, QStringLiteral("xl/worksheets/sheet2.xml"), QStringLiteral("drawing"));
        QVERIFY(package->data(drawing).contains("RenamedView"));
        bool hyperlink = false; for (const auto &link : package->relationships(drawing)) hyperlink |= link.external && link.target == QStringLiteral("https://example.test/help");
        QVERIFY(hyperlink);
        Workbook again; QVERIFY(IO::readXlsxFile(output, &again, &error, &warnings)); QCOMPARE(again.selectorViews.size(), 1);
        QCOMPARE(again.selectorViews.first().id, book.selectorViews.first().id);
        QCOMPARE(pivot(again, {1, 0}).result->valuesAt(0, 0)->first(), Value(48.0));
    }

    void authoredSlicerSharesFiltersAndSurvivesEditing()
    {
        Workbook book; fillSales(book); const auto ref = makePivot(book);
        QVERIFY(change(book, ref, [](auto &p, const auto &cache) { pivotPlaceField(p, cache, 0, PivotArea::Rows); pivotPlaceField(p, cache, 3, PivotArea::Values); }));
        QString error;
        const auto views = createSelectors(book, {request(ref, QStringLiteral("Product"))}, &error);
        QVERIFY2(views.size() == 1, qPrintable(error));
        const auto cacheId = book.selectorViews.first().cache;
        QVERIFY2(setSelectorSelection(book, cacheId, {QStringLiteral("Pear")}, false, &error), qPrintable(error));
        QCOMPARE(pivot(book, ref).result->valuesAt(0, 0)->first(), Value(50.0));
        QTemporaryDir dir; const auto path = dir.filePath(QStringLiteral("slicer.xlsx"));
        QVERIFY2(IO::writeXlsxFile(book, path, &error), qPrintable(error)); artifact(path); QQO_VERIFY_XLSX_SCHEMA(path);
        const auto package = Package::load(path); QVERIFY(package);
        QVERIFY2(QindaOffice::Test::brokenWiring(*package).isEmpty(), qPrintable(QindaOffice::Test::brokenWiring(*package).join(QLatin1Char('\n'))));
        Workbook reopened; QStringList warnings;
        QVERIFY2(IO::readXlsxFile(path, &reopened, &error, &warnings), qPrintable(error));
        QCOMPARE(reopened.selectorCaches.size(), 1); QCOMPARE(reopened.selectorViews.size(), 1);
        QVERIFY2(reopened.selectorCaches.first().modelled, qPrintable(warnings.join(QLatin1Char('\n'))));
        QVERIFY2(pivot(reopened, ref).modelled, qPrintable(warnings.join(QLatin1Char('\n'))));
        QCOMPARE(pivot(reopened, ref).result->valuesAt(0, 0)->first(), Value(50.0));
        const auto kept = dir.filePath(QStringLiteral("kept.xlsx"));
        QVERIFY2(IO::writeXlsxFile(reopened, kept, &error), qPrintable(error));
        const auto saved = Package::load(kept); QVERIFY(saved);
        const auto cachePart = related(*package, package->mainPart(), QStringLiteral("slicerCache"));
        const auto savedCache = related(*saved, saved->mainPart(), QStringLiteral("slicerCache"));
        QCOMPARE(saved->data(savedCache), package->data(cachePart));
        const auto sheet = QStringLiteral("xl/worksheets/sheet2.xml");
        QCOMPARE(saved->data(related(*saved, sheet, QStringLiteral("slicer"))), package->data(related(*package, sheet, QStringLiteral("slicer"))));
        QVERIFY2(setSelectorSelection(reopened, reopened.selectorCaches.first().id, {}, true, &error), qPrintable(error));
        QCOMPARE(pivot(reopened, ref).result->valuesAt(0, 0)->first(), Value(80.0));
        reopened.selectorViews.first().caption = QStringLiteral("Choose a product");
        reopened.selectorViews.first().columns = 2;
        const auto edited = dir.filePath(QStringLiteral("edited.xlsx"));
        QVERIFY2(IO::writeXlsxFile(reopened, edited, &error), qPrintable(error)); QQO_VERIFY_XLSX_SCHEMA(edited);
        Workbook again; QVERIFY2(IO::readXlsxFile(edited, &again, &error), qPrintable(error));
        QCOMPARE(again.selectorViews.first().caption, QStringLiteral("Choose a product"));
        QCOMPARE(again.selectorViews.first().columns, 2);
        QCOMPARE(pivot(again, ref).result->valuesAt(0, 0)->first(), Value(80.0));
    }
    void timelineOwnsDistinctNativeCache()
    {
        Workbook book; fillSales(book); const auto ref = makePivot(book);
        QVERIFY(change(book, ref, [](auto &p, const auto &cache) { pivotPlaceField(p, cache, 0, PivotArea::Rows); pivotPlaceField(p, cache, 3, PivotArea::Values); }));
        QString error;
        const auto views = createSelectors(book, {request(ref, QStringLiteral("Date"), SelectorKind::Timeline)}, &error);
        QVERIFY2(views.size() == 1, qPrintable(error));
        QVERIFY2(setTimelineSelection(book, book.selectorCaches.first().id, TimelineRange{QDate(2024, 3, 1), QDate(2024, 12, 31)}, &error), qPrintable(error));
        QCOMPARE(pivot(book, ref).result->valuesAt(0, 0)->first(), Value(42.0));
        QTemporaryDir dir; const auto path = dir.filePath(QStringLiteral("timeline.xlsx"));
        QVERIFY2(IO::writeXlsxFile(book, path, &error), qPrintable(error)); artifact(path); QQO_VERIFY_XLSX_SCHEMA(path);
        const auto package = Package::load(path); QVERIFY(package);
        const auto xml = package->xml(package->mainPart()); QVERIFY(xml);
        QVERIFY(find(*xml, QStringLiteral("timelineCachePivotCaches")));
        const auto timeline = package->xml(related(*package, package->mainPart(), QStringLiteral("timelineCache"))); QVERIFY(timeline);
        QVERIFY(find(*timeline, QStringLiteral("bounds"))); QVERIFY(find(*timeline, QStringLiteral("selection")));
        Workbook reopened; QStringList warnings;
        QVERIFY2(IO::readXlsxFile(path, &reopened, &error, &warnings), qPrintable(error));
        QCOMPARE(reopened.selectorViews.size(), 1); QCOMPARE(reopened.selectorCaches.size(), 1);
        const auto &cache = reopened.selectorCaches.first();
        QVERIFY2(cache.modelled, qPrintable(warnings.join(QLatin1Char('\n'))));
        QVERIFY(cache.timelineCacheId != pivot(reopened, ref).cacheId);
        QVERIFY(pivotCacheOf(reopened, cache.timelineCacheId)->timelineData);
        QCOMPARE(pivot(reopened, ref).result->valuesAt(0, 0)->first(), Value(42.0));
        const auto second = dir.filePath(QStringLiteral("twice.xlsx"));
        QVERIFY2(IO::writeXlsxFile(reopened, second, &error), qPrintable(error)); QQO_VERIFY_XLSX_SCHEMA(second);
        Workbook again; QVERIFY2(IO::readXlsxFile(second, &again, &error, &warnings), qPrintable(error));
        QCOMPARE(again.selectorViews.size(), 1);
        QVERIFY2(again.selectorCaches.first().modelled, qPrintable(warnings.join(QLatin1Char('\n'))));
        QVERIFY2(setTimelineSelection(again, again.selectorCaches.first().id, {}, &error), qPrintable(error));
        QCOMPARE(pivot(again, ref).result->valuesAt(0, 0)->first(), Value(80.0));
    }
    void timelineRetainsNoncontiguousManualSelectionAndRelativeDateFilters()
    {
        Workbook book; fillSales(book); const auto ref = makePivot(book);
        QVERIFY(change(book, ref, [](auto &p, const auto &cache) {
            pivotPlaceField(p, cache, 0, PivotArea::Rows); pivotPlaceField(p, cache, 3, PivotArea::Values);
            pivotPlaceField(p, cache, 2, PivotArea::Filters); p.fields[2].multipleSelection = true; p.fields[2].hidden = {1, 3, 5};
        }));
        QString error;
        QVERIFY2(createSelectors(book, {request(ref, QStringLiteral("Date"), SelectorKind::Timeline)}, &error).size() == 1, qPrintable(error));
        QCOMPARE(pivot(book, ref).result->valuesAt(0, 0)->first(), Value(47.0));
        QTemporaryDir dir; const auto path = dir.filePath(QStringLiteral("timeline-periods.xlsx"));
        QVERIFY2(IO::writeXlsxFile(book, path, &error), qPrintable(error)); QQO_VERIFY_XLSX_SCHEMA(path); artifact(path);
        Workbook reopened; QStringList warnings; QVERIFY(IO::readXlsxFile(path, &reopened, &error, &warnings));
        QCOMPARE(reopened.selectorViews.size(), 1); QVERIFY2(reopened.selectorCaches.first().modelled, qPrintable(warnings.join(QLatin1Char('\n'))));
        QCOMPARE(pivot(reopened, ref).result->valuesAt(0, 0)->first(), Value(47.0));
        QCOMPARE(reopened.selectorCaches.first().selected.size(), 3);
        auto cache = reopened.selectorCaches.first(); PivotFilter period; period.kind = PivotFilter::Kind::Date; period.dateType = QStringLiteral("thisYear");
        cache.timelineFilter = period; cache.selected.clear(); cache.all = false;
        QVERIFY2(applySelectorChanges(reopened, {{cache, {}, {}}}, &error), qPrintable(error));
        const auto relative = dir.filePath(QStringLiteral("timeline-relative.xlsx"));
        QVERIFY2(IO::writeXlsxFile(reopened, relative, &error), qPrintable(error)); QQO_VERIFY_XLSX_SCHEMA(relative);
        Workbook again; QVERIFY(IO::readXlsxFile(relative, &again, &error, &warnings));
        QCOMPARE(again.selectorViews.size(), 1); QVERIFY2(again.selectorCaches.first().modelled, qPrintable(warnings.join(QLatin1Char('\n'))));
        QVERIFY(again.selectorCaches.first().timelineFilter.has_value()); QCOMPARE(again.selectorCaches.first().timelineFilter->dateType, QStringLiteral("thisYear"));
    }

    void tableSlicerUsesColumnIdentityAndAutoFilter()
    {
        Workbook book; fillSales(book); QString error;
        QVERIFY(createTable(book, 0, {{0, 0}, {6, 4}}, &error));
        auto source = request({0, 0}, QStringLiteral("Product")); source.tableName = book.sheetAt(0).tables().first().name;
        const auto ids = createSelectors(book, {source}, &error); QVERIFY2(ids.size() == 1, qPrintable(error));
        QVERIFY(setSelectorSelection(book, book.selectorCaches.first().id, {QStringLiteral("Pear")}, false, &error));
        QTemporaryDir dir; const auto path = dir.filePath(QStringLiteral("table-slicer.xlsx"));
        QVERIFY2(IO::writeXlsxFile(book, path, &error), qPrintable(error)); artifact(path); QQO_VERIFY_XLSX_SCHEMA(path);
        Workbook reopened; QStringList warnings;
        QVERIFY2(IO::readXlsxFile(path, &reopened, &error, &warnings), qPrintable(error));
        QCOMPARE(reopened.selectorViews.size(), 1);
        QCOMPARE(reopened.selectorCaches.first().tableName, source.tableName);
        const auto items = selectorItems(reopened, reopened.selectorCaches.first(), &error); QCOMPARE(items.size(), 2);
        for (const auto &item : items) QCOMPARE(item.selected, item.value == Value(QStringLiteral("Pear")));
        for (int row = 1; row <= 6; ++row) QCOMPARE(reopened.sheetAt(0).isRowHidden(row), row != 2 && row != 3);
        QVERIFY2(setSelectorSelection(reopened, reopened.selectorCaches.first().id, {}, true, &error), qPrintable(error));
        for (int row = 1; row <= 6; ++row) QVERIFY(!reopened.sheetAt(0).isRowHidden(row));
    }
    void deletingLastViewKeepsCacheFilterAndRemovesDefinition()
    {
        Workbook book; fillSales(book); const auto ref = makePivot(book);
        QVERIFY(change(book, ref, [](auto &p, const auto &cache) { pivotPlaceField(p, cache, 0, PivotArea::Rows); pivotPlaceField(p, cache, 3, PivotArea::Values); }));
        QString error; QVERIFY(createSelectors(book, {request(ref, QStringLiteral("Region"))}, &error).size() == 1);
        QVERIFY(setSelectorSelection(book, book.selectorCaches.first().id, {QStringLiteral("East")}, false, &error));
        QTemporaryDir dir; const auto path = dir.filePath(QStringLiteral("one.xlsx"));
        QVERIFY(IO::writeXlsxFile(book, path, &error)); Workbook reopened; QVERIFY(IO::readXlsxFile(path, &reopened, &error));
        QCOMPARE(reopened.selectorViews.size(), 1);
        QVERIFY(removeSelectorView(reopened, reopened.selectorViews.first().id));
        const auto removed = dir.filePath(QStringLiteral("removed.xlsx")); QVERIFY2(IO::writeXlsxFile(reopened, removed, &error), qPrintable(error));
        Workbook again; QVERIFY2(IO::readXlsxFile(removed, &again, &error), qPrintable(error));
        QVERIFY(again.selectorViews.isEmpty()); QCOMPARE(again.selectorCaches.size(), 1);
        QCOMPARE(pivot(again, ref).result->valuesAt(0, 0)->first(), Value(48.0));
        const auto package = Package::load(removed); QVERIFY(package);
        QVERIFY(related(*package, QStringLiteral("xl/worksheets/sheet2.xml"), QStringLiteral("slicer")).isEmpty());
    }
};
QTEST_GUILESS_MAIN(CalcIoSelectorsTest)
#include "tst_calc_io_selectors.moc"
