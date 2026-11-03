// SPDX-License-Identifier: GPL-3.0-or-later
// The XPath 1.0 parser behind FILTERXML (xpath.h, M102, D-118): a tokenizer
// and a recursive-descent parser of the grammar in the XPath 1.0 recommendation
// (section 3, with the lexical disambiguation of section 3.7: a name is an
// operator only after something that can end an operand).

#include "xpath_ast.h"

#include <cmath>

namespace QindaOffice::Calc::Xml {

namespace {

constexpr int kMaxNesting = 48; // brackets / predicates / calls inside each other

struct Token {
    enum class Type { Number, Literal, Name, Op, End };
    Type type = Type::End;
    QString text;
    double number = 0;
};

bool isNameStart(QChar c)
{
    return c.isLetter() || c == QLatin1Char('_');
}

bool isNameChar(QChar c)
{
    return c.isLetterOrNumber() || c == QLatin1Char('_') || c == QLatin1Char('-') || c == QLatin1Char('.');
}

// Tokens, or an empty list with `error`.
QVector<Token> tokenize(const QString &text, QString *error)
{
    QVector<Token> out;
    qsizetype i = 0;
    while (i < text.size()) {
        const QChar c = text.at(i);
        if (c.isSpace()) {
            ++i;
            continue;
        }
        if (c == QLatin1Char('"') || c == QLatin1Char('\'')) {
            const qsizetype end = text.indexOf(c, i + 1);
            if (end < 0) {
                *error = QStringLiteral("unterminated string");
                return {};
            }
            out.append({Token::Type::Literal, text.mid(i + 1, end - i - 1), 0});
            i = end + 1;
        } else if (c.isDigit() || (c == QLatin1Char('.') && i + 1 < text.size() && text.at(i + 1).isDigit())) {
            qsizetype end = i;
            while (end < text.size() && (text.at(end).isDigit() || text.at(end) == QLatin1Char('.'))) {
                ++end;
            }
            bool ok = false;
            const double number = text.mid(i, end - i).toDouble(&ok);
            if (!ok) {
                *error = QStringLiteral("bad number");
                return {};
            }
            out.append({Token::Type::Number, QString(), number});
            i = end;
        } else if (isNameStart(c)) {
            qsizetype end = i;
            while (end < text.size() && (isNameChar(text.at(end)) || (text.at(end) == QLatin1Char(':') && end + 1 < text.size()
                                                                       && text.at(end + 1) != QLatin1Char(':')))) {
                ++end;
            }
            out.append({Token::Type::Name, text.mid(i, end - i), 0});
            i = end;
        } else {
            static const char *const kTwo[] = {"//", "::", "..", "!=", "<=", ">="};
            QString op(c);
            for (const char *two : kTwo) {
                if (text.mid(i, 2) == QLatin1String(two)) {
                    op = QString::fromLatin1(two);
                    break;
                }
            }
            if (!QStringLiteral("/()[]@.,|=<>+-*:!").contains(op.at(0))) {
                *error = QStringLiteral("unexpected character");
                return {};
            }
            out.append({Token::Type::Op, op, 0});
            i += op.size();
        }
    }
    out.append({Token::Type::End, QString(), 0});
    return out;
}

struct Parser {
    QVector<Token> tokens;
    qsizetype pos = 0;
    int depth = 0;
    QString error;

    const Token &peek(qsizetype ahead = 0) const { return tokens[qMin(pos + ahead, tokens.size() - 1)]; }
    const Token &take() { return tokens[qMin(pos++, tokens.size() - 1)]; }
    bool isOp(const char *op, qsizetype ahead = 0) const
    {
        return peek(ahead).type == Token::Type::Op && peek(ahead).text == QLatin1String(op);
    }
    // A name token that is the operator `word` (and/or/div/mod): only after an operand.
    bool isWordOp(const char *word) const
    {
        return peek().type == Token::Type::Name && peek().text == QLatin1String(word);
    }
    bool fail(const char *message)
    {
        if (error.isEmpty()) {
            error = QString::fromLatin1(message);
        }
        return false;
    }

    static ExprPtr make(Expr::Kind kind, QVector<ExprPtr> args = {}, const QString &text = {})
    {
        auto expr = std::make_shared<Expr>();
        expr->kind = kind;
        expr->args = std::move(args);
        expr->text = text;
        return expr;
    }

    ExprPtr parseOr()
    {
        ExprPtr left = parseAnd();
        while (left && isWordOp("or")) {
            take();
            ExprPtr right = parseAnd();
            left = right ? make(Expr::Kind::Or, {left, right}) : nullptr;
        }
        return left;
    }
    ExprPtr parseAnd()
    {
        ExprPtr left = parseEquality();
        while (left && isWordOp("and")) {
            take();
            ExprPtr right = parseEquality();
            left = right ? make(Expr::Kind::And, {left, right}) : nullptr;
        }
        return left;
    }
    ExprPtr parseEquality()
    {
        ExprPtr left = parseRelational();
        while (left && (isOp("=") || isOp("!="))) {
            const QString op = take().text;
            ExprPtr right = parseRelational();
            left = right ? make(Expr::Kind::Compare, {left, right}, op) : nullptr;
        }
        return left;
    }
    ExprPtr parseRelational()
    {
        ExprPtr left = parseAdditive();
        while (left && (isOp("<") || isOp(">") || isOp("<=") || isOp(">="))) {
            const QString op = take().text;
            ExprPtr right = parseAdditive();
            left = right ? make(Expr::Kind::Compare, {left, right}, op) : nullptr;
        }
        return left;
    }
    ExprPtr parseAdditive()
    {
        ExprPtr left = parseMultiplicative();
        while (left && (isOp("+") || isOp("-"))) {
            const bool plus = take().text == QLatin1String("+");
            ExprPtr right = parseMultiplicative();
            left = right ? make(plus ? Expr::Kind::Add : Expr::Kind::Sub, {left, right}) : nullptr;
        }
        return left;
    }
    ExprPtr parseMultiplicative()
    {
        ExprPtr left = parseUnary();
        while (left && (isOp("*") || isWordOp("div") || isWordOp("mod"))) {
            const QString op = take().text;
            ExprPtr right = parseUnary();
            const Expr::Kind kind = op == QLatin1String("*") ? Expr::Kind::Mul : (op == QLatin1String("div") ? Expr::Kind::Div : Expr::Kind::Mod);
            left = right ? make(kind, {left, right}) : nullptr;
        }
        return left;
    }
    ExprPtr parseUnary()
    {
        if (isOp("-")) {
            take();
            if (++depth > kMaxNesting) {
                fail("too deeply nested");
                return nullptr;
            }
            ExprPtr operand = parseUnary();
            --depth;
            return operand ? make(Expr::Kind::Negate, {operand}) : nullptr;
        }
        return parseUnion();
    }
    ExprPtr parseUnion()
    {
        ExprPtr left = parsePath();
        while (left && isOp("|")) {
            take();
            ExprPtr right = parsePath();
            left = right ? make(Expr::Kind::Union, {left, right}) : nullptr;
        }
        return left;
    }

    // [ predicates ] after a step or a primary expression.
    bool parsePredicates(QVector<ExprPtr> *into)
    {
        while (isOp("[")) {
            take();
            if (++depth > kMaxNesting) {
                return fail("too deeply nested");
            }
            ExprPtr predicate = parseOr();
            --depth;
            if (!predicate || !isOp("]")) {
                return fail("bad predicate");
            }
            take();
            into->append(predicate);
        }
        return true;
    }

    static bool axisFromName(const QString &name, Step::Axis *axis)
    {
        static const QList<QPair<QString, Step::Axis>> kAxes{
            {QStringLiteral("child"), Step::Axis::Child}, {QStringLiteral("descendant"), Step::Axis::Descendant},
            {QStringLiteral("descendant-or-self"), Step::Axis::DescendantOrSelf}, {QStringLiteral("parent"), Step::Axis::Parent},
            {QStringLiteral("ancestor"), Step::Axis::Ancestor}, {QStringLiteral("ancestor-or-self"), Step::Axis::AncestorOrSelf},
            {QStringLiteral("following-sibling"), Step::Axis::FollowingSibling},
            {QStringLiteral("preceding-sibling"), Step::Axis::PrecedingSibling},
            {QStringLiteral("following"), Step::Axis::Following}, {QStringLiteral("preceding"), Step::Axis::Preceding},
            {QStringLiteral("self"), Step::Axis::Self}, {QStringLiteral("attribute"), Step::Axis::Attribute}};
        for (const auto &[axisName, value] : kAxes) {
            if (axisName == name) {
                *axis = value;
                return true;
            }
        }
        return false;
    }

    bool parseStep(Step *step)
    {
        if (isOp(".")) {
            take();
            step->axis = Step::Axis::Self;
            return true;
        }
        if (isOp("..")) {
            take();
            step->axis = Step::Axis::Parent;
            return true;
        }
        if (isOp("@")) {
            take();
            step->axis = Step::Axis::Attribute;
        } else if (peek().type == Token::Type::Name && isOp("::", 1)) {
            if (!axisFromName(peek().text, &step->axis)) {
                return fail("axis not covered");
            }
            take();
            take();
        }
        // The node test.
        if (isOp("*")) {
            take();
            step->test = Step::Test::AnyName;
        } else if (peek().type == Token::Type::Name) {
            const QString name = take().text;
            if (isOp("(")) {
                take();
                if (!isOp(")")) {
                    return fail("node test takes no arguments");
                }
                take();
                if (name == QLatin1String("text")) {
                    step->test = Step::Test::Text;
                } else if (name == QLatin1String("node")) {
                    step->test = Step::Test::AnyNode;
                } else if (name == QLatin1String("comment") || name == QLatin1String("processing-instruction")) {
                    step->test = Step::Test::Nothing;
                } else {
                    return fail("unknown node test");
                }
            } else {
                step->test = Step::Test::Name;
                step->name = name;
            }
        } else {
            return fail("a step is missing");
        }
        return parsePredicates(&step->predicates);
    }

    static Step descendantOrSelf()
    {
        Step step;
        step.axis = Step::Axis::DescendantOrSelf;
        step.test = Step::Test::AnyNode;
        return step;
    }

    // steps after '/' or '//' (the leading separator is already taken; `deep` for //).
    bool parseSteps(Expr *path, bool deep)
    {
        while (true) {
            if (deep) {
                path->steps.append(descendantOrSelf());
            }
            Step step;
            if (!parseStep(&step)) {
                return false;
            }
            path->steps.append(step);
            if (isOp("/")) {
                take();
                deep = false;
            } else if (isOp("//")) {
                take();
                deep = true;
            } else {
                return true;
            }
        }
    }

    bool startsStep() const
    {
        if (isOp("@") || isOp(".") || isOp("..") || isOp("*")) {
            return true;
        }
        return peek().type == Token::Type::Name;
    }

    ExprPtr parsePrimary()
    {
        const Token &token = peek();
        if (token.type == Token::Type::Number) {
            auto expr = std::make_shared<Expr>();
            expr->kind = Expr::Kind::Number;
            expr->number = take().number;
            return expr;
        }
        if (token.type == Token::Type::Literal) {
            return make(Expr::Kind::Literal, {}, take().text);
        }
        if (isOp("(")) {
            take();
            if (++depth > kMaxNesting) {
                fail("too deeply nested");
                return nullptr;
            }
            ExprPtr inner = parseOr();
            --depth;
            if (!inner || !isOp(")")) {
                fail("missing )");
                return nullptr;
            }
            take();
            return inner;
        }
        // A function call: a name and '(' that is not a node test.
        const QString name = take().text;
        take(); // '('
        QVector<ExprPtr> args;
        if (++depth > kMaxNesting) {
            fail("too deeply nested");
            return nullptr;
        }
        if (!isOp(")")) {
            while (true) {
                ExprPtr arg = parseOr();
                if (!arg) {
                    return nullptr;
                }
                args.append(arg);
                if (isOp(",")) {
                    take();
                    continue;
                }
                break;
            }
        }
        --depth;
        if (!isOp(")")) {
            fail("missing )");
            return nullptr;
        }
        take();
        return make(Expr::Kind::Call, args, name);
    }

    ExprPtr parsePath()
    {
        auto path = std::make_shared<Expr>();
        path->kind = Expr::Kind::Path;
        const bool functionCall = peek().type == Token::Type::Name && isOp("(", 1) && peek().text != QLatin1String("text")
            && peek().text != QLatin1String("node") && peek().text != QLatin1String("comment")
            && peek().text != QLatin1String("processing-instruction");
        const bool filter = peek().type == Token::Type::Number || peek().type == Token::Type::Literal || isOp("(") || functionCall;
        if (filter) {
            ExprPtr primary = parsePrimary();
            if (!primary) {
                return nullptr;
            }
            QVector<ExprPtr> filters;
            if (!parsePredicates(&filters)) {
                return nullptr;
            }
            if (filters.isEmpty() && !isOp("/") && !isOp("//")) {
                return primary; // a plain value
            }
            path->args.append(primary);
            path->filters = filters;
            if (isOp("/") || isOp("//")) {
                const bool deep = take().text == QLatin1String("//");
                if (!parseSteps(path.get(), deep)) {
                    return nullptr;
                }
            }
            return path;
        }
        if (isOp("/") || isOp("//")) {
            path->absolute = true;
            const bool deep = take().text == QLatin1String("//");
            if (!deep && !startsStep()) {
                return path; // "/": the document itself
            }
            return parseSteps(path.get(), deep) ? path : nullptr;
        }
        return parseSteps(path.get(), false) ? path : nullptr;
    }
};

} // namespace

namespace {

// How deep the tree is, counted without recursing: a long chain of + or and
// is a deep left-leaning tree, and the evaluator recurses along it.
int treeDepth(const ExprPtr &root)
{
    int deepest = 0;
    QVector<QPair<const Expr *, int>> stack{{root.get(), 1}};
    while (!stack.isEmpty()) {
        const auto [expr, depth] = stack.takeLast();
        deepest = qMax(deepest, depth);
        for (const ExprPtr &arg : expr->args) {
            stack.append({arg.get(), depth + 1});
        }
        for (const ExprPtr &filter : expr->filters) {
            stack.append({filter.get(), depth + 1});
        }
        for (const Step &step : expr->steps) {
            for (const ExprPtr &predicate : step.predicates) {
                stack.append({predicate.get(), depth + 1});
            }
        }
    }
    return deepest;
}

constexpr int kMaxTreeDepth = 400;

} // namespace

ExprPtr parseXPath(const QString &expression, QString *error)
{
    Parser parser;
    parser.tokens = tokenize(expression, error);
    if (parser.tokens.isEmpty()) {
        return nullptr;
    }
    ExprPtr expr = parser.parseOr();
    if (!expr || parser.peek().type != Token::Type::End) {
        *error = parser.error.isEmpty() ? QStringLiteral("unexpected input") : parser.error;
        return nullptr;
    }
    if (treeDepth(expr) > kMaxTreeDepth) {
        *error = QStringLiteral("too long a chain of operators");
        return nullptr;
    }
    return expr;
}

} // namespace QindaOffice::Calc::Xml
