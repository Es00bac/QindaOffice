// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// xl/styles.xml read in full (M99, D-115): every cell format (<xf> of
// <cellXfs>) with its font, fill, borders, alignment and protection as the
// engine's CellStyle, the font table (rich text names fonts too), and the
// parts a save gives back as written. QXlsx's own Format loses most of what
// a cell format says (it keeps a font size as an int, no gradients, no
// theme reference), so calc_io reads the part itself and QXlsx supplies
// only the cells.
//
// AGENT-NOTE: the apply* flags of an <xf> are ignored on purpose, as QXlsx
// and Excel do for cell formats: the ids it names are the format. The
// writer (xlsx_styles_write) sets them the way Excel does.

#include "workbook.h"
#include "named_styles.h"
#include "table_styles.h"

#include <QByteArray>
#include <QVector>
#include <QXmlStreamAttributes>
#include <QXmlStreamReader>

namespace QindaOffice::Calc::IO {

// What a colour element resolves against: the workbook theme's twelve
// colours and the 64-entry indexed palette (the default one, or the file's
// <indexedColors>).
struct ColorContext {
    QVector<Rgb> theme;
    QVector<Rgb> indexed;
    // The palettes for a workbook whose theme part is `themeXml` (empty:
    // the theme calc_io writes for it) and whose styles part is
    // `stylesXml` (its <indexedColors>, when it has them).
    [[nodiscard]] static ColorContext forPackage(const QByteArray &themeXml, const QByteArray &stylesXml);
};

// A <color>, <fgColor>, <bgColor> or similar element's attributes (rgb,
// theme + tint, indexed, auto); nullopt when it states none of them.
[[nodiscard]] std::optional<StyleColor> readColor(const QXmlStreamAttributes &attributes, const ColorContext &colors);

// A <font> or a rich run's <rPr>, the reader on its start tag; it is left
// on the element's end tag. Both spellings of the family name (name,
// rFont) are read.
[[nodiscard]] RunFont readRunFont(QXmlStreamReader &reader, const ColorContext &colors);

struct StyleSheet {
    QVector<CellStyle> xfs;  // <cellXfs>, by the xf index a cell's s attribute names
    QVector<RunFont> fonts;  // <fonts>, by fontId (a <phoneticPr> names one)
    StylesKept kept;         // the parts a save gives back as written
    // M107 (D-124): <cellStyleXfs> (an xf's xfId indexes them) with the
    // <cellStyle> names, builtinIds and flags on them; and <tableStyles>.
    QList<NamedStyle> namedStyles;
    TableStyleBook tableStyles;
};
[[nodiscard]] StyleSheet readStyleSheet(const QByteArray &stylesXml, const ColorContext &colors);

// The indexed palette's default entry (0 … 63); nullopt past the table.
[[nodiscard]] std::optional<Rgb> defaultIndexedColor(int index);

} // namespace QindaOffice::Calc::IO
