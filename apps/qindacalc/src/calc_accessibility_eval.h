// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "workbook.h"
namespace QindaOffice::Apps::QindaCalc {
// Borrowed read-only view for conditional-format inspection. Cell values are
// cached values, names/structured references remain available, and UDF calls
// cannot reach the application's macro provider. GUI-thread lifetime: one scan.
class AccessibilityEval final : public QindaOffice::Calc::EvalHost {
    using Book = QindaOffice::Calc::Workbook;
    using Addr = QindaOffice::Calc::CellAddr;
    using Range = QindaOffice::Calc::CellRange;
    using Ref = QindaOffice::Calc::RangeRef;
    using Value = QindaOffice::Calc::Value;
    using Table = QindaOffice::Calc::TableSpec;
public:
    explicit AccessibilityEval(const Book &book) : m_book(book) {}
    mutable bool unsupportedFunction = false;
    Value cellValue(qint32 s, qint32 r, qint32 c) const override { return m_book.cellValue(s, r, c); }
    QVector<QPair<Addr, Value>> nonBlankCellsIn(qint32 s, const Range &r) const override { return m_book.nonBlankCellsIn(s, r); }
    qint32 sheetIndex(const QString &n) const override { return m_book.sheetIndex(n); }
    QString sheetName(qint32 s) const override { return m_book.sheetName(s); }
    qint32 sheetCount() const override { return m_book.sheetCount(); }
    std::optional<Ref> namedRange(const QString &n) const override { return m_book.namedRange(n); }
    std::shared_ptr<const QindaOffice::Calc::Node> nameFormula(const QString &n, qint32 s) const override { return m_book.nameFormula(n, s); }
    std::optional<Range> spillExtent(qint32 s, const Addr &a) const override { return m_book.spillExtent(s, a); }
    QString cellFormula(qint32 s, qint32 r, qint32 c) const override { return m_book.cellFormula(s, r, c); }
    std::optional<QString> phoneticText(qint32 s, qint32 r, qint32 c) const override { return m_book.phoneticText(s, r, c); }
    bool rowExcluded(qint32 s, qint32 r, bool h) const override { return m_book.rowExcluded(s, r, h); }
    const Table *tableNamed(const QString &n, qint32 *s) const override { return m_book.tableNamed(n, s); }
    const Table *tableAt(qint32 s, const Addr &a) const override { return m_book.tableAt(s, a); }
    QindaOffice::Calc::CellFacts cellFacts(qint32 s, qint32 r, qint32 c) const override { return m_book.cellFacts(s, r, c); }
    QString documentPath() const override { return m_book.documentPath(); }
    Value pivotData(qint32 s, const Addr &a, const QString &f, const QList<QPair<QString, Value>> &p) const override { return m_book.pivotData(s, a, f, p); }
    qint32 externalSheetId(qint32 b, const QString &s) const override { return m_book.externalSheetId(b, s); }
    std::optional<Ref> externalNamedRange(qint32 b, const QString &n, const QString &s) const override { return m_book.externalNamedRange(b, n, s); }
    bool hasUserFunction(const QString &) const override { unsupportedFunction = true; return false; }
private:
    const Book &m_book;
};
} // namespace QindaOffice::Apps::QindaCalc
