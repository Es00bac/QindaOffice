// SPDX-License-Identifier: GPL-3.0-or-later
#include "insertion_formats.h"
#include "sheet.h"
namespace QindaOffice::Calc
{
qint64 InsertionFormats::explicitCellCount() const
{
    return qint64(down ? area.bottomRight.row - area.topLeft.row + 1 : area.bottomRight.col - area.topLeft.col + 1) *
           styles.size();
}
void InsertionFormats::apply(Sheet &sheet) const
{
    const qint32 first = down ? area.topLeft.row : area.topLeft.col;
    const qint32 last = down ? area.bottomRight.row : area.bottomRight.col;
    for (qint32 line = first; line <= last; ++line)
    {
        if (whole)
        {
            if (down)
                sheet.setRowStyleId(line, lineStyle);
            else
                sheet.setColumnStyleId(line, lineStyle);
        }
        for (auto it = styles.cbegin(); it != styles.cend(); ++it)
            sheet.setStyleIdAt(down ? CellAddr{line, it.key()} : CellAddr{it.key(), line}, it.value());
    }
}

std::optional<InsertionFormats> insertionFormats(const Sheet &sheet, const CellRange &area, bool down, bool whole,
                                                 bool below, QString *error)
{
    InsertionFormats result;
    result.area = area;
    result.down = down;
    result.whole = whole;
    const qint32 start = down ? area.topLeft.row : area.topLeft.col;
    const qint32 source = below ? start : start - 1;
    if (source < 0)
        return result;
    const qint32 lo = down ? area.topLeft.col : area.topLeft.row;
    const qint32 hi = down ? area.bottomRight.col : area.bottomRight.row;
    if (whole)
    {
        result.lineStyle = down ? sheet.rowStyleId(source) : sheet.columnStyleId(source);
        for (auto it = sheet.styleIds().cbegin(); it != sheet.styleIds().cend(); ++it)
        {
            const CellAddr a{qint32(it.key() & 0xffffffffu), qint32(it.key() >> 32)};
            if ((down ? a.row : a.col) == source)
                result.styles.insert(down ? a.col : a.row, it.value());
        }
    }
    else
    {
        for (qint32 p = lo; p <= hi; ++p)
            result.styles.insert(p, sheet.styleIdAt(down ? CellAddr{source, p} : CellAddr{p, source}));
    }
    const qint64 count =
        down ? area.bottomRight.row - area.topLeft.row + 1 : area.bottomRight.col - area.topLeft.col + 1;
    if (count * result.styles.size() > 4'000'000)
    {
        if (error)
            *error = QStringLiteral("The inserted formatting is too large");
        return std::nullopt;
    }
    return result;
}

} // namespace QindaOffice::Calc
