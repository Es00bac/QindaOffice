// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Macros in QindaCalc (M114, D-131): the Developer tab's commands, macro
// security and consent, the Visual Basic editor's model, the Macros dialog,
// runs with progress and Stop, MsgBox/InputBox, the Immediate window, the
// workbook's events and its user-defined functions. calc_vba does the VBA;
// this is the window's side of it (CalcMacros.qml, VbaEditorWindow.qml,
// MacroNoticeBar.qml).
//
// AGENT-GUARD (security, D-131): a workbook's code never runs — not a
// macro, not an event handler, not a user-defined function in a cell —
// until the owner enabled it: Enable Content for this document in this
// session, or the document on the owner's trusted list (≤ 32,
// calc_macro_security.h), or code the owner wrote here in this session.
// Opening, recovering or reverting a document withdraws the consent.
//
// AGENT-NOTE (runs): a run happens on the GUI thread, like Excel's; the
// interpreter's checkpoint processes events every ~40 ms so the running
// dialog (with Stop) paints and answers, and MsgBox/InputBox wait in a
// nested event loop for the window's dialog. The workbook is snapshotted
// before the run's first change and the run becomes ONE undo step
// (SpreadsheetDocument::commitSnapshotStep) — Excel instead clears undo.
// Files: calc_macros.cpp (consent, session, events, commands),
// calc_macros_editor.cpp (editor and Macros dialog), calc_macros_run.cpp
// (runs, dialogs, errors).

#include "calc_macro_security.h"
#include "calc_undo.h"

#include "excel_session.h"
#include "vba_store.h"

#include <QElapsedTimer>
#include <QHash>
#include <QKeyCombination>
#include <QObject>
#include <QPointer>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

#include <functional>
#include <memory>
#include <optional>

namespace QindaTK {
class CodeDocument;
}

namespace QindaOffice::Quick {
class ActionModel;
class MenuTree;
}

class QKeyEvent;

namespace QindaOffice::Apps::QindaCalc {

class CalcHost;

class CalcMacros final : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Owned by CalcHost.")
    Q_PROPERTY(bool hasProject READ hasProject NOTIFY projectChanged)
    Q_PROPERTY(bool enabled READ enabled NOTIFY securityChanged)
    Q_PROPERTY(bool noticeVisible READ noticeVisible NOTIFY securityChanged)
    Q_PROPERTY(QString noticeText READ noticeText NOTIFY securityChanged)
    // Enable Content applies (a readable project, not yet enabled), and
    // the document has a file the trusted list can name.
    Q_PROPERTY(bool canEnable READ canEnable NOTIFY securityChanged)
    Q_PROPERTY(bool canTrust READ canTrust NOTIFY securityChanged)
    Q_PROPERTY(bool running READ running NOTIFY runningChanged)
    Q_PROPERTY(QString progressText READ progressText NOTIFY progressChanged)
    // The running dialog shows once a run has lasted 400 ms (short runs,
    // events among them, never flash a dialog).
    Q_PROPERTY(bool progressVisible READ progressVisible NOTIFY progressChanged)
    Q_PROPERTY(QString immediateText READ immediateText NOTIFY immediateChanged)
    // [{name, display, kind ("document" | "standard" | "class" | "form"), readOnly, missing}]
    Q_PROPERTY(QVariantList modules READ modules NOTIFY projectChanged)
    Q_PROPERTY(QString currentModule READ currentModule NOTIFY currentModuleChanged)
    Q_PROPERTY(QObject *editorDocument READ editorDocument CONSTANT)
    Q_PROPERTY(bool editorReadOnly READ editorReadOnly NOTIFY currentModuleChanged)
    Q_PROPERTY(QString editorNote READ editorNote NOTIFY currentModuleChanged)
    Q_PROPERTY(int editorLine READ editorLine NOTIFY currentModuleChanged)
    Q_PROPERTY(QString compileError READ compileError NOTIFY projectChanged)
    // [{name, module, procedure, description, shortcut}]
    Q_PROPERTY(QVariantList macroList READ macroList NOTIFY projectChanged)
    // [{sequence ("Ctrl+K"), macro}]
    Q_PROPERTY(QVariantList shortcuts READ shortcuts NOTIFY projectChanged)
    Q_PROPERTY(QStringList trustedDocuments READ trustedDocuments NOTIFY securityChanged)
    Q_PROPERTY(bool notifyWhenDisabled READ notifyWhenDisabled WRITE setNotifyWhenDisabled NOTIFY securityChanged)
public:
    explicit CalcMacros(CalcHost *host);
    ~CalcMacros() override;

    // Developer ▸ Visual Basic, Macros, Macro Security, and the menu.
    void createActions(Quick::ActionModel *model);
    void insertMenus(Quick::MenuTree *tree);

    [[nodiscard]] bool hasProject() const;
    [[nodiscard]] bool enabled() const { return m_enabled; }
    [[nodiscard]] bool noticeVisible() const;
    [[nodiscard]] QString noticeText() const;
    [[nodiscard]] bool canEnable() const;
    [[nodiscard]] bool canTrust() const;
    [[nodiscard]] bool running() const { return m_running; }
    [[nodiscard]] QString progressText() const { return m_progress; }
    [[nodiscard]] bool progressVisible() const { return m_progressVisible; }
    [[nodiscard]] QString immediateText() const { return m_immediate.join(QLatin1Char('\n')); }
    [[nodiscard]] QVariantList modules() const;
    [[nodiscard]] QString currentModule() const { return m_current; }
    [[nodiscard]] QObject *editorDocument() const;
    [[nodiscard]] bool editorReadOnly() const;
    [[nodiscard]] QString editorNote() const;
    [[nodiscard]] int editorLine() const { return m_editorLine; }
    [[nodiscard]] QString compileError() const { return m_compileError; }
    [[nodiscard]] QVariantList macroList() const;
    [[nodiscard]] QVariantList shortcuts() const;
    [[nodiscard]] QStringList trustedDocuments() const { return m_security.trusted(); }
    [[nodiscard]] bool notifyWhenDisabled() const { return m_security.notify(); }
    void setNotifyWhenDisabled(bool notify);

    // ---- the host's hooks (calc_macros.cpp) ----
    void documentReplaced();
    void cellsEdited(qint32 sheet, const QindaOffice::Calc::CellRange &range);
    void selectionMoved(qint32 sheet, const QindaOffice::Calc::CellRange &range);
    void contentChanged();
    [[nodiscard]] bool beforeSave(bool saveAs);
    [[nodiscard]] bool beforeClose();
    void saved(); // a save succeeded: a trusted document's fingerprint follows its code
    [[nodiscard]] QString lastFunctionProblem() const;

    // ---- security ----
    // Enable Content: this document, this session; `trust` also adds it to
    // the trusted documents. Workbook_Open (and Auto_Open) run then.
    Q_INVOKABLE void enableContent(bool trust);
    Q_INVOKABLE void dismissNotice();
    Q_INVOKABLE void removeTrusted(const QString &path);
    Q_INVOKABLE void clearTrusted();

    // ---- the Visual Basic editor (calc_macros_editor.cpp) ----
    Q_INVOKABLE void openEditor();
    Q_INVOKABLE void selectModule(const QString &name);
    // The editor's text into the module, as one undo step when it changed.
    Q_INVOKABLE bool commitEditor();
    // "module" or "class": the new module's name, or "" (and a status note).
    Q_INVOKABLE QString insertModule(const QString &kind);
    Q_INVOKABLE QString removeModule(const QString &name);
    Q_INVOKABLE void clearImmediate();
    Q_INVOKABLE void highlightEditor();

    // ---- the Macros dialog ----
    // "" when the macro ran (its errors go to runFailed), else why not.
    Q_INVOKABLE QString runMacro(const QString &name);
    Q_INVOKABLE void stop();
    Q_INVOKABLE QString deleteMacro(const QString &name);
    Q_INVOKABLE QString createMacro(const QString &name);
    Q_INVOKABLE QString editMacro(const QString &name);
    Q_INVOKABLE QVariantMap macroOptions(const QString &name) const;
    Q_INVOKABLE QString setMacroOptions(const QString &name, const QString &shortcut, const QString &description);
    // The editor's F5: the Sub at `position` in the current module (or the
    // Macros dialog when the caret is in none).
    Q_INVOKABLE void runFromEditor(int position);
    // A run-time error's Debug: the editor at that module and line.
    Q_INVOKABLE void debugAt(const QString &module, int line);

    // ---- the window's answers to MsgBox and InputBox (calc_macros_run.cpp) ----
    Q_INVOKABLE void answerMessage(int button);
    Q_INVOKABLE void answerInput(bool ok, const QString &text);
    // Tests answer the dialogs here instead of through the window.
    void setResponders(std::function<int(const QString &, int, const QString &)> message,
                       std::function<std::optional<QString>(const QString &, const QString &, const QString &)> input);

    // The macros' shortcut keys, and the guard while a run is in progress
    // (calc_macros_run.cpp: see the AGENT-GUARD there).
    bool eventFilter(QObject *watched, QEvent *event) override;

signals:
    void projectChanged();
    void securityChanged();
    void runningChanged();
    void progressChanged();
    void immediateChanged();
    void currentModuleChanged();
    void editorRequested();
    void macrosRequested();
    void securityRequested();
    void messageRequested(const QString &prompt, int buttons, const QString &title);
    void inputRequested(const QString &prompt, const QString &title, const QString &initial);
    void passwordRequested(const QString &prompt, const QString &title);
    // A run ended in an error: "Run-time error '1004':" and the text, where.
    void runFailed(const QString &title, const QString &message, const QString &module, int line);

private:
    friend class CalcHost;
    // calc_macros.cpp
    [[nodiscard]] QindaOffice::Calc::Workbook *workbook() const;
    CalcVba::ExcelSession *session();
    void dropSession();
    void installFunctions();
    void reloadProject();
    void setEnabled(bool enabled);
    [[nodiscard]] QString documentPath() const;
    // calc_macros_editor.cpp
    void createProject(); // ThisWorkbook and the sheets' modules
    [[nodiscard]] qsizetype moduleIndex(const QString &name) const;
    void commitProject(const WorkbookSnapshot &before, const QString &undoText);
    void loadEditor();
    [[nodiscard]] QPair<QString, QString> locateMacro(const QString &name) const; // module, procedure
    // calc_macros_run.cpp
    Vba::RunResult execute(const QString &undoText, const std::function<Vba::RunResult(CalcVba::ExcelSession &)> &body);
    void report(const Vba::RunResult &result);
    [[nodiscard]] CalcVba::SessionUi sessionUi();
    void applyView();
    // The macros' shortcut keys (after the code or the consent changed),
    // and the application filter, on while code runs or keys exist.
    void refreshKeys();
    void updateFilter();
    [[nodiscard]] QString macroForKey(QObject *watched, const QKeyEvent *key);

    CalcHost *m_host;
    CalcMacroSecurity m_security;
    std::unique_ptr<CalcVba::ExcelSession> m_session;
    QList<QindaOffice::Calc::VbaModuleSource> m_loaded; // what the session runs
    QList<QindaOffice::Calc::VbaModuleSource> m_seen;   // the code projectChanged last announced
    // macroList() for the code it was worked out from (parsing is not free).
    mutable QList<QindaOffice::Calc::VbaModuleSource> m_listedFrom;
    mutable QVariantList m_listed;
    mutable bool m_listValid = false;
    bool m_enabled = false;
    bool m_noticeDismissed = false;
    bool m_running = false;
    bool m_stop = false;
    bool m_firing = false; // an event handler is running
    bool m_waiting = false; // MsgBox / InputBox is up
    bool m_progressVisible = false;
    bool m_calculateQueued = false; // Worksheet_Calculate is coming
    bool m_filtering = false;
    QHash<QKeyCombination, QString> m_keys; // a macro's Ctrl+letter → its name
    QElapsedTimer m_runClock;
    QString m_progress;
    QStringList m_immediate;
    QString m_compileError;
    // The editor: one document showing the current module's visible code.
    QindaTK::CodeDocument *m_editor = nullptr;
    QString m_current;
    QString m_editorBaseline;
    int m_editorLine = 0;
    // The undo step of the run in progress (taken before its first change).
    std::shared_ptr<WorkbookSnapshot> m_before;
    // MsgBox / InputBox waiting for the window.
    std::optional<int> m_messageAnswer;
    std::optional<std::optional<QString>> m_inputAnswer;
    std::function<int(const QString &, int, const QString &)> m_messageResponder;
    std::function<std::optional<QString>(const QString &, const QString &, const QString &)> m_inputResponder;
};

} // namespace QindaOffice::Apps::QindaCalc
