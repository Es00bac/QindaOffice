// SPDX-License-Identifier: GPL-3.0-or-later
// Which part of a formula Evaluate Formula works out next (eval_steps.h, M104,
// D-121): a walk in evaluation order that stops at the first part not yet a
// value, with the real evaluator's laziness for IF, IFS, IFERROR, IFNA, CHOOSE
// and SWITCH (only the argument they return), LET's names bound in turn, and
// a LAMBDA definition or a range operator as one part.

#include "eval_steps_internal.h"

#include "eval_lambda.h"
#include "sheet.h"

namespace QindaOffice::Calc::Steps {

namespace {

bool isLiteral(const NodePtr &node)
{
    switch (node->kind) {
    case Node::Kind::Number:
    case Node::Kind::Text:
    case Node::Kind::Bool:
    case Node::Kind::Error:
    case Node::Kind::Array:
    case Node::Kind::Missing:
        return true;
    default:
        return false;
    }
}

// ---- finding the next step -------------------------------------------------

struct Finder {
    const Workbook &book;
    qint32 sheet;
    CellAddr at;
    bool dynamic;
    const QHash<const Node *, Arg> &done;

    EvalContext context(const QHash<QString, Arg> &locals) const
    {
        EvalContext ctx{&book, sheet, at};
        ctx.mode = dynamic ? ArrayMode::Dynamic : ArrayMode::Legacy;
        ctx.locals = locals;
        return ctx;
    }
    // The value of a part that is a value already: worked out, or a constant.
    Arg valueOfPart(const NodePtr &node, const QHash<QString, Arg> &locals) const
    {
        if (const auto found = done.constFind(node.get()); found != done.constEnd()) {
            return found.value();
        }
        EvalContext ctx = context(locals);
        return evalArg(node, ctx);
    }
    bool settled(const NodePtr &node) const { return !node || isLiteral(node) || done.contains(node.get()); }

    // true when a step is left in `node`'s subtree (stored in *out).
    bool descend(const NodePtr &node, bool scalar, const QHash<QString, Arg> &locals, Next *out) const
    {
        if (settled(node)) {
            return false;
        }
        switch (node->kind) {
        case Node::Kind::Ref:
        case Node::Kind::StructRef:
        case Node::Kind::Name:
            *out = {node, locals, scalar};
            return true;
        case Node::Kind::Unary:
            if (descend(node->left, scalar, locals, out)) {
                return true;
            }
            *out = {node, locals, scalar};
            return true;
        case Node::Kind::Binary:
            if (node->op != Op::Range && node->op != Op::Union && node->op != Op::Intersect) {
                if (descend(node->left, scalar, locals, out) || descend(node->right, scalar, locals, out)) {
                    return true;
                }
            }
            *out = {node, locals, scalar};
            return true;
        case Node::Kind::Call:
            return descendCall(node, scalar, locals, out);
        default:
            return false;
        }
    }

    bool allArguments(const NodePtr &node, const QHash<QString, Arg> &locals, Next *out, qsizetype from = 0) const
    {
        for (qsizetype i = from; i < node->args.size(); ++i) {
            if (descend(node->args.at(i), false, locals, out)) {
                return true;
            }
        }
        return false;
    }

    bool descendCall(const NodePtr &node, bool scalar, const QHash<QString, Arg> &locals, Next *out) const
    {
        const QString &name = node->text;
        const qsizetype count = node->args.size();
        const auto self = [&] {
            *out = {node, locals, scalar};
            return true;
        };
        if (name.compare(QLatin1String("LET"), Qt::CaseInsensitive) == 0 && count >= 3 && count % 2 == 1) {
            QHash<QString, Arg> scope = locals;
            for (qsizetype i = 0; i + 1 < count; i += 2) {
                const NodePtr &value = node->args.at(i + 1);
                if (descend(value, false, scope, out)) {
                    return true;
                }
                if (node->args.at(i) && node->args.at(i)->kind == Node::Kind::Name) {
                    scope.insert(node->args.at(i)->text.toUpper(), valueOfPart(value, scope));
                }
            }
            if (descend(node->args.last(), false, scope, out)) {
                return true;
            }
            return self();
        }
        if (isLambdaCall(node)) {
            return self(); // a LAMBDA definition is one part
        }
        if (name == kInvokeName) {
            return allArguments(node, locals, out, 1) || self(); // the callee is not stepped
        }
        if (name == QLatin1String("IF") && (count == 2 || count == 3)) {
            return lazy(node, locals, out, [&](Next *o) {
                if (descend(node->args.at(0), false, locals, o)) {
                    return true;
                }
                Value condition;
                if (!oneValue(valueOfPart(node->args.at(0), locals), book, &condition)) {
                    return allArguments(node, locals, o, 1); // an array: every branch is worked out
                }
                const auto truth = isErr(condition) ? std::nullopt : toBool(condition);
                if (!truth.has_value()) {
                    return false; // the call itself gives the error
                }
                return *truth ? descend(node->args.at(1), false, locals, o)
                              : (count > 2 && descend(node->args.at(2), false, locals, o));
            }, scalar);
        }
        if ((name == QLatin1String("IFERROR") || name == QLatin1String("IFNA")) && count == 2) {
            return lazy(node, locals, out, [&](Next *o) {
                if (descend(node->args.at(0), false, locals, o)) {
                    return true;
                }
                Value value;
                if (!oneValue(valueOfPart(node->args.at(0), locals), book, &value)) {
                    return allArguments(node, locals, o, 1);
                }
                const bool caught = name == QLatin1String("IFNA") ? (std::holds_alternative<Err>(value) && std::get<Err>(value) == Err::NA)
                                                                  : isErr(value);
                return caught && descend(node->args.at(1), false, locals, o);
            }, scalar);
        }
        if (name == QLatin1String("IFS") && count >= 2) {
            return lazy(node, locals, out, [&](Next *o) {
                for (qsizetype i = 0; i + 1 < count; i += 2) {
                    if (descend(node->args.at(i), false, locals, o)) {
                        return true;
                    }
                    Value condition;
                    if (!oneValue(valueOfPart(node->args.at(i), locals), book, &condition)) {
                        return allArguments(node, locals, o, i + 1);
                    }
                    const auto truth = toBool(condition);
                    if (truth.has_value() && *truth) {
                        return descend(node->args.at(i + 1), false, locals, o);
                    }
                }
                return false;
            }, scalar);
        }
        if (name == QLatin1String("CHOOSE") && count >= 2) {
            return lazy(node, locals, out, [&](Next *o) {
                if (descend(node->args.at(0), false, locals, o)) {
                    return true;
                }
                Value selector;
                if (!oneValue(valueOfPart(node->args.at(0), locals), book, &selector)) {
                    return allArguments(node, locals, o, 1);
                }
                const auto index = toNumber(selector);
                return index.has_value() && int(*index) >= 1 && int(*index) <= count - 1
                    && descend(node->args.at(int(*index)), false, locals, o);
            }, scalar);
        }
        if (name == QLatin1String("SWITCH") && count >= 3) {
            return lazy(node, locals, out, [&](Next *o) {
                if (descend(node->args.at(0), false, locals, o)) {
                    return true;
                }
                Value target;
                if (!oneValue(valueOfPart(node->args.at(0), locals), book, &target) || isErr(target)) {
                    return allArguments(node, locals, o, 1);
                }
                for (qsizetype i = 1; i + 1 < count; i += 2) {
                    if (descend(node->args.at(i), false, locals, o)) {
                        return true;
                    }
                    Value candidate;
                    if (!oneValue(valueOfPart(node->args.at(i), locals), book, &candidate)) {
                        return allArguments(node, locals, o, i + 1);
                    }
                    if (compareValues(target, candidate) == 0) {
                        return descend(node->args.at(i + 1), false, locals, o);
                    }
                }
                return (count - 1) % 2 == 1 && descend(node->args.last(), false, locals, o);
            }, scalar);
        }
        // An ordinary function: every argument, left to right — except the
        // ones it takes as references, which are not worked out on their own.
        const auto spec = functionRegistry().constFind(name.toUpper());
        const bool references = spec != functionRegistry().constEnd() && spec->preserveRefArgs;
        for (qsizetype i = 0; i < count; ++i) {
            const NodePtr &arg = node->args.at(i);
            if (references && arg && (arg->kind == Node::Kind::Ref || arg->kind == Node::Kind::StructRef)) {
                continue;
            }
            if (descend(arg, false, locals, out)) {
                return true;
            }
        }
        return self();
    }

    template<typename Branch>
    bool lazy(const NodePtr &node, const QHash<QString, Arg> &locals, Next *out, Branch branch, bool scalar) const
    {
        if (branch(out)) {
            return true;
        }
        *out = {node, locals, scalar};
        return true;
    }
};

} // namespace

bool nextStep(const Workbook &book, const NodePtr &root, qint32 sheet, const CellAddr &at, bool dynamic,
              const QHash<const Node *, Arg> &done, Next *out)
{
    const Finder finder{book, sheet, at, dynamic, done};
    return finder.descend(root, true, {}, out);
}

} // namespace QindaOffice::Calc::Steps
