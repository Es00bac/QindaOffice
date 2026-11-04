// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// The interpreter's internals (vba_interpreter.h), shared by
// vba_interpreter.cpp (loading, calls, frames), vba_exec.cpp (statements),
// vba_eval.cpp (expressions and names), vba_assign.cpp (assignment) and
// vba_classes.cpp (class instances, module references). Internal to
// vba_runtime.

#include "vba_interpreter.h"

#include <QSet>

namespace QindaOffice::Vba {

struct ModuleRuntime {
    ModuleAst ast;
    QHash<QString, std::shared_ptr<Procedure>> procs;   // Sub, Function, Declare
    QHash<QString, std::shared_ptr<Procedure>> getters; // Property Get
    QHash<QString, std::shared_ptr<Procedure>> letters; // Property Let
    QHash<QString, std::shared_ptr<Procedure>> setters; // Property Set
    [[nodiscard]] const Procedure *anyProcedure(const QString &key) const;
};

// A module's variables: one for a standard or document module, one per
// object of a class module.
struct Instance {
    ModuleRuntime *module = nullptr;
    QHash<QString, VarPtr> vars;
    QHash<QString, QHash<QString, VarPtr>> statics; // procedure → its Static locals
    std::weak_ptr<Object> self;                     // a class instance's object (Me)
    std::shared_ptr<Object> document;               // a document module's object (Me)
    bool initialized = false;
};

enum class Flow { Normal, ExitProc, ExitFor, ExitDo, GoTo, Retry, ResumeNext, End };

struct Frame {
    const Procedure *proc = nullptr;
    Instance *instance = nullptr;
    QHash<QString, VarPtr> locals;
    VarPtr result;
    QList<Value> withStack;
    int errorMode = 0;        // 0 off, 1 Resume Next, 2 GoTo label
    QString errorLabel;
    bool inHandler = false;
    QString jumpLabel;        // GoTo / Resume <label> target
    int line = 0;             // the statement running
    qint64 lineNumber = 0;    // the last numbered line passed (Erl)
};

// Ctrl+Break, the budget, Stop: never caught by On Error.
struct Interrupt {
    QString reason;
};
// The End statement: unwinds every frame and resets the project.
struct EndRun {};

// What a name means where it is used.
struct Binding {
    enum class Kind { None, Variable, Procedure, Member, Global, Constant, Builtin, Module, Document };
    Kind kind = Kind::None;
    VarPtr var;
    const Procedure *proc = nullptr;
    Instance *instance = nullptr; // the procedure's instance
    std::shared_ptr<Object> object; // Member: Me; Global: the host's globals; Module/Document: the object
    Value constant;
};

struct Interpreter::Impl {
    Interpreter *vm = nullptr;
    QHash<QString, std::shared_ptr<ModuleRuntime>> modules;
    QStringList order;                                  // module keys as loaded
    QHash<QString, std::shared_ptr<Instance>> instances; // standard and document modules
    QHash<const Procedure *, QList<const Stmt *>> hoisted; // Dim/Static/Const per procedure
    QList<Frame *> frames;
    QString printLine;
    // The budget of the outermost bounded call.
    qint64 maxSteps = 0;
    qint64 maxMs = 0;
    qint64 budgetStart = 0;
    QElapsedTimer budgetTimer;
    QElapsedTimer checkpointTimer;
    QString errorModule;
    int errorLine = 0;
    qint64 erl = 0;           // Erl: the numbered line of the last error

    // ---- vba_interpreter.cpp ----
    [[nodiscard]] ModuleRuntime *module(const QString &key) const;
    Instance *instance(const QString &moduleKey);
    void initialize(Instance *inst);
    [[nodiscard]] const TypeDecl *typeDecl(const QString &key) const;
    [[nodiscard]] TypeSpec resolveType(TypeSpec type) const;
    Value makeUdt(const QString &typeKey);
    Value initialValue(Frame *f, const VarDecl &decl);
    Value invoke(const Procedure *proc, Instance *inst, const Args &args, const Value *assigned = nullptr);
    void bindParameters(Frame &f, const Procedure *proc, const Args &args, const Value *assigned);
    void step(Frame &f, int line);
    [[nodiscard]] const QList<const Stmt *> &hoistedOf(const Procedure *proc);
    [[nodiscard]] Frame *current() const { return frames.isEmpty() ? nullptr : frames.last(); }

    // ---- vba_exec.cpp ----
    Flow execBlock(Frame &f, const StmtList &list, int from = 0);
    Flow execStmt(Frame &f, const Stmt &s);
    Flow onError(Frame &f, VbaError &e);
    Flow execFor(Frame &f, const Stmt &s);
    Flow execForEach(Frame &f, const Stmt &s);
    Flow execDo(Frame &f, const Stmt &s);
    Flow execSelect(Frame &f, const Stmt &s);
    void execDim(Frame &f, const Stmt &s, bool atEntry);
    void execReDim(Frame &f, const Stmt &s);
    void execPrint(Frame &f, const Stmt &s);

    // ---- vba_eval.cpp ----
    Value eval(Frame &f, const Expr &e);
    Value scalar(Frame &f, const Expr &e); // objects give their default value
    Value scalarOf(const Value &v);
    Binding resolve(Frame &f, const QString &key, bool forCall);
    Value evalName(Frame &f, const Expr &e);
    Value evalCall(Frame &f, const Expr &e);
    Value evalMember(Frame &f, const Expr &e, const Args &args);
    Value callBinding(Frame &f, const Binding &b, const QString &key, const Args &args, bool hasArgs);
    Value index(const Value &container, const Args &args);
    Args evalArgs(Frame &f, const QList<ArgExpr> &args, bool refs);
    [[nodiscard]] bool textCompare(const Frame &f) const;
    std::shared_ptr<Object> newObject(const QString &key);
    Value withObject(Frame &f, const Expr &e);
    VarPtr implicitVariable(Frame &f, const QString &key, const QString &name);

    // ---- vba_assign.cpp ----
    void assign(Frame &f, const Expr &target, const Value &value, bool isSet);
    void assignVariable(const VarPtr &var, const Value &value, bool isSet);
    Value *slot(Frame &f, const Expr &target, TypeSpec *type); // a variable, array element or Type field
    void storeSlot(Value *slot, const TypeSpec &type, const Value &value, bool isSet);
};

// A class module's object.
class ClassObject final : public Object {
public:
    ClassObject(Interpreter::Impl *impl, std::shared_ptr<Instance> instance);
    [[nodiscard]] QString typeName() const override;
    Value invoke(Interpreter &vm, const QString &name, const Args &args) override;
    void assign(Interpreter &vm, const QString &name, const Args &args, const Value &value, bool isSet) override;
    Value defaultGet(Interpreter &vm, const Args &args) override;
    [[nodiscard]] bool hasMember(const QString &name) const override;
    [[nodiscard]] Instance *state() const { return m_instance.get(); }

private:
    Interpreter::Impl *m_impl;
    std::shared_ptr<Instance> m_instance;
};

// "Module1" used as a qualifier: Module1.Macro, Module1.Counter.
class ModuleObject final : public Object {
public:
    ModuleObject(Interpreter::Impl *impl, QString moduleKey);
    [[nodiscard]] QString typeName() const override { return QStringLiteral("Module"); }
    Value invoke(Interpreter &vm, const QString &name, const Args &args) override;
    void assign(Interpreter &vm, const QString &name, const Args &args, const Value &value, bool isSet) override;
    [[nodiscard]] bool hasMember(const QString &name) const override;

private:
    Interpreter::Impl *m_impl;
    QString m_key;
};

} // namespace QindaOffice::Vba
