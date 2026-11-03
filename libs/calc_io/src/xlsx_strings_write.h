// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Rich text in shared strings (M99, D-115). QXlsx writes the shared string
// table and cannot say a run's theme colour, a half-point size, a double
// underline or a phonetic guide, so a cell whose text has runs or guides is
// written with a placeholder text (richMarker) and the post-pass swaps the
// placeholder's <si> for the real one here.

#include "cell_style.h"
#include "xlsx_styles_write.h"

#include <QByteArray>
#include <QList>
#include <QString>

namespace QindaOffice::Calc::IO {

// One rich string waiting in a workbook's cells: the cell's text and its runs.
struct RichString {
    QString text;
    RichTextPtr rich;
};

// The text QXlsx writes in place of rich string `index`: private-use
// delimiters around an ordinal, which no real cell holds.
[[nodiscard]] QString richMarker(int index);

// The <si> of one rich string, its phonetic font taken from `styles`.
[[nodiscard]] QByteArray richStringXml(const RichString &string, StylesWriter *styles);

// Swaps each placeholder <si> of QXlsx's xl/sharedStrings.xml for its rich
// string. False when a marker has no string (a defect, the save fails).
[[nodiscard]] bool applyRichStrings(QByteArray *sharedStringsXml, const QList<RichString> &strings, StylesWriter *styles);

} // namespace QindaOffice::Calc::IO
