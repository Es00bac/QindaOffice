// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Internal to Format Cells (calc_format_cells*.cpp, M107, D-124): colours and
// border lines across the QML boundary, and the workbook's theme palette.

#include "cell_style.h"

#include <QVariantMap>
#include <QVector>

#include <optional>

namespace QindaOffice::Calc {
class Workbook;
}

namespace QindaOffice::Apps::QindaCalc::FormatCells {

namespace CalcEng = QindaOffice::Calc;

// The twelve theme colours of the workbook the dialog edits (themePalette order).
[[nodiscard]] QVector<CalcEng::Rgb> paletteOf(const CalcEng::Workbook &book);

// {kind, color, slot, tint, index} of a colour; an empty map for none.
[[nodiscard]] QVariantMap colorMap(const std::optional<CalcEng::StyleColor> &color);
// The colour a map says (a theme colour resolved against `palette`); nullopt for none or an empty map.
[[nodiscard]] std::optional<CalcEng::StyleColor> colorFrom(const QVariant &value, const QVector<CalcEng::Rgb> &palette);
[[nodiscard]] QString hexOf(const CalcEng::Rgb &color);

// {style: BorderStyle as int, color: colorMap} of a line.
[[nodiscard]] QVariantMap edgeMap(const CalcEng::BorderEdge &edge);
[[nodiscard]] CalcEng::BorderEdge edgeFrom(const QVariantMap &map, const QVector<CalcEng::Rgb> &palette);

// The fields of Format Cells' draft (the keys of CalcFormatCells::state()) laid over one format: each
// key present sets that field (fill, pattern and pattern colour together; a gradient replaces them).
void applyFields(CalcEng::CellStyle *style, const QVariantMap &changes, const QVector<CalcEng::Rgb> &palette);

} // namespace QindaOffice::Apps::QindaCalc::FormatCells
