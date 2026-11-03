// SPDX-License-Identifier: GPL-3.0-or-later
// M99 (D-115): a workbook made in the model — a format with a bit of
// everything, row by row, no source package — is written, validated against
// the ECMA-376 schemas and read back equal; then LibreOffice renders a
// workbook of single-feature cells to PDF: a double line, a thick line,
// turned text and a pattern are on the page. The package side of the same
// gate is tst_calc_io_format.

#include "format_test_base.h"

#include "support/soffice_env.h"

#include <QDir>
#include <QGuiApplication>
#include <QImage>
#include <QProcess>
#include <QStandardPaths>

using namespace QindaOffice::Calc;
using namespace QindaOffice::Test;

class CalcIoFormatMadeTest : public FormatTestBase {
    Q_OBJECT
private slots:
    void initTestCase();
    void aWorkbookMadeHereWritesEveryFeature();
    void libreOfficeRendersWhatWasWritten();
};

void CalcIoFormatMadeTest::initTestCase()
{
    initFixture();
}

void CalcIoFormatMadeTest::aWorkbookMadeHereWritesEveryFeature()
{
    Workbook wb;
    Sheet &sheet = wb.addSheet(QStringLiteral("Made"));
    sheet.setTabColor(stockTheme(4, -0.5));
    // A format with a bit of everything, set row by row from the model alone (no source package).
    int row = 0;
    // A format says the Normal font (Calibri 11, theme text, scheme minor) when it sets no other:
    // a save writes the Normal font into a format that leaves it out, so it reads back stating it.
    const auto normalFont = [](CellStyle *style) {
        if (style->fontFamily.isEmpty()) {
            style->fontFamily = QStringLiteral("Calibri");
            style->fontSize = 11;
            style->fg = StyleColor::theme(1, 0.0, Rgb{0, 0, 0});
            style->fontTraits.family = 2;
            style->fontTraits.scheme = QStringLiteral("minor");
        }
    };
    const auto put = [&](CellStyle style) {
        normalFont(&style);
        wb.setCellValue(0, {row, 0}, Value(double(row + 1)));
        sheet.setStyleIdAt({row, 0}, wb.addStyle(style));
        ++row;
    };
    for (int i = 0; i < kBorderStyleCount - 1; ++i) {
        CellStyle s;
        s.borders.top.style = BorderStyle(1 + i);
        s.borders.top.color = StyleColor(Rgb{quint8(10 * i), 20, 30});
        s.borders.left.style = BorderStyle(1 + (i + 3) % 13);
        s.borders.diagonal.style = BorderStyle::Dotted;
        s.borders.diagonalUp = i % 2 == 0;
        s.borders.diagonalDown = i % 3 == 0;
        put(s);
    }
    for (int i = 0; i < kFillPatternCount; ++i) {
        if (i == int(FillPattern::None) || i == int(FillPattern::Gray125)) {
            continue; // the file's reserved fills
        }
        CellStyle s;
        s.pattern = FillPattern(i);
        s.bg = Rgb{quint8(i * 12), 0x40, 0x80};
        s.patternBg = stockTheme(4, 0.2);
        put(s);
    }
    CellStyle gradient;
    GradientFill g;
    g.degree = 90;
    g.stops = {{0, Rgb{1, 2, 3}}, {0.3, stockTheme(5, -0.1)}, {1, Rgb{250, 251, 252}}};
    gradient.gradient = g;
    put(gradient);
    GradientFill rectangular;
    rectangular.path = true;
    rectangular.left = 0.25;
    rectangular.right = 0.75;
    rectangular.top = 0.25;
    rectangular.bottom = 0.75;
    rectangular.stops = {{0, Rgb{255, 255, 255}}, {1, Rgb{0, 0, 0}}};
    gradient.gradient = rectangular;
    put(gradient);
    for (const int rotation : {0, 30, 90, 91, 135, 180, kRotationStacked}) {
        CellStyle s;
        s.rotation = rotation;
        s.alignment = kAlignCenterContinuous;
        s.vAlign = kVAlignDistributed;
        s.indent = rotation % 7;
        s.shrinkToFit = rotation == 30;
        put(s);
    }
    for (const Underline::Kind kind : {Underline::Single, Underline::Double, Underline::SingleAccounting, Underline::DoubleAccounting}) {
        for (const FontScript script : {FontScript::Baseline, FontScript::Superscript, FontScript::Subscript}) {
            CellStyle s;
            s.underline = Underline(kind);
            s.script = script;
            s.fontFamily = QStringLiteral("DejaVu Sans");
            s.fontSize = 9.5;
            s.fg = StyleColor::indexed(5, hex(0xFFFF00));
            put(s);
        }
    }
    RichText rich;
    rich.runs.append({QStringLiteral("Ab"), RunFont{}});
    RunFont styled;
    styled.bold = true;
    styled.size = 14.5;
    styled.underline = Underline(Underline::Double);
    styled.color = stockTheme(5, 0.4);
    styled.script = FontScript::Superscript;
    rich.runs.append({QStringLiteral("cd"), styled});
    RunFont explicitOff;
    explicitOff.bold = false;
    explicitOff.italic = false;
    rich.runs.append({QStringLiteral("e f"), explicitOff});
    rich.phonetic.append({0, 2, QStringLiteral("ab")});
    rich.phoneticSettings.present = true;
    rich.phoneticSettings.type = QStringLiteral("Hiragana");
    RunFont guideFont;
    guideFont.family = QStringLiteral("MS Gothic");
    guideFont.size = 8;
    rich.phoneticSettings.font = guideFont;
    wb.setCellValue(0, {row, 0}, Value(QStringLiteral("Abcde f")));
    QVERIFY(wb.setRichText(0, {row, 0}, std::make_shared<const RichText>(rich)));
    const int richRow = row++;
    wb.setCellValue(0, {row, 0}, Value(QStringLiteral("line\nbreak  and spaces ")));
    RichText spaced;
    spaced.runs.append({QStringLiteral("line\nbreak  "), styled});
    spaced.runs.append({QStringLiteral("and spaces "), RunFont{}});
    QVERIFY(wb.setRichText(0, {row, 0}, std::make_shared<const RichText>(spaced)));
    const int spacedRow = row++;
    wb.addSheet(QStringLiteral("Second")).setTabColor(StyleColor(hex(0x00B050)));

    QString error;
    const QString saved = path(QStringLiteral("made.xlsx"));
    QVERIFY2(IO::writeXlsxFile(wb, saved, &error), qPrintable(error));
    QQO_VERIFY_XLSX_SCHEMA(saved);
    Workbook back;
    QVERIFY2(IO::readXlsxFile(saved, &back, &error), qPrintable(error));
    for (int r = 0; r < row; ++r) {
        const CellStyle *was = wb.style(wb.sheetAt(0).styleIdAt({r, 0}));
        const CellStyle *is = back.style(back.sheetAt(0).styleIdAt({r, 0}));
        QVERIFY2(was != nullptr && is != nullptr, qPrintable(QStringLiteral("row %1").arg(r + 1)));
        QVERIFY2(*was == *is, qPrintable(QStringLiteral("row %1 changed").arg(r + 1)));
    }
    QVERIFY(back.sheetAt(0).tabColor() == wb.sheetAt(0).tabColor());
    QVERIFY(back.sheetAt(1).tabColor() == wb.sheetAt(1).tabColor());
    for (const int r : {richRow, spacedRow}) {
        const Cell *was = wb.sheetAt(0).cellAt({r, 0});
        const Cell *is = back.sheetAt(0).cellAt({r, 0});
        QVERIFY(is != nullptr && is->rich != nullptr);
        QCOMPARE(toText(is->value), toText(was->value));
        QVERIFY(*is->rich == *was->rich);
    }
}

void CalcIoFormatMadeTest::libreOfficeRendersWhatWasWritten()
{
    QProcess probe;
    startSoffice(probe, {QStringLiteral("--headless"), QStringLiteral("--version")});
    const QString pdftoppm = QStandardPaths::findExecutable(QStringLiteral("pdftoppm"));
    if (!probe.waitForFinished(15000) || probe.exitCode() != 0 || pdftoppm.isEmpty()) {
        QSKIP("LibreOffice or pdftoppm unavailable in this environment");
    }
    // A sheet of wide cells with a style apiece, far apart so each is read alone.
    Workbook wb;
    Sheet &sheet = wb.addSheet(QStringLiteral("Look"));
    for (int c = 0; c < 2; ++c) {
        sheet.setColumnWidth(c, 100);
    }
    for (int r = 0; r < 5; ++r) {
        sheet.setRowHeight(r, 60);
    }
    const auto put = [&](int row, int col, const CellStyle &style, const QString &text = {}) {
        if (!text.isEmpty()) {
            wb.setCellValue(0, {row, col}, Value(text));
        }
        sheet.setStyleIdAt({row, col}, wb.addStyle(style));
    };
    CellStyle doubled;
    doubled.borders.bottom.style = BorderStyle::Double;
    doubled.borders.bottom.color = StyleColor(Rgb{200, 0, 0});
    put(0, 0, doubled);
    CellStyle thickLine;
    thickLine.borders.bottom.style = BorderStyle::Thick;
    thickLine.borders.bottom.color = StyleColor(Rgb{0, 0, 200});
    put(0, 1, thickLine);
    CellStyle thinLine;
    thinLine.borders.bottom.style = BorderStyle::Thin;
    thinLine.borders.bottom.color = StyleColor(Rgb{0, 0, 200});
    put(1, 0, thinLine);
    CellStyle turned;
    turned.rotation = 90;
    turned.alignment = kAlignCenter;
    turned.vAlign = kVAlignCenter;
    turned.fontSize = 20;
    put(2, 0, turned, QStringLiteral("ROT"));
    CellStyle flat;
    flat.alignment = kAlignCenter;
    flat.vAlign = kVAlignCenter;
    flat.fontSize = 20;
    put(1, 1, flat, QStringLiteral("ROT"));
    CellStyle solid;
    solid.bg = Rgb{255, 255, 0};
    put(2, 1, solid);
    CellStyle pattern;
    pattern.pattern = FillPattern::DarkGrid;
    pattern.bg = Rgb{0, 0, 0};
    pattern.patternBg = StyleColor(Rgb{255, 255, 0});
    put(3, 0, pattern);
    CellStyle gradient;
    GradientFill g;
    g.stops = {{0, Rgb{255, 0, 0}}, {1, Rgb{0, 0, 255}}};
    gradient.gradient = g;
    put(4, 0, gradient);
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
        QFile::copy(path(QStringLiteral("pdf/look.pdf")), keep + QStringLiteral("/M99-libre-look.pdf"));
        QFile::remove(keep + QStringLiteral("/M99-libre-look.xlsx"));
        QFile::copy(xlsx, keep + QStringLiteral("/M99-libre-look.xlsx"));
    }
    QProcess raster;
    raster.start(pdftoppm, {QStringLiteral("-r"), QStringLiteral("144"), QStringLiteral("-png"), QStringLiteral("-f"), QStringLiteral("1"),
                            QStringLiteral("-l"), QStringLiteral("1"), path(QStringLiteral("pdf/look.pdf")), path(QStringLiteral("pdf/look"))});
    QVERIFY(raster.waitForFinished(60000));
    QStringList pages = QDir(path(QStringLiteral("pdf"))).entryList({QStringLiteral("look*.png")});
    QVERIFY(!pages.isEmpty());
    const QImage page(path(QStringLiteral("pdf/") + pages.first()));
    QVERIFY(!page.isNull());
    if (const QString keep = qEnvironmentVariable("QQO_GRAB_DIR"); !keep.isEmpty()) {
        page.save(keep + QStringLiteral("/M99-libre-look.png"));
    }
    // Where the cells are on the page: the solid yellow cell is found and every
    // other cell sits at its grid position from it (LibreOffice's column
    // width and page margin are its own, so nothing is assumed about them).
    const auto isYellow = [&page](int x, int y) {
        const QColor c = page.pixelColor(x, y);
        return c.red() > 235 && c.green() > 235 && c.blue() < 40;
    };
    QRect yellow;
    for (int y = 0; y < page.height(); ++y) {
        for (int x = 0; x < page.width(); ++x) {
            if (isYellow(x, y)) {
                yellow = yellow.isNull() ? QRect(x, y, 1, 1) : yellow.united(QRect(x, y, 1, 1));
            }
        }
    }
    QVERIFY2(yellow.width() > 80 && yellow.height() > 40, "the solid fill was not drawn");
    const int cellW = yellow.width() + 1;
    const int cellH = yellow.height() + 1;
    const QPoint origin(yellow.left() - cellW, yellow.top() - 2 * cellH); // the solid cell is column 1, row 2
    const auto cellRect = [&](int row, int col) { return QRect(origin.x() + col * cellW, origin.y() + row * cellH, cellW, cellH); };
    // How many runs of `colour` the vertical line x has inside `area`, and the longest.
    const auto runs = [&page](int x, const QRect &area, const std::function<bool(const QColor &)> &colour) {
        QList<int> lengths;
        int run = 0;
        for (int y = area.top(); y <= area.bottom() && y < page.height(); ++y) {
            if (colour(page.pixelColor(x, y))) {
                ++run;
            } else if (run > 0) {
                lengths.append(run);
                run = 0;
            }
        }
        if (run > 0) {
            lengths.append(run);
        }
        return lengths;
    };
    // A thin line is anti-aliased at this resolution: "red" and "blue" are near the pure colours.
    const auto red = [](const QColor &c) { return c.red() > 120 && c.red() - c.green() > 70 && c.red() - c.blue() > 70; };
    const auto blue = [](const QColor &c) { return c.blue() > 120 && c.blue() - c.red() > 70 && c.blue() - c.green() > 70; };
    // A double line: somewhere along the first cell's foot two red runs, a gap between them.
    const QRect foot0 = cellRect(0, 0).adjusted(0, cellH - 10, 0, 8);
    bool double_ = false;
    for (int x = cellRect(0, 0).left() + 10; x < cellRect(0, 0).right() - 10 && !double_; x += 3) {
        const QList<int> found = runs(x, foot0, red);
        double_ = found.size() == 2;
    }
    QVERIFY2(double_, "LibreOffice did not draw a double bottom border");
    // A thick line is thicker than a thin one, drawn in the same colour.
    int thick = 0;
    int thin = 0;
    for (int x = 10; x < cellW - 10; x += 3) {
        for (const int len : runs(cellRect(0, 1).left() + x, cellRect(0, 1).adjusted(0, cellH - 10, 0, 8), blue)) {
            thick = qMax(thick, len);
        }
        for (const int len : runs(cellRect(1, 0).left() + x, cellRect(1, 0).adjusted(0, cellH - 10, 0, 8), blue)) {
            thin = qMax(thin, len);
        }
    }
    QVERIFY2(thick > thin && thin >= 1, qPrintable(QStringLiteral("thick %1 thin %2").arg(thick).arg(thin)));
    // The turned text: its ink is taller than wide; the same text unturned is wider than tall.
    const auto inkBox = [&page](const QRect &area) {
        int left = 1 << 20;
        int right = -1;
        int top = 1 << 20;
        int bottom = -1;
        for (int y = area.top(); y < area.bottom() && y < page.height(); ++y) {
            for (int x = area.left(); x < area.right() && x < page.width(); ++x) {
                if (page.pixelColor(x, y).lightness() < 90) {
                    left = qMin(left, x);
                    right = qMax(right, x);
                    top = qMin(top, y);
                    bottom = qMax(bottom, y);
                }
            }
        }
        return right < 0 ? QRect() : QRect(QPoint(left, top), QPoint(right, bottom));
    };
    const QRect turnedInk = inkBox(cellRect(2, 0).adjusted(4, 4, -4, -4));
    const QRect flatInk = inkBox(cellRect(1, 1).adjusted(4, 4, -4, -4));
    QVERIFY2(!turnedInk.isNull() && !flatInk.isNull(), "the text was not drawn");
    QVERIFY2(turnedInk.height() > turnedInk.width(),
             qPrintable(QStringLiteral("turned text %1x%2").arg(turnedInk.width()).arg(turnedInk.height())));
    QVERIFY2(flatInk.width() > flatInk.height(),
             qPrintable(QStringLiteral("flat text %1x%2").arg(flatInk.width()).arg(flatInk.height())));
    // LibreOffice has no cell patterns or gradients: it reads the dark grid of black on yellow as the
    // blend of the two (olive), and the red-to-blue gradient as the purple between — proof that the
    // fills it read are the ones written (a missing fill would be white, a solid one pure yellow).
    const QColor patterned = page.pixelColor(cellRect(3, 0).center());
    QVERIFY2(patterned.red() > 90 && patterned.red() < 170 && patterned.green() > 90 && patterned.green() < 170 && patterned.blue() < 60,
             qPrintable(QStringLiteral("pattern cell %1").arg(patterned.name())));
    const QColor faded = page.pixelColor(cellRect(4, 0).center());
    QVERIFY2(faded.red() > 90 && faded.blue() > 90 && faded.green() < 80, qPrintable(QStringLiteral("gradient cell %1").arg(faded.name())));
}

int main(int argc, char *argv[])
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QGuiApplication app(argc, argv);
    CalcIoFormatMadeTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_calc_io_format_made.moc"
