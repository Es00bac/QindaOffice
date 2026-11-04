// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// The parser's internal state (vba_parser.h): a flat token stream with end
// of line markers, and the recursive-descent methods split over
// vba_parser.cpp (module level), vba_parser_stmt.cpp (statements) and
// vba_parser_expr.cpp (expressions). Internal to vba_runtime.

#include "vba_lexer.h"
#include "vba_parser.h"

#include <functional>

namespace QindaOffice::Vba::Detail {

struct ParseFailure {
    int line = 0;
    QString message;
};

class Parser {
public:
    Parser(const QList<SourceLine> &lines, ModuleAst *module);
    void parseModule();

    // ---- the token stream ----
    struct Tok {
        Token token;
        int line = 0;
        bool lineStart = false; // first token of a source line
        bool eol = false;       // the end-of-line marker
    };
    [[nodiscard]] const Tok &peek(int ahead = 0) const;
    [[nodiscard]] bool isKey(const char *key, int ahead = 0) const;
    [[nodiscard]] bool isOp(const char *op, int ahead = 0) const;
    [[nodiscard]] bool atStatementEnd() const; // ':' or end of line
    [[nodiscard]] bool atLineEnd() const;
    void advance();
    bool acceptKey(const char *key);
    bool acceptOp(const char *op);
    void expectKey(const char *key);
    void expectOp(const char *op);
    void expectStatementEnd();
    void skipSeparators(); // ':' and line ends between statements
    [[noreturn]] void fail(const QString &message) const;
    [[nodiscard]] QString identifier(); // any identifier (keywords included where VBA allows)
    [[nodiscard]] int line() const { return peek().line; }

    // ---- module level (vba_parser.cpp) ----
    void parseDeclarationLine(bool isPublic, bool isConst);
    void parseType(bool isPublic);
    void parseEnum();
    void parseProcedure(bool isPublic, bool isStatic);
    void parseDeclare(bool isPublic);
    [[nodiscard]] TypeSpec parseAsType(QChar suffix);
    [[nodiscard]] VarDecl parseVarDecl(bool allowBounds);
    [[nodiscard]] QList<Param> parseParams();

    // ---- statements (vba_parser_stmt.cpp) ----
    using Terminator = std::function<bool()>;
    [[nodiscard]] StmtList parseBlock(const Terminator &done);
    [[nodiscard]] StmtPtr parseStatement();
    [[nodiscard]] StmtPtr parseIf();
    [[nodiscard]] StmtPtr parseSelect();
    [[nodiscard]] StmtPtr parseFor();
    [[nodiscard]] StmtPtr parseDo();
    [[nodiscard]] StmtPtr parseWhile();
    [[nodiscard]] StmtPtr parseWith();
    [[nodiscard]] StmtPtr parseOnError();
    [[nodiscard]] StmtPtr parseDim(bool isStatic);
    [[nodiscard]] StmtPtr parseReDim();
    [[nodiscard]] StmtPtr parseConst();
    [[nodiscard]] StmtPtr parseDebug();
    [[nodiscard]] StmtPtr parseAssignOrCall(bool isSet, bool isCall);
    [[nodiscard]] StmtPtr refused(const QString &what);
    [[nodiscard]] bool atEndKey(const char *what) const; // "End <what>"

    // ---- expressions (vba_parser_expr.cpp) ----
    [[nodiscard]] ExprPtr parseExpr(int minPrec = 0);
    [[nodiscard]] ExprPtr parseUnary();
    [[nodiscard]] ExprPtr parsePrimary();
    [[nodiscard]] ExprPtr parsePostfix(ExprPtr base, bool stopAtSpacedParen);
    [[nodiscard]] QList<ArgExpr> parseArgs(const char *close);
    [[nodiscard]] QList<ArgExpr> parseBareArgs();
    [[nodiscard]] ArgExpr parseArg();

    ModuleAst *m_module;
    QList<Tok> m_tokens;
    int m_pos = 0;
    std::shared_ptr<Procedure> m_procedure; // the one being parsed
};

} // namespace QindaOffice::Vba::Detail
