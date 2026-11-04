// SPDX-License-Identifier: GPL-3.0-or-later
// The VBA parser: expressions (vba_parser.h). Precedence, lowest first:
// Imp, Eqv, Xor, Or, And, Not, comparisons (= <> < > <= >= Like Is), &,
// + -, Mod, \, * /, unary -, ^ — VBA's order (unary minus binds looser than
// ^, so -2^2 is -4; Not binds looser than comparisons).

#include "vba_parser_p.h"

namespace QindaOffice::Vba::Detail {
namespace {

struct BinaryOp {
    Expr::Op op;
    int prec;
};

ExprPtr makeExpr(Expr::Kind kind, int line)
{
    auto e = std::make_shared<Expr>();
    e->kind = kind;
    e->line = line;
    return e;
}

} // namespace

ExprPtr Parser::parseExpr(int minPrec)
{
    ExprPtr left = parseUnary();
    while (true) {
        const Tok &t = peek();
        if (t.eol) return left;
        BinaryOp op{Expr::Op::None, -1};
        const QString text = t.token.type == Token::Type::Op ? t.token.text
                           : (t.token.type == Token::Type::Ident && t.token.suffix.isNull() ? t.token.key : QString());
        if (text == QLatin1String("IMP")) op = {Expr::Op::Imp, 1};
        else if (text == QLatin1String("EQV")) op = {Expr::Op::Eqv, 2};
        else if (text == QLatin1String("XOR")) op = {Expr::Op::Xor, 3};
        else if (text == QLatin1String("OR")) op = {Expr::Op::Or, 4};
        else if (text == QLatin1String("AND")) op = {Expr::Op::And, 5};
        else if (text == QLatin1String("=")) op = {Expr::Op::Eq, 7};
        else if (text == QLatin1String("<>")) op = {Expr::Op::Ne, 7};
        else if (text == QLatin1String("<")) op = {Expr::Op::Lt, 7};
        else if (text == QLatin1String(">")) op = {Expr::Op::Gt, 7};
        else if (text == QLatin1String("<=")) op = {Expr::Op::Le, 7};
        else if (text == QLatin1String(">=")) op = {Expr::Op::Ge, 7};
        else if (text == QLatin1String("LIKE")) op = {Expr::Op::Like, 7};
        else if (text == QLatin1String("IS")) op = {Expr::Op::Is, 7};
        else if (text == QLatin1String("&")) op = {Expr::Op::Concat, 8};
        else if (text == QLatin1String("+")) op = {Expr::Op::Add, 9};
        else if (text == QLatin1String("-")) op = {Expr::Op::Sub, 9};
        else if (text == QLatin1String("MOD")) op = {Expr::Op::Mod, 10};
        else if (text == QLatin1String("\\")) op = {Expr::Op::IntDiv, 11};
        else if (text == QLatin1String("*")) op = {Expr::Op::Mul, 12};
        else if (text == QLatin1String("/")) op = {Expr::Op::Div, 12};
        else if (text == QLatin1String("^")) op = {Expr::Op::Pow, 14};
        if (op.prec < 0 || op.prec < minPrec) return left;
        const int at = t.line;
        advance();
        ExprPtr e = makeExpr(Expr::Kind::Binary, at);
        e->op = op.op;
        e->base = left;
        e->right = parseExpr(op.prec + 1);
        left = e;
    }
}

ExprPtr Parser::parseUnary()
{
    const int at = line();
    if (acceptKey("NOT")) {
        ExprPtr e = makeExpr(Expr::Kind::Unary, at);
        e->op = Expr::Op::Not;
        e->base = parseExpr(7);
        return e;
    }
    if (acceptOp("-")) {
        ExprPtr e = makeExpr(Expr::Kind::Unary, at);
        e->op = Expr::Op::Neg;
        e->base = parseExpr(14);
        return e;
    }
    if (acceptOp("+")) return parseExpr(14);
    return parsePostfix(parsePrimary(), false);
}

ExprPtr Parser::parsePrimary()
{
    const Tok &t = peek();
    const int at = t.line;
    if (t.eol) fail(QStringLiteral("Expected: expression"));
    switch (t.token.type) {
    case Token::Type::Number:
    case Token::Type::String:
    case Token::Type::Date: {
        ExprPtr e = makeExpr(Expr::Kind::Literal, at);
        e->literal = t.token.value;
        advance();
        return e;
    }
    case Token::Type::Op: {
        if (acceptOp("(")) {
            ExprPtr e = makeExpr(Expr::Kind::Paren, at);
            e->base = parseExpr();
            expectOp(")");
            return e;
        }
        if (isOp(".") || isOp("!")) { // inside With: .Value, !Name
            const bool bang = isOp("!");
            advance();
            ExprPtr with = makeExpr(Expr::Kind::WithDot, at);
            ExprPtr e = makeExpr(bang ? Expr::Kind::Bang : Expr::Kind::Member, at);
            e->base = with;
            e->name = identifier();
            e->key = e->name.toUpper();
            return e;
        }
        fail(QStringLiteral("Expected: expression"));
    }
    case Token::Type::Ident:
        break;
    }
    const QString key = t.token.suffix.isNull() ? t.token.key : QString();
    if (key == QLatin1String("TRUE") || key == QLatin1String("FALSE")) {
        ExprPtr e = makeExpr(Expr::Kind::Literal, at);
        e->literal = Value::boolean(key == QLatin1String("TRUE"));
        advance();
        return e;
    }
    if (key == QLatin1String("NOTHING") || key == QLatin1String("EMPTY") || key == QLatin1String("NULL")) {
        ExprPtr e = makeExpr(Expr::Kind::Literal, at);
        e->literal = key == QLatin1String("NOTHING") ? Value::object(nullptr) : key == QLatin1String("NULL") ? Value::null() : Value();
        advance();
        return e;
    }
    if (key == QLatin1String("ME")) {
        advance();
        return makeExpr(Expr::Kind::Me, at);
    }
    if (key == QLatin1String("NEW")) {
        advance();
        ExprPtr e = makeExpr(Expr::Kind::New, at);
        e->name = identifier();
        while (acceptOp(".")) e->name = identifier(); // New Scripting.Dictionary
        e->key = e->name.toUpper();
        return e;
    }
    if (key == QLatin1String("TYPEOF")) {
        advance();
        ExprPtr e = makeExpr(Expr::Kind::TypeOfIs, at);
        e->base = parsePostfix(parsePrimary(), false);
        expectKey("IS");
        e->name = identifier();
        while (acceptOp(".")) e->name = identifier();
        e->key = e->name.toUpper();
        return e;
    }
    if (key == QLatin1String("ADDRESSOF")) fail(QStringLiteral("AddressOf is not supported in QindaCalc macros"));
    ExprPtr e = makeExpr(Expr::Kind::Name, at);
    e->name = t.token.text;
    e->key = t.token.key;
    advance();
    return e;
}

ExprPtr Parser::parsePostfix(ExprPtr base, bool stopAtSpacedParen)
{
    while (true) {
        const Tok &t = peek();
        if (t.eol || t.token.type != Token::Type::Op) return base;
        if (t.token.text == QLatin1String("(")) {
            if (stopAtSpacedParen && t.token.spaceBefore) return base;
            advance();
            ExprPtr call = makeExpr(Expr::Kind::Call, t.line);
            call->base = base;
            call->args = parseArgs(")");
            base = call;
        } else if (t.token.text == QLatin1String(".") || t.token.text == QLatin1String("!")) {
            const bool bang = t.token.text == QLatin1String("!");
            advance();
            ExprPtr member = makeExpr(bang ? Expr::Kind::Bang : Expr::Kind::Member, t.line);
            member->base = base;
            member->name = identifier();
            member->key = member->name.toUpper();
            base = member;
        } else {
            return base;
        }
    }
}

ArgExpr Parser::parseArg()
{
    ArgExpr arg;
    if (peek().token.type == Token::Type::Ident && isOp(":=", 1)) {
        arg.name = peek().token.key;
        advance();
        advance();
    }
    acceptKey("BYVAL");
    arg.expr = parseExpr();
    return arg;
}

QList<ArgExpr> Parser::parseArgs(const char *close)
{
    QList<ArgExpr> args;
    if (acceptOp(close)) return args;
    while (true) {
        if (isOp(",")) {
            args.append(ArgExpr{}); // omitted
        } else if (isOp(close)) {
            args.append(ArgExpr{});
        } else {
            args.append(parseArg());
        }
        if (acceptOp(",")) continue;
        expectOp(close);
        return args;
    }
}

QList<ArgExpr> Parser::parseBareArgs()
{
    QList<ArgExpr> args;
    if (atStatementEnd()) return args;
    while (true) {
        if (isOp(",")) {
            args.append(ArgExpr{});
        } else if (atStatementEnd()) {
            args.append(ArgExpr{});
            return args;
        } else {
            args.append(parseArg());
        }
        if (!acceptOp(",")) return args;
    }
}

} // namespace QindaOffice::Vba::Detail
