// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Shared by the M106 (D-123) clipboard tests (tst_calc_paste_ui, tst_calc_clip_html_ui):
// reading cells back, styling them, copying and pasting through the clipboard seam.

#include "calc_m78_support.h"

#include "qindacalc/src/calc_clip_block.h"
#include "qindacalc/src/calc_clipboard.h"
#include "qindacalc/src/calc_paste.h"

namespace CalcTest::M106Paste {

namespace App = QindaOffice::Apps::QindaCalc;
namespace Calc = QindaOffice::Calc;
using namespace CalcTest;

inline Calc::Rgb rgb(quint32 v)
{
    return Calc::Rgb{quint8((v >> 16) & 0xff), quint8((v >> 8) & 0xff), quint8(v & 0xff)};
}

inline QString shown(Scene &scene, int row, int col)
{
    return Calc::toText(scene.doc->workbook()->cellValue(0, row, col));
}

inline QString input(Scene &scene, int row, int col)
{
    return scene.doc->inputTextAt({row, col});
}

inline const Calc::CellStyle *styleAt(Scene &scene, int row, int col)
{
    const qint32 id = scene.doc->workbook()->sheetAt(0).styleIdAt({row, col});
    return id == 0 ? nullptr : scene.doc->workbook()->style(id);
}

inline void setStyle(Scene &scene, int row, int col, const Calc::CellStyle &style)
{
    scene.doc->workbook()->sheetAt(0).setStyleIdAt({row, col}, scene.doc->workbook()->addStyle(style));
}

inline void copyRange(Scene &scene, int row0, int col0, int row1, int col1)
{
    App::copyRangeToClipboard(scene.doc, {{row0, col0}, {row1, col1}});
}

inline bool pasteAt(Scene &scene, int row, int col, const App::PasteOptions &options = {}, QString *why = nullptr)
{
    return App::pasteClipboard(scene.doc, {{row, col}, {row, col}}, options, why);
}

inline App::PasteOptions with(App::PasteWhat what)
{
    App::PasteOptions options;
    options.what = what;
    return options;
}

inline App::PasteOptions operation(App::PasteOperation op, bool skipBlanks = false)
{
    App::PasteOptions options = with(App::PasteWhat::All);
    options.operation = op;
    options.skipBlanks = skipBlanks;
    return options;
}

// The look of a showcase cell: bold, a number format, a fill and a bottom border.
inline Calc::CellStyle fancy()
{
    Calc::CellStyle style;
    style.bold = true;
    style.numberFormat = QStringLiteral("0.00");
    style.bg = Calc::StyleColor(rgb(0xFFEE99));
    style.borders.bottom = {Calc::BorderStyle::Medium, Calc::StyleColor(rgb(0x112233))};
    return style;
}

} // namespace CalcTest::M106Paste
