// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Excel's Formulas tab in QindaCalc (M104, D-121): the controller behind its
// four groups — Function Library (Insert Function, Function Arguments,
// AutoSum, the category drop-downs), Defined Names (Name Manager, Define
// Name, Use in Formula, Create from Selection), Formula Auditing (Trace
// Precedents / Dependents / Error, Remove Arrows, Show Formulas, Error
// Checking, Circular References, Evaluate Formula, Watch Window) and
// Calculation (Calculation Options, Calculate Now / Sheet, iteration,
// precision as displayed) — and the dialogs' state, handed to QML as plain
// maps and lists. The engine does the work (calc_engine: function_catalogue,
// defined_names, audit, error_check, eval_steps, calc_iterate); this class
// owns the session state a dialog needs between its calls and routes every
// change through the document, one undo step each.
//
// Files: calc_formulas.cpp (actions, menus, sync, the status text),
// calc_formulas_library.cpp, calc_formulas_names.cpp,
// calc_formulas_audit.cpp (arrows, Show Formulas, Evaluate Formula, watches,
// circular references), calc_formulas_errors.cpp (Error Checking),
// calc_formulas_calc.cpp (calculation, options, picking).
//
// AGENT-NOTE (range picking): a dialog that takes a reference collapses while
// the user picks it from the grid, as Excel's does: beginPick() starts the
// session, the grid's selection (and the sheet tabs) feed `pickText` until
// endPick(), and the QML (CalcFormulaDialogs.qml) hides its dialog and shows
// the pick bar meanwhile.

#include "audit.h"
#include "error_check.h"
#include "eval_steps.h"
#include "workbook.h"

#include <QObject>
#include <QPointer>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include <memory>
#include <optional>

namespace QindaOffice::Quick {
class ActionModel;
class MenuTree;
}

namespace QindaOffice::Apps::QindaCalc {

class CalcHost;
class SpreadsheetItem;

namespace CalcEng = QindaOffice::Calc;

class CalcFormulas final : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Owned by CalcHost.")
    // Calculation: the status bar's "Calculate", the mode (0 automatic, 1
    // automatic except data tables, 2 manual) and the circular references.
    Q_PROPERTY(bool calculationPending READ calculationPending NOTIFY calculationChanged)
    Q_PROPERTY(int calcMode READ calcMode NOTIFY calculationChanged)
    Q_PROPERTY(QString circularText READ circularText NOTIFY calculationChanged)
    Q_PROPERTY(QVariantList circularCells READ circularCells NOTIFY calculationChanged)
    // Range picking while a dialog is collapsed.
    Q_PROPERTY(bool picking READ picking NOTIFY pickChanged)
    Q_PROPERTY(QString pickLabel READ pickLabel NOTIFY pickChanged)
    Q_PROPERTY(QString pickText READ pickText NOTIFY pickChanged)
    // The Watch Window's rows, following every recalculation.
    Q_PROPERTY(QVariantList watches READ watches NOTIFY watchesChanged)
    // Recently used functions (most recent first) and the names Use in Formula lists.
    Q_PROPERTY(QStringList recentFunctions READ recentFunctions NOTIFY recentChanged)
    Q_PROPERTY(QVariantList nameChoices READ nameChoices NOTIFY namesChanged)
public:
    explicit CalcFormulas(CalcHost *host);
    ~CalcFormulas() override;

    // The host's wiring (calc_host.cpp, calc_host_m90.cpp's pattern).
    void createActions(Quick::ActionModel *model);
    void insertMenus(Quick::MenuTree *tree);
    void sync(Quick::ActionModel *model);
    void gridAttached(SpreadsheetItem *grid);
    // The text the status bar adds ("Calculate", "Circular References: B2").
    [[nodiscard]] QString statusText() const;
    // A document was loaded into the window: the traces, the walks and the
    // Evaluate Formula session belonged to the one before.
    void resetSession();
    // The error indicators' rules (for the grid).
    [[nodiscard]] const CalcEng::ErrorCheckOptions &errorOptions() const { return m_errorOptions; }

    // ---- Function Library (calc_formulas_library.cpp) ----
    // "Most Recently Used", "All", then Excel's categories.
    Q_INVOKABLE QStringList functionCategories() const;
    // [{name, signature, description, category}] of a category ("All",
    // "Most Recently Used" included) filtered by `search` (words matching a
    // name or a description); at most 400.
    Q_INVOKABLE QVariantList functionList(const QString &category, const QString &search) const;
    // {found, name, category, description, signature, args: [{name, optional}], minArgs, maxArgs, repeatSize}.
    Q_INVOKABLE QVariantMap functionInfo(const QString &name) const;
    // Function Arguments' state for `name`, or — empty name — for the call
    // the caret of `formula` is in: {found, name, …functionInfo, values:
    // [text], start, end (the call's span in `formula`, -1 for a new one)}.
    Q_INVOKABLE QVariantMap functionDialogState(const QString &name, const QString &formula, int caret) const;
    // The count of argument fields to show for a call of `name` with `given` arguments filled in.
    Q_INVOKABLE QString functionArgumentName(const QString &name, int index) const;
    // {values: [text per argument], result, formula, error}: each argument's
    // value as Evaluate Formula would show it, the call's result, and the
    // whole formula that OK would enter.
    Q_INVOKABLE QVariantMap previewFunction(const QString &name, const QStringList &args, const QString &formula, int start, int end) const;
    // OK: enters the formula the preview shows into the active cell, one undo
    // step; false with the status bar saying why when it does not parse.
    Q_INVOKABLE bool insertFunction(const QString &name, const QStringList &args, const QString &formula, int start, int end);
    // The call as text, "SUM(A1:A3,B1)": trailing empty optional arguments dropped.
    Q_INVOKABLE QString callText(const QString &name, const QStringList &args) const;
    Q_INVOKABLE void openFunction(const QString &name);   // the category drop-downs: Function Arguments for `name`
    Q_INVOKABLE QStringList categoryActionIds(const QString &category) const;
    [[nodiscard]] QStringList recentFunctions() const;

    // ---- Defined Names (calc_formulas_names.cpp) ----
    // [{name, scope (-1 workbook), scopeName, refersTo, value, comment, isTable, hasError}].
    Q_INVOKABLE QVariantList nameEntries() const;
    [[nodiscard]] QVariantList nameChoices() const;
    // New Name's start: {name, scope, scopes: [{label, index}], refersTo, comment}.
    Q_INVOKABLE QVariantMap newNameState() const;
    // Define Name's OK (`oldScope` -2: a new name): "" or Excel's message.
    Q_INVOKABLE QString saveName(const QString &oldName, int oldScope, const QVariantMap &entry);
    Q_INVOKABLE bool deleteNameEntry(const QString &name, int scope);
    // Create from Selection: {names: [{name, refersTo}], replaces: [names that already exist], skipped: [labels]}.
    Q_INVOKABLE QVariantMap createNamesPreview(bool top, bool left, bool bottom, bool right) const;
    Q_INVOKABLE QString createNames(bool top, bool left, bool bottom, bool right);
    // Paste Name / Use in Formula: `text` with `name` entered at `caret` (or, outside a formula, "=name").
    Q_INVOKABLE QVariantMap pasteName(const QString &text, int caret, const QString &name) const;
    // Paste List: the names and what they refer to, as text cells from the active cell down.
    Q_INVOKABLE void pasteNameList();
    // The name box: the name's range, or an empty string.
    Q_INVOKABLE QString nameTargetText(const QString &name) const;
    // Use in Formula's menu: the window enters `name` at the formula bar's caret.
    Q_INVOKABLE void useName(const QString &name) { emit useNameRequested(name); }

    // ---- Formula Auditing (calc_formulas_audit.cpp, calc_formulas_errors.cpp) ----
    // Evaluate Formula: each call answers the view {text, html, underlineStart,
    // underlineLength, finished, canStepIn, canStepOut, where, depth, result,
    // active}; `active` false when the cell holds no formula.
    Q_INVOKABLE QVariantMap evaluateBegin();
    Q_INVOKABLE QVariantMap evaluateStep();
    Q_INVOKABLE QVariantMap evaluateStepIn();
    Q_INVOKABLE QVariantMap evaluateStepOut();
    Q_INVOKABLE QVariantMap evaluateRestart();
    Q_INVOKABLE void evaluateEnd();
    // Error Checking: steps through the active sheet's errors. {found, complete,
    // index, count, cell, rule, ruleName, title, message, help, formula, fixes:
    // [{id, label}], canShowSteps}.
    Q_INVOKABLE QVariantMap errorCheckBegin();
    Q_INVOKABLE QVariantMap errorCheckNext();
    Q_INVOKABLE QVariantMap errorCheckPrevious();
    Q_INVOKABLE QVariantMap errorCheckIgnore();
    Q_INVOKABLE QVariantMap errorCheckFix(const QString &fix);
    Q_INVOKABLE void errorCheckEditInFormulaBar();
    Q_INVOKABLE void errorCheckShowSteps();
    // The cell's own errors, for a tooltip: [{title, message}].
    Q_INVOKABLE QVariantList errorsAtCursor() const;
    // File ▸ Options ▸ Formulas ▸ Error Checking Rules: {background, rules: [{rule, name, on}], ignored (count)}.
    Q_INVOKABLE QVariantMap errorOptionsState() const;
    Q_INVOKABLE void applyErrorOptions(const QVariantMap &state, bool resetIgnored);
    // Circular References: the cells of each cycle; go to one.
    [[nodiscard]] QVariantList circularCells() const;
    Q_INVOKABLE void goToCircular(int index);
    // Watch Window.
    [[nodiscard]] QVariantList watches() const;
    Q_INVOKABLE QString addWatch(const QString &refText);
    Q_INVOKABLE void deleteWatch(int index);
    Q_INVOKABLE void goToWatch(int index);
    Q_INVOKABLE QString watchDefault() const; // the selection, for Add Watch's field

    // ---- Calculation (calc_formulas_calc.cpp) ----
    [[nodiscard]] bool calculationPending() const;
    [[nodiscard]] int calcMode() const;
    [[nodiscard]] QString circularText() const;
    // Formula options: {mode, calcOnSave, iterate, iterateCount, iterateDelta, precisionAsDisplayed}.
    Q_INVOKABLE QVariantMap calcOptionsState() const;
    // OK: "" or why not; precision as displayed first rounds the constants, permanently.
    Q_INVOKABLE QString applyCalcOptions(const QVariantMap &state);
    // Range picking (see the file comment).
    [[nodiscard]] bool picking() const { return m_picking; }
    [[nodiscard]] QString pickLabel() const { return m_pickLabel; }
    [[nodiscard]] QString pickText() const { return m_pickText; }
    Q_INVOKABLE void beginPick(const QString &label, bool absolute);
    // Ends the session; `accept` false puts nothing — the text is the dialog's.
    Q_INVOKABLE QString endPick();

signals:
    // Dialog requests the window answers (CalcFormulaDialogs.qml).
    void insertFunctionRequested();
    // Formulas ▸ Function Library ▸ <category>, and More Functions… (an empty category): Insert Function.
    void insertFunctionCategoryRequested(const QString &category);
    void functionArgumentsRequested(const QString &name);
    void nameManagerRequested();
    void defineNameRequested();
    void pasteNamesRequested();
    void createNamesRequested();
    void errorCheckingRequested();
    void evaluateFormulaRequested();
    void watchWindowRequested();
    void formulaOptionsRequested();
    void circularWarningRequested();
    void circularListRequested();
    void focusFormulaBarRequested();
    void useNameRequested(const QString &name);
    void calculationChanged();
    void pickChanged();
    void watchesChanged();
    void recentChanged();
    void namesChanged();

private:
    // calc_formulas_audit.cpp
    void traceFrom(bool precedents);
    void removeArrows(int which); // 0 all, 1 precedents, 2 dependents
    void refreshArrows();
    [[nodiscard]] QString traceRootFormula(const CalcEng::CellKey &root) const;
    void toggleShowFormulas(bool on);
    void goToCell(qint32 sheet, const CalcEng::CellAddr &addr);
    [[nodiscard]] QVariantMap evaluateView() const;
    // calc_formulas_errors.cpp
    [[nodiscard]] QVariantMap errorState() const;
    void recheckErrors(bool keepIndex);
    void traceErrorChain();
    // calc_formulas_calc.cpp
    void setMode(CalcEng::CalcSettings::Mode mode);
    void afterContentChanged();
    void updatePickText(); // the pick bar's reference from the grid's selection (and the sheet on show)
    void createFunctionActions(Quick::ActionModel *model);
    void autoSumWith(const QString &function);
    void noteFunctionUsed(const QString &name);
    [[nodiscard]] CalcEng::CellKey cursorKey() const;
    [[nodiscard]] QString activeSheetName() const;

    CalcHost *m_host;
    QPointer<SpreadsheetItem> m_grid;
    // Auditing: the traces, the Evaluate Formula session, the Error Checking walk.
    struct Trace {
        CalcEng::CellKey root;
        bool precedents = true;
        int level = 1;
        bool error = false; // Trace Error: the chain back to the source
        QString rootFormula; // the root's formula when traced: the trace is dropped when that cell no longer holds it
    };
    QList<Trace> m_traces;
    std::unique_ptr<CalcEng::EvalSteps> m_eval;
    QList<CalcEng::CellError> m_errors;
    int m_errorIndex = 0;
    qint32 m_errorSheet = 0;
    CalcEng::ErrorCheckOptions m_errorOptions;
    // Calculation.
    bool m_circularWarned = false;
    bool m_showedPending = false;
    // Picking.
    bool m_picking = false;
    bool m_pickAbsolute = false;
    QString m_pickLabel;
    QString m_pickText;
    qint32 m_pickSheet = 0;
    CalcEng::CellAddr m_pickCell;
    QStringList m_recent;
};

} // namespace QindaOffice::Apps::QindaCalc
