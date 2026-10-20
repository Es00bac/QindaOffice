// SPDX-License-Identifier: GPL-3.0-or-later
#include "drive_sync.h"

#include "drive_client.h"

#include <QFileInfo>
#include <QTimer>

namespace QindaOffice::Quick {

using namespace Cloud;

DriveSync::DriveSync(HubProvider hub, QObject *parent)
    : QObject(parent)
    , m_hub(std::move(hub))
{
    qRegisterMetaType<QindaOffice::Quick::DriveSync::Result>();
}

QString DriveSync::copyName(const QString &driveName)
{
    const QFileInfo info(driveName);
    const QString suffix = info.suffix();
    const QString base = suffix.isEmpty() ? driveName : driveName.chopped(suffix.size() + 1);
    return suffix.isEmpty() ? tr("%1 (copy)").arg(base) : tr("%1 (copy).%2").arg(base, suffix);
}

void DriveSync::upload(const DriveBinding &binding, bool checkConflict)
{
    start({binding.isNew() ? Kind::Create : Kind::Update, binding, checkConflict, {}});
}

void DriveSync::createCopy(const DriveBinding &binding, const QString &name)
{
    start({Kind::Copy, binding, false, name});
}

void DriveSync::createAsOoxml(const DriveBinding &binding)
{
    start({Kind::Ooxml, binding, false, {}});
}

void DriveSync::retry() { start(m_last); }

void DriveSync::signInAndRetry()
{
    DriveHub *h = m_hub ? m_hub() : nullptr;
    DriveSession *session = h != nullptr ? h->session(m_last.binding.accountId) : nullptr;
    if (session == nullptr) {
        fail(m_last, {DriveStatus::Kind::Failed, tr("This Google account no longer has Google Drive turned on in QindaMail.")});
        return;
    }
    m_busy = true;
    const Request request = m_last;
    session->authorize([this, request](const DriveSession::Outcome &outcome) {
        m_busy = false;
        if (!outcome.ready()) {
            DriveStatus status;
            status.kind = outcome.state == DriveSession::State::ConsentRequired ? DriveStatus::Kind::ConsentRequired
                : outcome.state == DriveSession::State::Offline                 ? DriveStatus::Kind::Offline
                                                                                : DriveStatus::Kind::SignInRequired;
            status.message = outcome.message;
            fail(request, status);
            return;
        }
        start(request);
    });
}

void DriveSync::cancel()
{
    if (m_job) m_job->cancel();
}

void DriveSync::start(const Request &request)
{
    m_last = request;
    m_busy = true;
    DriveHub *h = m_hub ? m_hub() : nullptr;
    DriveClient *client = h != nullptr ? h->client(request.binding.accountId) : nullptr;
    if (client == nullptr) {
        QTimer::singleShot(0, this, [this, request] {
            fail(request, {DriveStatus::Kind::Failed,
                           tr("This Google account no longer has Google Drive turned on in QindaMail.")});
        });
        return;
    }
    // Remember that these bytes have not reached Drive (an interrupted
    // upload must not be replaced by a re-download).
    DriveBinding pending = request.binding;
    pending.pendingUpload = true;
    static_cast<void>(h->cache().writeBinding(pending));

    if (request.kind == Kind::Update && request.check) {
        m_job = client->get(request.binding.fileId, [this, request, client](const DriveStatus &status, const DriveFile &remote) {
            if (!status.ok()) {
                fail(request, status);
                return;
            }
            const DriveBinding &b = request.binding;
            const bool moved = remote.version != b.version
                || (!remote.headRevisionId.isEmpty() && !b.headRevisionId.isEmpty() && remote.headRevisionId != b.headRevisionId);
            if (moved) {
                Result r;
                r.outcome = Outcome::Conflict;
                r.binding = b;
                r.remote = remote;
                conclude(r);
                return;
            }
            doUpdate(request, client);
        });
        return;
    }
    if (request.kind == Kind::Update) doUpdate(request, client);
    else doCreate(request, client);
}

void DriveSync::doUpdate(const Request &request, DriveClient *client)
{
    const DriveBinding &b = request.binding;
    UploadSpec spec;
    spec.fileId = b.fileId;
    spec.localPath = b.path;
    spec.contentMime = mimeForFileName(b.path);
    // A Google Doc/Sheet/Slides takes the OOXML bytes and converts them back.
    spec.targetMime = b.googleType;
    m_job = client->upload(spec, [this, request](const DriveStatus &status, const DriveFile &file) {
        if (status.ok()) {
            succeeded(request, file);
            return;
        }
        const bool refused = request.binding.isNative()
            && (status.kind == DriveStatus::Kind::Forbidden || status.kind == DriveStatus::Kind::BadRequest);
        if (refused) {
            Result r;
            r.outcome = Outcome::NativeRefused;
            r.status = status;
            r.binding = request.binding;
            conclude(r);
            return;
        }
        fail(request, status);
    });
}

void DriveSync::doCreate(const Request &request, DriveClient *client)
{
    const DriveBinding &b = request.binding;
    UploadSpec spec;
    spec.localPath = b.path;
    spec.contentMime = mimeForFileName(b.path);
    spec.parents = {b.parentId.isEmpty() ? QStringLiteral("root") : b.parentId};
    switch (request.kind) {
    case Kind::Copy: spec.name = request.name; break;
    case Kind::Ooxml: {
        const QString suffix = suffixForMime(spec.contentMime);
        spec.name = suffix.isEmpty() || b.name.endsWith(QLatin1Char('.') + suffix, Qt::CaseInsensitive)
            ? b.name : b.name + QLatin1Char('.') + suffix;
        break;
    }
    default: spec.name = b.name; break;
    }
    m_job = client->upload(spec, [this, request](const DriveStatus &status, const DriveFile &file) {
        if (status.ok()) succeeded(request, file);
        else fail(request, status);
    });
}

void DriveSync::succeeded(const Request &request, const DriveFile &file)
{
    DriveHub *h = m_hub ? m_hub() : nullptr;
    Result r;
    r.outcome = Outcome::Uploaded;
    r.binding = request.binding;
    r.binding.fileId = file.id.isEmpty() ? request.binding.fileId : file.id;
    r.binding.name = file.name.isEmpty() ? request.binding.name : file.name;
    r.binding.mimeType = file.mimeType;
    r.binding.version = file.version;
    r.binding.headRevisionId = file.headRevisionId;
    r.binding.modifiedTime = file.modifiedTime;
    r.binding.parentId = file.parentId.isEmpty() ? request.binding.parentId : file.parentId;
    r.binding.pendingUpload = false;
    // A converted Google file stays native; a new file or a fallback copy is
    // an ordinary Drive file.
    if (request.kind != Kind::Update) r.binding.googleType.clear();
    if (h != nullptr) {
        QString error;
        // A new file (or a copy) moves into its own <fileId>/ cache entry.
        if (request.kind != Kind::Update || request.binding.isNew()) {
            const QString moved = h->cache().promoteStaging(r.binding, request.binding.path, &error);
            if (moved.isEmpty()) {
                fail(request, {DriveStatus::Kind::DiskError, error});
                return;
            }
            r.binding.path = moved;
        } else if (!h->cache().writeBinding(r.binding, &error)) {
            fail(request, {DriveStatus::Kind::DiskError, error});
            return;
        }
    }
    conclude(r);
}

void DriveSync::fail(const Request &request, const DriveStatus &status)
{
    Result r;
    r.outcome = Outcome::Failed;
    r.status = status;
    r.binding = request.binding;
    conclude(r);
}

void DriveSync::conclude(const Result &result)
{
    m_busy = false;
    emit finished(result);
}

} // namespace QindaOffice::Quick
