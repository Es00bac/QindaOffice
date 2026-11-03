// SPDX-License-Identifier: GPL-3.0-or-later
// 3-D references through sheet-list edits (M103, D-119; structure_sheets.cpp
// calls these).
//
// AGENT-NOTE: Excel keeps the two END sheets of Sheet1:Sheet3!A1 by name and
// takes what lies between from the sheet order as it is now. So an insert, a
// copy or a move needs no rewrite at all — the next evaluation (after the
// reindex every sheet-list edit does) simply reaches the new sheets — and
// there are exactly three things to keep up:
//   * a rename changes the text (requalifyRef);
//   * deleting an END sheet moves that end one sheet inward, "shrinking" the
//     span, and a span left on one sheet is that sheet's ordinary reference;
//   * a move may carry an end past the other, and Excel always writes the
//     sheet that is now first first (orderSpans).
// Row and column edits never touch a span (structure_internal.h): it names
// the same cells on every sheet it reaches.

#include "structure_internal.h"

#include "workbook.h"

#include <algorithm>
#include <functional>

namespace QindaOffice::Calc {
namespace {

using RefEdit = std::function<bool(RangeRef &)>;

[[nodiscard]] NodePtr mapRefs(const NodePtr &node, const RefEdit &edit)
{
    if (!node) {
        return node;
    }
    switch (node->kind) {
    case Node::Kind::Ref: {
        RangeRef ref = node->ref;
        return edit(ref) ? Node::makeRef(ref) : node;
    }
    case Node::Kind::Unary: {
        const NodePtr operand = mapRefs(node->left, edit);
        return operand == node->left ? node : Node::makeUnary(node->op, operand);
    }
    case Node::Kind::Binary: {
        const NodePtr lhs = mapRefs(node->left, edit);
        const NodePtr rhs = mapRefs(node->right, edit);
        return lhs == node->left && rhs == node->right ? node : Node::makeBinary(node->op, lhs, rhs);
    }
    case Node::Kind::Call: {
        QVector<NodePtr> args;
        bool changed = false;
        for (const NodePtr &arg : node->args) {
            args.append(mapRefs(arg, edit));
            changed = changed || args.last() != arg;
        }
        return changed ? Node::makeCall(node->text, std::move(args)) : node;
    }
    default:
        return node;
    }
}

[[nodiscard]] bool holdsSpan(const NodePtr &node)
{
    bool found = false;
    static_cast<void>(mapRefs(node, [&found](RangeRef &ref) {
        found = found || (ref.isSpan() && !ref.isExternal());
        return false;
    }));
    return found;
}

// Edits every local 3-D reference of the workbook: the formulas of all
// cells, range names and formula names.
void editSpans(Workbook &book, const RefEdit &edit)
{
    const RefEdit local = [&edit](RangeRef &ref) { return ref.isSpan() && !ref.isExternal() && edit(ref); };
    for (qint32 s = 0; s < book.sheetCount(); ++s) {
        Sheet &sheet = book.sheetAt(s);
        const bool any = std::any_of(sheet.cells().begin(), sheet.cells().end(),
                                     [](const Cell &cell) { return cell.ast && holdsSpan(cell.ast); });
        if (!any) {
            continue;
        }
        QHash<quint64, Cell> cells = sheet.cells();
        for (auto it = cells.begin(); it != cells.end(); ++it) {
            if (!it.value().ast) {
                continue;
            }
            const NodePtr adjusted = mapRefs(it.value().ast, local);
            if (adjusted != it.value().ast) {
                it.value().ast = adjusted;
                it.value().formula = nodeText(adjusted);
            }
        }
        sheet.replaceContents(std::move(cells), sheet.styleIds(), sheet.columnWidths(), sheet.rowHeights(),
                              sheet.merges());
    }
    const QHash<QString, RangeRef> names = book.namedRanges();
    for (const auto &[name, target] : names.asKeyValueRange()) {
        RangeRef ref = target;
        if (local(ref)) {
            book.defineName(name, ref);
        }
    }
    QList<DefinedName> defined = book.definedNames();
    bool touched = false;
    for (DefinedName &entry : defined) {
        const NodePtr adjusted = mapRefs(entry.ast, local);
        if (adjusted != entry.ast) {
            entry.ast = adjusted;
            entry.formula = nameBodyText(adjusted);
            touched = true;
        }
    }
    if (touched) {
        book.setDefinedNames(defined);
    }
}

// Excel matches sheet names without regard to case; the workbook's own
// lookup does not.
[[nodiscard]] qint32 positionOf(const Workbook &book, const QString &name)
{
    const qint32 exact = book.sheetIndex(name);
    if (exact >= 0) {
        return exact;
    }
    for (qint32 i = 0; i < book.sheetCount(); ++i) {
        if (book.sheetName(i).compare(name, Qt::CaseInsensitive) == 0) {
            return i;
        }
    }
    return -1;
}

// A span's ends settled to one sheet is that sheet's ordinary reference.
void collapseIfOneSheet(RangeRef &ref)
{
    if (ref.isSpan() && unquotedSheetName(ref.sheet).compare(unquotedSheetName(ref.sheetEnd), Qt::CaseInsensitive) == 0) {
        ref.sheetEnd.clear();
    }
}

} // namespace

namespace StructureMath {

RefFate requalifyRef(RangeRef *ref, const QString &from, const QString &to)
{
    if (ref->isExternal()) {
        return RefFate::Untouched; // another workbook's sheets are not this one's
    }
    const bool onFirst = !ref->sheet.isEmpty() && unquotedSheetName(ref->sheet).compare(from, Qt::CaseInsensitive) == 0;
    const bool onLast = ref->isSpan() && unquotedSheetName(ref->sheetEnd).compare(from, Qt::CaseInsensitive) == 0;
    if (!onFirst && !onLast) {
        return RefFate::Untouched;
    }
    if (to.isEmpty()) {
        return RefFate::Dead;
    }
    if (onFirst) {
        ref->sheet = to;
    }
    if (onLast) {
        ref->sheetEnd = to;
    }
    return RefFate::Changed;
}

void shrinkSpansForRemoval(Workbook &book, qint32 index)
{
    editSpans(book, [&book, index](RangeRef &ref) {
        const qint32 first = positionOf(book, unquotedSheetName(ref.sheet));
        const qint32 last = positionOf(book, unquotedSheetName(ref.sheetEnd));
        if (first < 0 || last < 0 || first == last || (index != first && index != last)) {
            return false; // a sheet inside the span just leaves it
        }
        // The end that goes is replaced by the next sheet of the span; the
        // names are those of the order as it is now.
        const qint32 gone = index;
        const qint32 other = gone == first ? last : first;
        const qint32 inward = gone < other ? gone + 1 : gone - 1;
        const QString replacement = book.sheetName(inward);
        if (gone == first) {
            ref.sheet = replacement;
        } else {
            ref.sheetEnd = replacement;
        }
        collapseIfOneSheet(ref);
        return true;
    });
}

void orderSpans(Workbook &book)
{
    editSpans(book, [&book](RangeRef &ref) {
        const qint32 first = positionOf(book, unquotedSheetName(ref.sheet));
        const qint32 last = positionOf(book, unquotedSheetName(ref.sheetEnd));
        if (first < 0 || last < 0 || first <= last) {
            return false;
        }
        std::swap(ref.sheet, ref.sheetEnd);
        return true;
    });
}

} // namespace StructureMath
} // namespace QindaOffice::Calc
