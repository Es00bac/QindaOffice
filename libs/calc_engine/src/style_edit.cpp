// SPDX-License-Identifier: GPL-3.0-or-later
// Editing the formats of a range of cells (style_edit.h, M107, D-124).

#include "style_edit.h"

#include "workbook.h"

#include <algorithm>

namespace QindaOffice::Calc {

namespace {

CellStyle styleById(const Workbook &book, qint32 id)
{
    const CellStyle *style = id > 0 ? book.style(id) : nullptr;
    return style != nullptr ? *style : CellStyle{};
}

} // namespace

void editStyles(Workbook &book, qint32 sheetIndex, const CellRange &range, LineKind kind, const StyleEditFn &edit)
{
    Sheet &sheet = book.sheetAt(sheetIndex);
    if (!range.isValid()) {
        return;
    }
    if (kind == LineKind::Cells) {
        for (qint32 row = range.topLeft.row; row <= range.bottomRight.row; ++row) {
            for (qint32 col = range.topLeft.col; col <= range.bottomRight.col; ++col) {
                CellStyle style = styleById(book, sheet.styleIdAt({row, col}));
                edit(&style, row, col);
                sheet.setStyleIdAt({row, col}, book.addStyle(style));
            }
        }
        return;
    }
    const bool rows = kind == LineKind::Rows;
    const qint32 first = rows ? range.topLeft.row : range.topLeft.col;
    const qint32 last = rows ? range.bottomRight.row : range.bottomRight.col;
    const auto inLines = [&](quint64 key) {
        const qint32 line = rows ? qint32(key & 0xffffffffu) : qint32(key >> 32);
        return line >= first && line <= last;
    };
    // The crossings with a default format of the other axis are formatted before
    // the line's own default changes (what they show now is the base of the edit).
    QList<CellAddr> crossings;
    const QHash<qint32, qint32> &others = rows ? sheet.columnStyleIds() : sheet.rowStyleIds();
    for (qint32 line = first; line <= last && !others.isEmpty(); ++line) {
        for (auto it = others.constBegin(); it != others.constEnd(); ++it) {
            const CellAddr at = rows ? CellAddr{line, it.key()} : CellAddr{it.key(), line};
            if (!sheet.hasOwnStyle(at)) {
                crossings.append(at);
            }
        }
    }
    std::vector<std::pair<CellAddr, CellStyle>> crossed;
    crossed.reserve(size_t(crossings.size()));
    for (const CellAddr &at : std::as_const(crossings)) {
        CellStyle style = styleById(book, sheet.styleIdAt(at));
        edit(&style, at.row, at.col);
        crossed.emplace_back(at, style);
    }
    // The cells of the lines that have a format of their own.
    QList<quint64> own;
    for (auto it = sheet.styleIds().constBegin(); it != sheet.styleIds().constEnd(); ++it) {
        if (inLines(it.key())) {
            own.append(it.key());
        }
    }
    for (const quint64 key : std::as_const(own)) {
        const CellAddr at{qint32(key & 0xffffffffu), qint32(key >> 32)};
        CellStyle style = styleById(book, sheet.styleIdAt(at));
        edit(&style, at.row, at.col);
        sheet.setStyleIdAt(at, book.addStyle(style));
    }
    for (const auto &[at, style] : crossed) {
        sheet.setStyleIdAt(at, book.addStyle(style));
    }
    // Explicit default (id 0) still overrides the other axis; absence is id -1.
    for (qint32 line = first; line <= last; ++line) {
        const qint32 current = rows ? sheet.rowStyleId(line) : sheet.columnStyleId(line);
        CellStyle style = styleById(book, current);
        edit(&style, rows ? line : -1, rows ? -1 : line);
        const qint32 id = book.addStyle(style);
        if (rows) {
            sheet.setRowStyleId(line, id);
        } else {
            sheet.setColumnStyleId(line, id);
        }
    }
}

void editUniformStyles(Workbook &book, qint32 index, const CellRange &area, const std::function<void(CellStyle &)> &patch)
{
    const bool rows = area.topLeft.col == 0 && area.bottomRight.col == Sheet::kMaxCols-1;
    const bool cols = area.topLeft.row == 0 && area.bottomRight.row == Sheet::kMaxRows-1;
    if (!rows || !cols) {
        editStyles(book, index, area, rows ? LineKind::Rows : cols ? LineKind::Columns : LineKind::Cells,
                   [&patch](CellStyle *style, qint32, qint32) { patch(*style); });
        return;
    }
    auto &sheet = book.sheetAt(index);
    QHash<qint32, qint32> made;
    const auto patched = [&](qint32 old) {
        old = qMax(0, old);
        if (!made.contains(old)) {
            auto style = styleById(book, old);
            patch(style);
            made.insert(old, book.addStyle(style));
        }
        return made.value(old);
    };
    // All cells receive the same patch. Patch each stored layer once and use
    // column defaults for the previously unformatted remainder of the grid.
    const auto own = sheet.styleIds();
    for (auto it = own.cbegin(); it != own.cend(); ++it)
        sheet.setStyleIdAt({qint32(it.key() & 0xffffffffu), qint32(it.key() >> 32)}, patched(it.value()));
    auto rowStyles = sheet.rowStyleIds();
    for (auto it = rowStyles.begin(); it != rowStyles.end(); ++it) it.value() = patched(it.value());
    sheet.setRowStyleIds(rowStyles);
    for (qint32 col = 0; col < Sheet::kMaxCols; ++col) sheet.setColumnStyleId(col, patched(sheet.columnStyleId(col)));
}

void applyNamedStyleToRange(Workbook &book, qint32 sheet, const CellRange &range, LineKind kind, qint32 index)
{
    if (index < 0 || index >= book.formats.namedStyles.size()) {
        return;
    }
    const NamedStyle style = book.formats.namedStyles.at(index);
    editStyles(book, sheet, range, kind, [&style, index](CellStyle *cell, qint32, qint32) { *cell = appliedNamedStyle(*cell, style, index); });
}

} // namespace QindaOffice::Calc
