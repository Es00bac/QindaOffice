// SPDX-License-Identifier: GPL-3.0-or-later
#include "cell_protection.h"
#include "workbook.h"
#include "range_math.h"
#include <QMap>
#include <algorithm>
namespace QindaOffice::Calc {
namespace {
bool before(CellAddr a, CellAddr b) { return a.row < b.row || (a.row == b.row && a.col < b.col); }
using Span = QPair<qint32, qint32>;
bool lockedStyle(const Workbook &book, qint32 id) { const auto *style = book.style(id); return !style || style->locked; }
QList<Span> columnSpans(const Workbook &book, const Sheet &sheet, const CellRange &area)
{
    QMap<qint32, bool> columns;
    for (auto it = sheet.columnStyleIds().cbegin(); it != sheet.columnStyleIds().cend(); ++it)
        if (it.key() >= area.topLeft.col && it.key() <= area.bottomRight.col) columns.insert(it.key(), lockedStyle(book, it.value()));
    const bool base = lockedStyle(book, 0);
    QList<Span> spans;
    qint32 next = area.topLeft.col;
    for (auto it = columns.cbegin(); it != columns.cend(); ++it) {
        if (base && next < it.key()) spans.append({next, it.key() - 1});
        if (it.value()) spans.append({it.key(), it.key()});
        next = it.key() + 1;
    }
    if (base && next <= area.bottomRight.col) spans.append({next, area.bottomRight.col});
    return spans;
}
std::optional<qint32> firstColumn(const QList<Span> &spans, const QMap<qint32, bool> &cells, const CellRange &area)
{
    std::optional<qint32> first;
    for (auto it = cells.lowerBound(area.topLeft.col); it != cells.cend() && it.key() <= area.bottomRight.col; ++it)
        if (it.value()) { first = it.key(); break; }
    for (const auto &span : spans) {
        qint32 col = span.first;
        auto it = cells.lowerBound(col);
        while (col <= span.second && it != cells.cend() && it.key() == col && !it.value()) { ++col; ++it; }
        if (col <= span.second) { if (!first || col < *first) first = col; break; }
    }
    return first;
}
}
std::optional<CellAddr> lockedCellInRange(const Workbook &book, qint32 s, const CellRange &range, const QList<CellRange> &exceptions)
{
    if (s < 0 || s >= book.sheetCount() || !range.isValid() || range.bottomRight.row >= Sheet::kMaxRows || range.bottomRight.col >= Sheet::kMaxCols) return CellAddr{};
    const auto &sheet = book.sheetAt(s);
    if (!sheet.protection().enabled) return std::nullopt;
    QList<CellRange> remaining{range};
    for (const auto &exception : exceptions) if (exception.isValid()) remaining = subtractRange(remaining, exception);
    if (remaining.isEmpty()) return std::nullopt;
    if (range.topLeft == range.bottomRight) return book.isCellLocked(s, range.topLeft) ? std::optional<CellAddr>{range.topLeft} : std::nullopt;
    QMap<qint32, QMap<qint32, bool>> cells;
    for (auto it = sheet.styleIds().cbegin(); it != sheet.styleIds().cend(); ++it) {
        const CellAddr at{qint32(it.key() & 0xffffffffu), qint32(it.key() >> 32)};
        if (range.contains(at)) cells[at.row].insert(at.col, lockedStyle(book, it.value()));
    }
    QMap<qint32, qint32> rows;
    for (auto it = sheet.rowStyleIds().cbegin(); it != sheet.rowStyleIds().cend(); ++it)
        if (it.key() >= range.topLeft.row && it.key() <= range.bottomRight.row) rows.insert(it.key(), it.value());
    for (auto it = cells.cbegin(); it != cells.cend(); ++it) if (!rows.contains(it.key())) rows.insert(it.key(), -1);
    std::optional<CellAddr> first;
    for (const auto &area : remaining) {
        const auto columns = columnSpans(book, sheet, area);
        qint32 row = area.topLeft.row;
        for (auto it = rows.lowerBound(row); row <= area.bottomRight.row;) {
            if (it == rows.cend() || it.key() > row) {
                if (!columns.isEmpty()) { const CellAddr at{row, columns.first().first}; if (!first || before(at, *first)) first = at; break; }
                if (it == rows.cend() || it.key() > area.bottomRight.row) break;
                row = it.key();
            }
            if (row > area.bottomRight.row) break;
            const auto spans = !sheet.rowStyleIds().contains(row) ? columns
                : lockedStyle(book, it.value()) ? QList<Span>{{area.topLeft.col, area.bottomRight.col}} : QList<Span>{};
            const auto col = firstColumn(spans, cells.value(row), area);
            if (col) { const CellAddr at{row, *col}; if (!first || before(at, *first)) first = at; break; }
            ++row; ++it;
        }
    }
    return first;
}
QList<CellRange> passwordlessEditAreas(const Workbook &book, qint32 s)
{
    QList<CellRange> out;
    if (s < 0 || s >= book.sheetCount()) return out;
    const auto &sheet = book.sheetAt(s);
    if (!sheet.protectedRangesInitialized()) return out;
    QHash<QString, int> names;
    for (const auto &range : sheet.protectedRanges()) ++names[range.name.toCaseFolded()];
    for (const auto &range : sheet.protectedRanges()) if (range.referencesKnown && !range.name.isEmpty()
        && names.value(range.name.toCaseFolded()) == 1 && !range.hasPassword()) out += range.areas;
    return out;
}
} // namespace QindaOffice::Calc
