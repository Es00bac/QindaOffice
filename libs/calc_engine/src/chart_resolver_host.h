// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Private chart-evaluation host. Painting, cache refresh and dialog validation
// read calculated cell caches; they must never run enabled workbook macros.
#include "workbook.h"
namespace QindaOffice::Calc::ChartSource {
inline bool randomExpression(const NodePtr &node)
{
    if (!node) return false;
    if (node->kind == Node::Kind::Call || node->kind == Node::Kind::Name) {
        const auto name = node->text.toUpper().section(u'.', -1);
        if (name == u"RAND" || name == u"RANDBETWEEN" || name == u"RANDARRAY") return true;
    }
    if (randomExpression(node->left) || randomExpression(node->right)) return true;
    for (const auto &arg : node->args) if (randomExpression(arg)) return true;
    return false;
}
class Host final : public EvalHost {
public:
    explicit Host(const Workbook &book) : m_book(book) {}
    Value cellValue(qint32 sheet, qint32 row, qint32 col) const override { return m_book.cellValue(sheet, row, col); }
    QVector<QPair<CellAddr, Value>> nonBlankCellsIn(qint32 sheet, const CellRange &range) const override { return m_book.nonBlankCellsIn(sheet, range); }
    qint32 sheetIndex(const QString &name) const override { return m_book.sheetIndex(name); }
    QString sheetName(qint32 index) const override { return m_book.sheetName(index); }
    qint32 sheetCount() const override { return m_book.sheetCount(); }
    std::optional<RangeRef> namedRange(const QString &name) const override { return m_book.namedRange(name); }
    NodePtr nameFormula(const QString &name, qint32 sheet) const override
    {
        const auto body = m_book.nameFormula(name, sheet);
        // Names may be reached dynamically (INDIRECT or named LAMBDA calls),
        // so checking only the top-level chart formula is insufficient.
        return randomExpression(body) ? Node::makeError(Err::Value) : body;
    }
    std::optional<CellRange> spillExtent(qint32 sheet, const CellAddr &anchor) const override { return m_book.spillExtent(sheet, anchor); }
    QString cellFormula(qint32 sheet, qint32 row, qint32 col) const override { return m_book.cellFormula(sheet, row, col); }
    std::optional<QString> phoneticText(qint32 sheet, qint32 row, qint32 col) const override { return m_book.phoneticText(sheet, row, col); }
    bool rowExcluded(qint32 sheet, qint32 row, bool hidden) const override { return m_book.rowExcluded(sheet, row, hidden); }
    const TableSpec *tableNamed(const QString &name, qint32 *sheet) const override { return m_book.tableNamed(name, sheet); }
    const TableSpec *tableAt(qint32 sheet, const CellAddr &at) const override { return m_book.tableAt(sheet, at); }
    CellFacts cellFacts(qint32 sheet, qint32 row, qint32 col) const override { return m_book.cellFacts(sheet, row, col); }
    QString documentPath() const override { return m_book.documentPath(); }
    Value pivotData(qint32 sheet, const CellAddr &at, const QString &field, const QList<QPair<QString, Value>> &pairs) const override
    { return m_book.pivotData(sheet, at, field, pairs); }
    qint32 externalSheetId(qint32 book, const QString &sheet) const override { return m_book.externalSheetId(book, sheet); }
    std::optional<RangeRef> externalNamedRange(qint32 book, const QString &name, const QString &sheet) const override
    { return m_book.externalNamedRange(book, name, sheet); }
    // EvalHost's default hasUserFunction/callUserFunction stay disabled. Do
    // not forward those methods: the workbook provider can have side effects.
private:
    const Workbook &m_book;
};
}
