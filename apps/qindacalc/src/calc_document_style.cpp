// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_document_style.h"
#include "workbook.h"
#include "theme_colors.h"
namespace QindaOffice::Apps::QindaCalc {
QFont documentCellFont(const Calc::Workbook &book, const QFont &fallback)
{
    QFont font = fallback;
    if (!book.formats.namedStyles.isEmpty()) {
        const auto &normal = book.formats.namedStyles.first().format;
        if (!normal.fontFamily.isEmpty()) font.setFamily(normal.fontFamily);
        if (normal.fontSize > 0) font.setPointSizeF(normal.fontSize);
    }
    return font;
}
QColor documentCellInk(const Calc::Workbook &book, const QColor &fallback)
{
    if (!book.formats.namedStyles.isEmpty()) {
        const auto &normal = book.formats.namedStyles.first().format;
        if (normal.fg) return QColor(normal.fg->r, normal.fg->g, normal.fg->b);
    }
    return fallback;
}
QColor documentLinkInk(const Calc::Workbook &book, const QColor &fallback)
{
    if (book.source.themeXml.isEmpty()) return fallback;
    const auto palette = Calc::themePalette(book.source.themeXml);
    return QColor(palette.at(10).r, palette.at(10).g, palette.at(10).b);
}
}
