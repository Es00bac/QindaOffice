// SPDX-License-Identifier: GPL-3.0-or-later
// CalcMacros' runs (calc_macros.h): the session's UI — MsgBox and InputBox
// through the window (a nested event loop waits for the answer), the
// Immediate window, the status bar, the checkpoint that keeps the window
// painting and Stop working — the one undo step a run makes, the view it
// leaves, and Excel's run-time error report.

#include "calc_macros.h"
#include "calc_clipboard.h"

#include "calc_host.h"
#include "calc_edit_access.h"
#include "calc_edit_ranges.h"
#include "calc_review.h"
#include "calc_windows_identity.h"

#include <QCoreApplication>
#include <QEventLoop>
#include <QFont>
#include <QFontMetricsF>
#include <QKeyEvent>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTimer>

namespace QindaOffice::Apps::QindaCalc {

namespace {
constexpr int kImmediateLines = 1000;
constexpr qint64 kProgressAfterMs = 400;

// MsgBox and InputBox wait here; `m_waiting` lets input through meanwhile.
struct Waiting {
    bool &flag;
    explicit Waiting(bool &f) : flag(f) { flag = true; }
    ~Waiting() { flag = false; }
};
} // namespace

// AGENT-GUARD (runs): installed on the application while a macro runs.
// Nothing but the run may change the workbook — an undo, a typed cell or
// a command under a running macro would pull the workbook from under the
// interpreter (its Range objects hold sheets). So every shortcut is
// swallowed (QtGui's QShortcut fires before Qt Quick's modal popups could
// block it), and keyboard and pointer input reach the windows only while
// the run's own dialogs are up: MsgBox, InputBox and the running dialog
// with Stop, all modal, so the grid behind them takes nothing. Ctrl+Break
// stops the run, and so does Esc when no MsgBox/InputBox is waiting.
//
// AGENT-NOTE (shortcuts): a macro's Ctrl+letter (Macro Options) outranks
// the window's own command on that key, as in Excel (Ctrl+K runs the
// macro, not Insert Link) — so it is taken here, before QShortcutMap,
// by accepting ShortcutOverride, and run on the KeyPress that follows. Only
// in this document's window, with its macros enabled, and not while a
// dialog of it is open.
bool CalcMacros::eventFilter(QObject *watched, QEvent *event)
{
    if (!m_running) {
        if (event->type() != QEvent::ShortcutOverride && event->type() != QEvent::KeyPress) return false;
        const QString macro = macroForKey(watched, static_cast<QKeyEvent *>(event));
        if (macro.isEmpty()) return false;
        if (event->type() == QEvent::ShortcutOverride) {
            event->accept();
            return true;
        }
        QTimer::singleShot(0, this, [this, macro] {
            const QString why = runMacro(macro);
            if (!why.isEmpty()) m_host->showStatusMessage(why, 8000);
        });
        return true;
    }
    const auto *review = m_host->review();
    const bool rangePrompt = review && review->editRanges()->unlockPending();
    const bool allowed = m_waiting || m_progressVisible || rangePrompt;
    switch (event->type()) {
    case QEvent::ShortcutOverride:
        event->accept(); // "the focus takes this key itself": no shortcut fires
        return true;
    case QEvent::KeyPress: {
        const auto *key = static_cast<QKeyEvent *>(event);
        const bool breakKey = key->key() == Qt::Key_Cancel
            || (key->key() == Qt::Key_Pause && key->modifiers().testFlag(Qt::ControlModifier));
        if (breakKey || (key->key() == Qt::Key_Escape && !m_waiting && !rangePrompt)) {
            stop();
            return true;
        }
        return !allowed;
    }
    case QEvent::KeyRelease:
    case QEvent::MouseButtonPress:
    case QEvent::MouseButtonRelease:
    case QEvent::MouseButtonDblClick:
    case QEvent::MouseMove:
    case QEvent::Wheel:
    case QEvent::TouchBegin:
    case QEvent::TouchUpdate:
    case QEvent::TouchEnd:
    case QEvent::TabletPress:
    case QEvent::TabletMove:
    case QEvent::TabletRelease:
    case QEvent::ContextMenu:
    case QEvent::InputMethod:
        return !allowed;
    default:
        return false;
    }
}

CalcVba::SessionUi CalcMacros::sessionUi()
{
    CalcVba::SessionUi ui;
    ui.msgBox = [this](const QString &prompt, int buttons, const QString &title) {
        if (m_messageResponder) return m_messageResponder(prompt, buttons, title);
        const Waiting waiting(m_waiting);
        m_messageAnswer.reset();
        emit messageRequested(prompt, buttons, title);
        QEventLoop wait;
        while (!m_messageAnswer && !m_stop) {
            wait.processEvents(QEventLoop::AllEvents | QEventLoop::WaitForMoreEvents, 50);
        }
        return m_messageAnswer.value_or(2); // vbCancel when stopped
    };
    ui.inputBox = [this](const QString &prompt, const QString &title, const QString &initial) -> std::optional<QString> {
        if (m_inputResponder) return m_inputResponder(prompt, title, initial);
        const Waiting waiting(m_waiting);
        m_inputAnswer.reset();
        emit inputRequested(prompt, title, initial);
        QEventLoop wait;
        while (!m_inputAnswer && !m_stop) {
            wait.processEvents(QEventLoop::AllEvents | QEventLoop::WaitForMoreEvents, 50);
        }
        return m_inputAnswer ? *m_inputAnswer : std::nullopt;
    };
    ui.passwordBox = [this](const QString &prompt, const QString &title) -> std::optional<QString> {
        if (m_inputResponder) return m_inputResponder(prompt, title, {});
        const Waiting waiting(m_waiting);
        m_inputAnswer.reset(); emit passwordRequested(prompt, title);
        QEventLoop wait;
        while (!m_inputAnswer && !m_stop) wait.processEvents(QEventLoop::AllEvents | QEventLoop::WaitForMoreEvents, 50);
        const auto answer = m_inputAnswer ? *m_inputAnswer : std::nullopt;
        m_inputAnswer.reset(); return answer;
    };
    ui.immediate = [this](const QString &line) {
        m_immediate.append(line);
        while (m_immediate.size() > kImmediateLines) m_immediate.removeFirst();
        emit immediateChanged();
    };
    ui.checkpoint = [this] {
        if (m_session) {
            m_progress = tr("Running… %1 statements").arg(QLocale().toString(m_session->interpreter().statementCount()));
            if (m_runClock.elapsed() >= kProgressAfterMs) m_progressVisible = true;
            emit progressChanged();
        }
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
        return m_stop;
    };
    ui.doEvents = [] { QCoreApplication::processEvents(QEventLoop::AllEvents, 20); };
    ui.statusBar = [this](const QString &text) { m_host->showStatusMessage(text, text.isEmpty() ? 1 : 0); };
    ui.aboutToChange = [this] {
        if (!m_before) m_before = m_host->spreadsheetDocument()->snapshotNow();
    };
    ui.viewChanged = [this] {
        if (m_running && m_session && m_session->screenUpdating()) applyView();
    };
    ui.save = [this] {
        m_host->save();
        return !m_host->spreadsheetDocument()->isDirty();
    };
    ui.isSaved = [this] { return !m_host->spreadsheetDocument()->isDirty(); };
    ui.fullName = [this] { return documentPath(); };
    ui.clipboardDocumentId = [this] { return clipDocumentId(m_host->spreadsheetDocument()); };
    ui.clipboardWrite = [](const CalcTransfer::ClipBlock &clip) { copyBlockToClipboard(clip); };
    ui.clipboardRead = [] { return clipboardBlock(); };
    ui.clipboardCutSource = [this]() -> std::optional<CalcVba::SessionCut> {
        const auto source=pendingCutSource(m_host->spreadsheetDocument());
        if(!source) return std::nullopt;
        return CalcVba::SessionCut{source->sheet,source->range,source->token};
    };
    ui.clipboardCutConsumed = [](const QByteArray &token) { consumePendingCut(token); };
    ui.clipboardCutCancelled = [] { cancelPendingCut(); };
    ui.authorizeCells = [this](qint32 sheet, const QindaOffice::Calc::CellRange &range) {
        return m_host->spreadsheetDocument()->editAccess()->authorize(sheet, range).isEmpty();
    };
    ui.protectionChanging = [this](qint32 sheet) { m_host->spreadsheetDocument()->editAccess()->invalidateSheet(sheet); };
    ui.unlockEditRange = [this](qint32 sheet, const QByteArray &key, const std::optional<QString> &password) {
        return m_host->review()->editRanges()->unlockForMacro(sheet, key, password);
    };
    ui.resolveWindowsPrincipal = [](const QString &name) { return awaitWindowsPrincipal(name, true); };
    ui.windowsPrincipalName = [](const QString &sid) { return awaitWindowsPrincipal(sid, false); };
    ui.textWidth = [](const QString &text, const QindaOffice::Calc::CellStyle &style) {
        QFont font(style.fontFamily.isEmpty() ? QStringLiteral("Calibri") : style.fontFamily);
        font.setPointSizeF(style.fontSize > 0 ? style.fontSize : 11);
        font.setBold(style.bold);
        font.setItalic(style.italic);
        return QFontMetricsF(font).horizontalAdvance(text);
    };
    return ui;
}

void CalcMacros::applyView()
{
    if (!m_session) return;
    SpreadsheetDocument *doc = m_host->spreadsheetDocument();
    const qint32 engine = m_session->activeSheet();
    if (engine != doc->activeSheet() && engine >= 0 && engine < workbook()->sheetCount()) {
        const qint32 view = m_host->viewSheetIndex(engine);
        if (view >= 0) m_host->setActiveSheet(view);
    }
    if (SpreadsheetItem *grid = m_host->grid()) {
        const QindaOffice::Calc::CellAddr active = m_session->activeCell();
        grid->setSelectionState(m_session->selectionAreas(), active);
        grid->refreshAll();
    }
}

Vba::RunResult CalcMacros::execute(const QString &undoText, const std::function<Vba::RunResult(CalcVba::ExcelSession &)> &body)
{
    CalcVba::ExcelSession *s = session();
    if (!s || m_running) return {};
    SpreadsheetDocument *doc = m_host->spreadsheetDocument();
    // The run starts where the window is.
    const SpreadsheetItem *grid = m_host->grid();
    const QindaOffice::Calc::CellRange selection = grid ? grid->selectionRange() : QindaOffice::Calc::CellRange{{0, 0}, {0, 0}};
    const QindaOffice::Calc::CellAddr cursor = grid ? grid->cursorCell() : QindaOffice::Calc::CellAddr{0, 0};
    s->setView(doc->activeSheet(), selection, cursor);
    if (grid) s->setSelectionAreas(grid->selectionAreas());
    QStringList sheetsBefore;
    for (qint32 i = 0; i < workbook()->sheetCount(); ++i) sheetsBefore.append(workbook()->sheetName(i));
    m_before.reset();
    m_stop = false;
    m_running = true;
    m_firing = true;
    m_progress.clear();
    m_progressVisible = false;
    m_runClock.start();
    updateFilter();
    emit runningChanged();
    emit currentModuleChanged(); // the editor is read-only while code runs
    Vba::RunResult result = body(*s);
    if (m_stop && !result.stopped) {
        result.ok = false; result.stopped = true; result.stopReason = tr("Code execution has been interrupted");
    }
    m_running = false;
    updateFilter();
    m_progressVisible = false;
    emit progressChanged();
    emit runningChanged();
    emit currentModuleChanged();
    QStringList sheetsAfter;
    for (qint32 i = 0; i < workbook()->sheetCount(); ++i) sheetsAfter.append(workbook()->sheetName(i));
    if (m_before) {
        // The whole run is one undo step (D-131).
        doc->commitSnapshotStep(*m_before, undoText, sheetsBefore != sheetsAfter);
        m_before.reset();
    }
    if(const auto cut=m_session ? m_session->takePendingCut() : std::optional<CalcVba::SessionCut>{}) {
        const auto shape=cut->range.topLeft.row==0 && cut->range.bottomRight.row==Calc::Sheet::kMaxRows-1 ? ClipShape::Columns
            : cut->range.topLeft.col==0 && cut->range.bottomRight.col==Calc::Sheet::kMaxCols-1 ? ClipShape::Rows : ClipShape::Cells;
        if(!cutRangeToClipboard(doc,cut->range,shape,cut->sheet)) m_host->showStatusMessage(tr("The selected cells could not be cut to the clipboard."),8000);
    }
    // The view the run left; its own selection events do not run code again.
    applyView();
    m_firing = false;
    m_host->refreshGrid();
    emit m_host->cursorChanged();
    if (!result.ok) report(result);
    if (const QString problem = m_session ? m_session->lastFunctionProblem() : QString(); !problem.isEmpty())
        m_host->showStatusMessage(problem, 8000);
    return result;
}

void CalcMacros::report(const Vba::RunResult &result)
{
    if (result.stopped) {
        emit runFailed(tr("Macro stopped"), result.stopReason, result.module, result.line);
        return;
    }
    emit runFailed(tr("Run-time error '%1':").arg(result.errorNumber), result.errorText, result.module, result.line);
}

QString CalcMacros::macroForKey(QObject *watched, const QKeyEvent *key)
{
    if (!m_enabled || m_keys.isEmpty()) return {};
    const QString macro = m_keys.value(key->keyCombination());
    if (macro.isEmpty()) return {};
    QQuickWindow *window = m_host->window();
    if (window == nullptr || !window->isActive()) return {};
    // Only this window, and not under one of its dialogs (popups).
    const auto *item = qobject_cast<const QQuickItem *>(watched);
    if (item == nullptr && watched != window) return {};
    if (item != nullptr && item->window() != window) return {};
    for (const QQuickItem *at = window->activeFocusItem(); at != nullptr; at = at->parentItem()) {
        if (QLatin1String(at->metaObject()->className()).contains(QLatin1String("PopupItem"))) return {};
    }
    return macro;
}

void CalcMacros::refreshKeys()
{
    m_keys.clear();
    if (m_enabled) {
        for (const QVariant &v : shortcuts()) {
            const QVariantMap entry = v.toMap();
            const QKeySequence sequence(entry.value(QStringLiteral("sequence")).toString());
            if (!sequence.isEmpty()) m_keys.insert(sequence[0], entry.value(QStringLiteral("macro")).toString());
        }
    }
    updateFilter();
}

void CalcMacros::updateFilter()
{
    const bool want = m_running || !m_keys.isEmpty();
    if (want == m_filtering) return;
    m_filtering = want;
    if (want) QCoreApplication::instance()->installEventFilter(this);
    else QCoreApplication::instance()->removeEventFilter(this);
}

QString CalcMacros::runMacro(const QString &name)
{
    if (m_running) return tr("A macro is already running.");
    if (!workbook()->vba.runnable()) return tr("This workbook has no macros to run.");
    if (!m_enabled)
        return tr("Because of your security settings, macros have been disabled. Use Enable Content in the message bar to run them.");
    commitEditor();
    if (!session()) return tr("The macros could not be started.");
    if (!m_compileError.isEmpty()) {
        emit runFailed(tr("Compile error"), m_compileError, QString(), 0);
        return m_compileError;
    }
    if (locateMacro(name).first.isEmpty()) return tr("Cannot run the macro '%1'. The macro may not be available in this workbook.").arg(name);
    execute(name, [name](CalcVba::ExcelSession &s) { return s.runMacro(name); });
    return {};
}

void CalcMacros::stop()
{
    m_stop = true;
    if (m_running) m_host->review()->editRanges()->cancelPendingUnlock();
    if (m_session) m_session->interpreter().requestStop();
}

void CalcMacros::answerMessage(int button)
{
    m_messageAnswer = button;
}

void CalcMacros::answerInput(bool ok, const QString &text)
{
    m_inputAnswer = ok ? std::optional<QString>(text) : std::optional<QString>();
}

void CalcMacros::setResponders(std::function<int(const QString &, int, const QString &)> message,
                               std::function<std::optional<QString>(const QString &, const QString &, const QString &)> input)
{
    m_messageResponder = std::move(message);
    m_inputResponder = std::move(input);
}

} // namespace QindaOffice::Apps::QindaCalc
