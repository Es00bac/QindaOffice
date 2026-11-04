// SPDX-License-Identifier: GPL-3.0-or-later
#include "copy_formula.h"
#include "sheet.h"
namespace QindaOffice::CalcTransfer
{
using namespace QindaOffice::Calc;
namespace
{
// A formula with every relative reference moved, a reference that leaves the
// sheet becoming #REF!.
NodePtr movedRef(const NodePtr &node, qint32 dr, qint32 dc)
{
    if (!node)
    {
        return node;
    }
    switch (node->kind)
    {
    case Node::Kind::Ref:
    {
        const NodePtr shifted = shiftNode(node, dr, dc);
        const CellRange &r = shifted->ref.range;
        const bool gone = (!shifted->ref.wholeCols && (r.topLeft.row < 0 || r.bottomRight.row >= Sheet::kMaxRows)) ||
                          (!shifted->ref.wholeRows && (r.topLeft.col < 0 || r.bottomRight.col >= Sheet::kMaxCols));
        return gone ? Node::makeError(Err::Ref) : shifted;
    }
    case Node::Kind::Unary:
        return Node::makeUnary(node->op, movedRef(node->left, dr, dc));
    case Node::Kind::Binary:
        return Node::makeBinary(node->op, movedRef(node->left, dr, dc), movedRef(node->right, dr, dc));
    case Node::Kind::Call:
    {
        QVector<NodePtr> args;
        for (const NodePtr &arg : node->args)
        {
            args.append(movedRef(arg, dr, dc));
        }
        return Node::makeCall(node->text, std::move(args));
    }
    default:
        return node;
    }
}

} // namespace
NodePtr shiftCopiedAst(const NodePtr &ast, qint32 dr, qint32 dc)
{
    return dr == 0 && dc == 0 ? ast : movedRef(ast, dr, dc);
}

void shiftCopiedFormula(QString &text, NodePtr &ast, qint32 dr, qint32 dc)
{
    if (text.isEmpty())
        return;
    const auto parsed = ast ? ast : parseFormula(text).root;
    if (!parsed)
        return;
    ast = shiftCopiedAst(parsed, dr, dc);
    text = nodeText(ast);
}

} // namespace QindaOffice::CalcTransfer
