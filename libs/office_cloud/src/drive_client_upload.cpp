// SPDX-License-Identifier: GPL-3.0-or-later
// DriveClient uploads: multipart for small files, the resumable protocol
// (initiation, then Content-Range chunks answered 308 until 200/201) above
// the multipart limit. Update and create share both paths.

#include "drive_client.h"

#include "drive_transfer.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QTimer>
#include <QUuid>

namespace QindaOffice::Cloud {

namespace {

const QString kUploadFields =
    QStringLiteral("id,name,mimeType,modifiedTime,size,parents,version,headRevisionId,capabilities/canEdit,ownedByMe");

DriveStatus failure(DriveStatus::Kind kind, const QString &message)
{
    DriveStatus s;
    s.kind = kind;
    s.message = message;
    return s;
}

} // namespace

QByteArray DriveClient::metadataJson(const UploadSpec &spec)
{
    QJsonObject meta;
    if (spec.fileId.isEmpty()) {
        meta.insert(QStringLiteral("name"), spec.name);
        if (!spec.parents.isEmpty()) meta.insert(QStringLiteral("parents"), QJsonArray::fromStringList(spec.parents));
        const QString mime = spec.targetMime.isEmpty() ? spec.contentMime : spec.targetMime;
        if (!mime.isEmpty()) meta.insert(QStringLiteral("mimeType"), mime);
    } else if (!spec.targetMime.isEmpty()) {
        meta.insert(QStringLiteral("mimeType"), spec.targetMime);
    }
    return QJsonDocument(meta).toJson(QJsonDocument::Compact);
}

DriveClient::Job *DriveClient::upload(const UploadSpec &spec, FileDone done)
{
    Job *job = newJob();
    QPointer<Job> guard(job);
    QTimer::singleShot(0, job, [this, guard, spec, done] {
        if (!guard) return;
        const auto fail = [&](const DriveStatus &status) {
            done(status, {});
            finishJob(guard);
        };
        QFile file(spec.localPath);
        if (!file.exists() || !file.open(QIODevice::ReadOnly)) {
            return fail(failure(DriveStatus::Kind::DiskError,
                                QStringLiteral("Cannot read %1 to upload it.").arg(spec.localPath)));
        }
        const qint64 total = file.size();
        file.close();
        if (total > m_maxTransfer) {
            return fail(failure(DriveStatus::Kind::TooLarge, QStringLiteral("This file is larger than the transfer limit (%1 MiB).").arg(m_maxTransfer / (1024 * 1024))));
        }
        if (guard->cancelled()) return fail(failure(DriveStatus::Kind::Cancelled, QStringLiteral("Cancelled.")));
        guard->m_total = total;
        if (total <= spec.multipartLimit) uploadMultipart(guard, spec, done);
        else uploadResumable(guard, spec, total, done);
    });
    return job;
}

void DriveClient::uploadMultipart(Job *job, const UploadSpec &spec, const FileDone &done)
{
    QFile file(spec.localPath);
    if (!file.open(QIODevice::ReadOnly)) {
        done(failure(DriveStatus::Kind::DiskError, QStringLiteral("Cannot read %1 to upload it.").arg(spec.localPath)), {});
        finishJob(job);
        return;
    }
    const QByteArray boundary = "qqo" + QUuid::createUuid().toByteArray(QUuid::Id128);
    QByteArray body;
    body += "--" + boundary + "\r\nContent-Type: application/json; charset=UTF-8\r\n\r\n" + metadataJson(spec)
        + "\r\n--" + boundary + "\r\nContent-Type: " + spec.contentMime.toUtf8() + "\r\n\r\n" + file.readAll()
        + "\r\n--" + boundary + "--\r\n";
    const bool create = spec.fileId.isEmpty();
    const QUrl url = uploadUrl(create ? QStringLiteral("/files") : QStringLiteral("/files/") + spec.fileId,
                               {{QStringLiteral("uploadType"), QStringLiteral("multipart")},
                                {QStringLiteral("supportsAllDrives"), QStringLiteral("true")},
                                {QStringLiteral("fields"), kUploadFields}});
    send(job,
         [url, body, boundary, create] {
             TransferRequest r;
             r.verb = create ? "POST" : "PATCH";
             r.url = url;
             r.body = body;
             addHeader(r, "Content-Type", "multipart/related; boundary=" + boundary);
             return r;
         },
         [this, job, done](const DriveStatus &status, const TransferResult &raw) {
             completeFile(job, status, raw, done);
         });
}

void DriveClient::uploadResumable(Job *job, const UploadSpec &spec, qint64 total, const FileDone &done)
{
    const bool create = spec.fileId.isEmpty();
    const QUrl url = uploadUrl(create ? QStringLiteral("/files") : QStringLiteral("/files/") + spec.fileId,
                               {{QStringLiteral("uploadType"), QStringLiteral("resumable")},
                                {QStringLiteral("supportsAllDrives"), QStringLiteral("true")},
                                {QStringLiteral("fields"), kUploadFields}});
    const QByteArray meta = metadataJson(spec);
    send(job,
         [url, meta, create, spec, total] {
             TransferRequest r;
             r.verb = create ? "POST" : "PATCH";
             r.url = url;
             r.body = meta;
             addHeader(r, "Content-Type", "application/json; charset=UTF-8");
             addHeader(r, "X-Upload-Content-Type", spec.contentMime.toUtf8());
             addHeader(r, "X-Upload-Content-Length", QByteArray::number(total));
             return r;
         },
         [this, job, spec, total, done](const DriveStatus &status, const TransferResult &raw) {
             if (!status.ok()) {
                 done(status, {});
                 finishJob(job);
                 return;
             }
             const QUrl session(QString::fromUtf8(raw.headers.value("location")));
             if (!session.isValid() || session.isEmpty()) {
                 done(failure(DriveStatus::Kind::Failed,
                              QStringLiteral("Google Drive did not start the upload.")), {});
                 finishJob(job);
                 return;
             }
             sendChunk(job, spec, session, 0, total, done);
         });
}

void DriveClient::sendChunk(Job *job, const UploadSpec &spec, const QUrl &session, qint64 offset, qint64 total,
                            const FileDone &done)
{
    QFile file(spec.localPath);
    QByteArray chunk;
    if (!file.open(QIODevice::ReadOnly) || !file.seek(offset)) {
        done(failure(DriveStatus::Kind::DiskError, QStringLiteral("Cannot read %1 to upload it.").arg(spec.localPath)), {});
        finishJob(job);
        return;
    }
    chunk = file.read(spec.chunkSize);
    const qint64 end = offset + chunk.size() - 1;
    job->m_base = offset;
    send(job,
         [session, chunk, offset, end, total] {
             TransferRequest r;
             r.verb = "PUT";
             r.url = session;
             r.body = chunk;
             addHeader(r, "Content-Range", "bytes " + QByteArray::number(offset) + "-" + QByteArray::number(end)
                                                    + "/" + QByteArray::number(total));
             return r;
         },
         [this, job, spec, session, total, offset, done](const DriveStatus &status, const TransferResult &raw) {
             if (raw.status == 308) {
                 // Intermediate chunk: continue after the last byte Drive holds.
                 const QByteArray range = raw.headers.value("range");   // "bytes=0-8388607"
                 const qint64 next = range.contains('-') ? range.mid(range.lastIndexOf('-') + 1).toLongLong() + 1 : 0;
                 if (next <= offset || next > total) {
                     done(failure(DriveStatus::Kind::Failed, QStringLiteral("Google Drive lost track of the upload.")), {});
                     finishJob(job);
                     return;
                 }
                 sendChunk(job, spec, session, next, total, done);
                 return;
             }
             completeFile(job, status, raw, done);
         });
}

} // namespace QindaOffice::Cloud
