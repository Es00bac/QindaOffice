// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// The parsed form of an XPath expression (xpath.h); internal to the parser
// (xpath_parse.cpp) and the evaluator (xpath_eval.cpp).

#include <QString>
#include <QVector>

#include <memory>

namespace QindaOffice::Calc::Xml {

struct Expr;
using ExprPtr = std::shared_ptr<const Expr>;

struct Step {
    enum class Axis {
        Child, Descendant, DescendantOrSelf, Parent, Ancestor, AncestorOrSelf,
        FollowingSibling, PrecedingSibling, Following, Preceding, Self, Attribute
    };
    enum class Test { Name, AnyName, Text, AnyNode, Nothing };
    Axis axis = Axis::Child;
    Test test = Test::AnyNode;
    QString name; // Test::Name
    QVector<ExprPtr> predicates;
};

struct Expr {
    enum class Kind {
        Number, Literal, Path, Or, And, Compare, Add, Sub, Mul, Div, Mod, Negate, Union, Call
    };
    Kind kind = Kind::Number;
    double number = 0;
    QString text;            // Literal; Call: the function name; Compare: the operator
    QVector<ExprPtr> args;   // operands / call arguments / Path: the optional start expression
    // Path
    bool absolute = false;
    QVector<Step> steps;
    // Filter predicates on the start expression of a Path, (expr)[1]/x.
    QVector<ExprPtr> filters;
};

// Parses `expression`; null (with `error`) when it is not XPath 1.0 or uses
// something xpath.h lists as not covered.
[[nodiscard]] ExprPtr parseXPath(const QString &expression, QString *error);

} // namespace QindaOffice::Calc::Xml
