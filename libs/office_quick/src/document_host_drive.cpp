// SPDX-License-Identifier: GPL-3.0-or-later
// DocumentHost x Google Drive (D-114, docs/drive.md): the Open / Save-to
// commands, the cache binding of a document, and the save-then-upload flow.
//
// AGENT-CONTRACT: a Drive document is an ordinary local file in the Drive
// cache (libs/office_cloud DriveCache). Open downloads it and goes through
// the normal open flow; Save is the normal local save followed by an upload
// that checks the file's version first. The document stays "unsynced" (dirty
// mark, close consent) until Drive has the bytes; a failure keeps the local
// copy and says so.
//
// AGENT-GUARD: nothing here may touch the network on the GUI thread
// synchronously, and auto-save never uploads (it would clear the dirty mark
// while Drive still holds the old version).

#include "document_host.h"
#include "document_host_drive_p.h"

#include "app_services.h"
#include "standard_actions.h"

#include <QFileInfo>
#include <QSet>
#include <QStandardPaths>
#include <QTimer>

namespace QindaOffice::Quick {

using namespace Cloud;

namespace {

bool samePath(const QString &a, const QString &b)
{
    if (a.isEmpty() || b.isEmpty()) return false;
    const QString ca = QFileInfo(a).canonicalFilePath();
    const QString cb = QFileInfo(b).canonicalFilePath();
    return (ca.isEmpty() ? a : ca) == (cb.isEmpty() ? b : cb);
}

} // namespace

// ---- wiring -------------------------------------------------------------------

void DocumentHost::wireDriveCommands()
{
    m_drive = std::make_unique<DriveHostState>();
    const auto provider = [this] { return driveHub(); };
    m_drive->browser = new DriveBrowser(provider, this);
    m_drive->sync = new DriveSync(provider, this);
    m_drive->keepAlive = new QTimer(this);
    m_drive->keepAlive->setInterval(10 * 60 * 1000);
    connect(m_drive->keepAlive, &QTimer::timeout, this, [this] {
        // The cache prunes by last use; a window left open for days still counts as in use.
        if (m_drive->binding) driveHub()->cache().touch(m_drive->binding->path);
    });
    m_drive->browser->setPathInUse([this](const QString &path) {
        return (m_document != nullptr && samePath(m_document->canonicalPath(), path))
            || (m_services != nullptr && m_services->isPathOpenInAnotherWindow(QFileInfo(path).canonicalFilePath(), this));
    });
    connect(m_drive->browser, &DriveBrowser::fileReady, this,
            [this](const QString &path) { emit openPathsRequested({path}); });
    connect(m_drive->browser, &DriveBrowser::saveChosen, this,
            [this](const QString &account, const QString &parent, const QString &name) {
                driveSaveChosen(account, parent, name);
            });
    connect(m_drive->browser, &DriveBrowser::statusMessage, this,
            [this](const QString &text) { showStatusMessage(text, 8000); });
    connect(m_drive->sync, &DriveSync::finished, this,
            [this](const DriveSync::Result &result) { onDriveResult(result); });
    connect(m_actions->entry(QString::fromLatin1(ActionId::kFileOpenFromDrive)), &ActionEntry::triggered, this,
            [this] { openDriveDialog(QStringLiteral("open")); });
    connect(m_actions->entry(QString::fromLatin1(ActionId::kFileSaveToDrive)), &ActionEntry::triggered, this,
            [this] { openDriveDialog(QStringLiteral("save")); });
}

DriveBrowser *DocumentHost::driveBrowser() const { return m_drive->browser; }

void DocumentHost::setDriveHub(DriveHub *hub) { m_drive->injectedHub = hub; }

DriveHub *DocumentHost::driveHub()
{
    if (m_drive->injectedHub != nullptr) return m_drive->injectedHub;
    if (m_drive->ownHub == nullptr) m_drive->ownHub = new DriveHub(this);
    return m_drive->ownHub;
}

const DriveBinding *DocumentHost::driveBinding() const
{
    return m_drive->binding ? &*m_drive->binding : nullptr;
}

bool DocumentHost::driveUnsynced() const { return m_drive->unsynced; }
bool DocumentHost::driveUploading() const { return m_drive->uploading; }

// ---- the dialog ------------------------------------------------------------------

void DocumentHost::pruneDriveCache()
{
    QSet<QString> keep;
    if (m_services != nullptr) {
        for (const QString &p : m_services->protectedPaths()) keep.insert(p);
    }
    if (m_document != nullptr && !m_document->canonicalPath().isEmpty()) keep.insert(m_document->canonicalPath());
    if (m_drive->binding) keep.insert(m_drive->binding->path);
    driveHub()->cache().prune(keep);
}

void DocumentHost::openDriveDialog(const QString &mode)
{
    if (m_document == nullptr) return;
    pruneDriveCache();
    QString suggested;
    if (mode == QLatin1String("save")) {
        const QString path = m_document->canonicalPath();
        QString base = m_drive->binding ? m_drive->binding->name
            : path.isEmpty() ? m_document->displayTitle() : QFileInfo(path).fileName();
        QString suffix;
        for (const QString &filter : saveNameFilters()) {
            for (const QString &s : DriveBrowser::suffixesOf(filter)) {
                if (suffix.isEmpty() && s != QLatin1String("*")) suffix = s;
            }
        }
        const QString own = QFileInfo(path).suffix();
        if (!own.isEmpty()) suffix = own;
        if (!suffix.isEmpty() && QFileInfo(base).suffix().compare(suffix, Qt::CaseInsensitive) != 0) {
            base += QLatin1Char('.') + suffix;
        }
        suggested = base;
    }
    m_drive->browser->begin(mode, mode == QLatin1String("save") ? saveNameFilters() : openNameFilters(), suggested);
    emit driveDialogRequested();
}

// ---- binding ---------------------------------------------------------------------

bool DocumentHost::attachDriveBinding(const QString &path)
{
    const DriveCache cache = m_drive->injectedHub != nullptr   ? m_drive->injectedHub->cache()
        : m_drive->ownHub != nullptr                           ? m_drive->ownHub->cache()
                                                                : DriveCache();
    const std::optional<DriveBinding> found = cache.bindingFor(path);
    if (!found) {
        if (m_drive->binding) {
            m_drive->binding.reset();
            m_drive->unsynced = false;
            m_drive->keepAlive->stop();
            syncTitle();
        }
        return false;
    }
    m_drive->binding = found;
    m_drive->unsynced = found->pendingUpload;
    m_drive->creating = found->isNew();
    cache.touch(path);
    m_drive->keepAlive->start();
    if (found->pendingUpload) {
        showStatusMessage(tr("The last save of this file never reached Google Drive. Save uploads it."), 10000);
    }
    syncTitle();
    return true;
}

// ---- saving ----------------------------------------------------------------------

bool DocumentHost::driveSaveFollows(const QString &path)
{
    if (!m_drive->binding) return false;
    if (!samePath(path, m_drive->binding->path)) {
        // Save As to a place of the user's own: an ordinary local file now.
        m_drive->binding.reset();
        m_drive->unsynced = false;
        m_drive->creating = false;
        m_drive->keepAlive->stop();
        syncTitle();
        return false;
    }
    startDriveUpload(!m_drive->binding->isNew());
    return true;
}

void DocumentHost::startDriveUpload(bool checkConflict)
{
    m_drive->uploading = true;
    m_drive->unsynced = true;
    syncTitle();
    showStatusMessage(tr("Saved. Uploading to Google Drive…"), 0);
    m_drive->sync->upload(*m_drive->binding, checkConflict);
}

void DocumentHost::revertDriveBinding()
{
    m_drive->binding = m_drive->previous;
    m_drive->previous.reset();
    m_drive->creating = false;
    syncTitle();
}

void DocumentHost::driveSaveChosen(const QString &accountId, const QString &parentId, const QString &name)
{
    if (m_document == nullptr || m_drive->uploading) return;
    QStringList suffixes;
    QString defaultSuffix = QFileInfo(m_document->canonicalPath()).suffix();
    for (const QString &filter : saveNameFilters()) {
        for (const QString &s : DriveBrowser::suffixesOf(filter)) {
            if (s == QLatin1String("*")) continue;
            suffixes.append(s);
            if (defaultSuffix.isEmpty()) defaultSuffix = s;
        }
    }
    QString driveName = name;
    if (!defaultSuffix.isEmpty() && !suffixes.contains(QFileInfo(name).suffix().toLower())) {
        driveName += QLatin1Char('.') + defaultSuffix;
    }
    DriveHub *hub = driveHub();
    QString error;
    const QString staging = hub->cache().stagingPath(accountId, DriveCache::safeName(driveName), &error);
    if (staging.isEmpty()) {
        emit messageRequested(tr("Save failed"), error, QStringLiteral("danger"));
        finishSave(false);
        return;
    }
    DriveBinding binding;
    binding.accountId = accountId;
    binding.name = driveName;
    binding.mimeType = mimeForFileName(driveName);
    binding.parentId = parentId;
    binding.path = staging;
    binding.pendingUpload = true;
    static_cast<void>(hub->cache().writeBinding(binding, &error));
    m_drive->previous = m_drive->binding;
    m_drive->binding = binding;
    m_drive->creating = true;
    m_pending = Pending::SaveAs;
    m_pendingPath = staging;
    performSave(staging);
}

void DocumentHost::onDriveResult(const DriveSync::Result &r)
{
    m_drive->uploading = false;
    const QString name = r.binding.name;
    switch (r.outcome) {
    case DriveSync::Outcome::Uploaded:
        m_drive->binding = r.binding;
        m_drive->previous.reset();
        m_drive->creating = false;
        m_drive->unsynced = false;
        if (!samePath(r.binding.path, m_document->canonicalPath())) m_document->adoptPath(r.binding.path);
        commitSuccessfulSave();
        driveHub()->cache().touch(r.binding.path);
        m_drive->keepAlive->start();
        syncTitle();
        showStatusMessage(tr("Saved to Google Drive: %1").arg(name));
        finishSave(true);
        return;
    case DriveSync::Outcome::Conflict:
        m_drive->waiting = r;
        m_drive->unsynced = true;
        syncTitle();
        showStatusMessage(tr("Google Drive has a newer version of %1").arg(name), 0);
        emit driveConflictRequested(name);
        return;
    case DriveSync::Outcome::NativeRefused:
        m_drive->waiting = r;
        m_drive->unsynced = true;
        syncTitle();
        emit driveNativeFallbackRequested(
            name, name.endsWith(QLatin1Char('.') + suffixForMime(mimeForFileName(r.binding.path)), Qt::CaseInsensitive)
                      ? name : name + QLatin1Char('.') + suffixForMime(mimeForFileName(r.binding.path)));
        return;
    case DriveSync::Outcome::Failed:
        break;
    }
    using Kind = DriveStatus::Kind;
    m_drive->lastFailure = r.status;
    m_drive->unsynced = true;
    syncTitle();
    QString retry;
    switch (r.status.kind) {
    case Kind::SignInRequired: retry = tr("Sign in and retry"); break;
    case Kind::ConsentRequired: retry = tr("Sign in again and retry"); break;
    case Kind::NotFound: case Kind::Forbidden: case Kind::BadRequest: case Kind::TooLarge: case Kind::DiskError:
    case Kind::NoClient: case Kind::ExportTooLarge: break;
    default: retry = tr("Retry"); break;
    }
    QString text = tr("“%1” is saved on this computer, but it has not reached Google Drive.\n\n%2").arg(name, r.status.message);
    if (r.status.kind == Kind::NotFound) text += tr("\n\nUse Save to Google Drive… to put it back.");
    showStatusMessage(tr("Not uploaded to Google Drive: %1").arg(r.status.message), 10000);
    emit driveFailureRequested(tr("Not saved to Google Drive"), text, retry);
    finishSave(false);
}

void DocumentHost::resolveDriveFailure(bool retry)
{
    if (!m_drive->binding || m_drive->uploading) return;
    if (!retry) {
        showStatusMessage(tr("Kept on this computer only. Save tries Google Drive again."), 8000);
        return;
    }
    m_drive->uploading = true;
    showStatusMessage(tr("Uploading to Google Drive…"), 0);
    const auto kind = m_drive->lastFailure.kind;
    if (kind == DriveStatus::Kind::SignInRequired || kind == DriveStatus::Kind::ConsentRequired) {
        m_drive->sync->signInAndRetry();
    } else {
        m_drive->sync->retry();
    }
}

void DocumentHost::resolveDriveConflict(const QString &choice)
{
    if (!m_drive->binding) return;
    const DriveBinding binding = *m_drive->binding;
    if (choice == QLatin1String("overwrite")) {
        m_drive->uploading = true;
        showStatusMessage(tr("Uploading to Google Drive…"), 0);
        m_drive->sync->upload(binding, false);
    } else if (choice == QLatin1String("copy")) {
        m_drive->uploading = true;
        showStatusMessage(tr("Saving a copy in Google Drive…"), 0);
        m_drive->sync->createCopy(binding, DriveSync::copyName(binding.name));
    } else {
        showStatusMessage(tr("Saved on this computer only: Google Drive has a newer version."), 10000);
        finishSave(false);
    }
}

void DocumentHost::resolveDriveNativeFallback(bool saveNew)
{
    if (!m_drive->binding) return;
    if (!saveNew) {
        showStatusMessage(tr("Saved on this computer only: Google would not update the Google file."), 10000);
        finishSave(false);
        return;
    }
    m_drive->uploading = true;
    showStatusMessage(tr("Saving a new file in Google Drive…"), 0);
    m_drive->sync->createAsOoxml(*m_drive->binding);
}

} // namespace QindaOffice::Quick
