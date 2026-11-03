// SPDX-License-Identifier: GPL-3.0-or-later
// The workbook's table of cell styles and the runs of a cell's text (M99,
// D-115): one style per distinct look, shared by id, and the rich text a cell
// keeps beside its plain value. Split from workbook.cpp for size; the
// declarations are in workbook.h.
#include "workbook.h"

namespace QindaOffice::Calc {

qint32 Workbook::addStyle(const CellStyle &style)
{
    const size_t hash = styleHash(style);
    for (auto it = m_styleIndex.constFind(hash); it != m_styleIndex.constEnd() && it.key() == hash; ++it) {
        if (m_styles.at(it.value()) == style) {
            return it.value();
        }
    }
    m_styles.append(style);
    const qint32 id = qint32(m_styles.size()) - 1;
    m_styleIndex.insert(hash, id);
    return id;
}

void Workbook::replaceStyles(const QVector<CellStyle> &styles)
{
    m_styles.clear();
    m_styleIndex.clear();
    m_styles.append(CellStyle{});
    m_styleIndex.insert(styleHash(m_styles.first()), 0);
    for (const CellStyle &style : styles) {
        m_styles.append(style);
        const size_t hash = styleHash(style);
        // The first of equal entries answers addStyle; later ones keep their ids.
        bool known = false;
        for (auto it = m_styleIndex.constFind(hash); it != m_styleIndex.constEnd() && it.key() == hash; ++it) {
            known = known || m_styles.at(it.value()) == style;
        }
        if (!known) {
            m_styleIndex.insert(hash, qint32(m_styles.size()) - 1);
        }
    }
}

bool Workbook::setRichText(qint32 sheet, const CellAddr &addr, RichTextPtr rich)
{
    Cell *cell = sheetAt(sheet).cellAt(addr);
    if (cell == nullptr || cell->hasFormula() || !isText(cell->value)) {
        return false;
    }
    if (rich == nullptr || rich->isTrivial()) {
        cell->rich.reset();
        return true;
    }
    if (!rich->runs.isEmpty() && rich->plainText() != std::get<QString>(cell->value)) {
        return false;
    }
    cell->rich = std::move(rich);
    return true;
}

std::optional<QString> Workbook::phoneticText(qint32 sheet, qint32 row, qint32 col) const
{
    if (sheet < 0 || sheet >= sheetCount()) {
        return std::nullopt;
    }
    const Cell *cell = sheetAt(sheet).cellAt({row, col});
    if (cell == nullptr || cell->rich == nullptr || cell->rich->phonetic.isEmpty()) {
        return std::nullopt;
    }
    return cell->rich->phoneticText();
}

const CellStyle *Workbook::style(qint32 id) const
{
    return id >= 0 && id < m_styles.size() ? &m_styles.at(id) : nullptr;
}

} // namespace QindaOffice::Calc
