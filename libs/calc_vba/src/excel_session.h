// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Excel's object model for VBA over a calc_engine workbook (M114, D-131):
// one ExcelSession per open workbook whose macros the owner enabled. It
// owns the interpreter (vba_runtime) loaded with the workbook's modules
// (Workbook::vba), answers its global names with Application's members —
// Range, Cells, ActiveSheet, Worksheets, WorksheetFunction, … — and gives
// the workbook its user-defined functions (Workbook::setUserFunctions).
//
// Every change a macro makes goes through calc_engine's own operations
// (cell input as typed, structure edits, the style table, defined names),
// so formulas follow and recalculation happens as for the window's edits.
// The session never pushes undo steps: before a run's first change it
// calls SessionUi::aboutToChange, where QindaCalc takes the snapshot that
// makes the whole run one undo step (D-131).
//
// AGENT-CONTRACT (threading): the GUI thread only, like the workbook. The
// application drives MsgBox/InputBox/DoEvents through SessionUi; a run is
// stopped through checkpoint() (Ctrl+Break) and leaves the workbook
// consistent — it stops between statements.

#include "vba_interpreter.h"
#include "workbook.h"
#include "cell_paste.h"

#include <QString>

#include <functional>
#include <memory>
#include <optional>

namespace QindaOffice::CalcVba {

namespace Calc = QindaOffice::Calc;

struct SessionCut { qint32 sheet = -1; Calc::CellRange range; QByteArray token; };

struct SessionUi {
    std::function<int(const QString &prompt, int buttons, const QString &title)> msgBox;
    std::function<std::optional<QString>(const QString &prompt, const QString &title, const QString &initial)> inputBox;
    std::function<std::optional<QString>(const QString &prompt, const QString &title)> passwordBox;
    std::function<void(const QString &line)> immediate;   // Debug.Print
    std::function<bool()> checkpoint;                     // events processed; true = stop the run
    std::function<void()> doEvents;
    std::function<void(const QString &text)> statusBar;   // empty: the application's own text
    std::function<void()> aboutToChange;                  // before the first change of a run
    std::function<void()> viewChanged;                    // active sheet or selection moved (ScreenUpdating on)
    std::function<bool()> save;                           // ThisWorkbook.Save
    std::function<bool()> isSaved;                        // the document has no unsaved changes
    std::function<QString()> fullName;                    // the file's path ("" when unsaved)
    std::function<QString()> clipboardDocumentId;
    std::function<void(const CalcTransfer::ClipBlock &)> clipboardWrite;
    std::function<CalcTransfer::ClipBlock()> clipboardRead;
    // Trusted process-local capability: MIME data alone can never authorize deletion.
    std::function<std::optional<SessionCut>()> clipboardCutSource;
    std::function<void(const QByteArray &)> clipboardCutConsumed;
    std::function<void()> clipboardCutCancelled;
    // Optional document-session range authorization, including password prompts.
    // False refuses before mutation. No callback: passwordless definitions only.
    std::function<bool(qint32 sheet, const Calc::CellRange &)> authorizeCells;
    std::function<void(qint32 sheet)> protectionChanging; // invalidate range grants before Protect/Unprotect
    // Explicit AllowEditRange.Unprotect. Password omission may prompt; an
    // explicit empty string must not be confused with an omitted argument.
    std::function<bool(qint32 sheet, const QByteArray &definitionKey, const std::optional<QString> &password)> unlockEditRange;
    std::function<QString(const QString &name)> resolveWindowsPrincipal; // trusted name -> SID, empty on failure
    std::function<QString(const QString &sid)> windowsPrincipalName; // SID -> display name, empty when unavailable
    // A cell's text width in pixels with its style (AutoFit); an estimate
    // from the character count when unset.
    std::function<qreal(const QString &text, const Calc::CellStyle &style)> textWidth;
};

struct SessionState;

class ExcelSession {
public:
    ExcelSession(Calc::Workbook *workbook, SessionUi ui);
    ~ExcelSession();
    ExcelSession(const ExcelSession &) = delete;
    ExcelSession &operator=(const ExcelSession &) = delete;

    // (Re)loads the project from workbook->vba (module variables reset).
    bool loadProject(QList<Vba::CompileError> *errors);
    [[nodiscard]] Vba::Interpreter &interpreter();
    [[nodiscard]] QList<Vba::MacroInfo> macros() const;

    // The view a run starts from and the one it leaves.
    void setView(qint32 activeSheet, const Calc::CellRange &selection, const Calc::CellAddr &activeCell);
    void setSelectionAreas(const QList<Calc::CellRange> &);
    [[nodiscard]] QList<Calc::CellRange> selectionAreas() const;
    [[nodiscard]] qint32 activeSheet() const;
    [[nodiscard]] Calc::CellRange selection() const;
    [[nodiscard]] Calc::CellAddr activeCell() const;

    // Host publishes a native pending Cut after committing the macro's one Undo
    // step, so its own batched contentChanged signal cannot invalidate it.
    [[nodiscard]] std::optional<SessionCut> takePendingCut();

    // A macro by name ("Macro1", "Module1.Macro1", "Sheet1.Macro2").
    Vba::RunResult runMacro(const QString &name);
    // Events (when EnableEvents is True and the handler exists); false when
    // nothing ran. Cancel arguments come back through `cancel`.
    bool fireWorkbookOpen(Vba::RunResult *result = nullptr);
    bool fireBeforeSave(bool saveAsUi, bool *cancel, Vba::RunResult *result = nullptr);
    bool fireBeforeClose(bool *cancel, Vba::RunResult *result = nullptr);
    bool fireSheetChange(qint32 sheet, const Calc::CellRange &range, Vba::RunResult *result = nullptr);
    bool fireSelectionChange(qint32 sheet, const Calc::CellRange &range, Vba::RunResult *result = nullptr);
    bool fireAreaSelectionChange(qint32 sheet, const QList<Calc::CellRange> &, Vba::RunResult *result = nullptr);
    bool fireSheetCalculate(qint32 sheet, Vba::RunResult *result = nullptr);
    [[nodiscard]] bool hasHandler(qint32 sheet, const QString &procedure) const;

    // Application state: EnableEvents lasts; ScreenUpdating, StatusBar and
    // Calculation are put back after every run (Excel restores them too).
    [[nodiscard]] bool enableEvents() const;
    [[nodiscard]] bool screenUpdating() const;
    // The last run changed the workbook (each run starts unchanged).
    [[nodiscard]] bool changed() const;
    void resetChanged();
    // Call after external edits/Undo; expires session protection modes whose
    // sheet or protection metadata changed. No workbook mutation or history.
    void refreshProtectionState();

    // The user-defined functions to install (Workbook::setUserFunctions);
    // each call is bounded by `budgetMs` when it is not inside a run.
    [[nodiscard]] std::shared_ptr<Calc::UserFunctionProvider> userFunctions(qint64 budgetMs = 2000);
    // The last UDF that ran out of time or failed, for a status message.
    [[nodiscard]] QString lastFunctionProblem() const;

private:
    std::shared_ptr<SessionState> m_state;
};

} // namespace QindaOffice::CalcVba
