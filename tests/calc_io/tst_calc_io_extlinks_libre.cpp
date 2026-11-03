// SPDX-License-Identifier: GPL-3.0-or-later
// M103 (D-119): LibreOffice, a second reader beside the ECMA-376 schema gate,
// re-opens what QindaCalc writes for 3-D references and external links (each
// package converted headless to flat ODS and read back). 3-D references
// evaluate across the sheets; a link whose source cannot be loaded shows the
// cache the part carries. Skips when soffice is missing or cannot convert a
// plain workbook; soffice runs with the svp backend and a private profile
// (support/soffice_env.h), so nothing reaches a desktop session.

#include "xlsx_bridge.h"

#include "calc_io_schema.h"
#include "carry_inspect.h"
#include "extlink_fixtures.h"
#include "support/soffice_env.h"

#include "external_links.h"
#include "workbook.h"

#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QTemporaryDir>
#include <QXmlStreamReader>

#include <QtTest>

using namespace QindaOffice::Calc;
using namespace QindaOffice::Test;
using namespace QindaOffice::Test::ExtLink;

namespace {

// The value LibreOffice shows in a cell of a flat ODS, with its formula.
struct OdsCell {
    QString formula;
    QString value;
};

// sheet name → (row, column) → cell, for the cells that hold something.
QHash<QString, QHash<QPair<int, int>, OdsCell>> readFods(const QString &fods)
{
    QHash<QString, QHash<QPair<int, int>, OdsCell>> out;
    QFile file(fods);
    if (!file.open(QIODevice::ReadOnly)) {
        return out;
    }
    QXmlStreamReader reader(&file);
    QString sheet;
    int row = 0;
    int col = 0;
    int rowRepeat = 1;
    int colRepeat = 1;
    QString formula;
    QString value;
    bool inCell = false;
    while (!reader.atEnd()) {
        const auto token = reader.readNext();
        const QString name = reader.name().toString();
        if (token == QXmlStreamReader::StartElement) {
            if (name == QLatin1String("table")) {
                sheet = reader.attributes().value(QLatin1String("table:name")).toString();
                row = 0;
            } else if (name == QLatin1String("table-row")) {
                col = 0;
                rowRepeat = qMax(1, reader.attributes().value(QLatin1String("table:number-rows-repeated")).toInt());
            } else if (name == QLatin1String("table-cell")) {
                const auto a = reader.attributes();
                colRepeat = qMax(1, a.value(QLatin1String("table:number-columns-repeated")).toInt());
                formula = a.value(QLatin1String("table:formula")).toString();
                value = a.hasAttribute(QLatin1String("office:value")) ? a.value(QLatin1String("office:value")).toString()
                                                                       : a.value(QLatin1String("office:string-value")).toString();
                inCell = true;
            } else if (name == QLatin1String("p") && inCell && value.isEmpty()) {
                value = reader.readElementText();
            }
        } else if (token == QXmlStreamReader::EndElement) {
            if (name == QLatin1String("table-cell") && inCell) {
                if ((!formula.isEmpty() || !value.isEmpty()) && rowRepeat == 1 && colRepeat == 1) {
                    out[sheet].insert({row, col}, {formula, value});
                }
                col += colRepeat;
                inCell = false;
            } else if (name == QLatin1String("table-row")) {
                row += rowRepeat;
            }
        }
    }
    return out;
}

} // namespace

class CalcIoExtLinksLibreTest : public QObject {
    Q_OBJECT
private slots:
    void initTestCase();
    void threeDReferencesEvaluateInLibreOffice();
    void externalLinkShowsItsCacheInLibreOffice();

private:
    QTemporaryDir m_dir;
    QString path(const QString &name) const { return m_dir.filePath(name); }
    // soffice --convert-to fods; the flat ODS path, empty when none came out.
    QString convert(const QString &package)
    {
        QProcess soffice;
        startSoffice(soffice, {QStringLiteral("--headless"), QStringLiteral("--norestore"), QStringLiteral("--nologo"),
                               QStringLiteral("-env:UserInstallation=file://%1/profile").arg(m_dir.path()),
                               QStringLiteral("--convert-to"), QStringLiteral("fods"), QStringLiteral("--outdir"),
                               path(QStringLiteral("ods")), package});
        if (!soffice.waitForFinished(180000)) {
            return {};
        }
        const QString out = path(QStringLiteral("ods/%1.fods").arg(QFileInfo(package).completeBaseName()));
        return QFileInfo::exists(out) ? out : QString();
    }
    bool open(const ExcelWorkbook &book, const QString &name, Workbook *wb)
    {
        QFile file(path(name));
        if (!file.open(QIODevice::WriteOnly)) {
            return false;
        }
        file.write(book.build());
        file.close();
        QString error;
        return IO::readXlsxFile(path(name), wb, &error);
    }
};

void CalcIoExtLinksLibreTest::initTestCase()
{
    QVERIFY(m_dir.isValid());
    QProcess probe;
    startSoffice(probe, {QStringLiteral("--headless"), QStringLiteral("--version")});
    if (!probe.waitForFinished(15000) || probe.exitCode() != 0) {
        QSKIP("LibreOffice unavailable in this environment");
    }
    // The control: a plain workbook must convert, or the environment cannot.
    Workbook plain;
    plain.addSheet(QStringLiteral("Plain"));
    plain.setCellValue(0, {0, 0}, Value(QStringLiteral("control")));
    QVERIFY(IO::writeXlsxFile(plain, path(QStringLiteral("control.xlsx"))));
    if (convert(path(QStringLiteral("control.xlsx"))).isEmpty()) {
        QSKIP("LibreOffice cannot convert in this environment");
    }
}

void CalcIoExtLinksLibreTest::threeDReferencesEvaluateInLibreOffice()
{
    Workbook spans;
    QVERIFY(open(spanBook(), QStringLiteral("lo-spans-in.xlsx"), &spans));
    QVERIFY(IO::writeXlsxFile(spans, path(QStringLiteral("lo-spans.xlsx"))));
    QCOMPARE(xlsxSchemaErrors(path(QStringLiteral("lo-spans.xlsx"))), QString());
    keepForInspection(path(QStringLiteral("lo-spans.xlsx")));
    const QString ods = convert(path(QStringLiteral("lo-spans.xlsx")));
    QVERIFY2(!ods.isEmpty(), "LibreOffice did not convert the 3-D workbook");
    const auto summary = readFods(ods).value(QStringLiteral("Summary"));
    QCOMPARE(summary.value({0, 0}).value.toDouble(), 600.0);   // SUM('Jan 2026:Mar 2026'!B2)
    QCOMPARE(summary.value({1, 0}).value.toDouble(), 101.0);   // AVERAGE over B2:B3
    QCOMPARE(summary.value({5, 0}).value.toDouble(), 6.0);     // SUM(North:East!A1)
    QVERIFY2(summary.value({0, 0}).formula.contains(QLatin1String("$'Jan 2026'.B2:$'Mar 2026'.B2")),
             qPrintable(summary.value({0, 0}).formula));
}

void CalcIoExtLinksLibreTest::externalLinkShowsItsCacheInLibreOffice()
{
    Workbook links;
    QVERIFY(open(linkBook(), QStringLiteral("lo-links-in.xlsx"), &links));
    // Refreshed from a source: the part LibreOffice reads is the one QindaCalc wrote.
    Workbook source;
    source.addSheet(QStringLiteral("Sheet1"));
    source.addSheet(QStringLiteral("Sheet2"));
    source.setCellInput(0, {0, 0}, QStringLiteral("100"));
    source.setCellInput(0, {1, 0}, QStringLiteral("200"));
    source.setCellInput(0, {2, 0}, QStringLiteral("300"));
    refreshExternalLink(links, 0, source);
    QVERIFY(IO::writeXlsxFile(links, path(QStringLiteral("lo-links.xlsx"))));
    QCOMPARE(xlsxSchemaErrors(path(QStringLiteral("lo-links.xlsx"))), QString());
    keepForInspection(path(QStringLiteral("lo-links.xlsx")));
    const QString ods = convert(path(QStringLiteral("lo-links.xlsx")));
    QVERIFY2(!ods.isEmpty(), "LibreOffice did not convert the linked workbook");
    const auto calc = readFods(ods).value(QStringLiteral("Calc"));
    QCOMPARE(calc.value({0, 0}).value.toDouble(), 200.0);  // [1]Sheet1!A1*2
    QCOMPARE(calc.value({1, 0}).value.toDouble(), 600.0);  // SUM([1]Sheet1!A1:A3)
    QVERIFY2(calc.value({0, 0}).formula.contains(QLatin1String("Book2.xlsx")), qPrintable(calc.value({0, 0}).formula));
}

QTEST_GUILESS_MAIN(CalcIoExtLinksLibreTest)
#include "tst_calc_io_extlinks_libre.moc"
