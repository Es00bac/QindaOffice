// SPDX-License-Identifier: GPL-3.0-or-later
// What a table style does to the cells being painted (calc_table_look.h, M107, D-124).

#include "calc_table_look.h"

#include "table_options.h"

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;

TableLook::TableLook(const Workbook &book, const Sheet &sheet)
    : m_book(book)
    , m_sheet(sheet)
    , m_any(!sheet.tables().isEmpty())
{
}

std::optional<ElementFormat> TableLook::at(const CellAddr &addr) const
{
    if (!m_any) {
        return std::nullopt;
    }
    const TableSpec *table = m_sheet.tableCovering(addr);
    if (table == nullptr) {
        return std::nullopt;
    }
    auto found = m_styles.find(table);
    if (found == m_styles.end()) {
        found = m_styles.emplace(table, findTableStyle(m_book, table->styleName)).first;
    }
    if (!found->second.has_value()) {
        return std::nullopt;
    }
    return resolveTableCell(*found->second, *table, addr.row, addr.col);
}

const CellStyle *TableLook::bordered(const CellAddr &addr, const CellStyle *own) const
{
    if (!m_any) {
        return own;
    }
    const quint64 key = (quint64(quint32(addr.col)) << 32) | quint32(addr.row);
    auto found = m_bordered.find(key);
    if (found == m_bordered.end()) {
        std::optional<CellStyle> merged;
        const std::optional<ElementFormat> table = at(addr);
        if (table && (table->left || table->right || table->top || table->bottom)) {
            CellStyle style = own != nullptr ? *own : CellStyle();
            const auto lay = [](BorderEdge *side, const std::optional<BorderEdge> &edge) {
                if (edge.has_value() && !side->visible()) {
                    *side = *edge;
                }
            };
            lay(&style.borders.left, table->left);
            lay(&style.borders.right, table->right);
            lay(&style.borders.top, table->top);
            lay(&style.borders.bottom, table->bottom);
            merged = std::move(style);
        }
        found = m_bordered.emplace(key, std::move(merged)).first;
    }
    return found->second.has_value() ? &*found->second : own;
}

} // namespace QindaOffice::Apps::QindaCalc
