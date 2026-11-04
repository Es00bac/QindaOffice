// SPDX-License-Identifier: GPL-3.0-or-later
// M107 (D-124): a workbook made in the model alone — no source package —
// writes its named cell styles (Excel's built-ins with their groups and
// builtinIds, a custom set of cells that follow them) and its whole-row and
// whole-column formats, schema-valid and read back equal; LibreOffice renders
// the saved file with the styles on the page. The hand-built Excel styles part
// is tst_calc_io_styles_m107.

#include "xlsx_bridge.h"
#include "xlsx_read_cells.h"

#include "calc_io_schema.h"

#include "named_styles.h"
#include "support/soffice_env.h"
#include "table_styles.h"
#include "workbook.h"

#include <KArchiveFile>
#include <KZip>

#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QImage>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest>

using namespace QindaOffice::Calc;
using namespace QindaOffice::Test;

namespace {

// A named style as a file gives it back against the one made in the application: a font the
// application left unstated (family, size, colour, traits) is the Normal font's in the file, so those
// fields are not compared where the application stated nothing.
bool sameNamedStyle(NamedStyle back, const NamedStyle &made)
{
    if (made.format.fontFamily.isEmpty()) {
        back.format.fontFamily.clear();
    }
    if (made.format.fontSize == 0) {
        back.format.fontSize = 0;
    }
    if (!made.format.fg.has_value()) {
        back.format.fg.reset();
    }
    if (made.format.fontTraits == FontTraits()) {
        back.format.fontTraits = FontTraits();
    }
    if (!made.format.patternBg.has_value()) {
        back.format.patternBg.reset(); // a solid fill's bgColor (indexed 64) is not read as a paper colour that was made
    }
    return back == made;
}

QStringList partsOf(const QString &path, const QString &part)
{
    KZip zip(path);
    if (!zip.open(QIODevice::ReadOnly)) {
        return {};
    }
    const KArchiveFile *file = zip.directory()->file(part);
    return {file != nullptr ? QString::fromUtf8(file->data()) : QString()};
}

QString partText(const QString &path, const QString &part)
{
    return partsOf(path, part).value(0);
}

const CellStyle &styleOf(const Workbook &wb, int row, int col)
{
    static const CellStyle plain;
    const CellStyle *style = wb.style(wb.sheetAt(0).styleIdAt({row, col}));
    return style != nullptr ? *style : plain;
}

} // namespace

class CalcIoStylesMadeM107Test : public QObject {
    Q_OBJECT
private slots:
    void explicitNormalLineDefaultsSurviveRepeatedSave()
    {
        const auto scan = IO::scanSheetCells(QByteArrayLiteral(
            "<worksheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\">"
            "<cols><col min=\"1\" max=\"1\" style=\"0\"/><col min=\"2\" max=\"2\"/></cols>"
            "<sheetData><row r=\"6\" s=\"0\" customFormat=\"1\"/><row r=\"7\"/></sheetData></worksheet>"), {}, {}, {});
        QCOMPARE(scan.rowStyles.size(), 1); QCOMPARE(scan.rowStyles.value(5), 0);
        QCOMPARE(scan.columnStyles.size(), 1); QCOMPARE(scan.columnStyles.first().xf, 0);
        Workbook wb; auto &sheet=wb.addSheet(QStringLiteral("Lines"));
        CellStyle bold; bold.bold=true; sheet.setColumnStyleId(2,wb.addStyle(bold));
        // An explicit Normal row overrides a bold column, including future blanks.
        sheet.setRowStyleId(5,0); sheet.setColumnStyleId(7,0);
        QString error;
        for (int round=0;round<2;++round) {
            const auto saved=path(QStringLiteral("normal-lines-%1.xlsx").arg(round));
            QVERIFY2(IO::writeXlsxFile(wb,saved,&error),qPrintable(error));
            QQO_VERIFY_XLSX_SCHEMA(saved);
            Workbook back; QVERIFY2(IO::readXlsxFile(saved,&back,&error),qPrintable(error));
            QVERIFY(back.sheetAt(0).rowStyleId(5)>=0); QVERIFY(back.sheetAt(0).columnStyleId(7)>=0);
            QVERIFY(!styleOf(back,5,2).bold); QVERIFY(styleOf(back,6,2).bold);
            QVERIFY(!styleOf(back,800000,7).bold);
            wb=std::move(back);
        }
    }
    void aWorkbookMadeHereWritesItsStyles();
    void libreOfficeRendersTheStyles();

private:
    QTemporaryDir m_dir;
    QString path(const QString &name) const { return m_dir.filePath(name); }
};

void CalcIoStylesMadeM107Test::aWorkbookMadeHereWritesItsStyles()
{
    // A workbook with no source package: the first cell style stored makes Normal the first.
    Workbook wb;
    Sheet &sheet = wb.addSheet(QStringLiteral("Made"));
    const qint32 heading = ensureNamedStyle(wb, QStringLiteral("Heading 1"));
    const qint32 note = ensureNamedStyle(wb, QStringLiteral("Note"));
    const qint32 accent = ensureNamedStyle(wb, QStringLiteral("20% - Accent2"));
    const qint32 comma = ensureNamedStyle(wb, QStringLiteral("Comma"));
    wb.setCellValue(0, {0, 0}, Value(QStringLiteral("Title")));
    sheet.setStyleIdAt({0, 0}, wb.addStyle(appliedNamedStyle(CellStyle{}, wb.formats.namedStyles.at(heading), heading)));
    wb.setCellValue(0, {1, 0}, Value(QStringLiteral("Careful")));
    sheet.setStyleIdAt({1, 0}, wb.addStyle(appliedNamedStyle(CellStyle{}, wb.formats.namedStyles.at(note), note)));
    wb.setCellValue(0, {2, 0}, Value(QStringLiteral("Soft")));
    sheet.setStyleIdAt({2, 0}, wb.addStyle(appliedNamedStyle(CellStyle{}, wb.formats.namedStyles.at(accent), accent)));
    wb.setCellValue(0, {3, 0}, Value(1234.5));
    sheet.setStyleIdAt({3, 0}, wb.addStyle(appliedNamedStyle(CellStyle{}, wb.formats.namedStyles.at(comma), comma)));
    QString error;
    const QString saved = path(QStringLiteral("made.xlsx"));
    QVERIFY2(IO::writeXlsxFile(wb, saved, &error), qPrintable(error));
    QQO_VERIFY_XLSX_SCHEMA(saved);
    const QString styles = partText(saved, QStringLiteral("xl/styles.xml"));
    QVERIFY(styles.contains(QStringLiteral("<cellStyle name=\"Normal\" xfId=\"0\" builtinId=\"0\"/>")));
    QVERIFY(styles.contains(QStringLiteral("<cellStyle name=\"Heading 1\" xfId=\"1\" builtinId=\"16\"/>")));
    QVERIFY(styles.contains(QStringLiteral("<cellStyle name=\"20% - Accent2\" xfId=\"3\" builtinId=\"34\"/>")));
    QVERIFY(styles.contains(QStringLiteral("<cellStyle name=\"Comma\" xfId=\"4\" builtinId=\"3\"/>")));
    // Heading 1's xf excludes Number, Fill, Alignment and Protection; a cell that is just Heading 1 sets no apply flag.
    QVERIFY(styles.contains(QStringLiteral("applyNumberFormat=\"0\" applyFill=\"0\" applyAlignment=\"0\" applyProtection=\"0\"")));
    Workbook back;
    QVERIFY2(IO::readXlsxFile(saved, &back, &error), qPrintable(error));
    QCOMPARE(back.formats.namedStyles.size(), 5);
    QCOMPARE(back.formats.namedStyles.at(1).name, QStringLiteral("Heading 1"));
    QCOMPARE(back.formats.namedStyles.at(1).includes, wb.formats.namedStyles.at(1).includes);
    QVERIFY(back.formats.namedStyles.at(2).format.borders.left.style == BorderStyle::Thin);
    QCOMPARE(styleOf(back, 0, 0).parentStyle, heading);
    QVERIFY(styleOf(back, 0, 0).bold);
    QCOMPARE(styleOf(back, 0, 0).fontSize, 15.0);
    QCOMPARE(styleOf(back, 2, 0).parentStyle, accent);
    QCOMPARE(styleOf(back, 3, 0).parentStyle, comma);
    QCOMPARE(styleOf(back, 3, 0).numberFormat, wb.formats.namedStyles.at(comma).format.numberFormat);
    // Both a style stored and cells that follow equal what was made.
    for (qint32 i = 0; i < wb.formats.namedStyles.size(); ++i) {
        QVERIFY2(sameNamedStyle(back.formats.namedStyles.at(i), wb.formats.namedStyles.at(i)), qPrintable(wb.formats.namedStyles.at(i).name));
    }
}

void CalcIoStylesMadeM107Test::libreOfficeRendersTheStyles()
{
    QProcess probe;
    startSoffice(probe, {QStringLiteral("--headless"), QStringLiteral("--version")});
    const QString pdftoppm = QStandardPaths::findExecutable(QStringLiteral("pdftoppm"));
    if (!probe.waitForFinished(15000) || probe.exitCode() != 0 || pdftoppm.isEmpty()) {
        QSKIP("LibreOffice or pdftoppm unavailable in this environment");
    }
    // A cell in Good (pale green fill), one in Bad (pale red) and a whole column and a whole row formatted:
    // a cell nobody formatted alone in them takes the fill.
    Workbook wb;
    Sheet &sheet = wb.addSheet(QStringLiteral("Look"));
    for (int c = 0; c < 4; ++c) {
        sheet.setColumnWidth(c, 100);
    }
    for (int r = 0; r < 4; ++r) {
        sheet.setRowHeight(r, 60);
    }
    const qint32 good = ensureNamedStyle(wb, QStringLiteral("Good"));
    const qint32 bad = ensureNamedStyle(wb, QStringLiteral("Bad"));
    const auto put = [&](int row, int col, qint32 style, const QString &text) {
        wb.setCellValue(0, {row, col}, Value(text));
        sheet.setStyleIdAt({row, col}, wb.addStyle(appliedNamedStyle(CellStyle{}, wb.formats.namedStyles.at(style), style)));
    };
    put(0, 0, good, QStringLiteral("Good"));
    put(0, 1, bad, QStringLiteral("Bad"));
    CellStyle blue;
    blue.bg = StyleColor(Rgb{0, 0, 255});
    sheet.setColumnStyleId(3, wb.addStyle(blue));
    CellStyle yellow;
    yellow.bg = StyleColor(Rgb{255, 255, 0});
    sheet.setRowStyleId(2, wb.addStyle(yellow));
    QString error;
    const QString xlsx = path(QStringLiteral("look.xlsx"));
    QVERIFY2(IO::writeXlsxFile(wb, xlsx, &error), qPrintable(error));
    QQO_VERIFY_XLSX_SCHEMA(xlsx);
    QProcess soffice;
    startSoffice(soffice, {QStringLiteral("--headless"), QStringLiteral("--norestore"), QStringLiteral("--nologo"),
                           QStringLiteral("-env:UserInstallation=file://%1/profile").arg(m_dir.path()),
                           QStringLiteral("--convert-to"), QStringLiteral("pdf"), QStringLiteral("--outdir"), path(QStringLiteral("pdf")), xlsx});
    if (!soffice.waitForFinished(180000) || !QFile::exists(path(QStringLiteral("pdf/look.pdf")))) {
        QSKIP("LibreOffice cannot convert in this environment");
    }
    if (const QString keep = qEnvironmentVariable("QQO_GRAB_DIR"); !keep.isEmpty()) {
        QFile::remove(keep + QStringLiteral("/M107-libre-styles.pdf"));
        QFile::copy(path(QStringLiteral("pdf/look.pdf")), keep + QStringLiteral("/M107-libre-styles.pdf"));
    }
    QProcess raster;
    raster.start(pdftoppm, {QStringLiteral("-r"), QStringLiteral("96"), QStringLiteral("-png"), QStringLiteral("-f"), QStringLiteral("1"),
                            QStringLiteral("-l"), QStringLiteral("1"), path(QStringLiteral("pdf/look.pdf")), path(QStringLiteral("pdf/look"))});
    QVERIFY(raster.waitForFinished(60000));
    const QStringList pages = QDir(path(QStringLiteral("pdf"))).entryList({QStringLiteral("look*.png")});
    QVERIFY(!pages.isEmpty());
    const QImage page(path(QStringLiteral("pdf/") + pages.first()));
    QVERIFY(!page.isNull());
    if (const QString keep = qEnvironmentVariable("QQO_GRAB_DIR"); !keep.isEmpty()) {
        page.save(keep + QStringLiteral("/M107-libre-styles.png"));
    }
    const auto count = [&page](const std::function<bool(const QColor &)> &match) {
        int n = 0;
        for (int y = 0; y < page.height(); ++y) {
            for (int x = 0; x < page.width(); ++x) {
                n += match(page.pixelColor(x, y)) ? 1 : 0;
            }
        }
        return n;
    };
    const auto near = [](const QColor &c, int r, int g, int b) {
        return qAbs(c.red() - r) < 12 && qAbs(c.green() - g) < 12 && qAbs(c.blue() - b) < 12;
    };
    QVERIFY2(count([&](const QColor &c) { return near(c, 0xC6, 0xEF, 0xCE); }) > 1500, "Good's fill is not on the page");
    QVERIFY2(count([&](const QColor &c) { return near(c, 0xFF, 0xC7, 0xCE); }) > 1500, "Bad's fill is not on the page");
    QVERIFY2(count([&](const QColor &c) { return near(c, 0, 0, 255); }) > 1500, "the formatted column is not on the page");
    QVERIFY2(count([&](const QColor &c) { return near(c, 255, 255, 0); }) > 1500, "the formatted row is not on the page");
}

int main(int argc, char *argv[])
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QGuiApplication app(argc, argv);
    CalcIoStylesMadeM107Test test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_calc_io_styles_made_m107.moc"
