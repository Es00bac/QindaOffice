// SPDX-License-Identifier: GPL-3.0-or-later
#include "xlsx_bridge.h"
#include "chart_data.h"
#include "chart_doc.h"
#include "chart_ex.h"
#include "workbook.h"
#include "xl_chart_support.h"
#include "calc_io_schema.h"
#include "chart_anchor_fixture.h"
#include <QGuiApplication>
#include <QBuffer>
#include <QTemporaryDir>
#include <QtTest>
using namespace QindaOffice;
using namespace QindaOffice::Calc;
namespace Chart = QindaOffice::Chart;

class ModernChartIoTest : public QObject {
    Q_OBJECT
private slots:
    void everyKindRoundTrips();
    void importedEditsAndKindConversions();
    void nativeChartSheet();
    void statisticsIgnoreNonNumericCells();
    void perSeriesFormattingRoundTrip();
    void nativeLabelsRoundTrip();
    void storedSeriesDataRoundTrips();
    void cachelessNamedSource();
};
namespace {
Workbook bookWithChart(const QString &kind)
{
    Workbook wb; wb.addSheet(QStringLiteral("Data"));
    wb.setCellInput(0, {0, 0}, QStringLiteral("Region")); wb.setCellInput(0, {0, 1}, QStringLiteral("Category")); wb.setCellInput(0, {0, 2}, QStringLiteral("Value"));
    for (int r = 1; r <= 6; ++r) {
        wb.setCellInput(0, {r, 0}, r < 4 ? QStringLiteral("North") : QStringLiteral("South"));
        wb.setCellInput(0, {r, 1}, QStringLiteral("Item %1").arg(r)); wb.setCellInput(0, {r, 2}, QString::number(r * 10));
    }
    const bool hierarchy = kind == u"treemap" || kind == u"sunburst";
    const CellRange range{{0, hierarchy ? 0 : 1}, {6, 2}};
    wb.charts.append(makeChart(wb, kind, 0, range, guessChartLayout(wb, 0, range, kind), QStringLiteral("Native modern chart"), 8, 0));
    return wb;
}
QStringList chartParts(const Ooxml::Package &p)
{
    QStringList out;
    for (const auto &name : p.partNames()) if (p.contentType(name) == u"application/vnd.ms-office.chartex+xml" || p.contentType(name) == u"application/vnd.openxmlformats-officedocument.drawingml.chart+xml") out.append(name);
    return out;
}
}
void ModernChartIoTest::cachelessNamedSource()
{
    // Shape follows the public LibreOffice chartex regression fixtures: a
    // hidden _xlchart name is the source and the dimension has no lvl cache.
    auto source = ChartAnchorFixture::fixture();
    source.definedNames = "<definedName name=\"_xlchart.v1.0\" hidden=\"1\">Data!$B$2:$B$4</definedName>";
    source.sheets[0].sheetData = "<row r=\"2\"><c r=\"B2\"><v>2</v></c></row><row r=\"3\"><c r=\"B3\"><v>3</v></c></row><row r=\"4\"><c r=\"B4\"><v>4</v></c></row>";
    auto tree = Ooxml::parseXml(source.parts[1].data); QVERIFY(tree);
    auto *dimension = tree->child(Chart::Ex::ns(), u"chartData")->child(Chart::Ex::ns(), u"data")->child(Chart::Ex::ns(), u"numDim");
    dimension->removeChildren(Chart::Ex::ns(), u"lvl"); auto formula = Chart::Ex::element(QStringLiteral("f")); formula->appendText(QStringLiteral("_xlchart.v1.0")); dimension->appendElement(formula);
    source.parts[1].data = Ooxml::serializeDocument(*tree);
    QTemporaryDir dir; const auto input = dir.filePath(QStringLiteral("names.xlsx")); QFile file(input); QVERIFY(file.open(QIODevice::WriteOnly)); file.write(source.build()); file.close();
    QQO_VERIFY_XLSX_SCHEMA(input); Workbook book; QString error; QVERIFY2(IO::readXlsxFile(input, &book, &error), qPrintable(error));
    QCOMPARE(book.charts.size(), 7); QCOMPARE(chartModel(book.charts[0], book).series[0].values, QList<double>({2, 3, 4}));
    const auto output = dir.filePath(QStringLiteral("saved.xlsx")); QVERIFY2(IO::writeXlsxFile(book, output, &error), qPrintable(error)); QQO_VERIFY_XLSX_SCHEMA(output);
    Workbook back; QVERIFY2(IO::readXlsxFile(output, &back, &error), qPrintable(error));
    QCOMPARE(chartModel(back.charts[0], back).series[0].values, QList<double>({2, 3, 4}));
    QCOMPARE(chartModel(back.charts[0], back).series[0].valueFormula, QStringLiteral("_xlchart.v1.0"));
}

void ModernChartIoTest::storedSeriesDataRoundTrips()
{
    auto book = bookWithChart(QStringLiteral("boxWhisker")); Chart::Doc edit(*book.charts[0].part->tree);
    auto root = edit.tree(); auto *region = root->child(Chart::Ex::ns(), u"chart")->child(Chart::Ex::ns(), u"plotArea")->child(Chart::Ex::ns(), u"plotAreaRegion");
    auto hidden = Chart::Ex::series(*root, 0)->clone(); hidden->setAttribute({}, QStringLiteral("hidden"), QStringLiteral("1")); region->children.prepend({hidden, {}});
    auto *dimension = root->child(Chart::Ex::ns(), u"chartData")->child(Chart::Ex::ns(), u"data")->child(Chart::Ex::ns(), u"numDim");
    dimension->removeChildren(Chart::Ex::ns(), u"f"); dimension->child(Chart::Ex::ns(), u"lvl")->setAttribute({}, QStringLiteral("name"), QStringLiteral("Stored amount"));
    const auto stored = Ooxml::serializeDocument(*dimension);
    auto refs = Chart::seriesRefs(*root); refs[0].name = QStringLiteral("Stored values"); refs[0].nameFormula.clear(); QVERIFY(edit.setSeries(refs));
    setChartTree(book.charts[0], edit.tree());
    QTemporaryDir dir; QString error;
    for (int pass = 0; pass < 2; ++pass) {
        const auto path = dir.filePath(QStringLiteral("stored-%1.xlsx").arg(pass));
        QVERIFY2(IO::writeXlsxFile(book, path, &error), qPrintable(error)); QQO_VERIFY_XLSX_SCHEMA(path);
        Workbook back; QVERIFY2(IO::readXlsxFile(path, &back, &error), qPrintable(error)); QCOMPARE(back.charts.size(), 1);
        const auto model = chartModel(back.charts[0], back); QCOMPARE(model.series.size(), 1); QCOMPARE(model.series[0].name, QStringLiteral("Stored values"));
        QCOMPARE(model.series[0].values, QList<double>({10, 20, 30, 40, 50, 60})); QVERIFY(model.series[0].valueFormula.isEmpty());
        auto tree = back.charts[0].part->tree; const auto *area = tree->child(Chart::Ex::ns(), u"chart")->child(Chart::Ex::ns(), u"plotArea")->child(Chart::Ex::ns(), u"plotAreaRegion");
        QCOMPARE(area->elements(Chart::Ex::ns(), u"series").size(), 2); QCOMPARE(area->elements(Chart::Ex::ns(), u"series")[0]->attr(u"hidden"), QStringLiteral("1"));
        QCOMPARE(Ooxml::serializeDocument(*tree->child(Chart::Ex::ns(), u"chartData")->child(Chart::Ex::ns(), u"data")->child(Chart::Ex::ns(), u"numDim")), stored);
        book = std::move(back);
    }
}

void ModernChartIoTest::nativeLabelsRoundTrip()
{
    auto wb = bookWithChart(QStringLiteral("treemap"));
    Chart::Doc doc(*wb.charts[0].part->tree);
    Chart::DataLabelOptions options; options.category = true; options.value = true; options.numberFormat = QStringLiteral("0.00"); options.separator = QStringLiteral("\n");
    QVERIFY(doc.setDataLabels(0, options));
    auto *labels = Chart::Ex::series(*doc.tree(), 0)->child(Chart::Ex::ns(), u"dataLabels");
    auto hidden = Chart::Ex::element(QStringLiteral("dataLabelHidden")); hidden->setAttribute({}, QStringLiteral("idx"), QStringLiteral("1"));
    Chart::Ex::put(*labels, QStringLiteral("dataLabelHidden"), hidden);
    setChartTree(wb.charts[0], doc.tree());
    QTemporaryDir dir; QString error; const QString path = dir.filePath(QStringLiteral("native-labels.xlsx"));
    QVERIFY2(IO::writeXlsxFile(wb, path, &error), qPrintable(error)); QQO_VERIFY_XLSX_SCHEMA(path);
    Workbook back; QVERIFY2(IO::readXlsxFile(path, &back, &error), qPrintable(error));
    const auto shown = chartModel(back.charts[0], back).series[0].labels;
    QVERIFY(shown.anyShown()); QVERIFY(shown.format.showCategory); QVERIFY(shown.format.showValue);
    QCOMPARE(shown.format.numFmt.code, QStringLiteral("0.00")); QCOMPARE(shown.format.separator, QStringLiteral("\n"));
    QCOMPARE(shown.points.size(), 1); QCOMPARE(shown.points[0].index, 1); QVERIFY(shown.points[0].deleted);
    Chart::Doc remove(*back.charts[0].part->tree); QVERIFY(remove.setDataLabels(0, std::nullopt)); setChartTree(back.charts[0], remove.tree());
    QVERIFY2(IO::writeXlsxFile(back, path, &error), qPrintable(error));
    Workbook reopened; QVERIFY2(IO::readXlsxFile(path, &reopened, &error), qPrintable(error));
    QVERIFY(!chartModel(reopened.charts[0], reopened).series[0].labels.anyShown());
}

void ModernChartIoTest::perSeriesFormattingRoundTrip()
{
    Workbook wb; wb.addSheet(QStringLiteral("Data"));
    wb.setCellInput(0, {0, 0}, QStringLiteral("North")); wb.setCellInput(0, {0, 1}, QStringLiteral("South"));
    for (int row = 1; row <= 5; ++row) for (int col = 0; col < 2; ++col) wb.setCellInput(0, {row, col}, QString::number(row * (col + 1)));
    const CellRange range{{0, 0}, {5, 1}};
    wb.charts.append(makeChart(wb, QStringLiteral("boxWhisker"), 0, range, guessChartLayout(wb, 0, range, QStringLiteral("boxWhisker")), QStringLiteral("Distributions"), 8, 0));
    Chart::Doc doc(*wb.charts[0].part->tree);
    QCOMPARE(doc.model().series.size(), 2); QVERIFY(doc.model().series[0].categories.isEmpty());
    Chart::ModernOptions options; options.inclusiveMedian = true; options.showMean = false;
    QVERIFY(doc.setModernOptions(options, 1)); QVERIFY(doc.applyStyle(5));
    setChartTree(wb.charts[0], doc.tree(), false);
    QTemporaryDir dir; QString error; const QString path = dir.filePath(QStringLiteral("native-format.xlsx"));
    QVERIFY2(IO::writeXlsxFile(wb, path, &error), qPrintable(error)); QQO_VERIFY_XLSX_SCHEMA(path);
    Workbook back; QVERIFY2(IO::readXlsxFile(path, &back, &error), qPrintable(error));
    const auto model = chartModel(back.charts[0], back);
    QVERIFY(!model.series[0].modern->inclusiveMedian); QVERIFY(model.series[1].modern->inclusiveMedian);
    QVERIFY(model.series[0].modern->showMean); QVERIFY(!model.series[1].modern->showMean);
    QCOMPARE(model.series[0].shape.fill.kind, Chart::Fill::Kind::Gradient);
    QCOMPARE(model.series[1].shape.fill.kind, Chart::Fill::Kind::Gradient);
    wb.setCellInput(0, {5, 1}, QStringLiteral("99"));
    const auto live = chartModel(wb.charts[0], wb); QCOMPARE(live.series[1].values.last(), 99.0);
    QVERIFY(live.series[1].modern->inclusiveMedian);
}

void ModernChartIoTest::everyKindRoundTrips()
{
    QTemporaryDir dir; QVERIFY(dir.isValid());
    for (const auto &kind : Chart::chartKinds()) {
        if (!kind.extended) continue;
        Workbook wb = bookWithChart(kind.id); QVERIFY(wb.charts[0].part);
        QString error; const QString path = dir.filePath(kind.id + QStringLiteral(".xlsx"));
        QVERIFY2(IO::writeXlsxFile(wb, path, &error), qPrintable(error));
        const auto pkg = Ooxml::Package::load(path, &error); QVERIFY2(pkg, qPrintable(error));
        QVERIFY2(XlChartSupport::brokenRelationships(*pkg).isEmpty(), qPrintable(XlChartSupport::brokenRelationships(*pkg)));
        const auto parts = chartParts(*pkg); QCOMPARE(parts.size(), 1);
        QCOMPARE(pkg->contentType(parts[0]), QStringLiteral("application/vnd.ms-office.chartex+xml"));
        bool chartExRel = false;
        for (const auto &part : pkg->partNames()) for (const auto &rel : pkg->relationships(part)) if (rel.type.endsWith(QLatin1String("/chartEx"))) chartExRel = true;
        QVERIFY(chartExRel);
        QQO_VERIFY_XLSX_SCHEMA(path);
        Workbook back; QVERIFY2(IO::readXlsxFile(path, &back, &error), qPrintable(error));
        QCOMPARE(back.charts.size(), 1); QCOMPARE(Chart::kindIdOf(chartModel(back.charts[0], back), 0), kind.id);
        QCOMPARE(chartModel(back.charts[0], back).series.first().values, QList<double>({10, 20, 30, 40, 50, 60}));
        if (kind.family == u"hierarchy") QCOMPARE(chartModel(back.charts[0], back).series.first().outerLevels.size(), 1);
        const QString twice = dir.filePath(kind.id + QStringLiteral("-again.xlsx"));
        QVERIFY2(IO::writeXlsxFile(back, twice, &error), qPrintable(error));
        const auto again = Ooxml::Package::load(twice, &error); QVERIFY(again);
        const auto againParts = chartParts(*again); QCOMPARE(againParts.size(), 1);
        QCOMPARE(again->data(againParts[0]), pkg->data(parts[0])); // untouched native part is carried byte for byte
    }
}
void ModernChartIoTest::importedEditsAndKindConversions()
{
    QTemporaryDir dir; QVERIFY(dir.isValid()); QString error;
    Workbook wb = bookWithChart(QStringLiteral("histogram")); const QString one = dir.filePath(QStringLiteral("one.xlsx"));
    QVERIFY2(IO::writeXlsxFile(wb, one, &error), qPrintable(error));
    Workbook opened; QVERIFY2(IO::readXlsxFile(one, &opened, &error), qPrintable(error));
    opened.setCellInput(0, {1, 2}, QStringLiteral("99"));
    Chart::Doc doc(*opened.charts[0].part->tree); Chart::ModernOptions options; options.binWidth = 5; options.underflow = 10; options.overflow = 80;
    QVERIFY(doc.setModernOptions(options)); QVERIFY(doc.setChartTitle(Chart::TitleMode::Above, QStringLiteral("Edited histogram")));
    setChartTree(opened.charts[0], doc.tree()); const QString two = dir.filePath(QStringLiteral("two.xlsx"));
    QVERIFY2(IO::writeXlsxFile(opened, two, &error), qPrintable(error));
    Workbook edited; QVERIFY2(IO::readXlsxFile(two, &edited, &error), qPrintable(error)); QCOMPARE(edited.charts.size(), 1);
    const auto model = chartModel(edited.charts[0], edited); QCOMPARE(model.series[0].values.first(), 99.0); QCOMPARE(model.plots[0].modern.binWidth.value(), 5.0);
    for (const QString &kind : {QStringLiteral("column.clustered"), QStringLiteral("waterfall")}) {
        Chart::Doc changed(*edited.charts[0].part->tree); QVERIFY(changed.changeKind(0, kind)); setChartTree(edited.charts[0], changed.tree());
        const QString path = dir.filePath(kind + QStringLiteral(".xlsx")); QVERIFY2(IO::writeXlsxFile(edited, path, &error), qPrintable(error));
        QQO_VERIFY_XLSX_SCHEMA(path);
        Workbook back; QVERIFY2(IO::readXlsxFile(path, &back, &error), qPrintable(error)); QCOMPARE(back.charts.size(), 1); QCOMPARE(Chart::kindIdOf(chartModel(back.charts[0], back), 0), kind);
        edited = std::move(back);
    }
}
void ModernChartIoTest::statisticsIgnoreNonNumericCells()
{
    Workbook wb = bookWithChart(QStringLiteral("histogram"));
    wb.setCellInput(0, {1, 2}, QStringLiteral("text"));
    wb.setCellInput(0, {2, 2}, QStringLiteral("TRUE"));
    const auto model = chartModel(wb.charts[0], wb);
    QVERIFY(std::isnan(model.series[0].values[0])); QVERIFY(std::isnan(model.series[0].values[1]));
    QTemporaryDir dir; QString error; const QString file = dir.filePath(QStringLiteral("observations.xlsx"));
    QVERIFY2(IO::writeXlsxFile(wb, file, &error), qPrintable(error));
    Workbook back; QVERIFY2(IO::readXlsxFile(file, &back, &error), qPrintable(error));
    const auto cached = Chart::readModel(*back.charts[0].part->tree);
    QVERIFY(std::isnan(cached.series[0].values[0])); QVERIFY(std::isnan(cached.series[0].values[1]));
    QCOMPARE(cached.series[0].values[2], 30.0);
}
void ModernChartIoTest::nativeChartSheet()
{
    QTemporaryDir dir; QVERIFY(dir.isValid()); QString error;
    Workbook wb = bookWithChart(QStringLiteral("waterfall"));
    const int sheet = wb.sheetCount(); wb.addSheet(QStringLiteral("Waterfall")); wb.sheetAt(sheet).setChartSheet(true); wb.charts[0].sheet = sheet;
    QImage pixel(8, 8, QImage::Format_RGB32); pixel.fill(Qt::red);
    QByteArray pictureBytes; QBuffer buffer(&pictureBytes); QVERIFY(buffer.open(QIODevice::WriteOnly)); QVERIFY(pixel.save(&buffer, "PNG"));
    ImageSpec picture; picture.sheet = sheet; picture.bytes = QSharedPointer<const QByteArray>::create(pictureBytes);
    picture.widthPx = 64; picture.heightPx = 64; picture.anchorCol = 2; picture.anchorRow = 1; wb.images.append(picture);
    const QString path = dir.filePath(QStringLiteral("chart-sheet.xlsx"));
    QVERIFY2(IO::writeXlsxFile(wb, path, &error), qPrintable(error)); QQO_VERIFY_XLSX_SCHEMA(path);
    Workbook back; QVERIFY2(IO::readXlsxFile(path, &back, &error), qPrintable(error));
    QCOMPARE(back.charts.size(), 1); QCOMPARE(back.charts[0].sheet, sheet); QVERIFY(back.sheetAt(sheet).isChartSheet());
    QCOMPARE(Chart::kindIdOf(chartModel(back.charts[0], back), 0), QStringLiteral("waterfall"));
    Chart::Doc doc(*back.charts[0].part->tree); QVERIFY(doc.changeKind(0, QStringLiteral("line.standard"))); setChartTree(back.charts[0], doc.tree());
    const QString changed = dir.filePath(QStringLiteral("classic-sheet.xlsx"));
    QVERIFY2(IO::writeXlsxFile(back, changed, &error), qPrintable(error)); QQO_VERIFY_XLSX_SCHEMA(changed);
    const auto package = Ooxml::Package::load(changed, &error); QVERIFY(package);
    QVERIFY(XlChartSupport::brokenRelationships(*package).isEmpty());
    bool keptPicture = false;
    for (const auto &part : package->partNames()) keptPicture = keptPicture || package->data(part) == pictureBytes;
    QVERIFY(keptPicture); // namespace conversion preserves chart-sheet objects
    Workbook classic; QVERIFY2(IO::readXlsxFile(changed, &classic, &error), qPrintable(error));
    QCOMPARE(classic.charts.size(), 1); QCOMPARE(Chart::kindIdOf(chartModel(classic.charts[0], classic), 0), QStringLiteral("line.standard"));
}
int main(int argc, char **argv) { qputenv("QT_QPA_PLATFORM", "offscreen"); QGuiApplication app(argc, argv); ModernChartIoTest test; return QTest::qExec(&test, argc, argv); }
#include "tst_calc_io_modern_charts.moc"
