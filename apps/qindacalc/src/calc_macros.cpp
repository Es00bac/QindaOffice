// SPDX-License-Identifier: GPL-3.0-or-later
// CalcMacros (calc_macros.h): consent and security, the session over the
// workbook, the events the window raises, and the Developer commands.

#include "calc_macros.h"

#include "calc_host.h"

#include "action_model.h"
#include "menu_tree.h"
#include "standard_actions.h"
#include "vba_source.h"

#include <code_document.h>

#include <QCoreApplication>
#include <QTimer>

namespace QindaOffice::Apps::QindaCalc {

namespace ActionId = Quick::ActionId;
using Quick::ActionEntry;
using Quick::MenuNode;

CalcMacros::CalcMacros(CalcHost *host)
    : QObject(host)
    , m_host(host)
    , m_editor(new QindaTK::CodeDocument(this))
{
    // The shortcut keys follow the code and the consent.
    connect(this, &CalcMacros::projectChanged, this, &CalcMacros::refreshKeys);
    connect(this, &CalcMacros::securityChanged, this, &CalcMacros::refreshKeys);
}

CalcMacros::~CalcMacros()
{
    if (m_filtering) QCoreApplication::instance()->removeEventFilter(this);
    dropSession();
}

void CalcMacros::createActions(Quick::ActionModel *model)
{
    ActionEntry *vb = model->add(QString::fromLatin1(ActionId::kCalcVisualBasic), tr("&Visual Basic"),
                                 QKeySequence(Qt::ALT | Qt::Key_F11), QStringLiteral("code"));
    connect(vb, &ActionEntry::triggered, this, &CalcMacros::openEditor);
    ActionEntry *macros = model->add(QString::fromLatin1(ActionId::kCalcMacros), tr("&Macros…"),
                                     QKeySequence(Qt::ALT | Qt::Key_F8), QStringLiteral("scroll-text"));
    connect(macros, &ActionEntry::triggered, this, [this] {
        if (!m_running) emit macrosRequested();
    });
    ActionEntry *security = model->add(QString::fromLatin1(ActionId::kCalcMacroSecurity), tr("Macro &Security…"), {},
                                       QStringLiteral("lock"));
    connect(security, &ActionEntry::triggered, this, [this] {
        if (!m_running) emit securityRequested();
    });
}

void CalcMacros::insertMenus(Quick::MenuTree *tree)
{
    // AGENT-GUARD: the exported tree is near the desktop validator's 1,024
    // items; one submenu with its three commands, nothing per option.
    const auto a = [](const char *id) { return MenuNode::action(QString::fromLatin1(id)); };
    tree->insertMenuBefore(QStringLiteral("aiMenu"),
                           MenuNode::submenu(QStringLiteral("calcDeveloperMenu"), tr("De&veloper"),
                                             {a(ActionId::kCalcVisualBasic), a(ActionId::kCalcMacros),
                                              a(ActionId::kCalcMacroSecurity)}));
}

QindaOffice::Calc::Workbook *CalcMacros::workbook() const
{
    return m_host->spreadsheetDocument()->workbook();
}

QString CalcMacros::documentPath() const
{
    return m_host->spreadsheetDocument()->canonicalPath();
}

bool CalcMacros::hasProject() const
{
    return workbook()->vba.present();
}

bool CalcMacros::noticeVisible() const
{
    return hasProject() && !m_enabled && !m_noticeDismissed && m_security.notify();
}

QString CalcMacros::noticeText() const
{
    const QindaOffice::Calc::WorkbookVba &vba = workbook()->vba;
    if (vba.state == QindaOffice::Calc::WorkbookVba::State::Unreadable)
        return tr("This workbook's macros could not be read. They are kept as they are when you save.");
    return tr("Macros have been disabled.");
}

bool CalcMacros::canEnable() const
{
    return !m_enabled && workbook()->vba.runnable();
}

bool CalcMacros::canTrust() const
{
    return canEnable() && !documentPath().isEmpty();
}

void CalcMacros::setNotifyWhenDisabled(bool notify)
{
    m_security.setNotify(notify);
    emit securityChanged();
}

void CalcMacros::setEnabled(bool enabled)
{
    if (m_enabled == enabled) return;
    m_enabled = enabled;
    emit securityChanged();
}

CalcVba::ExcelSession *CalcMacros::session()
{
    if (!m_enabled || !workbook()->vba.runnable()) return nullptr;
    if (!m_session) {
        m_session = std::make_unique<CalcVba::ExcelSession>(workbook(), sessionUi());
        reloadProject();
    }
    return m_session.get();
}

void CalcMacros::reloadProject()
{
    if (!m_session) return;
    QList<Vba::CompileError> errors;
    m_session->loadProject(&errors);
    m_loaded = workbook()->vba.modules;
    m_compileError = errors.isEmpty() ? QString()
                                      : tr("Compile error in %1, line %2: %3").arg(errors.first().module).arg(errors.first().line).arg(errors.first().message);
    installFunctions();
    emit projectChanged();
}

void CalcMacros::installFunctions()
{
    if (!m_session) return;
    workbook()->setUserFunctions(m_session->userFunctions());
    m_host->refreshGrid();
}

void CalcMacros::dropSession()
{
    if (m_host && m_host->spreadsheetDocument()) workbook()->setUserFunctions(nullptr);
    m_session.reset();
    m_loaded.clear();
}

void CalcMacros::documentReplaced()
{
    // A new document: no consent carries over (AGENT-GUARD in the header).
    dropSession();
    m_noticeDismissed = false;
    m_compileError.clear();
    m_current.clear();
    m_editorBaseline.clear();
    m_editor->setText(QString());
    const QindaOffice::Calc::WorkbookVba &vba = workbook()->vba;
    m_seen = vba.modules;
    m_enabled = vba.runnable() && m_security.isTrusted(documentPath(), CalcMacroSecurity::fingerprint(vba));
    emit securityChanged();
    emit projectChanged();
    emit currentModuleChanged();
    if (m_enabled) {
        QTimer::singleShot(0, this, [this] {
            if (!session()) return;
            execute(tr("Workbook_Open"), [](CalcVba::ExcelSession &s) {
                Vba::RunResult r;
                s.fireWorkbookOpen(&r);
                return r;
            });
        });
    }
}

void CalcMacros::enableContent(bool trust)
{
    if (m_enabled || !workbook()->vba.runnable()) return;
    if (trust && !documentPath().isEmpty()) m_security.trust(documentPath(), CalcMacroSecurity::fingerprint(workbook()->vba));
    setEnabled(true);
    if (!session()) return;
    execute(tr("Workbook_Open"), [](CalcVba::ExcelSession &s) {
        Vba::RunResult r;
        s.fireWorkbookOpen(&r);
        return r;
    });
}

void CalcMacros::dismissNotice()
{
    m_noticeDismissed = true;
    emit securityChanged();
}

void CalcMacros::removeTrusted(const QString &path)
{
    m_security.remove(path);
    emit securityChanged();
}

void CalcMacros::clearTrusted()
{
    m_security.clear();
    emit securityChanged();
}

void CalcMacros::contentChanged()
{
    if (m_session) m_session->refreshProtectionState();
    // An edit, undo or redo may have put other code in place.
    const QList<QindaOffice::Calc::VbaModuleSource> &modules = workbook()->vba.modules;
    if (modules != m_seen) {
        m_seen = modules;
        if (m_session && modules != m_loaded) reloadProject(); // announces it
        else emit projectChanged();
    }
    if (!m_current.isEmpty() && m_editor->text() == m_editorBaseline) {
        const qsizetype at = moduleIndex(m_current);
        const QString shown = at >= 0 ? Vba::visibleCode(workbook()->vba.modules.at(at).code) : QString();
        if (at >= 0 && shown != m_editorBaseline) loadEditor();
    }
    // Worksheet_Calculate for the active sheet when it holds formulas.
    if (m_enabled && !m_running && !m_firing && m_session) {
        const qint32 sheet = m_host->spreadsheetDocument()->activeSheet();
        if (m_session->hasHandler(sheet, QStringLiteral("Worksheet_Calculate"))) {
            bool formulas = false;
            const auto &cells = workbook()->sheetAt(sheet).cells();
            for (auto it = cells.constBegin(); it != cells.constEnd() && !formulas; ++it) formulas = it.value().hasFormula();
            if (formulas && !m_calculateQueued) {
                m_calculateQueued = true; // one handler run for a burst of changes
                QTimer::singleShot(0, this, [this, sheet] {
                    m_calculateQueued = false;
                    if (!m_session || m_running || m_firing) return;
                    execute(tr("Worksheet_Calculate"), [sheet](CalcVba::ExcelSession &s) {
                        Vba::RunResult r;
                        s.fireSheetCalculate(sheet, &r);
                        return r;
                    });
                });
            }
        }
    }
}

void CalcMacros::cellsEdited(qint32 sheet, const QindaOffice::Calc::CellRange &range)
{
    if (!m_enabled || m_running || m_firing || !session()) return;
    if (!m_session->hasHandler(sheet, QStringLiteral("Worksheet_Change"))
        && !m_session->interpreter().hasProcedure(workbook()->source.codeName, QStringLiteral("Workbook_SheetChange"))) {
        return;
    }
    execute(tr("Worksheet_Change"), [sheet, range](CalcVba::ExcelSession &s) {
        Vba::RunResult r;
        s.fireSheetChange(sheet, range, &r);
        return r;
    });
}

void CalcMacros::selectionMoved(qint32 sheet, const QindaOffice::Calc::CellRange &range)
{
    if (!m_enabled || m_running || m_firing || !m_session) return;
    if (!m_session->hasHandler(sheet, QStringLiteral("Worksheet_SelectionChange"))
        && !m_session->interpreter().hasProcedure(workbook()->source.codeName, QStringLiteral("Workbook_SheetSelectionChange"))) return;
    const auto areas = m_host->grid() ? m_host->grid()->selectionAreas() : QList<QindaOffice::Calc::CellRange>{range};
    execute(tr("Worksheet_SelectionChange"), [sheet, areas](CalcVba::ExcelSession &s) {
        Vba::RunResult r;
        s.fireAreaSelectionChange(sheet, areas, &r);
        return r;
    });
}

bool CalcMacros::beforeSave(bool saveAs)
{
    commitEditor();
    if (!m_enabled || m_running || !session()) return true;
    bool cancel = false;
    execute(tr("Workbook_BeforeSave"), [saveAs, &cancel](CalcVba::ExcelSession &s) {
        Vba::RunResult r;
        s.fireBeforeSave(saveAs, &cancel, &r);
        return r;
    });
    return !cancel;
}

bool CalcMacros::beforeClose()
{
    if (m_running) return false; // stop the macro first
    commitEditor();
    if (!m_enabled || !session()) return true;
    bool cancel = false;
    execute(tr("Workbook_BeforeClose"), [&cancel](CalcVba::ExcelSession &s) {
        Vba::RunResult r;
        s.fireBeforeClose(&cancel, &r);
        return r;
    });
    return !cancel;
}

void CalcMacros::saved()
{
    // The owner's own code, saved into a trusted document, stays trusted.
    const QString path = documentPath();
    if (m_enabled && m_security.isTrustedPath(path) && workbook()->vba.runnable())
        m_security.trust(path, CalcMacroSecurity::fingerprint(workbook()->vba));
}

QString CalcMacros::lastFunctionProblem() const
{
    return m_session ? m_session->lastFunctionProblem() : QString();
}

} // namespace QindaOffice::Apps::QindaCalc
