// SPDX-License-Identifier: GPL-3.0-or-later
#include "format_brush.h"
#include "cell_clip.h"
#include "range_math.h"
#include <QCoreApplication>

namespace QindaOffice::CalcTransfer
{
using namespace CalcEng;
CellStyle FormatBrush::styleAt(CellAddr at) const
{
    if (const auto own = cells.constFind(at.key()); own != cells.cend())
        return own.value();
    if (const auto row = rows.constFind(at.row); row != rows.cend())
        return row.value();
    return columns.value(at.col, plain);
}
std::optional<FormatBrush> captureFormatBrush(const Workbook &book, qint32 index, const CellRange &selected,
                                              LineKind kind, QString *error)
{
    if (error)
        error->clear();
    const auto refuse = [error](const char *text) -> std::optional<FormatBrush>
    {
        if (error)
            *error = QCoreApplication::translate("FormatPainter", text);
        return {};
    };
    if (index < 0 || index >= book.sheetCount() || !selected.isValid() || selected.bottomRight.row >= Sheet::kMaxRows ||
        selected.bottomRight.col >= Sheet::kMaxCols)
        return refuse("The formatting source is outside the worksheet.");
    const auto &sheet = book.sheetAt(index);
    if (sheet.isChartSheet())
        return refuse("A chart sheet has no cell formatting to copy.");
    FormatBrush result;
    result.source = selected;
    result.kind = kind;
    if (kind == LineKind::Rows)
    {
        result.source.topLeft.col = 0;
        result.source.bottomRight.col = Sheet::kMaxCols - 1;
    }
    if (kind == LineKind::Columns)
    {
        result.source.topLeft.row = 0;
        result.source.bottomRight.row = Sheet::kMaxRows - 1;
    }
    const auto format = [&](qint32 id)
    {
        const auto *s = book.style(id);
        auto style = s ? *s : CellStyle{};
        if (style.parentStyle > 0 && style.parentStyle < book.formats.namedStyles.size())
            result.parents.insert(style.parentStyle, book.formats.namedStyles.at(style.parentStyle));
        else if (style.parentStyle > 0)
            style.parentStyle = 0;
        return style;
    };
    result.plain = format(0);
    for (auto it = sheet.styleIds().cbegin(); it != sheet.styleIds().cend(); ++it)
    {
        const CellAddr at{qint32(it.key() & 0xffffffffu), qint32(it.key() >> 32)};
        if (result.source.contains(at))
            result.cells.insert(it.key(), format(it.value()));
    }
    const auto styles = [&](const auto &from, auto &to, qint32 first, qint32 last)
    {
        for (auto it = from.cbegin(); it != from.cend(); ++it)
            if (it.key() >= first && it.key() <= last)
                to.insert(it.key(), format(it.value()));
    };
    styles(sheet.rowStyleIds(), result.rows, result.source.topLeft.row, result.source.bottomRight.row);
    styles(sheet.columnStyleIds(), result.columns, result.source.topLeft.col, result.source.bottomRight.col);
    const auto sizes = [&](const auto &from, auto &to, qint32 first, qint32 last)
    {
        for (auto it = from.cbegin(); it != from.cend(); ++it)
            if (it.key() >= first && it.key() <= last)
                to.insert(it.key(), it.value());
    };
    sizes(sheet.rowHeights(), result.heights, result.source.topLeft.row, result.source.bottomRight.row);
    sizes(sheet.columnWidths(), result.widths, result.source.topLeft.col, result.source.bottomRight.col);
    result.defaultWidth = sheet.standardColumnWidth();
    for (const auto &kept : sheet.keptRules())
        if (kept.kind == KeptRule::Kind::CondFormat || kept.kind == KeptRule::Kind::CondFormatX14)
            for (const auto &area : kept.ranges)
                if (rangesOverlap(area, result.source))
                    return refuse("The source contains a conditional-format rule that Format Painter cannot copy yet.");
    for (const auto &merge : sheet.merges())
    {
        if (!rangesOverlap(merge, result.source))
            continue;
        if (!rangeContains(result.source, merge))
            return refuse("Select the whole merged cell before copying its formatting.");
        result.merges.append(translatedRange(merge, -result.source.topLeft.row, -result.source.topLeft.col));
    }
    for (const auto &rule : sheet.condFormats())
    {
        auto pieces = clipCondFormats({rule}, result.source);
        if (pieces.isEmpty())
            continue;
        auto combined = pieces.takeFirst();
        QList<CellRange> selected{combined.range};
        for (const auto &piece : pieces)
        {
            QList<CellRange> rest{piece.range};
            for (const auto &prior : selected)
                rest = subtractRange(rest, prior);
            selected.append(rest);
        }
        combined.range = selected.takeFirst();
        combined.moreRanges = selected;
        result.rules.append(combined);
    }
    return result;
}
} // namespace QindaOffice::CalcTransfer
