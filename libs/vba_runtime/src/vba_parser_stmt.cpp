// SPDX-License-Identifier: GPL-3.0-or-later
// The VBA parser: statements (vba_parser.h).

#include "vba_parser_p.h"

#include <QSet>

namespace QindaOffice::Vba::Detail {
namespace {

StmtPtr make(Stmt::Kind kind, int line)
{
    auto s = std::make_shared<Stmt>();
    s->kind = kind;
    s->line = line;
    return s;
}

// Statements VBA has for files, the shell and the keyboard: parsed so the
// module loads, refused when they run.
const QHash<QString, QString> &refusedStatements()
{
    static const QHash<QString, QString> refused = {
        {QStringLiteral("OPEN"), QStringLiteral("File access")}, {QStringLiteral("CLOSE"), QStringLiteral("File access")},
        {QStringLiteral("PRINT"), QStringLiteral("File access")}, {QStringLiteral("WRITE"), QStringLiteral("File access")},
        {QStringLiteral("INPUT"), QStringLiteral("File access")}, {QStringLiteral("LINE"), QStringLiteral("File access")},
        {QStringLiteral("GET"), QStringLiteral("File access")}, {QStringLiteral("PUT"), QStringLiteral("File access")},
        {QStringLiteral("SEEK"), QStringLiteral("File access")}, {QStringLiteral("LOCK"), QStringLiteral("File access")},
        {QStringLiteral("UNLOCK"), QStringLiteral("File access")}, {QStringLiteral("KILL"), QStringLiteral("File access (Kill)")},
        {QStringLiteral("MKDIR"), QStringLiteral("File access (MkDir)")}, {QStringLiteral("RMDIR"), QStringLiteral("File access (RmDir)")},
        {QStringLiteral("CHDIR"), QStringLiteral("File access (ChDir)")}, {QStringLiteral("CHDRIVE"), QStringLiteral("File access (ChDrive)")},
        {QStringLiteral("FILECOPY"), QStringLiteral("File access (FileCopy)")}, {QStringLiteral("RESET"), QStringLiteral("File access")},
        {QStringLiteral("SETATTR"), QStringLiteral("File access (SetAttr)")}, {QStringLiteral("SENDKEYS"), QStringLiteral("SendKeys")},
        {QStringLiteral("APPACTIVATE"), QStringLiteral("AppActivate")}, {QStringLiteral("GOSUB"), QStringLiteral("GoSub")},
        {QStringLiteral("RETURN"), QStringLiteral("GoSub … Return")}, {QStringLiteral("RAISEEVENT"), QStringLiteral("RaiseEvent")},
        {QStringLiteral("LSET"), QStringLiteral("LSet")}, {QStringLiteral("RSET"), QStringLiteral("RSet")},
        {QStringLiteral("SAVESETTING"), QStringLiteral("The registry (SaveSetting)")},
        {QStringLiteral("DELETESETTING"), QStringLiteral("The registry (DeleteSetting)")},
    };
    return refused;
}

} // namespace

StmtPtr Parser::refused(const QString &what)
{
    StmtPtr s = make(Stmt::Kind::Refused, line());
    s->refusal = what;
    while (!atStatementEnd()) advance();
    return s;
}

StmtList Parser::parseBlock(const Terminator &done)
{
    StmtList list;
    while (true) {
        skipSeparators();
        if (m_pos >= m_tokens.size() || done()) return list;
        // A label: an identifier followed by ':' (not ':=') or a line number,
        // at the start of a line.
        const Tok &t = peek();
        if (t.lineStart && t.token.type == Token::Type::Number) {
            StmtPtr label = make(Stmt::Kind::Label, t.line);
            label->label = t.token.text;
            advance();
            list.append(label);
            if (atStatementEnd()) continue;
        } else if (t.lineStart && t.token.type == Token::Type::Ident && t.token.suffix.isNull() && isOp(":", 1)
                   && !isKey("ELSE")) {
            StmtPtr label = make(Stmt::Kind::Label, t.line);
            label->label = t.token.key;
            advance();
            advance();
            list.append(label);
            continue;
        }
        if (done()) return list;
        list.append(parseStatement());
    }
}

StmtPtr Parser::parseStatement()
{
    const int at = line();
    const Tok &t = peek();
    if (t.token.type != Token::Type::Ident) {
        if (isOp(".") || isOp("!")) return parseAssignOrCall(false, false); // .Value = 1 inside With
        fail(QStringLiteral("Expected: statement"));
    }
    const QString key = t.token.suffix.isNull() ? t.token.key : QString();
    if (key == QLatin1String("DIM")) { advance(); return parseDim(false); }
    if (key == QLatin1String("STATIC")) { advance(); return parseDim(true); }
    if (key == QLatin1String("REDIM")) { advance(); return parseReDim(); }
    if (key == QLatin1String("CONST")) { advance(); return parseConst(); }
    if (key == QLatin1String("IF")) { advance(); return parseIf(); }
    if (key == QLatin1String("SELECT")) { advance(); return parseSelect(); }
    if (key == QLatin1String("FOR")) { advance(); return parseFor(); }
    if (key == QLatin1String("DO")) { advance(); return parseDo(); }
    if (key == QLatin1String("WHILE")) { advance(); return parseWhile(); }
    if (key == QLatin1String("WITH")) { advance(); return parseWith(); }
    if (key == QLatin1String("ON")) { advance(); return parseOnError(); }
    if (key == QLatin1String("SET")) { advance(); return parseAssignOrCall(true, false); }
    if (key == QLatin1String("LET")) { advance(); return parseAssignOrCall(false, false); }
    if (key == QLatin1String("CALL")) { advance(); return parseAssignOrCall(false, true); }
    if (key == QLatin1String("DEBUG") && isOp(".", 1)) return parseDebug();
    if (key == QLatin1String("EXIT")) {
        advance();
        StmtPtr s = make(Stmt::Kind::Exit, at);
        s->label = peek().token.key;
        if (!(isKey("SUB") || isKey("FUNCTION") || isKey("PROPERTY") || isKey("FOR") || isKey("DO")))
            fail(QStringLiteral("Expected: Do, For, Sub, Function or Property"));
        advance();
        return s;
    }
    if (key == QLatin1String("GOTO")) {
        advance();
        StmtPtr s = make(Stmt::Kind::GoTo, at);
        s->label = peek().token.type == Token::Type::Number ? peek().token.text : peek().token.key;
        advance();
        return s;
    }
    if (key == QLatin1String("RESUME")) {
        advance();
        StmtPtr s = make(Stmt::Kind::Resume, at);
        if (acceptKey("NEXT")) {
            s->mode = 1;
        } else if (!atStatementEnd()) {
            s->mode = 2;
            s->label = peek().token.type == Token::Type::Number ? peek().token.text : peek().token.key;
            if (s->label == QLatin1String("0")) s->mode = 0;
            advance();
        }
        return s;
    }
    if (key == QLatin1String("ERASE")) {
        advance();
        StmtPtr s = make(Stmt::Kind::Erase, at);
        do {
            VarDecl d;
            d.name = identifier();
            d.key = d.name.toUpper();
            s->decls.append(d);
        } while (acceptOp(","));
        return s;
    }
    if (key == QLatin1String("END") && (isOp(":", 1) || peek(1).eol)) { advance(); return make(Stmt::Kind::End, at); }
    if (key == QLatin1String("STOP") && (isOp(":", 1) || peek(1).eol)) { advance(); return make(Stmt::Kind::Stop, at); }
    if (key == QLatin1String("MID") || key == QLatin1String("MIDB")) {
        // Mid(s, 2, 1) = "x" (the Mid statement) versus a call of Mid.
        return refused(QStringLiteral("The Mid statement"));
    }
    if (const auto it = refusedStatements().constFind(key); it != refusedStatements().constEnd()) {
        // "Print" etc. are refused only where they begin a statement and
        // are not a call of the user's own procedure of that name.
        if (key != QLatin1String("LINE") || isKey("INPUT", 1)) return refused(it.value());
    }
    return parseAssignOrCall(false, false);
}

StmtPtr Parser::parseDim(bool isStatic)
{
    StmtPtr s = make(Stmt::Kind::Dim, line());
    s->isStatic = isStatic;
    do {
        acceptKey("WITHEVENTS");
        s->decls.append(parseVarDecl(true));
    } while (acceptOp(","));
    return s;
}

StmtPtr Parser::parseReDim()
{
    StmtPtr s = make(Stmt::Kind::ReDim, line());
    s->preserve = acceptKey("PRESERVE");
    do {
        VarDecl decl = parseVarDecl(true);
        if (decl.bounds.isEmpty()) fail(QStringLiteral("Expected: ("));
        s->decls.append(decl);
    } while (acceptOp(","));
    return s;
}

StmtPtr Parser::parseConst()
{
    StmtPtr s = make(Stmt::Kind::Const, line());
    do {
        VarDecl decl = parseVarDecl(false);
        expectOp("=");
        decl.value = parseExpr();
        s->decls.append(decl);
    } while (acceptOp(","));
    return s;
}

StmtPtr Parser::parseIf()
{
    StmtPtr s = make(Stmt::Kind::If, line());
    s->conditions.append(parseExpr());
    expectKey("THEN");
    if (!atLineEnd()) {
        // Single-line If: statements up to Else or the end of the line.
        StmtList then;
        if (peek().token.type == Token::Type::Number) { // If x Then 100
            StmtPtr go = make(Stmt::Kind::GoTo, line());
            go->label = peek().token.text;
            advance();
            then.append(go);
        }
        while (!atLineEnd() && !isKey("ELSE")) {
            if (acceptOp(":")) continue;
            then.append(parseStatement());
        }
        s->blocks.append(then);
        if (acceptKey("ELSE")) {
            StmtList otherwise;
            while (!atLineEnd()) {
                if (acceptOp(":")) continue;
                otherwise.append(parseStatement());
            }
            s->blocks.append(otherwise);
        }
        return s;
    }
    const auto done = [this] { return isKey("ELSEIF") || isKey("ELSE") || atEndKey("IF") || isKey("ENDIF"); };
    s->blocks.append(parseBlock(done));
    while (acceptKey("ELSEIF")) {
        s->conditions.append(parseExpr());
        expectKey("THEN");
        s->blocks.append(parseBlock(done));
    }
    if (acceptKey("ELSE")) s->blocks.append(parseBlock([this] { return atEndKey("IF") || isKey("ENDIF"); }));
    if (acceptKey("ENDIF")) return s;
    if (!atEndKey("IF")) fail(QStringLiteral("Block If without End If"));
    advance();
    advance();
    return s;
}

StmtPtr Parser::parseSelect()
{
    StmtPtr s = make(Stmt::Kind::Select, line());
    expectKey("CASE");
    s->value = parseExpr();
    skipSeparators();
    const auto done = [this] { return isKey("CASE") || atEndKey("SELECT"); };
    while (acceptKey("CASE")) {
        QList<CaseClause> clauses;
        if (!acceptKey("ELSE")) {
            do {
                CaseClause clause;
                if (acceptKey("IS")) {
                    clause.kind = CaseClause::Kind::Is;
                    static const QHash<QString, Expr::Op> ops = {
                        {QStringLiteral("="), Expr::Op::Eq}, {QStringLiteral("<>"), Expr::Op::Ne},
                        {QStringLiteral("<"), Expr::Op::Lt}, {QStringLiteral(">"), Expr::Op::Gt},
                        {QStringLiteral("<="), Expr::Op::Le}, {QStringLiteral(">="), Expr::Op::Ge}};
                    if (!ops.contains(peek().token.text)) fail(QStringLiteral("Expected: comparison operator"));
                    clause.op = ops.value(peek().token.text);
                    advance();
                    clause.first = parseExpr(8);
                } else {
                    clause.first = parseExpr();
                    if (acceptKey("TO")) {
                        clause.kind = CaseClause::Kind::Range;
                        clause.second = parseExpr();
                    }
                }
                clauses.append(clause);
            } while (acceptOp(","));
        }
        s->cases.append(clauses);
        s->blocks.append(parseBlock(done));
    }
    if (!atEndKey("SELECT")) fail(QStringLiteral("Select Case without End Select"));
    advance();
    advance();
    return s;
}

StmtPtr Parser::parseFor()
{
    const int at = line();
    const bool each = acceptKey("EACH");
    StmtPtr s = make(each ? Stmt::Kind::ForEach : Stmt::Kind::For, at);
    s->target = parsePostfix(parsePrimary(), false);
    if (each) {
        expectKey("IN");
        s->value = parseExpr();
    } else {
        expectOp("=");
        s->value = parseExpr();
        expectKey("TO");
        s->limit = parseExpr();
        if (acceptKey("STEP")) s->step = parseExpr();
    }
    s->body = parseBlock([this] { return isKey("NEXT"); });
    if (!acceptKey("NEXT")) fail(QStringLiteral("For without Next"));
    if (!atStatementEnd() && !isOp(",")) advance(); // Next i
    return s;
}

StmtPtr Parser::parseDo()
{
    StmtPtr s = make(Stmt::Kind::Do, line());
    if (isKey("WHILE") || isKey("UNTIL")) {
        s->until = isKey("UNTIL");
        advance();
        s->value = parseExpr();
        s->testFirst = true;
    }
    s->body = parseBlock([this] { return isKey("LOOP"); });
    if (!acceptKey("LOOP")) fail(QStringLiteral("Do without Loop"));
    if (isKey("WHILE") || isKey("UNTIL")) {
        if (s->value) fail(QStringLiteral("Do and Loop both have a condition"));
        s->until = isKey("UNTIL");
        advance();
        s->value = parseExpr();
        s->testFirst = false;
    }
    return s;
}

StmtPtr Parser::parseWhile()
{
    StmtPtr s = make(Stmt::Kind::While, line());
    s->value = parseExpr();
    s->body = parseBlock([this] { return isKey("WEND") || atEndKey("WHILE"); });
    if (acceptKey("WEND")) return s;
    if (!atEndKey("WHILE")) fail(QStringLiteral("While without Wend"));
    advance();
    advance();
    return s;
}

StmtPtr Parser::parseWith()
{
    StmtPtr s = make(Stmt::Kind::With, line());
    s->target = parseExpr();
    s->body = parseBlock([this] { return atEndKey("WITH"); });
    if (!atEndKey("WITH")) fail(QStringLiteral("Expected: End With"));
    advance();
    advance();
    return s;
}

StmtPtr Parser::parseOnError()
{
    if (!acceptKey("ERROR")) {
        // On x GoTo a, b (computed jumps) and On Local Error are rare.
        if (acceptKey("LOCAL") && acceptKey("ERROR")) {
        } else {
            return refused(QStringLiteral("On … GoTo (a computed jump)"));
        }
    }
    StmtPtr s = make(Stmt::Kind::OnError, line());
    if (acceptKey("RESUME")) {
        expectKey("NEXT");
        s->mode = 1;
    } else {
        expectKey("GOTO");
        if (acceptOp("-")) {
            advance(); // -1
            s->mode = 3;
        } else if (peek().token.type == Token::Type::Number && peek().token.text == QLatin1String("0")) {
            advance();
            s->mode = 0;
        } else {
            s->mode = 2;
            s->label = peek().token.type == Token::Type::Number ? peek().token.text : peek().token.key;
            advance();
        }
    }
    return s;
}

StmtPtr Parser::parseDebug()
{
    const int at = line();
    advance(); // Debug
    advance(); // .
    if (acceptKey("ASSERT")) {
        // Debug.Assert x: stops the macro when x is False (VBA breaks there).
        StmtPtr s = make(Stmt::Kind::If, at);
        auto notExpr = std::make_shared<Expr>();
        notExpr->kind = Expr::Kind::Unary;
        notExpr->op = Expr::Op::Not;
        notExpr->base = parseExpr();
        s->conditions.append(notExpr);
        s->blocks.append(StmtList{make(Stmt::Kind::Stop, at)});
        return s;
    }
    if (!acceptKey("PRINT")) fail(QStringLiteral("Expected: Print or Assert"));
    StmtPtr s = make(Stmt::Kind::DebugPrint, at);
    while (!atStatementEnd()) {
        if (isOp(";") || isOp(",")) {
            s->printItems.append({nullptr, peek().token.text});
            advance();
            continue;
        }
        ExprPtr e = parseExpr();
        QString sep;
        if (isOp(";") || isOp(",")) {
            sep = peek().token.text;
            advance();
        }
        s->printItems.append({e, sep});
    }
    return s;
}

StmtPtr Parser::parseAssignOrCall(bool isSet, bool isCall)
{
    const int at = line();
    ExprPtr target = parsePostfix(parsePrimary(), !isCall);
    if (!isCall && acceptOp("=")) {
        StmtPtr s = make(isSet ? Stmt::Kind::Set : Stmt::Kind::Let, at);
        s->target = target;
        s->value = parseExpr();
        return s;
    }
    if (isSet) fail(QStringLiteral("Expected: ="));
    StmtPtr s = make(Stmt::Kind::Call, at);
    if (atStatementEnd() || isCall) {
        // Foo(x) alone passes x as an expression in parentheses (ByVal).
        if (!isCall && target->kind == Expr::Kind::Call && target->args.size() == 1 && target->args.first().expr
            && target->args.first().name.isEmpty()) {
            auto paren = std::make_shared<Expr>();
            paren->kind = Expr::Kind::Paren;
            paren->base = target->args.first().expr;
            target->args.first().expr = paren;
        }
        s->target = target;
        return s;
    }
    // Foo 1, 2 — or Foo (1), 2, where "(1)" was read as a call.
    if (target->kind == Expr::Kind::Call && target->args.size() == 1 && isOp(",")) {
        auto paren = std::make_shared<Expr>();
        paren->kind = Expr::Kind::Paren;
        paren->base = target->args.first().expr;
        s->args.append(ArgExpr{{}, paren});
        target = target->base;
        acceptOp(",");
    }
    s->target = target;
    s->args += parseBareArgs();
    return s;
}

} // namespace QindaOffice::Vba::Detail
