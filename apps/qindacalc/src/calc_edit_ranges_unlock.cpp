// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_edit_ranges.h"
#include "calc_edit_ranges_refs.h"
#include "calc_edit_access.h"
#include "calc_windows_identity.h"
#include "calc_host.h"
#include <QEventLoop>
#include <QMetaMethod>
#include <QFutureWatcher>
#include <QtConcurrent/QtConcurrent>
namespace QindaOffice::Apps::QindaCalc {
using namespace QindaOffice::Calc;
bool CalcEditRanges::unlockForMacro(qint32 s, const QByteArray &key, const std::optional<QString> &password)
{
    const auto generation = ++m_macroUnlockGeneration;
    auto *doc = m_host->spreadsheetDocument(); auto *access = doc->editAccess();
    if (s < 0 || s >= doc->workbook()->sheetCount()) return false;
    const auto definitions = doc->workbook()->sheetAt(s).protectedRanges();
    int index = -1;
    for (int i = 0; i < definitions.size(); ++i) if (protectedRangeAccessKey(definitions.at(i)) == key) index = i;
    if (index < 0) return false;
    const auto revision = access->revision(); const int active = doc->activeSheet(); const auto sheetName = doc->workbook()->sheetName(s);
    const auto range = definitions.at(index);
    if (!password && !range.securityDescriptor.isEmpty() && !access->windowsIdentity()->fresh()
        && rangePermissionAccess(range.securityDescriptor, {}) != RangePermissionResult::Unsupported) access->windowsIdentity()->refresh(true);
    if (generation != m_macroUnlockGeneration || access->revision() != revision || doc->activeSheet() != active
        || s >= doc->workbook()->sheetCount() || doc->workbook()->sheetName(s) != sheetName) return false;
    if (!password && access->isUnlocked(s, index)) return true;
    if (!password) return requestUnlock(s, {}, {index}) && generation == m_macroUnlockGeneration;
    QFutureWatcher<bool> watcher; QEventLoop loop;
    connect(&watcher, &QFutureWatcher<bool>::finished, &loop, &QEventLoop::quit);
    watcher.setFuture(QtConcurrent::run([range, supplied = *password] { return protectedRangePasswordMatches(range, supplied); }));
    if (!watcher.isFinished()) loop.exec();
    return watcher.result() && generation == m_macroUnlockGeneration && access->revision() == revision && doc->activeSheet() == active && s < doc->workbook()->sheetCount()
        && doc->workbook()->sheetName(s) == sheetName && access->grantVerified(s, key).isEmpty();
}
void CalcEditRanges::cancelPendingUnlock() { ++m_macroUnlockGeneration; finishUnlock(false); }
bool CalcEditRanges::requestUnlock(qint32 s, CellAddr at, const QList<int> &candidates, bool waitForAnswer)
{
    if (m_unlockPending || !isSignalConnected(QMetaMethod::fromSignal(&CalcEditRanges::unlockRequested))) return false;
    auto *doc = m_host->spreadsheetDocument();
    if (s < 0 || s >= doc->workbook()->sheetCount()) return false;
    const auto &sheet = doc->workbook()->sheetAt(s);
    m_unlockRanges.clear();
    for (const int index : candidates) if (index >= 0 && index < sheet.protectedRanges().size()) m_unlockRanges.append(sheet.protectedRanges().at(index));
    if (m_unlockRanges.isEmpty()) return false;
    m_unlockSheet = s; m_unlockSheetName = sheet.name();
    m_unlockLocation = at.isValid() ? sheet.name() + QLatin1Char('!') + addrText(at) : sheet.name();
    m_unlockRevision = doc->editAccess()->revision();
    m_unlockIndex = 0; m_unlockPending = true; m_accepted = false; m_checkingPassword = false; ++m_unlockGeneration; m_unlockError.clear();
    QEventLoop wait;
    if (waitForAnswer) m_wait = &wait;
    sync(); emit unlockChanged(); emit unlockRequested();
    if (waitForAnswer && m_unlockPending) wait.exec();
    m_wait = nullptr;
    return m_accepted;
}
void CalcEditRanges::finishUnlock(bool accepted)
{
    if (!m_unlockPending) return;
    m_accepted = accepted; m_unlockPending = false; m_checkingPassword = false; ++m_unlockGeneration; m_unlockRanges.clear();
    if (m_wait) m_wait->quit();
    sync(); emit unlockChanged(); emit unlockFinished(); emit changed();
}
void CalcEditRanges::selectUnlock(int index)
{
    if (index < 0 || index >= m_unlockRanges.size()) return;
    m_unlockIndex = index; m_checkingPassword = false; ++m_unlockGeneration; m_unlockError.clear(); sync(); emit unlockChanged();
}
void CalcEditRanges::submitPassword(const QString &password)
{
    auto *doc = m_host->spreadsheetDocument();
    if (!m_unlockPending || m_unlockRevision != doc->editAccess()->revision() || m_unlockIndex < 0 || m_unlockIndex >= m_unlockRanges.size()
        || m_unlockSheet < 0 || m_unlockSheet >= doc->workbook()->sheetCount() || doc->workbook()->sheetName(m_unlockSheet) != m_unlockSheetName) {
        m_unlockError = tr("The workbook changed. Cancel this prompt and try the edit again."); emit unlockChanged(); return;
    }
    if (m_checkingPassword) return;
    const auto range = m_unlockRanges.at(m_unlockIndex);
    const auto key = protectedRangeAccessKey(range);
    const auto generation = ++m_unlockGeneration;
    m_checkingPassword = true; m_unlockError.clear(); sync(); emit unlockChanged();
    auto *watcher = new QFutureWatcher<bool>(this);
    connect(watcher, &QFutureWatcher<bool>::finished, this, [this, watcher, key, generation] {
        const bool verified = watcher->result(); watcher->deleteLater();
        if (!m_unlockPending || generation != m_unlockGeneration) return;
        m_checkingPassword = false;
        auto *access = m_host->spreadsheetDocument()->editAccess();
        if (m_unlockRevision != access->revision() || m_unlockSheet < 0 || m_unlockSheet >= m_host->spreadsheetDocument()->workbook()->sheetCount()
            || m_host->spreadsheetDocument()->workbook()->sheetName(m_unlockSheet) != m_unlockSheetName)
            m_unlockError = tr("The workbook changed. Cancel this prompt and try the edit again.");
        else m_unlockError = verified ? access->grantVerified(m_unlockSheet, key) : tr("The password is incorrect or this verifier cannot be checked.");
        if (m_unlockError.isEmpty()) finishUnlock(true);
        else { sync(); emit unlockChanged(); }
    });
    // Only detached values enter the worker; it cannot touch the document,
    // widgets or session grants. Cancellation invalidates its generation.
    watcher->setFuture(QtConcurrent::run([range, password] { return protectedRangePasswordMatches(range, password); }));
}
QVariantMap CalcEditRanges::unlockState() const
{
    QVariantList ranges;
    for (const auto &range : m_unlockRanges) ranges.append(QVariantMap{{QStringLiteral("label"), range.name + QStringLiteral(" — ") + editRangeReferenceText(range.areas)}});
    const bool stale = m_unlockRevision != m_host->spreadsheetDocument()->editAccess()->revision();
    bool hasPermissions = false;
    for (const auto &range : m_unlockRanges) hasPermissions = hasPermissions || !range.securityDescriptor.isEmpty();
    return {{QStringLiteral("ranges"), ranges}, {QStringLiteral("index"), m_unlockIndex}, {QStringLiteral("location"), m_unlockLocation},
        {QStringLiteral("identity"), hasPermissions ? m_host->spreadsheetDocument()->editAccess()->windowsIdentity()->status() : QString()},
        {QStringLiteral("error"), stale ? tr("The workbook changed. Cancel and try the edit again.") : m_unlockError},
        {QStringLiteral("pending"), m_unlockPending}, {QStringLiteral("stale"), stale}, {QStringLiteral("checking"), m_checkingPassword}};
}
} // namespace QindaOffice::Apps::QindaCalc
