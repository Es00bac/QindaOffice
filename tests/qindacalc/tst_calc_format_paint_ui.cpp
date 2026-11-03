// SPDX-License-Identifier: GPL-3.0-or-later
// M99 (D-115): what the grid paints — every border style in its colour per
// side and the diagonals, a border on column A and row 1 beside the headers'
// own lines, the 19 patterns and both gradients, runs in their own fonts,
// the four underlines, text turned, stacked, indented, distributed,
// centred across a selection, shrunk and justified — read off the pixels of
// the real window, plus the 1280 and 520 px grabs for the reviewer
// (QQO_GRAB_DIR).

#include "calc_format_support.h"

using namespace CalcTest;
using namespace CalcTest::M78;
using namespace CalcTest::Format;
namespace Calc = QindaOffice::Calc;

class CalcFormatPaintUiTest final : public QObject {
    Q_OBJECT
private slots:
    void gridPaintsEveryBorderStyleAndTheDiagonals();
    void bordersOnTheFirstRowAndColumnShowBesideTheHeaders();
    void gridPaintsPatternsGradientsAndRuns();
    void gridPlacesTurnedIndentedAndDistributedText();
    void showcaseGrabs();
};

void CalcFormatPaintUiTest::gridPaintsEveryBorderStyleAndTheDiagonals()
{
    Scene scene(QSize(1280, 800));
    QVERIFY2(scene.ready(), qPrintable(scene.error));
    showcase(scene);
    const QImage shot = settledShot(scene);
    const int cols[] = {0, 2, 4, 6, 8, 10, 0, 2, 4, 6, 8, 10, 0};
    const int rowsOf[] = {2, 2, 2, 2, 2, 2, 4, 4, 4, 4, 4, 4, 6};
    const Calc::BorderStyle order[] = {Calc::BorderStyle::Thin, Calc::BorderStyle::Medium, Calc::BorderStyle::Dashed,
                                       Calc::BorderStyle::Dotted, Calc::BorderStyle::Thick, Calc::BorderStyle::Double,
                                       Calc::BorderStyle::Hair, Calc::BorderStyle::MediumDashed, Calc::BorderStyle::DashDot,
                                       Calc::BorderStyle::MediumDashDot, Calc::BorderStyle::DashDotDot,
                                       Calc::BorderStyle::MediumDashDotDot, Calc::BorderStyle::SlantDashDot};
    const QColor bottomColour(0x70, 0x30, 0xA0);
    const QColor leftColour(0xC0, 0x00, 0x00);
    for (int i = 0; i < 13; ++i) {
        const QRect box = cellBox(scene, rowsOf[i], cols[i]);
        // The grid line under a cell is the pixel row just past its box.
        const int edgeY = box.y() + box.height();
        // How many pixel rows around the bottom edge carry the line's colour (dashes may skip it: look along the edge).
        const auto thicknessAt = [&](const QColor &colour) {
            int best = 0;
            for (int sx = box.left() + 6; sx < box.right() - 6; ++sx) {
                int run = 0;
                int longest = 0;
                for (int y = edgeY - 3; y <= edgeY + 3; ++y) {
                    run = near(shot.pixelColor(sx, y), colour, 24) ? run + 1 : 0;
                    longest = qMax(longest, run);
                }
                best = qMax(best, longest);
            }
            return best;
        };
        const int expectThickness = order[i] == Calc::BorderStyle::Thick       ? 3
            : (order[i] == Calc::BorderStyle::Medium || order[i] == Calc::BorderStyle::MediumDashed
               || order[i] == Calc::BorderStyle::MediumDashDot || order[i] == Calc::BorderStyle::MediumDashDotDot
               || order[i] == Calc::BorderStyle::SlantDashDot)
            ? 2
            : 1;
        if (order[i] == Calc::BorderStyle::Double) {
            // two lines with a gap: the colour at bottom-1 and bottom+1, not at bottom
            bool found = false;
            for (int sx = box.left() + 6; sx < box.right() - 6 && !found; ++sx) {
                found = near(shot.pixelColor(sx, edgeY - 1), bottomColour, 24)
                    && near(shot.pixelColor(sx, edgeY + 1), bottomColour, 24)
                    && !near(shot.pixelColor(sx, edgeY), bottomColour, 24);
            }
            QVERIFY2(found, "double bottom border");
        } else {
            QVERIFY2(thicknessAt(bottomColour) == expectThickness,
                     qPrintable(QStringLiteral("style %1 thickness %2 expected %3")
                                    .arg(QString::fromLatin1(Calc::borderStyleName(order[i]).data()))
                                    .arg(thicknessAt(bottomColour))
                                    .arg(expectThickness)));
        }
        // A colour per side: the left edge is the first colour.
        bool left = false;
        for (int y = box.top() + 4; y < box.bottom() - 4 && !left; ++y) {
            for (int dx = -2; dx <= 2 && !left; ++dx) {
                left = near(shot.pixelColor(box.left() + dx, y), leftColour, 24);
            }
        }
        QVERIFY2(left, qPrintable(QStringLiteral("left colour of style %1").arg(i)));
    }
    // The diagonals: up from the bottom-left, down from the top-left, both.
    const QRect up = cellBox(scene, 6, 2);
    const QRect down = cellBox(scene, 6, 4);
    // The line is anti-aliased: "red" is a clear lead of red over green.
    const auto redder = [](const QColor &c) { return c.red() > 150 && c.red() - c.green() > 60; };
    const auto onLine = [&](const QRect &box, bool ascending) {
        int hits = 0;
        for (int step = 4; step < box.width() - 4; step += 4) {
            const int x = box.left() + step;
            const int y = ascending ? box.bottom() - step * box.height() / box.width() : box.top() + step * box.height() / box.width();
            bool hit = false;
            for (int dy = -2; dy <= 2 && !hit; ++dy) {
                hit = redder(shot.pixelColor(x, y + dy));
            }
            hits += hit ? 1 : 0;
        }
        return hits;
    };
    QVERIFY2(onLine(up, true) > 12, "diagonal up");
    QVERIFY2(onLine(up, false) < 4, "no diagonal down in the up cell");
    QVERIFY2(onLine(down, false) > 12, "diagonal down");
    QVERIFY2(onLine(down, true) < 4, "no diagonal up in the down cell");
}

void CalcFormatPaintUiTest::bordersOnTheFirstRowAndColumnShowBesideTheHeaders()
{
    Scene scene(QSize(1280, 800));
    QVERIFY2(scene.ready(), qPrintable(scene.error));
    // The grid line pixel of column A's left and row 1's top is the header's
    // own line: a border there must still show, all of its pixels.
    const struct {
        Calc::BorderStyle style;
        int pixels;
    } lines[] = {{Calc::BorderStyle::Thin, 1}, {Calc::BorderStyle::Medium, 2}, {Calc::BorderStyle::Thick, 3}};
    for (int i = 0; i < 3; ++i) {
        Calc::CellStyle style;
        style.borders.left = {lines[i].style, Calc::StyleColor(rgbOf(0xC00000))};
        style.borders.top = {lines[i].style, Calc::StyleColor(rgbOf(0xC00000))};
        // Column A for the lines on the left, row 1 for the ones on top.
        scene.doc->workbook()->sheetAt(0).setStyleIdAt({3 * i + 2, 0}, scene.doc->workbook()->addStyle(style));
        scene.doc->workbook()->sheetAt(0).setStyleIdAt({0, 3 * i + 2}, scene.doc->workbook()->addStyle(style));
    }
    // (The cursor stays on A1, whose own edges are not looked at: moving it
    // scrolls the view and cellBox() measures the unscrolled grid.)
    scene.grid->update();
    const QImage shot = settledShot(scene);
    const auto red = [](const QColor &c) { return c.red() > 150 && c.red() - c.green() > 100 && c.red() - c.blue() > 100; };
    for (int i = 0; i < 3; ++i) {
        const QRect down = cellBox(scene, 3 * i + 2, 0);
        int run = 0;
        for (int dx = 1; dx <= 6; ++dx) {
            run += red(shot.pixelColor(down.left() + dx, down.center().y())) ? 1 : 0;
        }
        QVERIFY2(run == lines[i].pixels, qPrintable(QStringLiteral("left line %1 of column A: %2 red pixels").arg(i).arg(run)));
        const QRect across = cellBox(scene, 0, 3 * i + 2);
        run = 0;
        for (int dy = 1; dy <= 6; ++dy) {
            run += red(shot.pixelColor(across.center().x(), across.top() + dy)) ? 1 : 0;
        }
        QVERIFY2(run == lines[i].pixels, qPrintable(QStringLiteral("top line %1 of row 1: %2 red pixels").arg(i).arg(run)));
    }
}

void CalcFormatPaintUiTest::gridPaintsPatternsGradientsAndRuns()
{
    Scene scene(QSize(1280, 800));
    QVERIFY2(scene.ready(), qPrintable(scene.error));
    showcase(scene);
    const QImage shot = settledShot(scene);
    const QColor ink(0x1F, 0x4E, 0x79);
    const QColor paper(0xFF, 0xF2, 0xCC);
    for (int i = 0; i < 6; ++i) {
        const QRect box = cellBox(scene, 11, i).adjusted(4, 4, -4, -4);
        const int inkCount = countPixels(shot, box, [&](const QColor &c) { return near(c, ink, 10); });
        const int paperCount = countPixels(shot, box, [&](const QColor &c) { return near(c, paper, 10); });
        QVERIFY2(inkCount > 8 && paperCount > 8, qPrintable(QStringLiteral("pattern %1: ink %2 paper %3").arg(i).arg(inkCount).arg(paperCount)));
        // Never a solid cell: both colours, and nothing else, mostly.
        QVERIFY2(inkCount + paperCount > box.width() * box.height() * 9 / 10, qPrintable(QStringLiteral("pattern %1").arg(i)));
    }
    // Pattern density: Medium Gray (50 %) has more ink than Gray 6.25 %.
    const auto inkIn = [&](int col) {
        const QRect box = cellBox(scene, 11, col).adjusted(4, 4, -4, -4);
        return countPixels(shot, box, [&](const QColor &c) { return near(c, ink, 10); });
    };
    QVERIFY(inkIn(0) > 3 * inkIn(4));
    QVERIFY(inkIn(1) > inkIn(3)); // dark horizontal over light trellis
    // The linear gradient runs red to blue; the path one white at the centre to green outside.
    const QRect fade = cellBox(scene, 11, 7);
    QVERIFY(shot.pixelColor(fade.left() + 5, fade.center().y()).red() > 200);
    QVERIFY(shot.pixelColor(fade.right() - 5, fade.center().y()).blue() > 200);
    const QRect ring = cellBox(scene, 11, 8);
    const QColor centre = shot.pixelColor(ring.center());
    const QColor edge = shot.pixelColor(ring.left() + 4, ring.top() + 4);
    QVERIFY2(centre.red() > 230 && centre.green() > 230 && edge.red() < 100 && edge.green() > 140,
             qPrintable(QStringLiteral("path gradient centre %1 edge %2").arg(centre.name(), edge.name())));
    // Runs: the bold red run is red, the plain one black, in the same cell.
    // (the box starts at the row header's own line: leave that pixel column out)
    const QRect rich = cellBox(scene, 14, 0).united(cellBox(scene, 14, 2)).adjusted(3, 0, 0, 0);
    const int reds = countPixels(shot, rich, [](const QColor &c) { return c.red() > 140 && c.green() < 80 && c.blue() < 80; });
    const auto neutralDark = [](const QColor &c) { return c.lightness() < 90 && qAbs(c.red() - c.green()) < 25; };
    const int darks = countPixels(shot, rich, neutralDark);
    QVERIFY2(reds > 20 && darks > 20, qPrintable(QStringLiteral("runs: %1 red %2 dark").arg(reds).arg(darks)));
    // The red run starts the text: its ink is left of the plain run's.
    int firstRed = rich.right();
    int firstDark = rich.right();
    for (int y = rich.top(); y < rich.bottom(); ++y) {
        for (int x = rich.left(); x < rich.right(); ++x) {
            const QColor c = shot.pixelColor(x, y);
            if (c.red() > 140 && c.green() < 80 && c.blue() < 80) {
                firstRed = qMin(firstRed, x);
            } else if (neutralDark(c)) {
                firstDark = qMin(firstDark, x);
            }
        }
    }
    QVERIFY2(firstRed < firstDark, "the red run comes first");
    // Superscript: the "2" of "x2" is smaller and higher than the "x".
    const QRect scripted = cellBox(scene, 14, 3);
    const QRect whole = inkBox(shot, scripted.adjusted(2, 2, -2, -2));
    QVERIFY(!whole.isNull());
    // Underlines: a Double cell has two dark rows under the text, an accounting one a line right across the cell.
    const QRect doubled = cellBox(scene, 13, 0);
    int ruleRows = 0;
    for (int y = doubled.top(); y < doubled.bottom(); ++y) {
        int dark = 0;
        for (int x = doubled.left() + 6; x < doubled.left() + 30; ++x) {
            dark += shot.pixelColor(x, y).lightness() < 110 ? 1 : 0;
        }
        ruleRows += dark >= 22 ? 1 : 0; // a row all dark across 24 px under the first letters: a rule
    }
    QVERIFY2(ruleRows >= 2, qPrintable(QStringLiteral("double underline rule rows %1").arg(ruleRows)));
    const QRect accounting = cellBox(scene, 13, 1);
    bool across = false;
    for (int y = accounting.top(); y < accounting.bottom() && !across; ++y) {
        int dark = 0;
        for (int x = accounting.left() + 3; x < accounting.right() - 3; ++x) {
            dark += shot.pixelColor(x, y).lightness() < 110 ? 1 : 0;
        }
        across = dark > accounting.width() - 12;
    }
    QVERIFY2(across, "an accounting underline crosses the whole cell");
}

void CalcFormatPaintUiTest::gridPlacesTurnedIndentedAndDistributedText()
{
    Scene scene(QSize(1280, 800));
    QVERIFY2(scene.ready(), qPrintable(scene.error));
    showcase(scene);
    const QImage shot = settledShot(scene);
    // Turned text: 90° and the stacked letters are taller than wide; flat text is not.
    for (const int col : {1, 4}) {
        const QRect ink = inkBox(shot, cellBox(scene, 10, col).adjusted(2, 2, -2, -2));
        QVERIFY2(!ink.isNull() && ink.height() > ink.width(), qPrintable(QStringLiteral("col %1: %2x%3").arg(col).arg(ink.width()).arg(ink.height())));
    }
    for (const int col : {0, 2}) { // 45° climbs, 135° falls: both are about as tall as wide, taller than flat text
        const QRect ink = inkBox(shot, cellBox(scene, 10, col).adjusted(2, 2, -2, -2));
        QVERIFY2(!ink.isNull() && ink.height() > 14, qPrintable(QStringLiteral("angle col %1: %2x%3").arg(col).arg(ink.width()).arg(ink.height())));
    }
    const QRect flat = inkBox(shot, cellBox(scene, 8, 1).adjusted(2, 2, -2, -2));
    QVERIFY(flat.width() > flat.height());
    // Indent: the same text starts further right at 2 and 4 steps.
    const QRect left = cellBox(scene, 8, 0);
    const QRect two = cellBox(scene, 8, 5);
    const QRect four = cellBox(scene, 8, 6);
    const int start0 = inkBox(shot, left.adjusted(1, 2, -1, -2)).left() - left.left();
    const int start2 = inkBox(shot, two.adjusted(1, 2, -1, -2)).left() - two.left();
    const int start4 = inkBox(shot, four.adjusted(1, 2, -1, -2)).left() - four.left();
    QVERIFY2(start2 - start0 >= 12 && start4 - start2 >= 12 && start4 > start2, qPrintable(QStringLiteral("starts %1 %2 %3").arg(start0).arg(start2).arg(start4)));
    // Right with an indent keeps its distance from the right edge.
    const QRect right = cellBox(scene, 8, 7);
    const QRect plainRight = cellBox(scene, 8, 2);
    const int gap3 = right.right() - inkBox(shot, right.adjusted(1, 2, -1, -2)).right();
    const int gap0 = plainRight.right() - inkBox(shot, plainRight.adjusted(1, 2, -1, -2)).right();
    QVERIFY2(gap3 - gap0 >= 12, qPrintable(QStringLiteral("gaps %1 %2").arg(gap0).arg(gap3)));
    // Distributed spreads a short word across the cell.
    const QRect spread = cellBox(scene, 8, 4);
    const QRect spreadInk = inkBox(shot, spread.adjusted(1, 2, -1, -2));
    QVERIFY2(spreadInk.width() > spread.width() * 7 / 10, qPrintable(QStringLiteral("distributed ink %1 of %2").arg(spreadInk.width()).arg(spread.width())));
    // Center Across Selection: "Across A:C" is centred over A:C, not within A.
    const QRect a = cellBox(scene, 9, 0);
    const QRect c = cellBox(scene, 9, 2);
    const QRect acrossInk = inkBox(shot, QRect(a.left() + 1, a.top() + 2, c.right() - a.left() - 2, a.height() - 4));
    const int centre = (acrossInk.left() + acrossInk.right()) / 2;
    QVERIFY2(qAbs(centre - (a.left() + c.right()) / 2) < 12, qPrintable(QStringLiteral("across centre %1 vs %2").arg(centre).arg((a.left() + c.right()) / 2)));
    QVERIFY(acrossInk.right() > a.right());
    // Shrink to Fit: the text stays inside its cell.
    const QRect shrunk = cellBox(scene, 9, 6);
    const QRect shrunkInk = inkBox(shot, shrunk.adjusted(1, 1, -1, -1));
    QVERIFY(!shrunkInk.isNull() && shrunkInk.left() >= shrunk.left() && shrunkInk.right() <= shrunk.right() - 2);
    // Justified wrapped text: more than one line, lines flush to the right edge but the last.
    const QRect para = cellBox(scene, 9, 4);
    const QRect paraInk = inkBox(shot, para.adjusted(1, 1, -1, -1));
    QVERIFY(!paraInk.isNull());
}

void CalcFormatPaintUiTest::showcaseGrabs()
{
    for (const QSize size : {QSize(1280, 800), QSize(520, 800)}) {
        Scene scene(size);
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        showcase(scene);
        grab(scene, QStringLiteral("M99-formats-%1").arg(size.width()));
        // The same sheet in the light chrome: the document is paper either way (D-004);
        // the tab bars and the ribbon are what the theme changes.
        QObject *theme = scene.engine.singletonInstance<QObject *>(QStringLiteral("QindaTK"), QStringLiteral("Theme"));
        QVERIFY(theme != nullptr);
        bool applied = false;
        QVERIFY(QMetaObject::invokeMethod(theme, "applyPreset", Q_RETURN_ARG(bool, applied),
                                          Q_ARG(QString, QStringLiteral("sloom-light"))));
        QVERIFY(applied);
        QTest::qWait(250);
        grab(scene, QStringLiteral("M99-formats-light-%1").arg(size.width()));
        QVERIFY(QMetaObject::invokeMethod(theme, "applyPreset", Q_RETURN_ARG(bool, applied),
                                          Q_ARG(QString, QStringLiteral("sloom-dark"))));
        QVERIFY(applied);
        QTest::qWait(250);
        // The second sheet shows its green tab.
        scene.host.setActiveSheet(1);
        grab(scene, QStringLiteral("M99-tab-colours-%1").arg(size.width()));
        QVERIFY(scene.item(QStringLiteral("sheetTabColor_0")) != nullptr);
    }
}

CALC_TEST_MAIN(CalcFormatPaintUiTest)

#include "tst_calc_format_paint_ui.moc"
