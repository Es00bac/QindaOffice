// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// The worker-thread half of Google Tasks sync: one job = one sequential REST
// dialogue (lists, a pull per list, then the pushes), returning plain data
// that GoogleTasksProvider applies on the GUI thread.
//
// AGENT-CONTRACT (google_tasks_provider_apply.cpp applies the result map):
//   fetched   [{id, href, listId, listName, etag, parent, updated, completed,
//               isNew, localCopy, fields}]   server -> store; localCopy: the
//             record had unsent edits, the provider keeps them as a local copy
//   removed   [{id}]                         deleted on the server (or by removeRemote)
//   detached  [{id}]                         gone on the server but edited here: keep it, local only
//   pushed    [{id, href, listId, listName, etag, updated, completed, digest, created}]
//   markers   {listId: updatedMin}           per COMPLETE list; absent = pull everything next time
//   lists     [{id, name}]
//   conflictNames [title]                    for the host's notice
//   + ok, state, error, retryable, transcript, [retryAfterSeconds], [authRejected], [consentRequired]
// Every entry is a confirmed server fact: the provider applies them even when
// a later request of the same job failed (a created task must learn its
// remote id or the next sync would create it twice).

#include "google_tasks_client.h"

#include <QHash>
#include <QList>
#include <QVariantMap>

namespace QindaOffice::Mail::GoogleTasks {

struct LocalTask {
    QString id, href, etag, digest;     // digest = of the record now; dirty compares it to syncDigest
    bool dirty = false;
    QVariantMap record;
    [[nodiscard]] QString listId() const;
};

struct Job {
    enum class Mode { Sync, Delete };
    Mode mode = Mode::Sync;
    QString accountId;
    Config config;
    QList<LocalTask> items;             // Sync: this account's records
    LocalTask target;                   // Delete
    QHash<QString, QString> markers;    // listId -> updatedMin of the last complete pull
};

QVariantMap run(const Job &job);

} // namespace QindaOffice::Mail::GoogleTasks
