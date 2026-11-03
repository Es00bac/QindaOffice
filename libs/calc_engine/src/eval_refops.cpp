// SPDX-License-Identifier: GPL-3.0-or-later
// The union and intersection reference operators (eval_refs.h, M102, D-118).
//
// AGENT-NOTE: before M102 the union operator, valid only inside brackets,
// was evaluated as the BOUNDING BOX of its operands — (A1:A2,C1:C2) summed
// A1:C2, middle column included. Excel's union is a reference of several
// areas: SUM((A1:A2,C1:C2)) adds those four cells. RangeView::more carries
// the areas after the first; buildCallArgs hands one only to a function
// that declares acceptsAreas.

#include "eval_refs.h"

#include "eval_lift.h"

namespace QindaOffice::Calc::EvalRefs {

namespace {

// The reference an operand stands for, or false (*error set when it is an
// error value). Names are resolved without reading their cells: a one-cell
// name is still a reference here.
bool operandView(const NodePtr &node, EvalContext &ctx, RangeView *view, Value *error)
{
    if (!node) {
        *error = Err::Value;
        return false;
    }
    if (refView(node, ctx, view)) {
        return true;
    }
    if (node->kind == Node::Kind::Name) {
        const auto local = ctx.locals.constFind(node->text.toUpper());
        if (local == ctx.locals.constEnd()) {
            if (const auto target = namedTarget(node, ctx)) {
                *view = viewFromRef(*target, ctx);
                if (!view->isValid()) {
                    *error = Err::Ref;
                    return false;
                }
                return true;
            }
        }
    }
    const Arg result = evalArg(node, ctx);
    if (const auto *found = std::get_if<RangeView>(&result); found != nullptr && found->isValid()) {
        *view = *found;
        return true;
    }
    if (const auto *value = std::get_if<Value>(&result); value != nullptr && isErr(*value)) {
        *error = *value;
    } else {
        *error = Err::Value;
    }
    return false;
}

QVector<CellRange> areasOf(const RangeView &view)
{
    QVector<CellRange> areas{view.range};
    if (view.more) {
        areas += *view.more;
    }
    return areas;
}

RangeView fromAreas(qint32 sheet, const QVector<CellRange> &areas)
{
    RangeView view{sheet, areas.first(), nullptr};
    if (areas.size() > 1) {
        view.more = std::make_shared<const QVector<CellRange>>(areas.mid(1));
    }
    return view;
}

// The cells two rectangles share, if any.
std::optional<CellRange> overlap(const CellRange &a, const CellRange &b)
{
    CellRange out;
    out.topLeft = {qMax(a.topLeft.row, b.topLeft.row), qMax(a.topLeft.col, b.topLeft.col)};
    out.bottomRight = {qMin(a.bottomRight.row, b.bottomRight.row), qMin(a.bottomRight.col, b.bottomRight.col)};
    return out.isValid() ? std::optional<CellRange>(out) : std::nullopt;
}

} // namespace

Arg unionOf(const NodePtr &node, EvalContext &ctx)
{
    RangeView left;
    RangeView right;
    Value error;
    if (!operandView(node->left, ctx, &left, &error)) {
        return error;
    }
    if (!operandView(node->right, ctx, &right, &error)) {
        return error;
    }
    if (left.sheet != right.sheet) {
        return Err::Value; // areas of one reference share a sheet
    }
    return fromAreas(left.sheet, areasOf(left) + areasOf(right));
}

Arg intersectionOf(const NodePtr &node, EvalContext &ctx)
{
    RangeView left;
    RangeView right;
    Value error;
    if (!operandView(node->left, ctx, &left, &error)) {
        return error;
    }
    if (!operandView(node->right, ctx, &right, &error)) {
        return error;
    }
    if (left.sheet != right.sheet) {
        return Err::Value;
    }
    QVector<CellRange> shared;
    for (const CellRange &a : areasOf(left)) {
        for (const CellRange &b : areasOf(right)) {
            if (const auto common = overlap(a, b)) {
                shared.append(*common);
            }
        }
    }
    if (shared.isEmpty()) {
        return Err::Null;
    }
    return fromAreas(left.sheet, shared);
}

} // namespace QindaOffice::Calc::EvalRefs
