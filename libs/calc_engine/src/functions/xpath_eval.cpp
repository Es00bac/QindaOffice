// SPDX-License-Identifier: GPL-3.0-or-later
// The XPath 1.0 evaluator behind FILTERXML (xpath.h, M102, D-118). The rules
// are the recommendation's: string-values, number() and boolean()
// conversions (section 4), comparisons with node-sets (3.4), positions in
// reverse for reverse axes, results of a step in document order.

#include "xpath.h"
#include "xpath_ast.h"

#include <QRegularExpression>
#include <QSet>

#include <algorithm>
#include <cmath>
#include <limits>

namespace QindaOffice::Calc::Xml {

namespace {

constexpr qsizetype kMaxNodeSet = 200000;

struct Context {
    Node *node = nullptr;
    qsizetype position = 1;
    qsizetype size = 1;
};

class Evaluator {
public:
    explicit Evaluator(Document &document)
        : m_document(document)
    {
    }

    bool failed() const { return !m_error.isEmpty(); }
    QString error() const { return m_error; }

    Value eval(const Expr &expr, const Context &ctx);

private:
    Document &m_document;
    QString m_error;
    int m_steps = 0;

    Value fail(const QString &why)
    {
        if (m_error.isEmpty()) {
            m_error = why;
        }
        return {};
    }

    static Value number(double n)
    {
        Value v;
        v.type = Value::Type::Number;
        v.number = n;
        return v;
    }
    static Value string(const QString &s)
    {
        Value v;
        v.type = Value::Type::String;
        v.text = s;
        return v;
    }
    static Value boolean(bool b)
    {
        Value v;
        v.type = Value::Type::Boolean;
        v.boolean = b;
        return v;
    }
    static Value nodeSet(QVector<Node *> nodes)
    {
        std::sort(nodes.begin(), nodes.end(), [](const Node *a, const Node *b) { return a->order < b->order; });
        nodes.erase(std::unique(nodes.begin(), nodes.end()), nodes.end());
        Value v;
        v.nodes = std::move(nodes);
        return v;
    }

    static double parseNumber(const QString &text)
    {
        const QString t = text.trimmed();
        static const QRegularExpression kNumber(QStringLiteral("^-?(\\d+(\\.\\d*)?|\\.\\d+)$"));
        return kNumber.match(t).hasMatch() ? t.toDouble() : std::numeric_limits<double>::quiet_NaN();
    }

    // XPath 1.0's number-to-string: no exponent, no trailing zeros.
    static QString numberText(double n)
    {
        if (std::isnan(n)) {
            return QStringLiteral("NaN");
        }
        if (std::isinf(n)) {
            return n > 0 ? QStringLiteral("Infinity") : QStringLiteral("-Infinity");
        }
        QString text = QString::number(n, 'f', n == std::floor(n) ? 0 : 15);
        if (text.contains(QLatin1Char('.'))) {
            while (text.endsWith(QLatin1Char('0'))) {
                text.chop(1);
            }
            if (text.endsWith(QLatin1Char('.'))) {
                text.chop(1);
            }
        }
        return text == QLatin1String("-0") ? QStringLiteral("0") : text;
    }

    static QString stringOf(const Value &v)
    {
        switch (v.type) {
        case Value::Type::NodeSet: return v.nodes.isEmpty() ? QString() : v.nodes.first()->stringValue();
        case Value::Type::Number: return numberText(v.number);
        case Value::Type::String: return v.text;
        case Value::Type::Boolean: return v.boolean ? QStringLiteral("true") : QStringLiteral("false");
        }
        return {};
    }
    static double numberOf(const Value &v)
    {
        switch (v.type) {
        case Value::Type::Number: return v.number;
        case Value::Type::Boolean: return v.boolean ? 1 : 0;
        default: return parseNumber(stringOf(v));
        }
    }
    static bool booleanOf(const Value &v)
    {
        switch (v.type) {
        case Value::Type::NodeSet: return !v.nodes.isEmpty();
        case Value::Type::Number: return v.number != 0 && !std::isnan(v.number);
        case Value::Type::String: return !v.text.isEmpty();
        case Value::Type::Boolean: return v.boolean;
        }
        return false;
    }

    static bool compareNumbers(const QString &op, double a, double b)
    {
        if (op == QLatin1String("=")) return a == b;
        if (op == QLatin1String("!=")) return a != b;
        if (op == QLatin1String("<")) return a < b;
        if (op == QLatin1String("<=")) return a <= b;
        if (op == QLatin1String(">")) return a > b;
        return a >= b;
    }
    // Two atomic values (section 3.4).
    static bool compareAtoms(const QString &op, const Value &a, const Value &b)
    {
        const bool equality = op == QLatin1String("=") || op == QLatin1String("!=");
        if (equality && (a.type == Value::Type::Boolean || b.type == Value::Type::Boolean)) {
            return compareNumbers(op, booleanOf(a) ? 1 : 0, booleanOf(b) ? 1 : 0);
        }
        if (!equality || a.type == Value::Type::Number || b.type == Value::Type::Number) {
            return compareNumbers(op, numberOf(a), numberOf(b));
        }
        const bool same = stringOf(a) == stringOf(b);
        return op == QLatin1String("=") ? same : !same;
    }
    static Value fromNode(const Node *node)
    {
        return string(node->stringValue());
    }
    static bool compare(const QString &op, const Value &a, const Value &b)
    {
        const bool aSet = a.type == Value::Type::NodeSet;
        const bool bSet = b.type == Value::Type::NodeSet;
        if (aSet && bSet) {
            for (const Node *x : a.nodes) {
                for (const Node *y : b.nodes) {
                    if (compareAtoms(op, fromNode(x), fromNode(y))) return true;
                }
            }
            return false;
        }
        if (aSet || bSet) {
            const Value &set = aSet ? a : b;
            const Value &other = aSet ? b : a;
            if (other.type == Value::Type::Boolean) {
                return aSet ? compareAtoms(op, boolean(booleanOf(set)), other) : compareAtoms(op, other, boolean(booleanOf(set)));
            }
            for (const Node *node : set.nodes) {
                if (aSet ? compareAtoms(op, fromNode(node), other) : compareAtoms(op, other, fromNode(node))) return true;
            }
            return false;
        }
        return compareAtoms(op, a, b);
    }

    // ---- axes and steps ----

    static bool matches(const Node *node, const Step &step)
    {
        const bool attribute = step.axis == Step::Axis::Attribute;
        switch (step.test) {
        case Step::Test::AnyNode: return true;
        case Step::Test::Nothing: return false;
        case Step::Test::Text: return node->kind == Node::Kind::Text;
        case Step::Test::AnyName: return node->kind == (attribute ? Node::Kind::Attribute : Node::Kind::Element);
        case Step::Test::Name: {
            if (node->kind != (attribute ? Node::Kind::Attribute : Node::Kind::Element)) return false;
            // No prefix: the name in no namespace; with one: the prefix as written.
            return step.name.contains(QLatin1Char(':')) ? node->name == step.name
                                                         : (node->name == step.name && node->uri.isEmpty());
        }
        }
        return false;
    }

    // The nodes on `axis` from `from`, in axis order (reverse axes: nearest first).
    QVector<Node *> axisNodes(Node *from, Step::Axis axis) const
    {
        QVector<Node *> out;
        const auto descendants = [&out](Node *root, bool self) {
            if (self) out.append(root);
            QVector<Node *> stack;
            for (qsizetype i = root->children.size(); i-- > 0;) stack.append(root->children.at(i));
            while (!stack.isEmpty()) {
                Node *node = stack.takeLast();
                out.append(node);
                for (qsizetype i = node->children.size(); i-- > 0;) stack.append(node->children.at(i));
            }
        };
        switch (axis) {
        case Step::Axis::Child: out = from->children; break;
        case Step::Axis::Descendant: descendants(from, false); break;
        case Step::Axis::DescendantOrSelf: descendants(from, true); break;
        case Step::Axis::Self: out.append(from); break;
        case Step::Axis::Attribute: out = from->attributes; break;
        case Step::Axis::Parent:
            if (from->parent) out.append(from->parent);
            break;
        case Step::Axis::Ancestor:
        case Step::Axis::AncestorOrSelf:
            if (axis == Step::Axis::AncestorOrSelf) out.append(from);
            for (Node *p = from->parent; p; p = p->parent) out.append(p);
            break;
        case Step::Axis::FollowingSibling:
        case Step::Axis::PrecedingSibling: {
            if (!from->parent || from->kind == Node::Kind::Attribute) break;
            const QVector<Node *> &siblings = from->parent->children;
            const qsizetype at = siblings.indexOf(from);
            if (axis == Step::Axis::FollowingSibling) {
                for (qsizetype i = at + 1; i < siblings.size(); ++i) out.append(siblings.at(i));
            } else {
                for (qsizetype i = at - 1; i >= 0; --i) out.append(siblings.at(i));
            }
            break;
        }
        case Step::Axis::Following:
        case Step::Axis::Preceding: {
            const auto &all = m_document.nodes();
            if (axis == Step::Axis::Following) {
                for (qsizetype i = from->last + 1; i < qsizetype(all.size()); ++i) {
                    if (all[i]->kind != Node::Kind::Attribute) out.append(all[i].get());
                }
            } else {
                QSet<const Node *> ancestors;
                for (Node *p = from->parent; p; p = p->parent) ancestors.insert(p);
                for (qsizetype i = from->order - 1; i > 0; --i) {
                    Node *n = all[i].get();
                    if (n->kind != Node::Kind::Attribute && !ancestors.contains(n)) out.append(n);
                }
            }
            break;
        }
        }
        return out;
    }

    // Keeps the nodes of `list` the predicates accept (positions in list order).
    QVector<Node *> filterBy(const QVector<Node *> &list, const QVector<ExprPtr> &predicates)
    {
        QVector<Node *> current = list;
        for (const ExprPtr &predicate : predicates) {
            QVector<Node *> kept;
            for (qsizetype i = 0; i < current.size(); ++i) {
                const Value result = eval(*predicate, {current.at(i), i + 1, current.size()});
                const bool keep = result.type == Value::Type::Number ? result.number == double(i + 1) : booleanOf(result);
                if (keep) kept.append(current.at(i));
                if (failed()) return {};
            }
            current = kept;
        }
        return current;
    }

    QVector<Node *> applyStep(const QVector<Node *> &from, const Step &step)
    {
        QVector<Node *> out;
        for (Node *node : from) {
            QVector<Node *> candidates;
            for (Node *candidate : axisNodes(node, step.axis)) {
                if (matches(candidate, step)) candidates.append(candidate);
            }
            out += filterBy(candidates, step.predicates);
            if (out.size() > kMaxNodeSet || ++m_steps > 2000000) {
                fail(QStringLiteral("too much"));
                return {};
            }
        }
        return nodeSet(out).nodes;
    }

    Value call(const Expr &expr, const Context &ctx);
};

Value Evaluator::call(const Expr &expr, const Context &ctx)
{
    const QString &name = expr.text;
    const qsizetype n = expr.args.size();
    const auto arg = [&](qsizetype i) { return eval(*expr.args.at(i), ctx); };
    const auto needs = [&](qsizetype lo, qsizetype hi) { return n >= lo && n <= hi; };
    // The string / number argument, or the context node's when there is none.
    const auto stringArg = [&](qsizetype i) { return n > i ? stringOf(arg(i)) : ctx.node->stringValue(); };
    const auto nodeArg = [&]() -> Node * {
        if (n == 0) return ctx.node;
        const Value v = arg(0);
        return v.type == Value::Type::NodeSet && !v.nodes.isEmpty() ? v.nodes.first() : nullptr;
    };
    if (name == QLatin1String("last") && n == 0) return number(double(ctx.size));
    if (name == QLatin1String("position") && n == 0) return number(double(ctx.position));
    if (name == QLatin1String("count") && n == 1) {
        const Value v = arg(0);
        return v.type == Value::Type::NodeSet ? number(double(v.nodes.size())) : fail(QStringLiteral("count of a non-node-set"));
    }
    if ((name == QLatin1String("local-name") || name == QLatin1String("name") || name == QLatin1String("namespace-uri")) && needs(0, 1)) {
        const Node *node = nodeArg();
        if (!node || (node->kind != Node::Kind::Element && node->kind != Node::Kind::Attribute)) return string(QString());
        return string(name == QLatin1String("local-name") ? node->localName() : (name == QLatin1String("name") ? node->name : node->uri));
    }
    if (name == QLatin1String("string") && needs(0, 1)) return string(stringArg(0));
    if (name == QLatin1String("concat") && n >= 2) {
        QString out;
        for (qsizetype i = 0; i < n; ++i) out += stringOf(arg(i));
        return string(out);
    }
    if (name == QLatin1String("starts-with") && n == 2) return boolean(stringOf(arg(0)).startsWith(stringOf(arg(1))));
    if (name == QLatin1String("contains") && n == 2) return boolean(stringOf(arg(0)).contains(stringOf(arg(1))));
    if (name == QLatin1String("substring-before") && n == 2) {
        const QString s = stringOf(arg(0));
        const qsizetype at = s.indexOf(stringOf(arg(1)));
        return string(at < 0 ? QString() : s.left(at));
    }
    if (name == QLatin1String("substring-after") && n == 2) {
        const QString s = stringOf(arg(0));
        const QString t = stringOf(arg(1));
        const qsizetype at = s.indexOf(t);
        return string(at < 0 ? QString() : s.mid(at + t.size()));
    }
    if (name == QLatin1String("substring") && needs(2, 3)) {
        const QString s = stringOf(arg(0));
        const double start = std::floor(numberOf(arg(1)) + 0.5);
        const double length = n == 3 ? std::floor(numberOf(arg(2)) + 0.5) : std::numeric_limits<double>::infinity();
        QString out;
        for (qsizetype i = 0; i < s.size(); ++i) {
            const double position = double(i + 1);
            if (position >= start && position < start + length) out.append(s.at(i));
        }
        return string(out);
    }
    if (name == QLatin1String("string-length") && needs(0, 1)) return number(double(stringArg(0).size()));
    if (name == QLatin1String("normalize-space") && needs(0, 1)) return string(stringArg(0).simplified());
    if (name == QLatin1String("translate") && n == 3) {
        const QString s = stringOf(arg(0));
        const QString from = stringOf(arg(1));
        const QString to = stringOf(arg(2));
        QString out;
        for (const QChar c : s) {
            const qsizetype at = from.indexOf(c);
            if (at < 0) out.append(c);
            else if (at < to.size()) out.append(to.at(at));
        }
        return string(out);
    }
    if (name == QLatin1String("boolean") && n == 1) return boolean(booleanOf(arg(0)));
    if (name == QLatin1String("not") && n == 1) return boolean(!booleanOf(arg(0)));
    if (name == QLatin1String("true") && n == 0) return boolean(true);
    if (name == QLatin1String("false") && n == 0) return boolean(false);
    if (name == QLatin1String("number") && needs(0, 1)) return number(n == 0 ? parseNumber(ctx.node->stringValue()) : numberOf(arg(0)));
    if (name == QLatin1String("sum") && n == 1) {
        const Value v = arg(0);
        if (v.type != Value::Type::NodeSet) return fail(QStringLiteral("sum of a non-node-set"));
        double total = 0;
        for (const Node *node : v.nodes) total += parseNumber(node->stringValue());
        return number(total);
    }
    if (name == QLatin1String("floor") && n == 1) return number(std::floor(numberOf(arg(0))));
    if (name == QLatin1String("ceiling") && n == 1) return number(std::ceil(numberOf(arg(0))));
    if (name == QLatin1String("round") && n == 1) return number(std::floor(numberOf(arg(0)) + 0.5));
    return fail(QStringLiteral("function not covered: ") + name);
}

Value Evaluator::eval(const Expr &expr, const Context &ctx)
{
    if (failed()) {
        return {};
    }
    switch (expr.kind) {
    case Expr::Kind::Number: return number(expr.number);
    case Expr::Kind::Literal: return string(expr.text);
    case Expr::Kind::Or: return boolean(booleanOf(eval(*expr.args.at(0), ctx)) || booleanOf(eval(*expr.args.at(1), ctx)));
    case Expr::Kind::And: return boolean(booleanOf(eval(*expr.args.at(0), ctx)) && booleanOf(eval(*expr.args.at(1), ctx)));
    case Expr::Kind::Compare: {
        const Value a = eval(*expr.args.at(0), ctx);
        const Value b = eval(*expr.args.at(1), ctx);
        return boolean(compare(expr.text, a, b));
    }
    case Expr::Kind::Add: return number(numberOf(eval(*expr.args.at(0), ctx)) + numberOf(eval(*expr.args.at(1), ctx)));
    case Expr::Kind::Sub: return number(numberOf(eval(*expr.args.at(0), ctx)) - numberOf(eval(*expr.args.at(1), ctx)));
    case Expr::Kind::Mul: return number(numberOf(eval(*expr.args.at(0), ctx)) * numberOf(eval(*expr.args.at(1), ctx)));
    case Expr::Kind::Div: return number(numberOf(eval(*expr.args.at(0), ctx)) / numberOf(eval(*expr.args.at(1), ctx)));
    case Expr::Kind::Mod: return number(std::fmod(numberOf(eval(*expr.args.at(0), ctx)), numberOf(eval(*expr.args.at(1), ctx))));
    case Expr::Kind::Negate: return number(-numberOf(eval(*expr.args.at(0), ctx)));
    case Expr::Kind::Union: {
        const Value a = eval(*expr.args.at(0), ctx);
        const Value b = eval(*expr.args.at(1), ctx);
        if (a.type != Value::Type::NodeSet || b.type != Value::Type::NodeSet) return fail(QStringLiteral("union of non-node-sets"));
        return nodeSet(a.nodes + b.nodes);
    }
    case Expr::Kind::Call: return call(expr, ctx);
    case Expr::Kind::Path: {
        QVector<Node *> current;
        if (!expr.args.isEmpty()) {
            const Value start = eval(*expr.args.first(), ctx);
            if (start.type != Value::Type::NodeSet) return fail(QStringLiteral("a path from a non-node-set"));
            current = filterBy(start.nodes, expr.filters);
        } else {
            current = {expr.absolute ? m_document.root() : ctx.node};
        }
        for (const Step &step : expr.steps) {
            current = applyStep(current, step);
            if (failed()) return {};
        }
        return nodeSet(current);
    }
    }
    return {};
}

} // namespace

bool evaluate(Document &document, const QString &expression, Value *out, QString *error)
{
    const ExprPtr expr = parseXPath(expression, error);
    if (!expr) {
        return false;
    }
    Evaluator evaluator(document);
    // The context is the document: a relative path starts at the root.
    *out = evaluator.eval(*expr, {document.root(), 1, 1});
    if (evaluator.failed()) {
        *error = evaluator.error();
        return false;
    }
    return true;
}

} // namespace QindaOffice::Calc::Xml
