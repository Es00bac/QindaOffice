// SPDX-License-Identifier: GPL-3.0-or-later
// DriveClient: queries, metadata, downloads, exports and the shared request
// pipeline (token, 401 retry, error mapping). Uploads: drive_client_upload.cpp.

#include "drive_client.h"

#include "drive_transfer.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkAccessManager>

namespace QindaOffice::Cloud {

namespace {

const QString kFileFields =
    QStringLiteral("id,name,mimeType,modifiedTime,size,parents,version,headRevisionId,capabilities/canEdit,ownedByMe");

QString percent(const QString &text)
{
    return QString::fromLatin1(QUrl::toPercentEncoding(text));
}

DriveStatus sessionStatus(const DriveSession::Outcome &outcome)
{
    DriveStatus status;
    status.message = outcome.message;
    switch (outcome.state) {
    case DriveSession::State::SignInRequired: status.kind = DriveStatus::Kind::SignInRequired; break;
    case DriveSession::State::ConsentRequired: status.kind = DriveStatus::Kind::ConsentRequired; break;
    case DriveSession::State::NoClient: status.kind = DriveStatus::Kind::NoClient; break;
    case DriveSession::State::Offline:
        status.kind = DriveStatus::Kind::Offline;
        status.retryable = true;
        break;
    default: status.kind = DriveStatus::Kind::Failed; break;
    }
    return status;
}

} // namespace

void DriveJob::cancel()
{
    m_cancelled = true;
    if (m_current) m_current->abort();
}

DriveClient::DriveClient(DriveSession *session, QNetworkAccessManager *manager, QObject *parent)
    : QObject(parent)
    , m_session(session)
    , m_manager(manager != nullptr ? manager : new QNetworkAccessManager(this))
    , m_api(QStringLiteral("https://www.googleapis.com/drive/v3"))
    , m_upload(QStringLiteral("https://www.googleapis.com/upload/drive/v3"))
{
}

void DriveClient::setEndpoints(const QUrl &api, const QUrl &upload)
{
    m_api = api;
    m_upload = upload;
}

QString DriveClient::quoted(const QString &text)
{
    QString out = text;
    out.replace(QLatin1Char('\\'), QStringLiteral("\\\\"));
    out.replace(QLatin1Char('\''), QStringLiteral("\\'"));
    return QLatin1Char('\'') + out + QLatin1Char('\'');
}

QString DriveClient::queryFor(const DriveListQuery &query)
{
    const QString live = QStringLiteral("trashed=false");
    if (!query.search.trimmed().isEmpty()) {
        const QString needle = quoted(query.search.trimmed());
        return QStringLiteral("(name contains %1 or fullText contains %1) and %2").arg(needle, live);
    }
    if (!query.folderId.isEmpty()) return QStringLiteral("%1 in parents and %2").arg(quoted(query.folderId), live);
    switch (query.place) {
    case DrivePlace::MyDrive: return QStringLiteral("'root' in parents and %1").arg(live);
    case DrivePlace::SharedWithMe: return QStringLiteral("sharedWithMe=true and %1").arg(live);
    case DrivePlace::Recent:
        return QStringLiteral("mimeType != %1 and %2").arg(quoted(kFolderMime), live);
    case DrivePlace::Starred: return QStringLiteral("starred=true and %1").arg(live);
    }
    return live;
}

QUrl DriveClient::apiUrl(const QString &path, const QList<std::pair<QString, QString>> &query) const
{
    QUrl url(m_api);
    url.setPath(url.path() + path);
    QStringList parts;
    for (const auto &item : query) parts << percent(item.first) + QLatin1Char('=') + percent(item.second);
    url.setQuery(parts.join(QLatin1Char('&')), QUrl::TolerantMode);
    return url;
}

QUrl DriveClient::uploadUrl(const QString &path, const QList<std::pair<QString, QString>> &query) const
{
    QUrl url(m_upload);
    url.setPath(url.path() + path);
    QStringList parts;
    for (const auto &item : query) parts << percent(item.first) + QLatin1Char('=') + percent(item.second);
    url.setQuery(parts.join(QLatin1Char('&')), QUrl::TolerantMode);
    return url;
}

DriveFile DriveClient::fileFromJson(const QJsonObject &o)
{
    DriveFile f;
    f.id = o.value(QLatin1String("id")).toString();
    f.name = o.value(QLatin1String("name")).toString();
    f.mimeType = o.value(QLatin1String("mimeType")).toString();
    f.modifiedTime = o.value(QLatin1String("modifiedTime")).toString();
    f.version = o.value(QLatin1String("version")).toString();
    f.headRevisionId = o.value(QLatin1String("headRevisionId")).toString();
    f.parentId = o.value(QLatin1String("parents")).toArray().first().toString();
    f.size = o.contains(QLatin1String("size")) ? o.value(QLatin1String("size")).toString().toLongLong() : -1;
    f.canEdit = o.value(QLatin1String("capabilities")).toObject().value(QLatin1String("canEdit")).toBool(true);
    f.ownedByMe = o.value(QLatin1String("ownedByMe")).toBool(true);
    return f;
}

DriveStatus DriveClient::statusFor(const TransferResult &r)
{
    using Kind = DriveStatus::Kind;
    DriveStatus s;
    s.http = r.status;
    switch (r.kind) {
    case TransferResult::Kind::Ok: return s;
    case TransferResult::Kind::Aborted:
        s.kind = Kind::Cancelled;
        s.message = QStringLiteral("Cancelled.");
        return s;
    case TransferResult::Kind::Network:
    case TransferResult::Kind::Timeout:
        s.kind = Kind::Offline;
        s.retryable = true;
        s.message = QStringLiteral("Google Drive could not be reached. Check the connection and try again.");
        return s;
    case TransferResult::Kind::TooLarge:
        s.kind = Kind::TooLarge;
        s.message = r.error;
        return s;
    case TransferResult::Kind::DiskError:
        s.kind = Kind::DiskError;
        s.message = r.error;
        return s;
    case TransferResult::Kind::Refused:
        s.kind = Kind::Failed;
        s.message = r.error;
        return s;
    case TransferResult::Kind::HttpError: break;
    }

    QStringList reasons;
    QString message;
    const QJsonObject error = QJsonDocument::fromJson(r.body).object().value(QLatin1String("error")).toObject();
    message = error.value(QLatin1String("message")).toString().left(200);
    for (const QJsonValue &v : error.value(QLatin1String("errors")).toArray())
        reasons << v.toObject().value(QLatin1String("reason")).toString();
    for (const QJsonValue &v : error.value(QLatin1String("details")).toArray())
        reasons << v.toObject().value(QLatin1String("reason")).toString();
    s.reason = reasons.value(0);
    const auto has = [&reasons](const char *reason) { return reasons.contains(QLatin1String(reason)); };

    if (r.status == 401) {
        s.kind = Kind::SignInRequired;
        s.message = QStringLiteral("Google no longer accepts the saved sign-in. Sign in again.");
    } else if (r.status == 403 && (has("insufficientPermissions") || has("ACCESS_TOKEN_SCOPE_INSUFFICIENT")
                                   || has("insufficientScopes"))) {
        s.kind = Kind::ConsentRequired;
        s.message = QStringLiteral("Google sign-in did not allow Google Drive. Sign in again and leave Google Drive "
                                   "ticked on Google's page.");
    } else if (r.status == 403 && (has("exportSizeLimitExceeded") || has("fileNotExportable"))) {
        s.kind = Kind::ExportTooLarge;
        s.message = QStringLiteral("Google can only export Docs, Sheets and Slides up to about 10 MB, and this one "
                                   "is bigger. Download it from Drive in a browser instead.");
    } else if (r.status == 429 || r.status >= 500
               || (r.status == 403 && (has("rateLimitExceeded") || has("userRateLimitExceeded")
                                       || has("sharingRateLimitExceeded") || has("backendError")))) {
        s.kind = Kind::Offline;
        s.retryable = true;
        s.message = QStringLiteral("Google Drive is busy right now. Try again in a moment.");
    } else if (r.status == 404) {
        s.kind = Kind::NotFound;
        s.message = QStringLiteral("This file no longer exists in Google Drive.");
    } else if (r.status == 403) {
        s.kind = Kind::Forbidden;
        s.message = message.isEmpty() ? QStringLiteral("Google Drive refused the request.")
                                      : QStringLiteral("Google Drive refused: %1").arg(message);
    } else {
        s.kind = r.status == 400 ? Kind::BadRequest : Kind::Failed;
        s.message = message.isEmpty() ? QStringLiteral("Google Drive answered with an error (HTTP %1).").arg(r.status)
                                      : QStringLiteral("Google Drive: %1").arg(message);
    }
    return s;
}

DriveClient::Job *DriveClient::newJob() { return new DriveJob(this); }

void DriveClient::finishJob(Job *job)
{
    if (job != nullptr) job->deleteLater();
}

void DriveClient::send(Job *job, const Build &build, const RawDone &done, bool retried)
{
    QPointer<Job> guard(job);
    const auto onToken = [this, guard, build, done, retried](const DriveSession::Outcome &outcome) {
        if (!guard) return;
        if (guard->cancelled()) return done(DriveStatus{DriveStatus::Kind::Cancelled, QStringLiteral("Cancelled.")}, {});
        if (!outcome.ready()) return done(sessionStatus(outcome), {});
        TransferRequest request = build();
        addHeader(request, "Authorization", "Bearer " + m_session->accessToken().toUtf8());
        DriveTransfer *transfer = DriveTransfer::run(m_manager, request, guard);
        guard->m_current = transfer;
        connect(transfer, &DriveTransfer::progress, guard, [guard](qint64 done, qint64 total) {
            emit guard->progress(guard->m_base + done, guard->m_total > 0 ? guard->m_total : total);
        });
        connect(transfer, &DriveTransfer::finished, guard,
                [this, guard, build, done, retried](const TransferResult &raw) {
                    if (guard->cancelled() && raw.kind != TransferResult::Kind::Ok) {
                        return done(DriveStatus{DriveStatus::Kind::Cancelled, QStringLiteral("Cancelled.")}, raw);
                    }
                    if (raw.kind == TransferResult::Kind::HttpError && raw.status == 401 && !retried) {
                        send(guard, build, done, true);   // one forced refresh, then again
                        return;
                    }
                    done(statusFor(raw), raw);
                });
    };
    if (retried) m_session->refreshToken(onToken);
    else m_session->ensureToken(onToken);
}

DriveClient::Job *DriveClient::list(const DriveListQuery &query, const QString &pageToken, ListDone done)
{
    Job *job = newJob();
    const bool byRecency = !query.search.isEmpty() ? true : (query.folderId.isEmpty() && query.place == DrivePlace::Recent);
    QList<std::pair<QString, QString>> params = {
        {QStringLiteral("q"), queryFor(query)},
        {QStringLiteral("pageSize"), QString::number(kPageSize)},
        {QStringLiteral("fields"), QStringLiteral("nextPageToken,files(%1)").arg(kFileFields)},
        {QStringLiteral("orderBy"), byRecency ? QStringLiteral("recency desc") : QStringLiteral("folder,name_natural")},
        {QStringLiteral("supportsAllDrives"), QStringLiteral("true")},
        {QStringLiteral("includeItemsFromAllDrives"), QStringLiteral("true")},
    };
    if (!pageToken.isEmpty()) params.append({QStringLiteral("pageToken"), pageToken});
    const QUrl url = apiUrl(QStringLiteral("/files"), params);
    send(job, [url] { TransferRequest r; r.url = url; return r; },
         [this, job, done](const DriveStatus &status, const TransferResult &raw) {
             DriveListPage page;
             DriveStatus out = status;
             if (status.ok()) {
                 const QJsonObject o = QJsonDocument::fromJson(raw.body).object();
                 if (!o.contains(QLatin1String("files"))) {
                     out = {DriveStatus::Kind::Failed, QStringLiteral("Google Drive sent an answer this app does not understand.")};
                 }
                 for (const QJsonValue &v : o.value(QLatin1String("files")).toArray())
                     page.files.append(fileFromJson(v.toObject()));
                 page.nextPageToken = o.value(QLatin1String("nextPageToken")).toString();
             }
             done(out, page);
             finishJob(job);
         });
    return job;
}

DriveClient::Job *DriveClient::get(const QString &fileId, FileDone done)
{
    Job *job = newJob();
    const QUrl url = apiUrl(QStringLiteral("/files/") + percent(fileId),
                            {{QStringLiteral("fields"), kFileFields}, {QStringLiteral("supportsAllDrives"), QStringLiteral("true")}});
    send(job, [url] { TransferRequest r; r.url = url; return r; },
         [this, job, done](const DriveStatus &status, const TransferResult &raw) {
             completeFile(job, status, raw, done);
         });
    return job;
}

void DriveClient::completeFile(Job *job, const DriveStatus &status, const TransferResult &raw, const FileDone &done)
{
    DriveFile file;
    DriveStatus out = status;
    if (status.ok()) {
        file = fileFromJson(QJsonDocument::fromJson(raw.body).object());
        if (file.id.isEmpty())
            out = {DriveStatus::Kind::Failed, QStringLiteral("Google Drive sent an answer this app does not understand.")};
    }
    done(out, file);
    finishJob(job);
}

DriveClient::Job *DriveClient::download(const QString &fileId, const QString &destPath, StatusDone done)
{
    Job *job = newJob();
    const QUrl url = apiUrl(QStringLiteral("/files/") + percent(fileId),
                            {{QStringLiteral("alt"), QStringLiteral("media")},
                             {QStringLiteral("supportsAllDrives"), QStringLiteral("true")}});
    send(job,
         [url, destPath, cap = m_maxTransfer] {
             TransferRequest r;
             r.url = url;
             r.sinkFile = destPath;
             r.maxBytes = cap;
             r.followRedirects = true;
             return r;
         },
         [this, job, done](const DriveStatus &status, const TransferResult &) {
             done(status);
             finishJob(job);
         });
    return job;
}

DriveClient::Job *DriveClient::exportFile(const QString &fileId, const QString &mimeType, const QString &destPath,
                                          StatusDone done)
{
    Job *job = newJob();
    const QUrl url = apiUrl(QStringLiteral("/files/") + percent(fileId) + QStringLiteral("/export"),
                            {{QStringLiteral("mimeType"), mimeType}});
    send(job,
         [url, destPath, cap = m_maxTransfer] {
             TransferRequest r;
             r.url = url;
             r.sinkFile = destPath;
             r.maxBytes = cap;
             r.followRedirects = true;
             return r;
         },
         [this, job, done](const DriveStatus &status, const TransferResult &) {
             done(status);
             finishJob(job);
         });
    return job;
}

} // namespace QindaOffice::Cloud
