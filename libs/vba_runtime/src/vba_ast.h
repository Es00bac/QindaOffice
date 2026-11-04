// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// The parsed form of a VBA module (M114, D-131): expressions, statements,
// procedures and module-level declarations, made by vba_parser and walked
// by the interpreter. Names keep their spelling (`name`) and an upper-case
// key (`key`) for lookups — VBA names compare without case.

#include "vba_value.h"

#include <QHash>
#include <QList>
#include <QString>

#include <memory>

namespace QindaOffice::Vba {

struct Expr;
struct Stmt;
using ExprPtr = std::shared_ptr<Expr>;
using StmtPtr = std::shared_ptr<Stmt>;
using StmtList = QList<StmtPtr>;

struct ArgExpr {
    QString name;      // named argument (upper-case), or empty
    ExprPtr expr;      // null when omitted (Foo 1, , 3)
};

struct Expr {
    enum class Kind {
        Literal, Name, Member, Bang, Call, Unary, Binary, New, TypeOfIs, Paren, Me, WithDot,
    };
    enum class Op {
        None, Neg, Not, Pow, Mul, Div, IntDiv, Mod, Add, Sub, Concat, Eq, Ne, Lt, Gt, Le, Ge, Like, Is, And, Or, Xor, Eqv, Imp,
    };
    Kind kind = Kind::Literal;
    Op op = Op::None;
    Value literal;
    QString name;           // Name, Member, Bang, New, TypeOfIs (the class)
    QString key;            // upper-case name
    ExprPtr base;           // Member/Bang/Call: what it applies to; Unary/Paren/TypeOfIs operand; Binary left
    ExprPtr right;          // Binary right
    QList<ArgExpr> args;    // Call
    int line = 0;
};

// A variable a Dim, Static, Public, Private, Const or ReDim declares.
struct VarDecl {
    QString name;
    QString key;
    TypeSpec type;
    QList<QPair<ExprPtr, ExprPtr>> bounds; // Dim a(1 To 5, 3): lower may be null (Option Base)
    ExprPtr value;          // Const's value
    bool withEvents = false;
};

struct CaseClause {
    // One test: a value (Case 3), a range (Case 1 To 5) or Is <op> value.
    enum class Kind { Value, Range, Is };
    Kind kind = Kind::Value;
    Expr::Op op = Expr::Op::Eq;
    ExprPtr first;
    ExprPtr second;
};

struct Stmt {
    enum class Kind {
        Let, Set, Call, Dim, ReDim, Const, If, Select, For, ForEach, Do, While, Exit, GoTo, OnError,
        Resume, With, Label, Erase, End, Stop, DebugPrint, Refused, Nop,
    };
    Kind kind = Kind::Nop;
    int line = 0;
    ExprPtr target;                   // Let/Set/Call target; For counter; With object; ForEach element
    ExprPtr value;                    // Let/Set value; For start; ForEach collection; Do/While condition
    ExprPtr limit;                    // For end
    ExprPtr step;                     // For step
    QList<ArgExpr> args;              // Call arguments (no parentheses form)
    QList<VarDecl> decls;             // Dim/Const/ReDim
    bool isStatic = false;            // Static
    bool preserve = false;            // ReDim Preserve
    QList<ExprPtr> conditions;        // If/ElseIf conditions, in order
    QList<StmtList> blocks;           // If: one per condition, then Else (when present); Select: one per case
    QList<QList<CaseClause>> cases;   // Select: per Case (empty list = Case Else)
    StmtList body;                    // loops, With
    bool testFirst = true;            // Do While … Loop (true) or Do … Loop While (false)
    bool until = false;               // Until instead of While
    QString label;                    // GoTo/OnError/Resume/Label target; Exit what ("FOR", "DO", …)
    int mode = 0;                     // OnError: 0 GoTo 0, 1 Resume Next, 2 GoTo label, 3 GoTo -1; Resume: 0 plain, 1 Next, 2 label
    QList<QPair<ExprPtr, QString>> printItems; // Debug.Print: expressions and the separator after each (";", ",", "")
    QString refusal;                  // Refused: what it is ("File access", "GoSub", …)
};

struct Param {
    QString name;
    QString key;
    TypeSpec type;
    bool byRef = true;     // VBA's default
    bool optional = false;
    bool paramArray = false;
    ExprPtr defaultValue;
};

struct Procedure {
    enum class Kind { Sub, Function, PropertyGet, PropertyLet, PropertySet, Declare };
    Kind kind = Kind::Sub;
    QString name;
    QString key;
    bool isPublic = true;
    bool isStatic = false;  // Static Sub: every local is static
    QList<Param> params;
    TypeSpec returnType;
    StmtList body;
    int line = 0;
    QString moduleKey;      // the module it belongs to
};

struct TypeDecl {
    QString name;
    QList<VarDecl> fields;
};

struct ModuleAst {
    QString name;
    QString key;
    enum class Kind { Standard, Class, Document } kind = Kind::Standard;
    bool optionExplicit = false;
    bool optionCompareText = false;
    int optionBase = 0;
    bool optionPrivate = false;
    QList<VarDecl> variables;          // module-level Dim/Private/Public (isPublic below)
    QHash<QString, bool> publicVars;   // key → Public
    QList<VarDecl> constants;
    QHash<QString, bool> publicConsts;
    QHash<QString, TypeDecl> types;    // key → Type block
    QHash<QString, Value> enumValues;  // member key → value (Enum members are global)
    QList<std::shared_ptr<Procedure>> procedures;
};

} // namespace QindaOffice::Vba
