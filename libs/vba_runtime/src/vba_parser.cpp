// SPDX-License-Identifier: GPL-3.0-or-later
// The VBA parser: the token stream and the module level (vba_parser.h).

#include "vba_parser_p.h"

namespace QindaOffice::Vba {

using namespace Detail;

namespace {

TypeSpec simpleType(VType base)
{
    TypeSpec t;
    t.base = base;
    return t;
}

TypeSpec suffixType(QChar suffix)
{
    switch (suffix.unicode()) {
    case '%': return simpleType(VType::Integer);
    case '&': return simpleType(VType::Long);
    case '^': return simpleType(VType::LongLong);
    case '!': return simpleType(VType::Single);
    case '#': return simpleType(VType::Double);
    case '@': return simpleType(VType::Currency);
    case '$': return simpleType(VType::String);
    default: return simpleType(VType::Variant);
    }
}

} // namespace

bool parseModule(const QString &name, ModuleAst::Kind kind, const QString &text, ModuleAst *out, CompileError *error)
{
    *out = ModuleAst();
    out->name = name;
    out->key = name.toUpper();
    out->kind = kind;
    QList<SourceLine> lines;
    LexError lexError;
    if (!lexModule(text, &lines, &lexError)) {
        *error = {name, lexError.line, lexError.message};
        return false;
    }
    try {
        Parser parser(lines, out);
        parser.parseModule();
    } catch (const ParseFailure &failure) {
        *error = {name, failure.line, failure.message};
        return false;
    } catch (const VbaError &e) { // a literal out of range while lexing a constant
        *error = {name, 0, e.description};
        return false;
    }
    return true;
}

namespace Detail {

Parser::Parser(const QList<SourceLine> &lines, ModuleAst *module)
    : m_module(module)
{
    for (const SourceLine &line : lines) {
        bool first = true;
        for (const Token &token : line.tokens) {
            m_tokens.append(Tok{token, line.number, first, false});
            first = false;
        }
        Tok eol;
        eol.line = line.number;
        eol.eol = true;
        m_tokens.append(eol);
    }
}

const Parser::Tok &Parser::peek(int ahead) const
{
    static const Tok end = [] {
        Tok t;
        t.eol = true;
        t.line = 0;
        return t;
    }();
    const int at = m_pos + ahead;
    return at < m_tokens.size() ? m_tokens.at(at) : end;
}

bool Parser::isKey(const char *key, int ahead) const
{
    const Tok &t = peek(ahead);
    return !t.eol && t.token.type == Token::Type::Ident && t.token.suffix.isNull() && t.token.key == QLatin1String(key);
}

bool Parser::isOp(const char *op, int ahead) const
{
    const Tok &t = peek(ahead);
    return !t.eol && t.token.type == Token::Type::Op && t.token.text == QLatin1String(op);
}

bool Parser::atLineEnd() const
{
    return peek().eol;
}

bool Parser::atStatementEnd() const
{
    // Else ends a statement too: If x Then a = 1 Else a = 2.
    return peek().eol || isOp(":") || isKey("ELSE");
}

void Parser::advance()
{
    if (m_pos < m_tokens.size()) ++m_pos;
}

bool Parser::acceptKey(const char *key)
{
    if (!isKey(key)) return false;
    advance();
    return true;
}

bool Parser::acceptOp(const char *op)
{
    if (!isOp(op)) return false;
    advance();
    return true;
}

void Parser::expectKey(const char *key)
{
    if (!acceptKey(key)) fail(QStringLiteral("Expected: %1").arg(QString::fromLatin1(key)));
}

void Parser::expectOp(const char *op)
{
    if (!acceptOp(op)) fail(QStringLiteral("Expected: %1").arg(QString::fromLatin1(op)));
}

void Parser::expectStatementEnd()
{
    if (!atStatementEnd()) fail(QStringLiteral("Expected: end of statement"));
}

void Parser::skipSeparators()
{
    while (m_pos < m_tokens.size() && (peek().eol || isOp(":"))) advance();
}

void Parser::fail(const QString &message) const
{
    throw ParseFailure{peek().line > 0 ? peek().line : (m_tokens.isEmpty() ? 0 : m_tokens.last().line), message};
}

QString Parser::identifier()
{
    const Tok &t = peek();
    if (t.eol || t.token.type != Token::Type::Ident) fail(QStringLiteral("Expected: identifier"));
    const QString text = t.token.text;
    advance();
    return text;
}

void Parser::parseModule()
{
    while (true) {
        skipSeparators();
        if (m_pos >= m_tokens.size()) return;
        if (acceptKey("OPTION")) {
            if (acceptKey("EXPLICIT")) {
                m_module->optionExplicit = true;
            } else if (acceptKey("BASE")) {
                const Tok &t = peek();
                if (t.token.type != Token::Type::Number) fail(QStringLiteral("Expected: 0 or 1"));
                m_module->optionBase = int(t.token.value.toLong());
                advance();
            } else if (acceptKey("COMPARE")) {
                m_module->optionCompareText = isKey("TEXT") || isKey("DATABASE");
                advance();
            } else if (acceptKey("PRIVATE")) {
                expectKey("MODULE");
                m_module->optionPrivate = true;
            } else {
                fail(QStringLiteral("Expected: Explicit, Base, Compare or Private Module"));
            }
            expectStatementEnd();
            continue;
        }
        if (isKey("IMPLEMENTS") || isKey("EVENT")) fail(QStringLiteral("%1 is not supported in QindaCalc macros").arg(peek().token.text));
        if (isKey("DEFINT") || isKey("DEFLNG") || isKey("DEFSTR") || isKey("DEFDBL") || isKey("DEFBOOL") || isKey("DEFVAR")
            || isKey("DEFSNG") || isKey("DEFCUR") || isKey("DEFDATE") || isKey("DEFOBJ") || isKey("DEFBYTE")) {
            fail(QStringLiteral("%1 is not supported in QindaCalc macros; declare the variables' types").arg(peek().token.text));
        }
        bool isPublic = true;
        bool explicitScope = false;
        if (acceptKey("PUBLIC") || acceptKey("GLOBAL")) {
            explicitScope = true;
        } else if (acceptKey("PRIVATE") || acceptKey("FRIEND")) {
            isPublic = false;
            explicitScope = true;
        }
        const bool isStatic = acceptKey("STATIC");
        if (isKey("SUB") || isKey("FUNCTION") || isKey("PROPERTY")) {
            parseProcedure(isPublic, isStatic);
        } else if (acceptKey("TYPE")) {
            parseType(isPublic);
        } else if (acceptKey("ENUM")) {
            parseEnum();
        } else if (acceptKey("DECLARE")) {
            parseDeclare(isPublic);
        } else if (acceptKey("CONST")) {
            parseDeclarationLine(isPublic && explicitScope, true);
        } else if (acceptKey("DIM") || explicitScope || isStatic) {
            // A module-level Dim is private; Public/Private alone declare too.
            if (acceptKey("WITHEVENTS")) {
                // A WithEvents variable is an ordinary object variable here.
            }
            parseDeclarationLine(isPublic && explicitScope, false);
        } else {
            fail(QStringLiteral("Only comments and declarations may appear after End Sub, End Function, or End Property"));
        }
    }
}

void Parser::parseDeclarationLine(bool isPublic, bool isConst)
{
    do {
        acceptKey("WITHEVENTS");
        VarDecl decl = parseVarDecl(!isConst);
        if (isConst) {
            expectOp("=");
            decl.value = parseExpr();
            m_module->constants.append(decl);
            m_module->publicConsts.insert(decl.key, isPublic);
        } else {
            m_module->variables.append(decl);
            m_module->publicVars.insert(decl.key, isPublic);
        }
    } while (acceptOp(","));
    expectStatementEnd();
}

VarDecl Parser::parseVarDecl(bool allowBounds)
{
    VarDecl decl;
    const Tok &t = peek();
    if (t.eol || t.token.type != Token::Type::Ident) fail(QStringLiteral("Expected: identifier"));
    decl.name = t.token.text;
    decl.key = t.token.key;
    const QChar suffix = t.token.suffix;
    advance();
    bool isArray = false;
    if (allowBounds && acceptOp("(")) {
        isArray = true;
        if (!isOp(")")) {
            do {
                ExprPtr first = parseExpr();
                if (acceptKey("TO")) {
                    decl.bounds.append({first, parseExpr()});
                } else {
                    decl.bounds.append({nullptr, first});
                }
            } while (acceptOp(","));
        }
        expectOp(")");
    }
    decl.type = parseAsType(suffix);
    decl.type.isArray = isArray;
    return decl;
}

TypeSpec Parser::parseAsType(QChar suffix)
{
    if (!acceptKey("AS")) return suffixType(suffix);
    TypeSpec type;
    type.autoNew = acceptKey("NEW");
    QString name = identifier();
    while (acceptOp(".")) name = identifier(); // Excel.Range, Scripting.Dictionary, VBA.Collection
    const QString key = name.toUpper();
    if (acceptOp("*")) { // String * 10: a fixed-length string reads as a String
        static_cast<void>(parseExpr(15));
    }
    static const QHash<QString, VType> builtin = {
        {QStringLiteral("INTEGER"), VType::Integer}, {QStringLiteral("LONG"), VType::Long},
        {QStringLiteral("LONGLONG"), VType::LongLong}, {QStringLiteral("LONGPTR"), VType::LongLong},
        {QStringLiteral("SINGLE"), VType::Single}, {QStringLiteral("DOUBLE"), VType::Double},
        {QStringLiteral("CURRENCY"), VType::Currency}, {QStringLiteral("DATE"), VType::Date},
        {QStringLiteral("STRING"), VType::String}, {QStringLiteral("BOOLEAN"), VType::Boolean},
        {QStringLiteral("BYTE"), VType::Byte}, {QStringLiteral("VARIANT"), VType::Variant},
        {QStringLiteral("OBJECT"), VType::Object}};
    if (key == QLatin1String("DECIMAL")) fail(QStringLiteral("The Decimal type is not supported in QindaCalc macros; use Double or Currency"));
    if (const auto it = builtin.constFind(key); it != builtin.constEnd()) {
        type.base = it.value();
        return type;
    }
    type.base = m_module->types.contains(key) ? VType::Udt : VType::Object;
    type.className = key;
    return type;
}

void Parser::parseType(bool isPublic)
{
    Q_UNUSED(isPublic);
    TypeDecl decl;
    decl.name = identifier();
    expectStatementEnd();
    while (true) {
        skipSeparators();
        if (m_pos >= m_tokens.size()) fail(QStringLiteral("Expected: End Type"));
        if (atEndKey("TYPE")) {
            advance();
            advance();
            break;
        }
        decl.fields.append(parseVarDecl(true));
        expectStatementEnd();
    }
    m_module->types.insert(decl.name.toUpper(), decl);
    expectStatementEnd();
}

void Parser::parseEnum()
{
    const QString name = identifier();
    Q_UNUSED(name);
    expectStatementEnd();
    qint64 next = 0;
    while (true) {
        skipSeparators();
        if (m_pos >= m_tokens.size()) fail(QStringLiteral("Expected: End Enum"));
        if (atEndKey("ENUM")) {
            advance();
            advance();
            break;
        }
        const Tok &t = peek();
        const QString key = t.token.key;
        advance();
        if (acceptOp("=")) {
            // Enum values are constant expressions; the common ones are
            // literals, negated literals and sums of earlier members.
            const ExprPtr value = parseExpr();
            if (value->kind == Expr::Kind::Literal) {
                next = value->literal.toLong();
            } else if (value->kind == Expr::Kind::Unary && value->base->kind == Expr::Kind::Literal) {
                next = -value->base->literal.toLong();
            } else if (value->kind == Expr::Kind::Name && m_module->enumValues.contains(value->key)) {
                next = m_module->enumValues.value(value->key).toLong();
            } else {
                fail(QStringLiteral("Enum values must be numbers here"));
            }
        }
        m_module->enumValues.insert(key, Value::longValue(next));
        ++next;
        expectStatementEnd();
    }
    expectStatementEnd();
}

QList<Param> Parser::parseParams()
{
    QList<Param> params;
    if (!acceptOp("(")) return params;
    if (acceptOp(")")) return params;
    do {
        Param p;
        p.optional = acceptKey("OPTIONAL");
        if (acceptKey("BYVAL")) p.byRef = false;
        else acceptKey("BYREF");
        p.paramArray = acceptKey("PARAMARRAY");
        const Tok &t = peek();
        if (t.eol || t.token.type != Token::Type::Ident) fail(QStringLiteral("Expected: identifier"));
        p.name = t.token.text;
        p.key = t.token.key;
        const QChar suffix = t.token.suffix;
        advance();
        bool isArray = false;
        if (acceptOp("(")) {
            expectOp(")");
            isArray = true;
        }
        p.type = parseAsType(suffix);
        p.type.isArray = isArray || p.paramArray;
        if (acceptOp("=")) p.defaultValue = parseExpr();
        params.append(p);
    } while (acceptOp(","));
    expectOp(")");
    return params;
}

void Parser::parseProcedure(bool isPublic, bool isStatic)
{
    auto proc = std::make_shared<Procedure>();
    proc->isPublic = isPublic;
    proc->isStatic = isStatic;
    proc->line = line();
    proc->moduleKey = m_module->key;
    const char *endWord = "SUB";
    if (acceptKey("SUB")) {
        proc->kind = Procedure::Kind::Sub;
    } else if (acceptKey("FUNCTION")) {
        proc->kind = Procedure::Kind::Function;
        endWord = "FUNCTION";
    } else {
        expectKey("PROPERTY");
        endWord = "PROPERTY";
        if (acceptKey("GET")) proc->kind = Procedure::Kind::PropertyGet;
        else if (acceptKey("LET")) proc->kind = Procedure::Kind::PropertyLet;
        else if (acceptKey("SET")) proc->kind = Procedure::Kind::PropertySet;
        else fail(QStringLiteral("Expected: Get, Let or Set"));
    }
    const Tok &nameTok = peek();
    proc->name = identifier();
    proc->key = proc->name.toUpper();
    proc->params = parseParams();
    proc->returnType = parseAsType(nameTok.token.suffix);
    expectStatementEnd();
    m_procedure = proc;
    proc->body = parseBlock([this, endWord] { return atEndKey(endWord); });
    if (!atEndKey(endWord)) fail(QStringLiteral("Expected: End %1").arg(QString::fromLatin1(endWord)));
    advance();
    advance();
    expectStatementEnd();
    m_procedure.reset();
    m_module->procedures.append(proc);
}

void Parser::parseDeclare(bool isPublic)
{
    acceptKey("PTRSAFE");
    auto proc = std::make_shared<Procedure>();
    proc->kind = Procedure::Kind::Declare;
    proc->isPublic = isPublic;
    proc->line = line();
    proc->moduleKey = m_module->key;
    if (!acceptKey("SUB")) expectKey("FUNCTION");
    proc->name = identifier();
    proc->key = proc->name.toUpper();
    expectKey("LIB");
    while (!atStatementEnd()) advance(); // Lib "…" Alias "…" (…) As …
    m_module->procedures.append(proc);
}

bool Parser::atEndKey(const char *what) const
{
    return isKey("END") && isKey(what, 1);
}

} // namespace Detail
} // namespace QindaOffice::Vba
