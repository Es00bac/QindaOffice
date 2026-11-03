// SPDX-License-Identifier: GPL-3.0-or-later
// The formula AST's factories (parser.h). Split out of parser.cpp in M102
// (D-118), which had reached its line budget.

#include "parser.h"

#include "eval_lambda.h"
#include "functions/functions.h"

namespace QindaOffice::Calc {

NodePtr Node::makeNumber(double v)
{
    auto n = std::make_shared<Node>();
    n->kind = Kind::Number;
    n->number = v;
    return n;
}
NodePtr Node::makeText(const QString &s)
{
    auto n = std::make_shared<Node>();
    n->kind = Kind::Text;
    n->text = s;
    return n;
}
NodePtr Node::makeBool(bool b)
{
    auto n = std::make_shared<Node>();
    n->kind = Kind::Bool;
    n->boolean = b;
    return n;
}
NodePtr Node::makeError(Err e)
{
    auto n = std::make_shared<Node>();
    n->kind = Kind::Error;
    n->error = e;
    return n;
}
NodePtr Node::makeRef(const RangeRef &r)
{
    auto n = std::make_shared<Node>();
    n->kind = Kind::Ref;
    n->ref = r;
    return n;
}
NodePtr Node::makeUnary(Op op, NodePtr operand)
{
    auto n = std::make_shared<Node>();
    n->kind = Kind::Unary;
    n->op = op;
    n->left = std::move(operand);
    return n;
}
NodePtr Node::makeBinary(Op op, NodePtr lhs, NodePtr rhs)
{
    auto n = std::make_shared<Node>();
    n->kind = Kind::Binary;
    n->op = op;
    n->left = std::move(lhs);
    n->right = std::move(rhs);
    return n;
}
NodePtr Node::makeCall(const QString &name, QVector<NodePtr> args)
{
    auto n = std::make_shared<Node>();
    n->kind = Kind::Call;
    // Worksheet functions are canonically upper case. A call of anything
    // else — a defined name bound to a LAMBDA, M102 (D-118) — keeps the
    // spelling it was typed with, so a structural edit does not rewrite
    // MyFn(2) as MYFN(2); the name matches without regard to case anyway.
    const QString upper = name.toUpper();
    const bool known = upper == QLatin1String("LET") || upper == QLatin1String("LAMBDA")
        || upper == QLatin1String("ISOMITTED") || name == kInvokeName || functionRegistry().contains(upper);
    n->text = known ? upper : name;
    n->args = std::move(args);
    return n;
}
NodePtr Node::makeName(const QString &identifier)
{
    auto n = std::make_shared<Node>();
    n->kind = Kind::Name;
    n->text = identifier;
    return n;
}
NodePtr Node::makeStructRef(const StructRef &ref)
{
    auto n = std::make_shared<Node>();
    n->kind = Kind::StructRef;
    n->structRef = std::make_shared<const StructRef>(ref);
    return n;
}
NodePtr Node::makeMissing()
{
    auto n = std::make_shared<Node>();
    n->kind = Kind::Missing;
    return n;
}
NodePtr Node::makeArray(const ArrayConstant &array)
{
    auto n = std::make_shared<Node>();
    n->kind = Kind::Array;
    n->array = std::make_shared<const ArrayConstant>(array);
    return n;
}

} // namespace QindaOffice::Calc
