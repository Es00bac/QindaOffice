// SPDX-License-Identifier: GPL-3.0-or-later
// The colours and icon a cell shows (cell_colors.h, M108, D-125).

#include "cell_colors.h"

#include "workbook.h"

namespace QindaOffice::Calc {

namespace {

// The cell's conditional format, evaluated only on a sheet that has rules.
CondFormat conditional(const Workbook &book, qint32 sheet, const CellAddr &addr)
{
    if (sheet < 0 || sheet >= book.sheetCount() || book.sheetAt(sheet).condFormats().isEmpty()) {
        return {};
    }
    return book.condFormatFor(sheet, addr);
}

} // namespace

std::optional<Rgb> cellFillColor(const Workbook &book, qint32 sheet, const CellAddr &addr)
{
    if (const CondFormat format = conditional(book, sheet, addr); format.background.has_value()) {
        return format.background;
    }
    const CellStyle *style = book.style(book.sheetAt(sheet).styleIdAt(addr));
    if (style == nullptr || !style->hasFill()) {
        return std::nullopt;
    }
    if (style->bg.has_value() && style->pattern != FillPattern::None) {
        return style->bg->rgb();
    }
    if (style->gradient.has_value() && !style->gradient->stops.isEmpty()) {
        return style->gradient->stops.first().color.rgb();
    }
    return std::nullopt;
}

std::optional<Rgb> cellFontColor(const Workbook &book, qint32 sheet, const CellAddr &addr)
{
    if (const CondFormat format = conditional(book, sheet, addr); format.foreground.has_value()) {
        return format.foreground;
    }
    const CellStyle *style = book.style(book.sheetAt(sheet).styleIdAt(addr));
    if (style == nullptr || !style->fg.has_value() || style->fg->kind == StyleColor::Kind::Auto) {
        return std::nullopt;
    }
    return style->fg->rgb();
}

std::optional<IconPaint> cellIcon(const Workbook &book, qint32 sheet, const CellAddr &addr)
{
    return conditional(book, sheet, addr).icon;
}

} // namespace QindaOffice::Calc
