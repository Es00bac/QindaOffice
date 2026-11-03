// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// The elements of xl/styles.xml and of a rich text run, written the way
// Excel writes them (M99, D-115): colours, fonts, borders, fills, the
// alignment and protection of an xf. Shared by the styles part
// (xlsx_styles_write) and the shared strings (xlsx_strings_write), and the
// source of the canonical text two equal records both come to — which is how
// a format is matched with a font, fill or border the source already had.

#include "cell_style.h"

#include <QByteArray>

namespace QindaOffice::Calc::IO {

// "FFRRGGBB".
[[nodiscard]] QByteArray argbHex(const Rgb &color);
// A colour element of any name: <color theme="4" tint="-0.25"/>, <fgColor rgb="FF00FF00"/>, …
[[nodiscard]] QByteArray colorXml(const char *element, const StyleColor &color);

// The children of a <font> (`run` false: a cell format's font, complete — an
// unset toggle is off and the family is <name>) or of a rich text run's
// <rPr> (`run` true: every stated property, false toggles included, the
// family is <rFont>).
[[nodiscard]] QByteArray fontChildrenXml(const RunFont &font, bool run);

// A whole <border>: the four sides and the diagonal, with their colours.
[[nodiscard]] QByteArray borderXml(const CellBorders &borders);

// The <fill> a cell format paints with (the plain "none" fill when it paints
// nothing).
[[nodiscard]] QByteArray fillXml(const CellStyle &style);

// <alignment …/> of a format; empty when it is all defaults. Vertical
// bottom and horizontal general are the file's defaults.
[[nodiscard]] QByteArray alignmentXml(const CellStyle &style);
// <protection …/>; empty for Excel's default (locked, formula shown).
[[nodiscard]] QByteArray protectionXml(const CellStyle &style);

// A double the way Excel writes one: shortest, no exponent for sane values.
[[nodiscard]] QByteArray numberXml(double value);

} // namespace QindaOffice::Calc::IO
