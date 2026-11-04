// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_edit_ranges.h"
#include "calc_edit_access.h"
#include "calc_windows_identity.h"
#include "calc_host.h"
#include "range_permissions.h"
#include "standard_actions.h"
#include <QFutureWatcher>
#include <QtConcurrent/QtConcurrent>
namespace QindaOffice::Apps::QindaCalc {
using namespace QindaOffice::Calc;
namespace ActionId = Quick::ActionId;
void CalcEditRanges::beginEdit(bool adding)
{
    m_mode = adding ? QStringLiteral("new") : QStringLiteral("edit");
    m_initialRefs = adding ? selectionText() : QString();
    const int s = sheetIndex(), i = selectedIndex();
    m_rangeDescriptor = !adding && s >= 0 && i >= 0 ? m_host->spreadsheetDocument()->workbook()->sheetAt(s).protectedRanges().at(i).securityDescriptor : QString();
    m_error.clear(); ++m_epoch; sync(); emit changed();
}
void CalcEditRanges::createPermissionActions(Quick::ActionModel *model)
{
    const auto make = [&](const char *id, const QString &text, const char *icon, const std::function<void()> &run) {
        connect(model->add(QString::fromLatin1(id), text, {}, QString::fromLatin1(icon)), &Quick::ActionEntry::triggered, this, run);
    };
    make(ActionId::kCalcEditRangePermissions, tr("User Permissions…"), "users", [this] { beginPermissions(); });
    make(ActionId::kCalcEditRangePermissionAllow, tr("Allow Editing"), "check", [this] { changePermission(false); });
    make(ActionId::kCalcEditRangePermissionDeny, tr("Require Password"), "lock", [this] { changePermission(true); });
    make(ActionId::kCalcEditRangePermissionRemove, tr("Remove Permission"), "trash-2", [this] { changePermission(std::nullopt); });
    make(ActionId::kCalcEditRangePermissionResolve, tr("Check Name"), "search", [this] { resolvePrincipal(); });
    make(ActionId::kCalcEditRangePermissionsAccept, tr("Done"), "check", [this] { finishPermissions(true); });
    make(ActionId::kCalcEditRangePermissionsCancel, tr("Cancel"), "x", [this] { finishPermissions(false); });
    make(ActionId::kCalcEditRangesIdentity, tr("Check Signed-in Account"), "refresh-cw", [this] { m_host->spreadsheetDocument()->editAccess()->windowsIdentity()->refresh(); });
}
void CalcEditRanges::syncPermissions()
{
    const auto enabled = [&](const char *id, bool on) { m_host->actions()->setEnabled(QString::fromLatin1(id), on); };
    const bool editable = m_permissionsOpen && !m_permissionsReadOnly && !m_resolvingPrincipal && definitionRefusal().isEmpty()
        && rangePermissionList(m_permissionDescriptor).problem.isEmpty();
    enabled(ActionId::kCalcEditRangePermissions, m_open && !m_permissionsOpen && !m_unlockPending && (m_mode != QLatin1String("list") || selectedIndex() >= 0));
    enabled(ActionId::kCalcEditRangePermissionAllow, editable);
    enabled(ActionId::kCalcEditRangePermissionDeny, editable);
    enabled(ActionId::kCalcEditRangePermissionRemove, editable && m_permissionIndex >= 0);
    enabled(ActionId::kCalcEditRangePermissionResolve, editable);
    enabled(ActionId::kCalcEditRangePermissionsAccept, m_permissionsOpen && !m_resolvingPrincipal && (m_permissionsReadOnly || definitionRefusal().isEmpty()));
    enabled(ActionId::kCalcEditRangePermissionsCancel, m_permissionsOpen);
    enabled(ActionId::kCalcEditRangesIdentity, m_permissionsOpen && !m_host->spreadsheetDocument()->editAccess()->windowsIdentity()->busy());
}
void CalcEditRanges::beginPermissions()
{
    m_permissionsReadOnly = m_mode == QLatin1String("list");
    if (!m_permissionsReadOnly) m_permissionDescriptor = m_rangeDescriptor;
    else {
        const int s = sheetIndex(), i = selectedIndex();
        if (s < 0 || i < 0) return;
        m_permissionDescriptor = m_host->spreadsheetDocument()->workbook()->sheetAt(s).protectedRanges().at(i).securityDescriptor;
    }
    m_permissionsOpen = true; m_resolvingPrincipal = false; m_permissionError.clear();
    m_permissionIndex = rangePermissionList(m_permissionDescriptor).entries.isEmpty() ? -1 : 0; ++m_permissionGeneration;
    sync(); emit permissionsChanged(); emit permissionsRequested();
}
void CalcEditRanges::finishPermissions(bool accepted)
{
    if (!m_permissionsOpen) return;
    if (accepted && !m_permissionsReadOnly) {
        if (const auto why = definitionRefusal(); !why.isEmpty()) { m_permissionError = why; emit permissionsChanged(); return; }
        m_rangeDescriptor = m_permissionDescriptor;
    }
    m_permissionsOpen = false; m_resolvingPrincipal = false; ++m_permissionGeneration;
    m_permissionDescriptor.clear(); m_permissionError.clear(); sync(); emit permissionsChanged(); emit permissionsFinished();
}
void CalcEditRanges::selectPermission(int index)
{
    if (!m_permissionsOpen) return;
    const auto entries = rangePermissionList(m_permissionDescriptor).entries;
    m_permissionIndex = index >= 0 && index < entries.size() ? index : -1;
    sync(); emit permissionsChanged();
}
void CalcEditRanges::changePermission(std::optional<bool> deny)
{
    if (!m_permissionsOpen || m_permissionsReadOnly) return;
    if (const auto why = definitionRefusal(); !why.isEmpty()) { m_permissionError = why; emit permissionsChanged(); return; }
    QString principal = m_draft.value(QStringLiteral("principal")).toString().trimmed();
    if (!deny) {
        const auto entries = rangePermissionList(m_permissionDescriptor).entries;
        if (m_permissionIndex < 0 || m_permissionIndex >= entries.size()) return;
        principal = entries.at(m_permissionIndex).sid;
    }
    m_permissionError = setRangePermission(&m_permissionDescriptor, principal, deny);
    if (m_permissionError.isEmpty()) {
        const auto entries = rangePermissionList(m_permissionDescriptor).entries;
        m_permissionIndex = entries.isEmpty() ? -1 : 0;
        if (deny) for (int i = 0; i < entries.size(); ++i) if (entries.at(i).sid == rangePermissionSid(principal)) m_permissionIndex = i;
    }
    sync(); emit permissionsChanged();
}
void CalcEditRanges::resolvePrincipal()
{
    const auto name = m_draft.value(QStringLiteral("principal")).toString().trimmed();
    if (name.isEmpty()) { m_permissionError = tr("Enter a Windows account name or SID."); emit permissionsChanged(); return; }
    const auto generation = ++m_permissionGeneration;
    m_resolvingPrincipal = true; m_permissionError.clear(); sync(); emit permissionsChanged();
    auto *watcher = new QFutureWatcher<QString>(this);
    connect(watcher, &QFutureWatcher<QString>::finished, this, [this, watcher, name, generation] {
        const auto sid = watcher->result(); watcher->deleteLater();
        if (!m_permissionsOpen || generation != m_permissionGeneration) return;
        m_resolvingPrincipal = false;
        if (!definitionRefusal().isEmpty()) m_permissionError = definitionRefusal();
        else if (sid.isEmpty()) m_permissionError = tr("The account could not be resolved. Enter its Windows SID or check the system Winbind configuration.");
        else emit principalResolved(name, sid);
        sync(); emit permissionsChanged();
    });
    watcher->setFuture(QtConcurrent::run([name] { return resolveWindowsPrincipal(name, runWindowsIdentityQuery); }));
}
QVariantMap CalcEditRanges::permissionState() const
{
    const auto list = rangePermissionList(m_permissionDescriptor);
    QString problem = list.problem;
    if (rangePermissionAccess(m_permissionDescriptor, {}) == RangePermissionResult::Unsupported)
        problem = tr("This Windows descriptor includes restrictions that cannot be evaluated here. Its original rules are retained; use the range password.");
    else if (list.unrestricted) problem = tr("This Windows descriptor permits every verified identity.");
    QVariantList entries;
    for (const auto &p : list.entries) entries.append(QVariantMap{{QStringLiteral("sid"), p.sid}, {QStringLiteral("deny"), p.deny},
        {QStringLiteral("label"), (p.deny ? tr("Require password — %1") : tr("Allow editing — %1")).arg(p.sid)}});
    auto *identity = m_host->spreadsheetDocument()->editAccess()->windowsIdentity();
    return {{QStringLiteral("entries"), entries}, {QStringLiteral("selected"), m_permissionIndex}, {QStringLiteral("pending"), m_permissionsOpen},
        {QStringLiteral("readOnly"), m_permissionsReadOnly}, {QStringLiteral("checking"), m_resolvingPrincipal},
        {QStringLiteral("problem"), problem},
        {QStringLiteral("error"), m_permissionError}, {QStringLiteral("identity"), identity->status()},
        {QStringLiteral("refusal"), m_permissionsReadOnly ? tr("Choose Modify Range on an unprotected sheet to change these permissions.") : definitionRefusal()}};
}
} // namespace QindaOffice::Apps::QindaCalc
