// SPDX-License-Identifier: GPL-3.0-or-later
#include "copy_formula.h"
#include "format_paint_p.h"
#include "range_math.h"
#include <QCoreApplication>
namespace QindaOffice::CalcTransfer
{
namespace
{
constexpr qint64 kMaxExplicit = 4'000'000;
QString message(const char *text) { return QCoreApplication::translate("FormatPainter", text); }
void reanchor(CondFormatRule &rule, qint32 dr, qint32 dc)
{
    shiftCopiedFormula(rule.formula, rule.ast, dr, dc);
    shiftCopiedFormula(rule.formula2, rule.ast2, dr, dc);
    for (auto &threshold : rule.thresholds)
        if (threshold.type == CfThreshold::Type::Formula)
        {
            NodePtr ast;
            shiftCopiedFormula(threshold.value, ast, dr, dc);
        }
}
} // namespace
QString preparePaintMetadata(const Sheet &sheet, const FormatBrush &brush, PreparedFormatPaint::Data &data)
{
    for (const auto &kept : sheet.keptRules())
        if (kept.kind == KeptRule::Kind::CondFormat || kept.kind == KeptRule::Kind::CondFormatX14)
            for (const auto &part : kept.ranges)
                for (const auto &area : data.areas)
                    if (rangesOverlap(part, area))
                        return message("The destination contains a conditional-format rule that Format Painter cannot "
                                       "replace yet.");
    for (const auto &merge : sheet.merges())
    {
        bool touched = false;
        for (const auto &area : data.areas)
            touched |= rangesOverlap(area, merge);
        if (touched && !coveredBy(merge, data.areas))
            return message("Select the whole merged cell before painting over it.");
        if (!touched)
            data.merges.append(merge);
    }
    // Keep outside pieces anchored correctly when removing target formatting.
    for (auto rule : sheet.condFormats())
    {
        auto parts = rule.ranges();
        for (const auto &area : data.areas)
            parts = subtractRange(parts, area);
        if (parts.isEmpty())
            continue;
        reanchor(rule, parts.first().topLeft.row - rule.range.topLeft.row,
                 parts.first().topLeft.col - rule.range.topLeft.col);
        rule.range = parts.takeFirst();
        rule.moreRanges = parts;
        data.rules.append(rule);
    }
    const qint32 h = brush.source.bottomRight.row - brush.source.topLeft.row + 1;
    const qint32 w = brush.source.bottomRight.col - brush.source.topLeft.col + 1;
    const CellRange sourceBlock{{0, 0}, {h - 1, w - 1}};
    for (const auto &area : data.areas)
    {
        // No tile walk for a source without merges.
        if (!brush.merges.isEmpty())
            for (qint32 top = area.topLeft.row; top <= area.bottomRight.row; top += h)
                for (qint32 left = area.topLeft.col; left <= area.bottomRight.col; left += w)
                    for (const auto &merge : brush.merges)
                    {
                        const auto moved = translatedRange(merge, top, left);
                        if (!rangesOverlap(moved, area))
                            continue;
                        if (!rangeContains(area, moved))
                            return message("The painted selection would cut a copied merged cell.");
                        data.merges.append(moved);
                        if (data.merges.size() > kMaxExplicit)
                            return message("The painted merges are too large.");
                    }
    }
    // Repeated pieces of ONE source rule remain one rule. A colour scale or
    // data bar must measure the complete destination, not each one-cell tile.
    for (auto rule : brush.rules)
    {
        QList<CellRange> painted;
        const auto sourceParts = rule.ranges();
        if (coveredBy(sourceBlock, sourceParts))
            painted = data.areas;
        else
            for (const auto &area : data.areas)
                for (qint32 top = area.topLeft.row; top <= area.bottomRight.row; top += h)
                    for (qint32 left = area.topLeft.col; left <= area.bottomRight.col; left += w)
                        for (const auto &part : sourceParts)
                        {
                            const auto piece = intersectRanges(translatedRange(part, top, left), area);
                            if (piece)
                                painted.append(*piece);
                            if (painted.size() > kMaxExplicit)
                                return message("The painted conditional-format ranges are too large.");
                        }
        if (painted.isEmpty())
            continue;
        const auto original = translatedRange(rule.range, brush.source.topLeft.row, brush.source.topLeft.col);
        reanchor(rule, painted.first().topLeft.row - original.topLeft.row,
                 painted.first().topLeft.col - original.topLeft.col);
        rule.range = painted.takeFirst();
        rule.moreRanges = painted;
        rule.priority = 0;
        rule.dxfId = -1;
        rule.x14Id.clear();
        data.rules.append(rule);
    }
    return {};
}
} // namespace QindaOffice::CalcTransfer
