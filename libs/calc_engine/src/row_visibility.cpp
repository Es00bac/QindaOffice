// SPDX-License-Identifier: GPL-3.0-or-later
// Visibility is a formula input, independent of the range's cell values.
#include "workbook.h"
#include "row_visibility.h"
#include "sheet.h"
#include "functions/aggregate_refs.h"

namespace QindaOffice::Calc {
bool Workbook::rowExcluded(qint32 index, qint32 row, bool includeHidden) const
{
    if (index < 0 || index >= sheetCount()) return false;
    // M108 (D-125): a filter hides rows when it is applied and marks them
    // (LineOutline::filtered); a row hidden by hand counts only for the
    // hidden-rows variants of SUBTOTAL and AGGREGATE.
    const LineOutline line = sheetAt(index).outline().line(OutlineAxis::Rows, row);
    return line.hidden && (includeHidden || line.filtered);
}
QSet<CellKey> rowVisibilityTotals(const Workbook &book)
{
    bool filtering = false;
    for (qint32 s = 0; s < book.sheetCount() && !filtering; ++s) {
        filtering = book.sheetAt(s).autoFilter().active || !book.sheetAt(s).filteredOutRows().isEmpty();
        for (const TableSpec &table : book.sheetAt(s).tables()) filtering = filtering || !table.filter.columns.isEmpty();
    }
    if (!filtering) return {};
    QSet<CellKey> totals;
    for (qint32 s = 0; s < book.sheetCount(); ++s) {
        for (const auto &[key, cell] : book.sheetAt(s).cells().asKeyValueRange()) {
            if (containsSubtotal(cell.ast)) totals.insert(CellKey(s, qint32(key & 0xffffffffu), qint32(key >> 32)));
        }
    }
    // The first pass has settled filter-column formulas. A second ordered
    // pass propagates changed visibility totals to their own dependants.
    return totals;
}
} // namespace QindaOffice::Calc
