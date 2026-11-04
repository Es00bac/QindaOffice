// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// The VBA interpreter (M114, D-131): a tree-walking run time over the
// parsed modules of one project. It runs macros (Subs without arguments),
// calls any procedure (event handlers, user-defined functions), keeps the
// modules' variables between runs (as VBA does until the project is reset
// or edited), and talks to its application through Host: the global
// objects (Excel's Application and its shortcuts), the document objects of
// document modules (ThisWorkbook, Sheet1), MsgBox and InputBox, the
// Immediate window, and a checkpoint where the application processes
// events and may stop the run.
//
// Errors follow VBA: On Error GoTo / Resume Next / GoTo 0 / GoTo -1, Resume,
// Resume Next, Resume <label>, the Err object; a handler runs where the
// error happened, so Resume Next continues inside the loop that failed.
// An error no handler takes ends the run; the result names the error, the
// module and the line.
//
// AGENT-CONTRACT (threading): one thread at a time — QindaCalc's GUI
// thread. requestStop() alone may be called from anywhere. A budget
// (setBudget) bounds a call by statements and time; when it runs out the
// call ends with `stopped` (user-defined functions use one so a runaway
// UDF cannot hang recalculation).

#include "vba_ast.h"
#include "vba_object.h"
#include "vba_parser.h"

#include <QElapsedTimer>

#include <atomic>
#include <optional>

namespace QindaOffice::Vba {

struct Variable {
    Value value;
    TypeSpec type;
    bool isConst = false;
};
using VarPtr = std::shared_ptr<Variable>;

class Host {
public:
    virtual ~Host() = default;
    // The application's global namespace (Excel: Application's global
    // members — Range, Cells, ActiveSheet, Worksheets, …). Null for none.
    [[nodiscard]] virtual std::shared_ptr<Object> globals() = 0;
    // An application constant (xlUp, xlValues, …).
    [[nodiscard]] virtual bool constant(const QString &key, Value *out) const = 0;
    // Me of a document module and the object its name stands for
    // (ThisWorkbook, Sheet1); null when the module has no object.
    [[nodiscard]] virtual std::shared_ptr<Object> documentObject(const QString &moduleKey) = 0;
    // MsgBox: the button pressed (vbOK = 1 … vbNo = 7).
    virtual int msgBox(const QString &prompt, int buttons, const QString &title) = 0;
    // InputBox: the text, or nullopt for Cancel (VBA returns "").
    virtual std::optional<QString> inputBox(const QString &prompt, const QString &title, const QString &initial) = 0;
    // A finished line of Debug.Print output.
    virtual void debugPrint(const QString &line) = 0;
    // DoEvents, and the periodic checkpoint: true when the run must stop.
    virtual void doEvents() = 0;
    virtual bool checkpoint() = 0;
};

struct RunResult {
    bool ok = true;
    Value value;            // a Function's result
    int errorNumber = 0;
    QString errorText;
    QString module;         // where the error happened
    int line = 0;
    bool stopped = false;   // Stop, Ctrl+Break or the budget
    QString stopReason;
};

struct MacroInfo {
    QString name;           // as the Macros dialog lists it: "Macro1", "Sheet1.Macro2"
    QString module;
    QString procedure;
    bool isPublic = true;
};

class Interpreter {
public:
    explicit Interpreter(Host *host);
    ~Interpreter();

    struct Source {
        QString name;
        ModuleAst::Kind kind = ModuleAst::Kind::Standard;
        QString code;
    };
    // Parses and loads every module (the previous ones and their variables
    // go). False with every module's first compile error in `*errors`; the
    // modules that compiled are still loaded.
    bool load(const QList<Source> &modules, QList<CompileError> *errors);

    // The public Subs without required arguments (the Macros dialog).
    [[nodiscard]] QList<MacroInfo> macros() const;
    // Public Functions of standard modules (user-defined functions), with
    // whether each calls Application.Volatile.
    [[nodiscard]] QHash<QString, bool> userFunctions() const;
    [[nodiscard]] bool hasProcedure(const QString &module, const QString &procedure) const;
    // The first standard module that has `procedure` ("" when none).
    [[nodiscard]] QString moduleOf(const QString &procedure) const;

    // Runs "Module.Procedure" or "Procedure" with `args`.
    RunResult run(const QString &name, const QList<Value> &args = {});
    RunResult call(const QString &module, const QString &procedure, const Args &args);

    // A bound for calls made after this: statements and milliseconds (0 =
    // none). Nested calls share the outer bound.
    void setBudget(qint64 maxStatements, qint64 maxMilliseconds);
    void requestStop() { m_stopRequested.store(true); }
    // End: every module variable back to its initial value.
    void reset();

    [[nodiscard]] Host *host() const { return m_host; }
    [[nodiscard]] bool textCompare() const; // the running module's Option Compare
    [[nodiscard]] std::shared_ptr<ErrObject> errObject() const { return m_err; }
    // Creates an instance of a class module (New), or nullptr.
    [[nodiscard]] std::shared_ptr<Object> newInstance(const QString &classKey);
    // Statements run since load (tests and the progress display).
    [[nodiscard]] qint64 statementCount() const { return m_steps; }
    // Calls a procedure value-style from host objects (Application.Run).
    Value runProcedure(const QString &name, const Args &args);
    // A value where VBA wants a plain value: an object gives its default
    // member (a Range its Value), Nothing raises error 91.
    Value scalar(const Value &value);
    // Whether a statement-level error handler is active in the running
    // procedure (host objects use it to decide how loudly to fail).
    [[nodiscard]] int depth() const;
    // Erl: the numbered line (a line label like "100") last passed before
    // the most recent error; 0 when the code has no line numbers.
    [[nodiscard]] qint64 erl() const;

    struct Impl;
    Impl *impl() const { return m_impl.get(); }

private:
    friend struct Impl;
    Host *m_host;
    std::shared_ptr<ErrObject> m_err;
    std::unique_ptr<Impl> m_impl;
    std::atomic<bool> m_stopRequested{false};
    qint64 m_steps = 0;
};

} // namespace QindaOffice::Vba
