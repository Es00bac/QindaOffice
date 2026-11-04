// SPDX-License-Identifier: GPL-3.0-or-later
// M99 (D-115): the formats on paper and in the data paths — Export PDF
// draws the same lines, patterns, gradients, turned text and runs (read
// back through Poppler); the clipboard (v2), undo and the recovery journal
// carry each cell's format and runs, older journals still read; retyping a
// cell replaces its runs and committing it unchanged keeps them.

#include "calc_format_support.h"

#include "qindacalc/src/calc_clipboard.h"
#include "qindacalc/src/calc_recovery.h"
#include "qindacalc/src/calc_undo.h"

#include "table_options.h"
#include "table_styles.h"

#include <QClipboard>
#include <QGuiApplication>

#include <poppler-qt6.h>

using namespace CalcTest;
using namespace CalcTest::M78;
using namespace CalcTest::Format;
namespace Calc = QindaOffice::Calc;
namespace App = QindaOffice::Apps::QindaCalc;

class CalcFormatDataUiTest final : public QObject {
    Q_OBJECT
private slots:
    void paperPaintsTheSameLines();
    void formatsAndRunsSurviveClipboardUndoAndRecovery();
    void retypingAReplacesRunsButAnUnchangedCommitKeepsThem();
    void tableStylesAndAccountingFillPrintOnPaper();
};

void CalcFormatDataUiTest::paperPaintsTheSameLines()
{
    Scene scene(QSize(1280, 800));
    QVERIFY2(scene.ready(), qPrintable(scene.error));
    // Normal margins: 0.7 in left, 0.75 in top; 96 px columns are 72 pt, 20 px rows 15 pt.
    type(scene, 0, 0, QStringLiteral("x"));
    Calc::CellStyle thickBlue;
    thickBlue.borders.bottom = {Calc::BorderStyle::Thick, Calc::StyleColor(rgbOf(0x0000C8))};
    scene.doc->workbook()->sheetAt(0).setStyleIdAt({0, 0}, scene.doc->workbook()->addStyle(thickBlue));
    Calc::CellStyle thinBlue;
    thinBlue.borders.bottom = {Calc::BorderStyle::Thin, Calc::StyleColor(rgbOf(0x0000C8))};
    scene.doc->workbook()->sheetAt(0).setStyleIdAt({0, 1}, scene.doc->workbook()->addStyle(thinBlue));
    Calc::CellStyle doubled;
    doubled.borders.bottom = {Calc::BorderStyle::Double, Calc::StyleColor(rgbOf(0xC80000))};
    scene.doc->workbook()->sheetAt(0).setStyleIdAt({0, 2}, scene.doc->workbook()->addStyle(doubled));
    Calc::CellStyle pattern;
    pattern.pattern = Calc::FillPattern::DarkGrid;
    pattern.bg = Calc::StyleColor(rgbOf(0x000000));
    pattern.patternBg = Calc::StyleColor(rgbOf(0xFFFF00));
    scene.doc->workbook()->sheetAt(0).setStyleIdAt({2, 0}, scene.doc->workbook()->addStyle(pattern));
    Calc::CellStyle gradient;
    Calc::GradientFill g;
    g.stops = {{0, Calc::StyleColor(rgbOf(0xFF0000))}, {1, Calc::StyleColor(rgbOf(0x0000FF))}};
    gradient.gradient = g;
    scene.doc->workbook()->sheetAt(0).setStyleIdAt({2, 2}, scene.doc->workbook()->addStyle(gradient));
    type(scene, 4, 0, QStringLiteral("TURNED"));
    Calc::CellStyle turned;
    turned.rotation = 90;
    scene.doc->workbook()->sheetAt(0).setStyleIdAt({4, 0}, scene.doc->workbook()->addStyle(turned));
    scene.doc->setRowHeights({4}, 90);
    type(scene, 6, 0, QStringLiteral("Bold red then plain"));
    Calc::RichText rich;
    Calc::RunFont red;
    red.bold = true;
    red.color = Calc::StyleColor(rgbOf(0xC00000));
    rich.runs.append({QStringLiteral("Bold red"), red});
    rich.runs.append({QStringLiteral(" then plain"), Calc::RunFont{}});
    scene.doc->workbook()->setRichText(0, {6, 0}, std::make_shared<const Calc::RichText>(rich));
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString pdfPath = (qEnvironmentVariableIsSet("QQO_GRAB_DIR") ? qEnvironmentVariable("QQO_GRAB_DIR") : dir.path())
        + QStringLiteral("/M99-formats.pdf");
    QVERIFY(scene.host.exportPdf(pdfPath));
    std::unique_ptr<Poppler::Document> pdf(Poppler::Document::load(pdfPath));
    QVERIFY(pdf != nullptr && pdf->numPages() >= 1);
    std::unique_ptr<Poppler::Page> page(pdf->page(0));
    const qreal dpi = 144;
    const QImage image = page->renderToImage(dpi, dpi);
    const qreal s = dpi / 72;
    const qreal left = 0.7 * 72;
    const qreal top = 0.75 * 72;
    const auto at = [&](qreal x, qreal y) { return image.pixelColor(int(x * s), int(y * s)); };
    const auto verticalRun = [&](qreal x, qreal y0, qreal y1, const std::function<bool(const QColor &)> &match) {
        int best = 0;
        int run = 0;
        for (int py = int(y0 * s); py < int(y1 * s); ++py) {
            run = match(image.pixelColor(int(x * s), py)) ? run + 1 : 0;
            best = qMax(best, run);
        }
        return best;
    };
    const auto blue = [](const QColor &c) { return c.blue() > 120 && c.blue() - c.red() > 70 && c.blue() - c.green() > 70; };
    const auto redLine = [](const QColor &c) { return c.red() > 120 && c.red() - c.green() > 70 && c.red() - c.blue() > 70; };
    // Thick is thicker than thin; both are blue; the double is two red lines with white between.
    const int thickRun = verticalRun(left + 50, top + 10, top + 20, blue);
    const int thinRun = verticalRun(left + 72 + 50, top + 10, top + 20, blue);
    QVERIFY2(thickRun > thinRun && thinRun >= 1, qPrintable(QStringLiteral("thick %1 thin %2").arg(thickRun).arg(thinRun)));
    int bands = 0;
    bool inBand = false;
    for (int py = int((top + 10) * s); py < int((top + 20) * s); ++py) {
        const bool isRed = redLine(image.pixelColor(int((left + 144 + 50) * s), py));
        bands += (isRed && !inBand) ? 1 : 0;
        inBand = isRed;
    }
    QCOMPARE(bands, 2);
    // The pattern: black on yellow, both there.
    const QRectF patternBox((left + 4) * s, (top + 30 + 3) * s, 64 * s, 9 * s);
    int dark = 0;
    int yellow = 0;
    for (int py = int(patternBox.top()); py < int(patternBox.bottom()); ++py) {
        for (int px = int(patternBox.left()); px < int(patternBox.right()); ++px) {
            const QColor c = image.pixelColor(px, py);
            dark += c.lightness() < 60 ? 1 : 0;
            yellow += (c.red() > 220 && c.green() > 220 && c.blue() < 90) ? 1 : 0;
        }
    }
    QVERIFY2(dark > 30 && yellow > 30, qPrintable(QStringLiteral("pattern on paper: %1 dark %2 yellow").arg(dark).arg(yellow)));
    // The gradient: red at the left, blue at the right of its cell.
    QVERIFY(at(left + 144 + 4, top + 37).red() > 200 && at(left + 144 + 68, top + 37).blue() > 200);
    // The turned text stands: its ink is taller than wide.
    int l = 1 << 20;
    int r = -1;
    int t = 1 << 20;
    int b = -1;
    for (int py = int((top + 60) * s); py < int((top + 150) * s); ++py) {
        for (int px = int(left * s); px < int((left + 70) * s); ++px) {
            if (image.pixelColor(px, py).lightness() < 110) {
                l = qMin(l, px);
                r = qMax(r, px);
                t = qMin(t, py);
                b = qMax(b, py);
            }
        }
    }
    QVERIFY2(r > l && (b - t) > (r - l), qPrintable(QStringLiteral("turned on paper %1x%2").arg(r - l).arg(b - t)));
    // Runs on paper: red bold first, plain after, in one cell.
    const QString text = page->text(QRectF());
    QVERIFY2(text.contains(QStringLiteral("Bold red then plain")) || text.contains(QStringLiteral("Bold red")), qPrintable(text.left(200)));
    int reds = 0;
    for (int py = int((top + 120) * s); py < int((top + 150) * s); ++py) {
        for (int px = int(left * s); px < int((left + 110) * s); ++px) {
            const QColor c = image.pixelColor(px, py);
            reds += (c.red() > 140 && c.green() < 90 && c.blue() < 90) ? 1 : 0;
        }
    }
    // The row of the runs sits after the 90 pt turned row: look where the cell is.
    int redsAnywhere = 0;
    for (int py = 0; py < image.height(); ++py) {
        for (int px = 0; px < image.width(); px += 2) {
            const QColor c = image.pixelColor(px, py);
            redsAnywhere += (c.red() > 140 && c.green() < 90 && c.blue() < 90 && py > int((top + 140) * s)) ? 1 : 0;
        }
    }
    QVERIFY2(reds + redsAnywhere > 15, "the red run is red on paper");
}

void CalcFormatDataUiTest::formatsAndRunsSurviveClipboardUndoAndRecovery()
{
    Scene scene(QSize(1280, 800));
    QVERIFY2(scene.ready(), qPrintable(scene.error));
    type(scene, 0, 0, QStringLiteral("Bold red then plain"));
    Calc::RichText rich;
    Calc::RunFont red;
    red.bold = true;
    red.size = 14.5;
    red.underline = Calc::Underline(Calc::Underline::Double);
    red.color = Calc::StyleColor::theme(5, 0.4, rgbOf(0x778899));
    rich.runs.append({QStringLiteral("Bold red"), red});
    rich.runs.append({QStringLiteral(" then plain"), Calc::RunFont{}});
    rich.phonetic.append({0, 4, QStringLiteral("guide")});
    rich.phoneticSettings.present = true;
    rich.phoneticSettings.type = QStringLiteral("Hiragana");
    QVERIFY(scene.doc->workbook()->setRichText(0, {0, 0}, std::make_shared<const Calc::RichText>(rich)));
    Calc::CellStyle style;
    style.borders.bottom = {Calc::BorderStyle::MediumDashDotDot, Calc::StyleColor::theme(4, -0.25, rgbOf(0x112233))};
    style.pattern = Calc::FillPattern::LightUp;
    style.bg = Calc::StyleColor(rgbOf(0x123456));
    style.patternBg = Calc::StyleColor(rgbOf(0xFEDCBA));
    style.rotation = 45;
    style.indent = 2;
    style.alignment = Calc::kAlignDistributed;
    scene.doc->workbook()->sheetAt(0).setStyleIdAt({0, 0}, scene.doc->workbook()->addStyle(style));
    type(scene, 1, 0, QStringLiteral("2"));
    // Clipboard: copy A1:A2, paste at C4 — the formats and the runs come along.
    select(scene, 0, 0, 1, 0);
    App::copyRangeToClipboard(scene.doc, {{0, 0}, {1, 0}});
    QVERIFY(App::pasteClipboardAt(scene.doc, {3, 2}));
    const Calc::Cell *pasted = scene.doc->workbook()->sheetAt(0).cellAt({3, 2});
    QVERIFY(pasted != nullptr && pasted->rich != nullptr);
    QVERIFY(*pasted->rich == rich);
    QVERIFY(styleAt(scene, 3, 2) != nullptr && *styleAt(scene, 3, 2) == style);
    QVERIFY(styleAt(scene, 4, 2) == nullptr || !styleAt(scene, 4, 2)->borders.any()); // the plain cell's own look
    // One undo step takes the whole paste back.
    scene.doc->undoStack()->undo();
    QVERIFY(scene.doc->workbook()->sheetAt(0).cellAt({3, 2}) == nullptr);
    QVERIFY(styleAt(scene, 3, 2) == nullptr);
    scene.doc->undoStack()->redo();
    QVERIFY(scene.doc->workbook()->sheetAt(0).cellAt({3, 2})->rich != nullptr);
    // Pasting plain text (another application's) leaves the target's look alone.
    QGuiApplication::clipboard()->setText(QStringLiteral("outside"));
    QVERIFY(App::pasteClipboardAt(scene.doc, {3, 2}));
    QVERIFY(scene.doc->workbook()->sheetAt(0).cellAt({3, 2})->rich == nullptr); // a retype
    QVERIFY(styleAt(scene, 3, 2) != nullptr && *styleAt(scene, 3, 2) == style);
    scene.doc->undoStack()->undo();
    QVERIFY(scene.doc->workbook()->sheetAt(0).cellAt({3, 2})->rich != nullptr); // undo restores the runs

    // The recovery journal: snapshot to JSON and back, the runs and formats equal.
    scene.doc->workbook()->sheetAt(0).setTabColor(Calc::StyleColor::theme(4, 0.4, rgbOf(0x445566)));
    const App::WorkbookSnapshot snapshot = App::takeSnapshot(*scene.doc->workbook(), 0);
    const QByteArray json = App::snapshotToJson(snapshot);
    App::WorkbookSnapshot back;
    QString error;
    QVERIFY2(App::snapshotFromJson(json, &back, &error), qPrintable(error));
    Calc::Workbook restored;
    App::restoreSnapshot(&restored, back);
    const Calc::Cell *recovered = restored.sheetAt(0).cellAt({0, 0});
    QVERIFY(recovered != nullptr && recovered->rich != nullptr);
    QVERIFY(*recovered->rich == rich);
    const Calc::CellStyle *recoveredStyle = restored.style(restored.sheetAt(0).styleIdAt({0, 0}));
    QVERIFY(recoveredStyle != nullptr && *recoveredStyle == style);
    QVERIFY(restored.sheetAt(0).tabColor() == scene.doc->workbook()->sheetAt(0).tabColor());
    // Older journals still read: an underline written as a boolean, borders as the presence mask, a colour as three numbers.
    const QByteArray old = QByteArrayLiteral(
        "{\"version\":1,\"activeSheet\":0,\"styles\":[{\"fmt\":\"General\",\"u\":true,\"borders\":5,\"fg\":[1,2,3],\"bg\":[4,5,6]}],"
        "\"sheets\":[{\"name\":\"S\",\"cells\":[{\"r\":0,\"c\":0,\"t\":\"x\"}],\"styleIds\":[[0,0,1]]}]}");
    App::WorkbookSnapshot legacy;
    QVERIFY2(App::snapshotFromJson(old, &legacy, &error), qPrintable(error));
    QCOMPARE(legacy.styles.size(), 1);
    QCOMPARE(legacy.styles.first().underline.kind(), Calc::Underline::Single);
    QCOMPARE(legacy.styles.first().borders.mask(), 5);
    QCOMPARE(legacy.styles.first().borders.left.style, Calc::BorderStyle::Thin);
    QVERIFY(legacy.styles.first().fg.has_value() && legacy.styles.first().fg->b == 3);
    QVERIFY(legacy.styles.first().bg.has_value() && legacy.styles.first().bg->r == 4);
    QCOMPARE(legacy.styles.first().pattern, Calc::FillPattern::Solid);
}

void CalcFormatDataUiTest::retypingAReplacesRunsButAnUnchangedCommitKeepsThem()
{
    Scene scene(QSize(1280, 800));
    QVERIFY2(scene.ready(), qPrintable(scene.error));
    type(scene, 0, 0, QStringLiteral("Bold then plain"));
    Calc::RichText rich;
    Calc::RunFont bold;
    bold.bold = true;
    rich.runs.append({QStringLiteral("Bold"), bold});
    rich.runs.append({QStringLiteral(" then plain"), Calc::RunFont{}});
    QVERIFY(scene.doc->workbook()->setRichText(0, {0, 0}, std::make_shared<const Calc::RichText>(rich)));
    // Committing the editor with the text as it was keeps the runs (Excel's F2 + Enter).
    const int depth = scene.doc->undoStack()->count();
    scene.doc->applyInput({0, 0}, QStringLiteral("Bold then plain"));
    QVERIFY(scene.doc->workbook()->sheetAt(0).cellAt({0, 0})->rich != nullptr);
    QCOMPARE(scene.doc->undoStack()->count(), depth);
    // Other text replaces them.
    scene.doc->applyInput({0, 0}, QStringLiteral("Bold then plainer"));
    QVERIFY(scene.doc->workbook()->sheetAt(0).cellAt({0, 0})->rich == nullptr);
    scene.doc->undoStack()->undo();
    QVERIFY(scene.doc->workbook()->sheetAt(0).cellAt({0, 0})->rich != nullptr);
}

// M107 (D-124): a table style is the lowest layer on paper too, and Accounting's repeat-fill puts the
// symbol at the cell's left edge and the number at its right.
void CalcFormatDataUiTest::tableStylesAndAccountingFillPrintOnPaper()
{
    Scene scene(QSize(1280, 800));
    QVERIFY2(scene.ready(), qPrintable(scene.error));
    for (int col = 0; col < 3; ++col) {
        type(scene, 0, col, QStringLiteral("H%1").arg(col));
        for (int row = 1; row <= 4; ++row) {
            type(scene, row, col, QString::number(row + col));
        }
    }
    select(scene, 0, 0, 4, 2);
    QVERIFY(scene.host.formatCells()->tableStyles()->apply(QStringLiteral("TableStyleMedium9")).isEmpty());
    // An Accounting cell in a wide column of its own.
    scene.doc->setColumnWidths({4}, 192);
    type(scene, 8, 4, QStringLiteral("1234.5"));
    select(scene, 8, 4, 8, 4);
    scene.host.formatCells()->accountingFormat(1);
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString pdfPath = dir.path() + QStringLiteral("/M107-table.pdf");
    QVERIFY(scene.host.exportPdf(pdfPath));
    std::unique_ptr<Poppler::Document> pdf(Poppler::Document::load(pdfPath));
    QVERIFY(pdf != nullptr && pdf->numPages() >= 1);
    std::unique_ptr<Poppler::Page> page(pdf->page(0));
    const qreal dpi = 144;
    const QImage image = page->renderToImage(dpi, dpi);
    const qreal s = dpi / 72;
    const qreal left = 0.7 * 72;
    const qreal top = 0.75 * 72;
    const auto style = Calc::findTableStyle(*scene.doc->workbook(), QStringLiteral("TableStyleMedium9"));
    QVERIFY(style.has_value());
    const Calc::TableSpec table = scene.doc->workbook()->sheetAt(0).tables().at(0);
    const Calc::ElementFormat headerLook = Calc::resolveTableCell(*style, table, 0, 0);
    QVERIFY(headerLook.fill.has_value());
    const QColor headerFill(headerLook.fill->r, headerLook.fill->g, headerLook.fill->b);
    // The header row of the table: its fill, over the first three columns of the first row.
    const QRect header(int(left * s), int(top * s), int(3 * 72 * s), int(14 * s));
    const int filled = countPixels(image, header, [&](const QColor &c) { return near(c, headerFill, 14); });
    QVERIFY2(filled > header.width() * header.height() / 3, qPrintable(QStringLiteral("header fill %1 of %2").arg(filled).arg(header.width() * header.height())));
    // Accounting: the ink of the cell spans its width.
    qreal cellLeft = left;
    for (int col = 0; col < 4; ++col) {
        cellLeft += scene.doc->workbook()->sheetAt(0).columnWidth(col) * 0.75;
    }
    const qreal cellWidth = scene.doc->workbook()->sheetAt(0).columnWidth(4) * 0.75;
    qreal cellTop = top;
    for (int row = 0; row < 8; ++row) {
        cellTop += scene.doc->workbook()->sheetAt(0).rowHeight(row) * 0.75;
    }
    const QRect cell(int((cellLeft + 1) * s), int((cellTop + 1) * s), int((cellWidth - 2) * s), int(13 * s));
    const QRect ink = inkBox(image, cell);
    QVERIFY(!ink.isNull());
    QVERIFY2(ink.width() > cell.width() * 0.8, qPrintable(QStringLiteral("ink %1 of %2").arg(ink.width()).arg(cell.width())));
}

CALC_TEST_MAIN(CalcFormatDataUiTest)

#include "tst_calc_format_data_ui.moc"
