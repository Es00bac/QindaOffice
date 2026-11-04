// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// The colours and icon a cell SHOWS (M108, D-125), which Sort ▸ Cell Color /
// Font Color / Icon and Filter by Color read: a conditional format's fill,
// font colour or icon wins over the cell's own format, as it does on screen
// and on paper. Colours compare as the RGB that is painted.
//
// Qt Core only.

#include "sheet_rules.h"

#include <optional>

namespace QindaOffice::Calc {

class Workbook;

// The fill painted behind the cell's text: the conditional format's, else
// the cell format's fill colour; nullopt is "No Fill".
[[nodiscard]] std::optional<Rgb> cellFillColor(const Workbook &book, qint32 sheet, const CellAddr &addr);
// The colour of the cell's text: the conditional format's, else the font's;
// nullopt is "Automatic".
[[nodiscard]] std::optional<Rgb> cellFontColor(const Workbook &book, qint32 sheet, const CellAddr &addr);
// The icon a conditional format's icon set puts in the cell; nullopt: none.
[[nodiscard]] std::optional<IconPaint> cellIcon(const Workbook &book, qint32 sheet, const CellAddr &addr);

} // namespace QindaOffice::Calc
