// SPDX-License-Identifier: GPL-3.0-or-later
// Shared by the M99 (D-115) format UI tests (tst_calc_format_ui,
// tst_calc_format_paint_ui, tst_calc_format_data_ui): pixel helpers over the
// grid of the real window, and the sheet the grabs and the painting checks
// share — every border style, diagonals, alignments, turned text, patterns,
// gradients, fonts and runs, with tab colours on two sheets.
#pragma once

#include "calc_m78_support.h"

#include <QImage>
#include <QRect>

#include <functional>

namespace CalcTest::Format {

namespace Calc = QindaOffice::Calc;
using namespace CalcTest::M78; // type(), trigger(), grab(): the window's own helpers

inline Calc::Rgb rgbOf(quint32 value)
{
    return Calc::Rgb{quint8((value >> 16) & 0xff), quint8((value >> 8) & 0xff), quint8(value & 0xff)};
}

// The cell's box in window pixels (the offscreen window's DPR is 1).
inline QRect cellBox(Scene &scene, int row, int col)
{
    SpreadsheetItem *grid = scene.grid;
    const qreal x = grid->headerWidth() + grid->colLeftForTest(col);
    const qreal y = grid->headerHeight() + grid->rowTopForTest(row);
    const qreal w = grid->colLeftForTest(col + 1) - grid->colLeftForTest(col);
    const qreal h = grid->rowTopForTest(row + 1) - grid->rowTopForTest(row);
    const QPointF at = grid->mapToScene(QPointF(x, y));
    return QRect(qRound(at.x()), qRound(at.y()), qRound(w), qRound(h));
}

inline QImage settledShot(Scene &scene)
{
    QTest::qWait(150);
    return scene.window->grabWindow();
}

inline bool near(const QColor &actual, const QColor &expected, int tolerance = 12)
{
    return qAbs(actual.red() - expected.red()) <= tolerance && qAbs(actual.green() - expected.green()) <= tolerance
        && qAbs(actual.blue() - expected.blue()) <= tolerance;
}

// The box of the dark ink in `area` (text), empty without any.
inline QRect inkBox(const QImage &image, const QRect &area)
{
    int left = 1 << 20;
    int right = -1;
    int top = 1 << 20;
    int bottom = -1;
    for (int y = qMax(0, area.top()); y < area.bottom() && y < image.height(); ++y) {
        for (int x = qMax(0, area.left()); x < area.right() && x < image.width(); ++x) {
            if (image.pixelColor(x, y).lightness() < 110) {
                left = qMin(left, x);
                right = qMax(right, x);
                top = qMin(top, y);
                bottom = qMax(bottom, y);
            }
        }
    }
    return right < 0 ? QRect() : QRect(QPoint(left, top), QPoint(right, bottom));
}

inline int countPixels(const QImage &image, const QRect &area, const std::function<bool(const QColor &)> &match)
{
    int count = 0;
    for (int y = qMax(0, area.top()); y < area.bottom() && y < image.height(); ++y) {
        for (int x = qMax(0, area.left()); x < area.right() && x < image.width(); ++x) {
            count += match(image.pixelColor(x, y)) ? 1 : 0;
        }
    }
    return count;
}

// The cell's own format, nullptr for the default (style id 0).
const Calc::CellStyle *styleAt(Scene &scene, int row, int col)
{
    const qint32 id = scene.doc->workbook()->sheetAt(0).styleIdAt({row, col});
    return id == 0 ? nullptr : scene.doc->workbook()->style(id);
}

inline void select(Scene &scene, int row, int col, int row2, int col2)
{
    scene.grid->setCursorCell(row, col, false);
    scene.grid->setCursorCell(row2, col2, true);
}

inline void showcase(Scene &scene)
{
    scene.doc->insertSheet(QStringLiteral("Tab colours"));
    scene.doc->setActiveSheet(0);
    QList<qint32> columns;
    for (qint32 c = 0; c < 13; ++c) {
        columns.append(c);
    }
    scene.doc->setColumnWidths(columns, 92);
    QList<qint32> rows;
    for (qint32 r = 0; r < 16; ++r) {
        rows.append(r);
    }
    scene.doc->setRowHeights(rows, 30);
    type(scene, 0, 0, QStringLiteral("M99 cell formatting: borders, alignment, fills, rich text"));
    // Border styles, one cell apiece with a colour per side.
    const Calc::BorderStyle styles[] = {Calc::BorderStyle::Thin, Calc::BorderStyle::Medium, Calc::BorderStyle::Dashed,
                                        Calc::BorderStyle::Dotted, Calc::BorderStyle::Thick, Calc::BorderStyle::Double,
                                        Calc::BorderStyle::Hair, Calc::BorderStyle::MediumDashed, Calc::BorderStyle::DashDot,
                                        Calc::BorderStyle::MediumDashDot, Calc::BorderStyle::DashDotDot,
                                        Calc::BorderStyle::MediumDashDotDot, Calc::BorderStyle::SlantDashDot};
    const quint32 colours[] = {0xC00000, 0x0070C0, 0x00B050, 0x7030A0};
    for (int i = 0; i < 13; ++i) {
        const int row = 2 + 2 * (i / 6);
        const int col = 2 * (i % 6);
        type(scene, row, col, QString::fromLatin1(Calc::borderStyleName(styles[i]).data()));
        Calc::CellStyle style;
        style.alignment = Calc::kAlignCenter;
        style.borders.left = {styles[i], Calc::StyleColor(rgbOf(colours[0]))};
        style.borders.top = {styles[i], Calc::StyleColor(rgbOf(colours[1]))};
        style.borders.right = {styles[i], Calc::StyleColor(rgbOf(colours[2]))};
        style.borders.bottom = {styles[i], Calc::StyleColor(rgbOf(colours[3]))};
        scene.doc->workbook()->sheetAt(0).setStyleIdAt({row, col}, scene.doc->workbook()->addStyle(style));
    }
    // Diagonals.
    for (int i = 0; i < 3; ++i) {
        Calc::CellStyle style;
        style.borders.diagonal = {Calc::BorderStyle::Medium, Calc::StyleColor(rgbOf(0xC00000))};
        style.borders.diagonalUp = i != 1;
        style.borders.diagonalDown = i != 0;
        scene.doc->workbook()->sheetAt(0).setStyleIdAt({6, 2 * i + 2}, scene.doc->workbook()->addStyle(style));
    }
    // Alignments: Left, Center, Right, Fill, Justify, Center Across (A:C), Distributed, indents.
    const struct {
        int row;
        int col;
        const char *text;
        int alignment;
        int indent;
    } aligned[] = {{8, 0, "Left", Calc::kAlignLeft, 0},        {8, 1, "Center", Calc::kAlignCenter, 0},
                   {8, 2, "Right", Calc::kAlignRight, 0},      {8, 3, "ab", Calc::kAlignFill, 0},
                   {8, 4, "Distributed", Calc::kAlignDistributed, 0}, {8, 5, "Indent 2", Calc::kAlignLeft, 2},
                   {8, 6, "Indent 4", Calc::kAlignLeft, 4},    {8, 7, "Right 3", Calc::kAlignRight, 3}};
    for (const auto &a : aligned) {
        type(scene, a.row, a.col, QString::fromLatin1(a.text));
        Calc::CellStyle style;
        style.alignment = a.alignment;
        style.indent = a.indent;
        scene.doc->workbook()->sheetAt(0).setStyleIdAt({a.row, a.col}, scene.doc->workbook()->addStyle(style));
    }
    type(scene, 9, 0, QStringLiteral("Across A:C"));
    for (int c = 0; c < 3; ++c) {
        Calc::CellStyle style;
        style.alignment = Calc::kAlignCenterContinuous;
        scene.doc->workbook()->sheetAt(0).setStyleIdAt({9, c}, scene.doc->workbook()->addStyle(style));
    }
    type(scene, 9, 4, QStringLiteral("a justified paragraph of words that wraps over lines"));
    Calc::CellStyle justify;
    justify.alignment = Calc::kAlignJustify;
    justify.wrap = true;
    justify.vAlign = Calc::kVAlignTop;
    scene.doc->workbook()->sheetAt(0).setStyleIdAt({9, 4}, scene.doc->workbook()->addStyle(justify));
    type(scene, 9, 6, QStringLiteral("shrunk to fit this narrow cell"));
    Calc::CellStyle shrink;
    shrink.shrinkToFit = true;
    scene.doc->workbook()->sheetAt(0).setStyleIdAt({9, 6}, scene.doc->workbook()->addStyle(shrink));
    // Turned text.
    const int turns[] = {45, 90, 135, 180, Calc::kRotationStacked};
    for (int i = 0; i < 5; ++i) {
        type(scene, 10, i, i == 4 ? QStringLiteral("Stack") : QStringLiteral("Turn %1").arg(turns[i]));
        Calc::CellStyle style;
        style.rotation = turns[i];
        style.alignment = Calc::kAlignCenter;
        scene.doc->workbook()->sheetAt(0).setStyleIdAt({10, i}, scene.doc->workbook()->addStyle(style));
    }
    scene.doc->setRowHeights({10}, 64);
    // Patterns and gradients.
    const Calc::FillPattern patterns[] = {Calc::FillPattern::MediumGray, Calc::FillPattern::DarkHorizontal, Calc::FillPattern::DarkGrid,
                                          Calc::FillPattern::LightTrellis, Calc::FillPattern::Gray0625, Calc::FillPattern::DarkUp};
    for (int i = 0; i < 6; ++i) {
        Calc::CellStyle style;
        style.pattern = patterns[i];
        style.bg = Calc::StyleColor(rgbOf(0x1F4E79));
        style.patternBg = Calc::StyleColor(rgbOf(0xFFF2CC));
        scene.doc->workbook()->sheetAt(0).setStyleIdAt({11, i}, scene.doc->workbook()->addStyle(style));
    }
    Calc::CellStyle linear;
    Calc::GradientFill g;
    g.degree = 0;
    g.stops = {{0, Calc::StyleColor(rgbOf(0xFF0000))}, {1, Calc::StyleColor(rgbOf(0x0000FF))}};
    linear.gradient = g;
    scene.doc->workbook()->sheetAt(0).setStyleIdAt({11, 7}, scene.doc->workbook()->addStyle(linear));
    Calc::CellStyle path;
    Calc::GradientFill p;
    p.path = true;
    p.left = p.right = p.top = p.bottom = 0.5;
    p.stops = {{0, Calc::StyleColor(rgbOf(0xFFFFFF))}, {1, Calc::StyleColor(rgbOf(0x00B050))}};
    path.gradient = p;
    scene.doc->workbook()->sheetAt(0).setStyleIdAt({11, 8}, scene.doc->workbook()->addStyle(path));
    // Fonts: underline kinds, scripts, runs and a guide.
    const struct {
        const char *text;
        Calc::Underline underline;
        Calc::FontScript script;
    } fonts[] = {{"Double", Calc::Underline(Calc::Underline::Double), Calc::FontScript::Baseline},
                 {"Accounting", Calc::Underline(Calc::Underline::SingleAccounting), Calc::FontScript::Baseline},
                 {"Super", Calc::Underline(), Calc::FontScript::Superscript},
                 {"Sub", Calc::Underline(), Calc::FontScript::Subscript}};
    for (int i = 0; i < 4; ++i) {
        type(scene, 13, i, QString::fromLatin1(fonts[i].text));
        Calc::CellStyle style;
        style.underline = fonts[i].underline;
        style.script = fonts[i].script;
        scene.doc->workbook()->sheetAt(0).setStyleIdAt({13, i}, scene.doc->workbook()->addStyle(style));
    }
    type(scene, 14, 0, QStringLiteral("Bold red then plain"));
    Calc::RichText rich;
    Calc::RunFont red;
    red.bold = true;
    red.color = Calc::StyleColor(rgbOf(0xC00000));
    rich.runs.append({QStringLiteral("Bold red"), red});
    rich.runs.append({QStringLiteral(" then plain"), Calc::RunFont{}});
    type(scene, 14, 0, QStringLiteral("Bold red then plain"));
    scene.doc->workbook()->setRichText(0, {14, 0}, std::make_shared<const Calc::RichText>(rich));
    type(scene, 14, 3, QStringLiteral("x2"));
    Calc::RichText scripts;
    Calc::RunFont up;
    up.script = Calc::FontScript::Superscript;
    scripts.runs.append({QStringLiteral("x"), Calc::RunFont{}});
    scripts.runs.append({QStringLiteral("2"), up});
    scene.doc->workbook()->setRichText(0, {14, 3}, std::make_shared<const Calc::RichText>(scripts));
    // Through the document, so the tab strip hears of it (a bare workbook edit paints no bar).
    scene.doc->setSheetTabColor(1, Calc::StyleColor(rgbOf(0x00B050)));
    scene.doc->setSheetTabColor(0, Calc::StyleColor(rgbOf(0xC00000)));
    scene.grid->update();
}

} // namespace CalcTest::Format
