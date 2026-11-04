// SPDX-License-Identifier: GPL-3.0-or-later
#include "format_paint_p.h"
#include <array>
namespace QindaOffice::CalcTransfer
{
namespace
{
// 0 is an absent default; 1..4 describe Locked/Hidden. Paired old/new
// defaults give only 25 classes, however large the selected grid is.
int flags(const CellStyle &s) { return 1 + int(s.locked) + 2 * int(s.hiddenFormula); }
int oldFlags(const Workbook &book, qint32 id)
{
    if (id < 0)
        return 0;
    const auto *s = book.style(id);
    return flags(s ? *s : CellStyle{});
}
int pairAt(const Workbook &book, const QHash<qint32, qint32> &old, const QHash<qint32, CellStyle> &changed, qint32 line,
           bool whole)
{
    const int before = oldFlags(book, old.value(line, -1));
    const auto next = changed.constFind(line);
    const int after = next != changed.cend() ? flags(next.value()) : whole ? 0 : before;
    return before * 5 + after;
}
std::array<qint64, 25> classes(const Workbook &book, const QHash<qint32, qint32> &old,
                               const QHash<qint32, CellStyle> &changed, qint32 first, qint32 last, bool whole)
{
    std::array<qint64, 25> counts{};
    qint64 covered = 0;
    for (auto it = old.cbegin(); it != old.cend(); ++it)
        if (it.key() >= first && it.key() <= last)
        {
            ++counts[size_t(pairAt(book, old, changed, it.key(), whole))];
            ++covered;
        }
    for (auto it = changed.cbegin(); it != changed.cend(); ++it)
        if (it.key() >= first && it.key() <= last && !old.contains(it.key()))
        {
            ++counts[size_t(pairAt(book, old, changed, it.key(), whole))];
            ++covered;
        }
    counts[0] += qint64(last) - first + 1 - covered;
    return counts;
}
int inherited(int row, int col, int plain) { return row ? row : col ? col : plain; }
} // namespace
bool paintChangesProtection(const Workbook &book, qint32 index, const PreparedFormatPaint::Data &data)
{
    const auto &sheet = book.sheetAt(index);
    const int plain = oldFlags(book, 0);
    for (const auto &area : data.areas)
    {
        const auto rows =
            classes(book, sheet.rowStyleIds(), data.rows, area.topLeft.row, area.bottomRight.row, data.wholeStyles);
        const auto cols = classes(book, sheet.columnStyleIds(), data.columns, area.topLeft.col, area.bottomRight.col,
                                  data.wholeStyles);
        std::array<qint64, 625> own{};
        const auto cell = [&](quint64 key)
        {
            const CellAddr at{qint32(key & 0xffffffffu), qint32(key >> 32)};
            if (!area.contains(at))
                return false;
            const int row = pairAt(book, sheet.rowStyleIds(), data.rows, at.row, data.wholeStyles);
            const int col = pairAt(book, sheet.columnStyleIds(), data.columns, at.col, data.wholeStyles);
            ++own[size_t(row * 25 + col)];
            const auto next = data.cells.constFind(key);
            const int after = next != data.cells.cend() ? flags(next.value()) : inherited(row % 5, col % 5, plain);
            return oldFlags(book, sheet.styleIdAt(at)) != after;
        };
        // Count the union once. Explicit overrides can cover an entire default
        // class intersection; do not refuse a change hidden under those cells.
        for (auto it = sheet.styleIds().cbegin(); it != sheet.styleIds().cend(); ++it)
            if (cell(it.key()))
                return true;
        for (auto it = data.cells.cbegin(); it != data.cells.cend(); ++it)
            if (!sheet.styleIds().contains(it.key()) && cell(it.key()))
                return true;
        for (int row = 0; row < 25; ++row)
            for (int col = 0; col < 25; ++col)
                if (rows[size_t(row)] * cols[size_t(col)] > own[size_t(row * 25 + col)] &&
                    inherited(row / 5, col / 5, plain) != inherited(row % 5, col % 5, plain))
                    return true;
    }
    return false;
}
} // namespace QindaOffice::CalcTransfer
