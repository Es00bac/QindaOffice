// SPDX-License-Identifier: GPL-3.0-or-later
// M101 (D-117): the statistical functions in the file. Excel stores a
// function added after 2007 with an _xlfn. prefix - every dotted 2010 name
// (T.DIST, BETA.INV, CHISQ.TEST, FORECAST.ETS, …), GAUSS, PHI - and the
// older names it keeps (LINEST, TREND, PROB, TDIST, BETADIST, …) without one.
// A workbook Excel wrote is built by hand here, loaded (the functions
// evaluate, they are not #NAME?), saved and checked in the saved XML (the
// prefix exactly where Excel puts it, the package valid against ECMA-376), and
// loaded again equal. A spilled TREND and a LINEST block are saved as the
// dynamic arrays they are and survive the round trip.

#include "xlsx_bridge.h"

#include "calc_io_schema.h"
#include "excel_inspect.h"
#include "excel_package.h"

#include <QCoreApplication>
#include <QFile>
#include <QTemporaryDir>

#include <QtTest>

#include <cmath>

using namespace QindaOffice::Calc;
using QindaOffice::Test::ExcelSheet;
using QindaOffice::Test::ExcelWorkbook;
using QindaOffice::Test::SavedCell;

class CalcIoStatsTest : public QObject {
    Q_OBJECT
private slots:
    void prefixedNamesEvaluateAndKeepTheirPrefix();
    void olderNamesStayPlain();
    void spilledTrendAndLinestSurviveSaveAndReopen();
    void forecastEtsRoundTrips();

private:
    QTemporaryDir m_dir;
};

namespace {

struct Entry {
    const char *fileFormula; // as Excel writes it
    double expected;         // NaN: only "is a number" is asserted
};

// The cells of one sheet from (formula, expected) pairs, one per row in column B, with data in A1:A5.
QByteArray sheetXml(const QList<Entry> &entries)
{
    QByteArray rows;
    for (int i = 0; i < entries.size(); ++i) {
        const int row = i + 1;
        rows += "<row r=\"" + QByteArray::number(row) + "\">";
        if (row <= 5) {
            rows += "<c r=\"A" + QByteArray::number(row) + "\"><v>" + QByteArray::number(row) + "</v></c>";
        }
        QByteArray formula = QByteArray(entries.at(i).fileFormula);
        formula.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;");
        rows += "<c r=\"B" + QByteArray::number(row) + "\"><f>" + formula + "</f></c></row>";
    }
    return rows;
}

bool near(const Value &got, double want)
{
    return isNumber(got) && (std::isnan(want) || std::abs(std::get<double>(got) - want) <= 1e-9 * std::max(1.0, std::abs(want)));
}

QString writeBook(QTemporaryDir &dir, const QString &name, const ExcelWorkbook &book)
{
    const QString path = dir.filePath(name);
    QFile file(path);
    if (file.open(QIODevice::WriteOnly)) {
        file.write(book.build());
    }
    return path;
}

} // namespace

void CalcIoStatsTest::prefixedNamesEvaluateAndKeepTheirPrefix()
{
    const QList<Entry> entries{
        {"_xlfn.BETA.DIST(0.4,2,3,TRUE)", 0.5248},
        {"_xlfn.BETA.INV(0.5248,2,3)", 0.4},
        {"_xlfn.BINOM.DIST.RANGE(10,0.5,5,5)", 252.0 / 1024.0},
        {"_xlfn.BINOM.INV(6,0.5,0.75)", 4.0},
        {"_xlfn.CHISQ.DIST(0.5,1,TRUE)", 0.520499877813047},
        {"_xlfn.CHISQ.DIST.RT(0.5,1)", 0.479500122186953},
        {"_xlfn.CHISQ.INV(0.93,1)", 3.28302028675954},
        {"_xlfn.CHISQ.INV.RT(0.050001,10)", 18.3069734569611},
        {"_xlfn.CHISQ.TEST({1,2,3},{2,2,2})", std::exp(-0.5)},
        {"_xlfn.CONFIDENCE.T(0.05,1,50)", 0.28419685549573},
        {"_xlfn.F.DIST(15.2069,6,4,TRUE)", 0.990000043002763},
        {"_xlfn.F.DIST.RT(15.2069,6,4)", 0.00999995699723731},
        {"_xlfn.F.INV(0.01,6,4)", 0.109309914124579},
        {"_xlfn.F.INV.RT(0.01,6,4)", 15.2068648611575},
        {"_xlfn.F.TEST(A1:A5,{2,4,6,9,20})", std::nan("")},
        {"_xlfn.FORECAST.ETS(7,{3;5;7;9;11;13},{1;2;3;4;5;6},0)", 15.0},
        {"_xlfn.FORECAST.ETS.CONFINT(7,{3;5;7;9;11;13},{1;2;3;4;5;6},0.95,0)", 0.0},
        {"_xlfn.FORECAST.ETS.SEASONALITY({3;5;7;9;11;13},{1;2;3;4;5;6})", 1.0},
        {"_xlfn.FORECAST.ETS.STAT({3;5;7;9;11;13},{1;2;3;4;5;6},8)", 1.0},
        {"_xlfn.GAMMA.DIST(10.00001131,9,2,TRUE)", 0.0680940038697872},
        {"_xlfn.GAMMA.INV(0.068094,9,2)", 10.0000111914372},
        {"_xlfn.GAUSS(2)", 0.477249868051821},
        {"_xlfn.HYPGEOM.DIST(1,4,8,20,TRUE)", 0.465428276573787},
        {"_xlfn.LOGNORM.DIST(4,3.5,1.2,TRUE)", 0.0390835557068005},
        {"_xlfn.LOGNORM.INV(0.039084,3.5,1.2)", 4.00002521868064},
        {"_xlfn.MODE.MULT({1,2,2,3,3})", 2.0},
        {"_xlfn.NEGBINOM.DIST(10,5,0.25,FALSE)", 0.0550486603751779},
        {"_xlfn.PHI(0.75)", 0.301137432154804},
        {"_xlfn.T.DIST(60,1,TRUE)", 0.994695326367377},
        {"_xlfn.T.DIST.2T(1.959999998,60)", 0.0546449299759211},
        {"_xlfn.T.DIST.RT(1.959999998,60)", 0.0273224649879605},
        {"_xlfn.T.INV(0.75,2)", 0.816496580927726},
        {"_xlfn.T.INV.2T(0.546449,60)", 0.606533075825754},
        {"_xlfn.T.TEST(A1:A5,{2,4,6,9,20},2,1)", std::nan("")},
        {"_xlfn.WEIBULL.DIST(105,20,100,TRUE)", 0.929581390069277},
        {"_xlfn.Z.TEST(A1:A5,2)", std::nan("")},
    };
    ExcelWorkbook book;
    book.sheets.append(ExcelSheet{QStringLiteral("Stats"), sheetXml(entries), {}, {}});
    const QString source = writeBook(m_dir, QStringLiteral("stats-future.xlsx"), book);

    Workbook wb;
    QString error;
    QVERIFY2(IO::readXlsxFile(source, &wb, &error), qPrintable(error));
    for (int i = 0; i < entries.size(); ++i) {
        const Value got = wb.cellValue(0, i, 1);
        QVERIFY2(near(got, entries.at(i).expected), qPrintable(QStringLiteral("%1 -> %2").arg(QString::fromLatin1(entries.at(i).fileFormula), toText(got))));
        // Read strips the prefix: the engine's own spelling has none.
        QVERIFY2(!wb.cellFormula(0, i, 1).contains(QLatin1String("_xlfn.")), qPrintable(wb.cellFormula(0, i, 1)));
    }

    const QString saved = m_dir.filePath(QStringLiteral("stats-future-saved.xlsx"));
    QVERIFY2(IO::writeXlsxFile(wb, saved, &error), qPrintable(error));
    QQO_VERIFY_XLSX_SCHEMA(saved);
    const auto package = QindaOffice::Ooxml::Package::load(saved);
    QVERIFY(package);
    const QHash<QString, SavedCell> cells =
        QindaOffice::Test::savedCells(*package, QStringLiteral("xl/worksheets/sheet1.xml"));
    for (int i = 0; i < entries.size(); ++i) {
        const SavedCell cell = cells.value(QStringLiteral("B%1").arg(i + 1));
        QVERIFY(cell.hasFormula);
        QCOMPARE(cell.formula, QString::fromLatin1(entries.at(i).fileFormula));
    }
    Workbook back;
    QVERIFY2(IO::readXlsxFile(saved, &back, &error), qPrintable(error));
    for (int i = 0; i < entries.size(); ++i) {
        QCOMPARE(back.cellValue(0, i, 1), wb.cellValue(0, i, 1));
    }
}

// The names that existed before Excel 2010 take no prefix, in both directions.
void CalcIoStatsTest::olderNamesStayPlain()
{
    const QList<Entry> entries{
        {"BETADIST(0.4,2,3)", 0.5248},
        {"BETAINV(0.5248,2,3)", 0.4},
        {"CHIDIST(0.5,1)", 0.479500122186953},
        {"CHIINV(0.050001,10)", 18.3069734569611},
        {"CHITEST({1,2,3},{2,2,2})", std::exp(-0.5)},
        {"CRITBINOM(6,0.5,0.75)", 4.0},
        {"FDIST(15.2069,6,4)", 0.00999995699723731},
        {"FINV(0.01,6,4)", 15.2068648611575},
        {"FTEST(A1:A5,{2,4,6,9,20})", std::nan("")},
        {"GAMMADIST(10.00001131,9,2,TRUE)", 0.0680940038697872},
        {"GAMMAINV(0.068094,9,2)", 10.0000111914372},
        {"HYPGEOMDIST(1,4,8,20)", 0.363261093911249},
        {"LOGINV(0.039084,3.5,1.2)", 4.00002521868064},
        {"LOGNORMDIST(4,3.5,1.2)", 0.0390835557068005},
        {"NEGBINOMDIST(10,5,0.25)", 0.0550486603751779},
        {"TDIST(1.959999998,60,2)", 0.0546449299759211},
        {"TINV(0.546449,60)", 0.606533075825754},
        {"TTEST(A1:A5,{2,4,6,9,20},2,1)", std::nan("")},
        {"WEIBULL(105,20,100,TRUE)", 0.929581390069277},
        {"ZTEST(A1:A5,2)", std::nan("")},
        {"PROB({0,1,2,3},{0.2,0.3,0.1,0.4},1,3)", 0.8},
        {"STEYX({2,3,9,1,8,7,5},{6,5,11,7,5,4,4})", 3.30571895021004},
        {"STDEVPA(A1:A5)", std::sqrt(2.0)},
        {"VARPA(A1:A5)", 2.0},
        {"LINEST({1,9,5,7},{0,4,2,3})", 2.0},
        {"LOGEST({2,4,8,16},{1,2,3,4})", 2.0},
        {"TREND({1,9,5,7},{0,4,2,3},{5,6})", 11.0},
        {"GROWTH({2,4,8,16},{1,2,3,4},{5,6})", 32.0},
    };
    ExcelWorkbook book;
    book.sheets.append(ExcelSheet{QStringLiteral("Old"), sheetXml(entries), {}, {}});
    const QString source = writeBook(m_dir, QStringLiteral("stats-old.xlsx"), book);
    Workbook wb;
    QString error;
    QVERIFY2(IO::readXlsxFile(source, &wb, &error), qPrintable(error));
    for (int i = 0; i < entries.size(); ++i) {
        QVERIFY2(near(wb.cellValue(0, i, 1), entries.at(i).expected),
                 qPrintable(QStringLiteral("%1 -> %2").arg(QString::fromLatin1(entries.at(i).fileFormula), toText(wb.cellValue(0, i, 1)))));
    }
    // A formula typed in the app is written the way Excel writes it: no prefix on these.
    QVERIFY(wb.setCellInput(0, {30, 1}, QStringLiteral("=TDIST(1,10,2)")));
    QVERIFY(wb.setCellInput(0, {31, 1}, QStringLiteral("=T.DIST.2T(1,10)")));
    const QString saved = m_dir.filePath(QStringLiteral("stats-old-saved.xlsx"));
    QVERIFY2(IO::writeXlsxFile(wb, saved, &error), qPrintable(error));
    QQO_VERIFY_XLSX_SCHEMA(saved);
    const auto package = QindaOffice::Ooxml::Package::load(saved);
    QVERIFY(package);
    const QHash<QString, SavedCell> cells =
        QindaOffice::Test::savedCells(*package, QStringLiteral("xl/worksheets/sheet1.xml"));
    for (int i = 0; i < entries.size(); ++i) {
        QCOMPARE(cells.value(QStringLiteral("B%1").arg(i + 1)).formula, QString::fromLatin1(entries.at(i).fileFormula));
    }
    QCOMPARE(cells.value(QStringLiteral("B31")).formula, QStringLiteral("TDIST(1,10,2)"));
    QCOMPARE(cells.value(QStringLiteral("B32")).formula, QStringLiteral("_xlfn.T.DIST.2T(1,10)"));
}

// TREND and LINEST typed in the app are dynamic-array formulas: the anchor is
// <f t="array" ref="…"> with the cell-metadata flag, the other cells of the
// block plain cached values (#N/A cells as errors) - Excel's own storage.
void CalcIoStatsTest::spilledTrendAndLinestSurviveSaveAndReopen()
{
    Workbook wb;
    wb.addSheet(QStringLiteral("Data"));
    const double y[] = {2, 4, 5, 4, 5};
    for (int i = 0; i < 8; ++i) {
        wb.setCellValue(0, {i, 0}, double(i + 1));
        if (i < 5) {
            wb.setCellValue(0, {i, 1}, y[i]);
        }
    }
    QVERIFY(wb.setCellInput(0, {0, 3}, QStringLiteral("=TREND(B1:B5,A1:A5,A1:A8)")));
    QVERIFY(wb.setCellInput(0, {0, 5}, QStringLiteral("=LINEST(B1:B5,A1:A5,TRUE,TRUE)")));
    QVERIFY(wb.setCellInput(0, {9, 0}, QStringLiteral("=D8*2")));
    QVERIFY(std::abs(std::get<double>(wb.cellValue(0, 7, 3)) - (0.6 * 8 + 2.2)) < 1e-9);
    QCOMPARE(wb.cellValue(0, 3, 6), Value(3.0)); // LINEST's df

    const QString saved = m_dir.filePath(QStringLiteral("spill-saved.xlsx"));
    QString error;
    QVERIFY2(IO::writeXlsxFile(wb, saved, &error), qPrintable(error));
    QQO_VERIFY_XLSX_SCHEMA(saved);
    const auto package = QindaOffice::Ooxml::Package::load(saved, &error);
    QVERIFY2(package, qPrintable(error));
    const QString sheetPart = QStringLiteral("xl/worksheets/sheet1.xml");
    const auto anchor = [&package, &sheetPart](const char *ref) {
        struct Anchor {
            QString cm;
            QString type;
            QString range;
            QString formula;
        } out;
        const auto root = package->xml(sheetPart);
        const auto *data = root ? root->child(QindaOffice::Test::sml(), u"sheetData") : nullptr;
        for (const auto *row : data != nullptr ? data->elements(QindaOffice::Test::sml(), u"row") : QList<const QindaOffice::Ooxml::XmlElement *>()) {
            for (const auto *c : row->elements(QindaOffice::Test::sml(), u"c")) {
                if (c->attr(u"r") != QLatin1String(ref)) {
                    continue;
                }
                out.cm = c->attr(u"cm");
                if (const auto *f = c->child(QindaOffice::Test::sml(), u"f")) {
                    out.type = f->attr(u"t");
                    out.range = f->attr(u"ref");
                    out.formula = f->text();
                }
            }
        }
        return out;
    };
    // The anchors carry the array reference and the dynamic-array metadata flag.
    QCOMPARE(anchor("D1").type, QStringLiteral("array"));
    QCOMPARE(anchor("D1").range, QStringLiteral("D1:D8"));
    QCOMPARE(anchor("D1").formula, QStringLiteral("TREND(B1:B5,A1:A5,A1:A8)"));
    QCOMPARE(anchor("F1").type, QStringLiteral("array"));
    QCOMPARE(anchor("F1").range, QStringLiteral("F1:G5"));
    QCOMPARE(anchor("F1").formula, QStringLiteral("LINEST(B1:B5,A1:A5,TRUE,TRUE)"));
    QVERIFY(!anchor("D1").cm.isEmpty() && anchor("D1").cm == anchor("F1").cm);
    QVERIFY(!package->data(sheetPart).contains("_xlfn.TREND") && !package->data(sheetPart).contains("_xlfn.LINEST"));
    const QHash<QString, SavedCell> cells = QindaOffice::Test::savedCells(*package, sheetPart);
    QVERIFY(!cells.value(QStringLiteral("D5")).hasFormula); // spilled cells hold plain values
    QVERIFY(std::abs(cells.value(QStringLiteral("D8")).value.toDouble() - (0.6 * 8 + 2.2)) < 1e-9);
    QVERIFY(std::abs(cells.value(QStringLiteral("F1")).value.toDouble() - 0.6) < 1e-9); // LINEST's slope
    QVERIFY(!cells.contains(QStringLiteral("H1")));                                      // outside the block: nothing

    Workbook back;
    QVERIFY2(IO::readXlsxFile(saved, &back, &error), qPrintable(error));
    for (int row = 0; row < 8; ++row) {
        QCOMPARE(back.cellValue(0, row, 3), wb.cellValue(0, row, 3));
    }
    for (int row = 0; row < 5; ++row) {
        for (int col = 5; col < 7; ++col) {
            QCOMPARE(back.cellValue(0, row, col), wb.cellValue(0, row, col));
        }
    }
    QCOMPARE(back.cellValue(0, 9, 0), wb.cellValue(0, 9, 0));
    // The reopened array is live: it spills again from its inputs.
    QVERIFY(back.setCellInput(0, {4, 1}, QStringLiteral("9")));
    QVERIFY(std::abs(std::get<double>(back.cellValue(0, 0, 5)) - 1.4) < 1e-9);
    QVERIFY(std::abs(std::get<double>(back.cellValue(0, 7, 3)) - (1.4 * 8 + 0.6)) < 1e-9);
}

void CalcIoStatsTest::forecastEtsRoundTrips()
{
    Workbook wb;
    wb.addSheet(QStringLiteral("F"));
    for (int i = 0; i < 12; ++i) {
        wb.setCellValue(0, {i, 0}, double(i + 1));
        wb.setCellValue(0, {i, 1}, double(2 * (i + 1) + 1));
    }
    QVERIFY(wb.setCellInput(0, {0, 3}, QStringLiteral("=FORECAST.ETS(13,B1:B12,A1:A12)")));
    QVERIFY(wb.setCellInput(0, {1, 3}, QStringLiteral("=FORECAST.ETS.CONFINT(13,B1:B12,A1:A12,0.9)")));
    QVERIFY(wb.setCellInput(0, {2, 3}, QStringLiteral("=FORECAST.ETS.SEASONALITY(B1:B12,A1:A12)")));
    QVERIFY(wb.setCellInput(0, {3, 3}, QStringLiteral("=FORECAST.ETS.STAT(B1:B12,A1:A12,8)")));
    QVERIFY(std::abs(std::get<double>(wb.cellValue(0, 0, 3)) - 27.0) < 1e-9);
    const QString saved = m_dir.filePath(QStringLiteral("forecast-saved.xlsx"));
    QString error;
    QVERIFY2(IO::writeXlsxFile(wb, saved, &error), qPrintable(error));
    QQO_VERIFY_XLSX_SCHEMA(saved);
    const auto package = QindaOffice::Ooxml::Package::load(saved, &error);
    QVERIFY2(package, qPrintable(error));
    const QHash<QString, SavedCell> cells =
        QindaOffice::Test::savedCells(*package, QStringLiteral("xl/worksheets/sheet1.xml"));
    QCOMPARE(cells.value(QStringLiteral("D1")).formula, QStringLiteral("_xlfn.FORECAST.ETS(13,B1:B12,A1:A12)"));
    QCOMPARE(cells.value(QStringLiteral("D2")).formula, QStringLiteral("_xlfn.FORECAST.ETS.CONFINT(13,B1:B12,A1:A12,0.9)"));
    QCOMPARE(cells.value(QStringLiteral("D3")).formula, QStringLiteral("_xlfn.FORECAST.ETS.SEASONALITY(B1:B12,A1:A12)"));
    QCOMPARE(cells.value(QStringLiteral("D4")).formula, QStringLiteral("_xlfn.FORECAST.ETS.STAT(B1:B12,A1:A12,8)"));
    Workbook back;
    QVERIFY2(IO::readXlsxFile(saved, &back, &error), qPrintable(error));
    for (int row = 0; row < 4; ++row) {
        QCOMPARE(back.cellValue(0, row, 3), wb.cellValue(0, row, 3));
    }
    QCOMPARE(back.cellFormula(0, 0, 3), QStringLiteral("FORECAST.ETS(13,B1:B12,A1:A12)"));
}

int main(int argc, char *argv[])
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QCoreApplication app(argc, argv);
    CalcIoStatsTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_calc_io_stats.moc"
