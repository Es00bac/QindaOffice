// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_edit_ranges_refs.h"
#include "range_math.h"
#include <QCoreApplication>
namespace QindaOffice::Apps::QindaCalc {
using namespace QindaOffice::Calc;
QString editRangeReferenceText(const QList<CellRange> &areas)
{
    QStringList refs;
    for (const auto &area : areas) refs.append(addrText(area.topLeft, true, true)
        + (area.topLeft == area.bottomRight ? QString() : QLatin1Char(':') + addrText(area.bottomRight, true, true)));
    return QLatin1Char('=') + refs.join(QLatin1Char(','));
}
QList<CellRange> editRangeReferences(const Workbook &book, qint32 s, QString text, QString *error)
{
    text = text.trimmed();
    if (text.startsWith(QLatin1Char('='))) text.remove(0, 1);
    const auto parsed = parseFormula(QLatin1Char('(') + text + QLatin1Char(')'));
    std::function<QList<CellRange>(const NodePtr &, int)> refs;
    refs = [&](const NodePtr &node, int depth) -> QList<CellRange> {
        if (!node || depth > 32 || s < 0 || s >= book.sheetCount()) return {};
        if (node->kind == Node::Kind::Ref) {
            const auto &ref = node->ref;
            const auto sheet = unquotedSheetName(ref.sheet);
            if (ref.isSpan() || ref.isExternal() || (!sheet.isEmpty() && sheet.compare(book.sheetName(s), Qt::CaseInsensitive) != 0)
                || !ref.range.isValid() || ref.range.bottomRight.row >= Sheet::kMaxRows || ref.range.bottomRight.col >= Sheet::kMaxCols) return {};
            return {ref.range};
        }
        if (node->kind == Node::Kind::Name) {
            if (const auto formula = book.nameFormula(node->text, s)) return refs(formula, depth + 1);
            if (const auto range = book.namedRange(node->text)) return refs(Node::makeRef(*range), depth + 1);
            return {};
        }
        if (node->kind != Node::Kind::Binary || (node->op != Op::Union && node->op != Op::Range && node->op != Op::Intersect)) return {};
        const auto a = refs(node->left, depth + 1), b = refs(node->right, depth + 1);
        if (a.isEmpty() || b.isEmpty()) return {};
        if (node->op == Op::Union) return a + b;
        if (node->op == Op::Range) {
            if (a.size() != 1 || b.size() != 1) return {};
            return {{{qMin(a.first().topLeft.row, b.first().topLeft.row), qMin(a.first().topLeft.col, b.first().topLeft.col)},
                {qMax(a.first().bottomRight.row, b.first().bottomRight.row), qMax(a.first().bottomRight.col, b.first().bottomRight.col)}}};
        }
        QList<CellRange> out;
        for (const auto &left : a) for (const auto &right : b) if (const auto overlap = intersectRanges(left, right)) out.append(*overlap);
        return out;
    };
    const auto result = parsed.root && parsed.error.isEmpty() ? refs(parsed.root, 0) : QList<CellRange>{};
    if (result.isEmpty() && error) *error = QCoreApplication::translate("CalcEditRanges", "Enter cell references on this sheet, such as =$A$1:$B$4,$D$8. External references and formulas are not allowed.");
    return result;
}
} // namespace QindaOffice::Apps::QindaCalc
