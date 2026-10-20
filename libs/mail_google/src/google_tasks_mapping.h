// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Google Tasks v1 <-> the Tasks board's records (docs/mail.md "Google Tasks").
//
// AGENT-CONTRACT (QindaTK ical_codec.cpp taskFields(), TasksWorkspace):
// a task record carries id, title, description, dueDate ("yyyy-MM-dd"),
// status (todo|doing|done), order, priority, assignee, categories. The
// adapter owns these extra fields on a record that belongs to a Google
// account: remoteAccount, remoteHref ("<listId>/<taskId>"), remoteEtag,
// remoteList, remoteListName, remoteParent, remoteUpdated, remoteCompleted,
// syncState, syncDigest. A local edit is a changed digest() against
// `syncDigest` (QindaTK D-188), so the store needs no dirty flag.
// AGENT-NOTE: "doing" has no Google equivalent. It is needsAction on the
// wire and the digest hashes the wire status, so moving a card between To do
// and In progress is not an edit, and a pull never turns "doing" into "todo".

#include <QJsonObject>
#include <QString>
#include <QVariantMap>

namespace QindaOffice::Mail::GoogleTasks {

struct RemoteTask {
    QString listId, id, etag, title, notes, status, due, completed, parent, updated;
    bool deleted = false;
    [[nodiscard]] QString href() const { return hrefOf(listId, id); }
    static QString hrefOf(const QString &listId, const QString &taskId);
};

RemoteTask parseTask(const QString &listId, const QJsonObject &json);
// "<listId>/<taskId>" -> parts; false when malformed.
bool splitHref(const QString &href, QString *listId, QString *taskId);

// Google keeps a due DATE only, as midnight UTC ("2026-10-20T00:00:00.000Z").
QString dueDateOf(const QString &stamp);
QString dueStampOf(const QString &date);

// The wire status of a local board status (todo|doing|cancelled -> needsAction).
QString wireStatus(const QString &localStatus);
// The board status for a wire status; a "doing" card stays "doing" while the
// server still says needsAction.
QString boardStatus(const QString &wireStatus, const QString &currentLocal);

// SHA-1 over the synced fields of a record (title, description, dueDate, wire status).
QString digest(const QVariantMap &record);
// The synced fields of a remote task, for a record whose current status is `currentLocal`.
QVariantMap syncedFields(const RemoteTask &task, const QString &currentLocal);
// PATCH / POST body: every synced field, nulls where the record has none.
QJsonObject bodyOf(const QVariantMap &record);

} // namespace QindaOffice::Mail::GoogleTasks
