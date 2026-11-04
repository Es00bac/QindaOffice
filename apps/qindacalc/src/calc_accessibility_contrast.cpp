// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_accessibility_scan.h"
#include "calc_table_look.h"
#include "calc_cell_paint.h"
#include "spreadsheet_item_cells.h"
#include "number_format.h"
#include "pivot_style.h"
#include <algorithm>
#include <cmath>
#include <limits>
namespace QindaOffice::Apps::QindaCalc {
namespace {
using namespace QindaOffice::Calc;
double luminance(const QColor &color)
{
    const auto linear = [](double c) { return c <= 0.04045 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4); };
    return 0.2126 * linear(color.redF()) + 0.7152 * linear(color.greenF()) + 0.0722 * linear(color.blueF());
}
double ratio(double a, double b) { return (qMax(a, b) + 0.05) / (qMin(a, b) + 0.05); }
bool automatic(const StyleColor &c) { return c.kind == StyleColor::Kind::Auto || (c.kind == StyleColor::Kind::Indexed && c.index >= 64); }
}
CellContrast accessibilityCellContrast(const Workbook &book, int s, CellAddr at, const QFont &baseFont,
    const TableLook &tables, const QVector<Rgb> &pivotTheme, const CondFormat &conditional)
{
    const auto &sheet = book.sheetAt(s);
    const auto *cell = sheet.cellAt(at);
    if (!cell || isBlank(cell->value)) return {};
    if (conditional.hideValue) return {};
    const auto *style = sheet.styleIdAt(at) != 0 ? book.style(sheet.styleIdAt(at)) : nullptr;
    const auto table = tables.at(at);
    std::optional<PivotCellLook> pivot;
    for (const auto &p : sheet.pivots()) if (p.extent.contains(at)) { pivot = pivotCellLook(p, at, pivotTheme); break; }
    const auto formatted = NumberFormat(style ? style->numberFormat : QStringLiteral("General")).format(cell->value);
    if (formatted.text.trimmed().isEmpty()) return {};
    // AGENT-CONTRACT: use the grid's document-ink precedence
    // (spreadsheet_item_text.cpp), independent of chrome/theme/selection.
    QColor ink = GridPaint::kInk;
    if (table && table->fontColor) ink = toQColor(*table->fontColor);
    if (sheet.hyperlinkAt(at) || (!cell->formula.isEmpty() && cell->formula.startsWith(QLatin1String("HYPERLINK("), Qt::CaseInsensitive))) ink = GridPaint::kLinkInk;
    if (pivot && pivot->text) ink = toQColor(*pivot->text);
    if (style && style->fg) ink = toQColor(*style->fg);
    if (formatted.colour) ink = toQColor(*formatted.colour);
    if (conditional.foreground) ink = toQColor(*conditional.foreground);
    double size = style && style->fontSize > 0 ? style->fontSize : baseFont.pointSizeF();
    if (size <= 0) size = 10;
    bool bold = style ? style->bold : baseFont.bold();
    bold = bold || (pivot && pivot->bold) || (table && table->bold.value_or(false));
    bold = conditional.bold.value_or(bold);
    QList<double> backgrounds;
    QColor paper = GridPaint::kPaper;
    if (pivot && pivot->fill) paper = toQColor(*pivot->fill);
    if (table && table->fill) paper = toQColor(*table->fill);
    bool gradient = false;
    if (conditional.background) backgrounds.append(luminance(toQColor(*conditional.background)));
    else if (style && style->hasFill()) {
        if (style->gradient && !style->gradient->stops.isEmpty()) {
            gradient = true;
            for (const auto &stop : style->gradient->stops) backgrounds.append(luminance(toQColor(stop.color)));
        } else if (style->pattern != FillPattern::None && style->pattern != FillPattern::Solid) {
            backgrounds.append(luminance(style->bg && !automatic(*style->bg) ? toQColor(*style->bg) : QColor(Qt::black)));
            backgrounds.append(luminance(style->patternBg && !automatic(*style->patternBg) ? toQColor(*style->patternBg) : QColor(Qt::white)));
        } else if (style->bg && !automatic(*style->bg)) backgrounds.append(luminance(toQColor(*style->bg)));
    }
    if (backgrounds.isEmpty()) backgrounds.append(luminance(paper));
    if (conditional.dataBar && conditional.dataBar->fraction > 0) backgrounds.append(luminance(toQColor(conditional.dataBar->color)));
    const auto bounds = std::minmax_element(backgrounds.cbegin(), backgrounds.cend());
    CellContrast result;
    result.shown = true;
    double worstMargin = std::numeric_limits<double>::infinity();
    const auto check = [&](const QColor &color, double points, bool strong, FontScript script) {
        const double lum = luminance(color);
        double lowest = 21;
        for (const auto bg : backgrounds) lowest = qMin(lowest, ratio(lum, bg));
        if (gradient && lum >= *bounds.first && lum <= *bounds.second) lowest = 1;
        const bool large = (!style || !style->shrinkToFit) && script == FontScript::Baseline && (points >= 18 || (strong && points >= 14));
        const double required = large ? 3 : 4.5;
        if (lowest / required < worstMargin) { worstMargin = lowest / required; result.ratio = lowest; result.required = required; }
    };
    const auto script = style ? style->script : FontScript::Baseline;
    if (cell->rich && isText(cell->value) && cell->rich->plainText() == formatted.text) {
        for (const auto &run : cell->rich->runs) if (!run.text.trimmed().isEmpty())
            check(run.font.color ? toQColor(*run.font.color) : ink, run.font.size.value_or(size), run.font.bold.value_or(bold), run.font.script.value_or(script));
    } else check(ink, size, bold, script);
    return result;
}
} // namespace QindaOffice::Apps::QindaCalc
