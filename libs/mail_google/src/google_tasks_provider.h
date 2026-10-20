// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Two-way sync of the Tasks board with Google Tasks (REST v1) over
// QindaTK's LocalProductivityStore. A host adapter with the invokables,
// signals and record fields of QindaTK::CalDavProvider, so MailService's
// ProviderCalls and AccountRuntime::run() drive it like every other provider.
// Field mapping, sync rules and conflict policy: docs/mail.md "Google Tasks".
//
// Configure: accountId, store, baseUrl (injectable for tests), then
// setSecret(accessToken, "bearer") - the host's OAuth flow (office_mail) owns
// sign-in and refresh and retries once after `authRejected`.
//
// AGENT-CONTRACT:
// - One request in, one signal out: sync -> syncFinished; removeRemote ->
//   changeFinished. Validation failures arrive through the same signal on the
//   next event-loop turn. result: requestId, ok, state (accepted|offline|
//   rejected), error, retryable, transcript, fetched/deleted/pushed/created/
//   updated (counts), conflictNames, [retryAfterSeconds], [authRejected],
//   [consentRequired].
// - A record belongs to this adapter when remoteAccount == accountId. A record
//   with no remoteHref is created on the server (in remoteList, "@default"
//   when empty); a synced one carries remoteHref "<listId>/<taskId>",
//   remoteEtag, syncDigest and syncState.
// - Syncs never overlap (two would both create the same new task): a sync
//   asked for while one runs waits, and everything that waited runs as ONE
//   later sync whose result answers each request.
// - The per-list `updatedMin` markers live in this object only: a new process
//   reads every list once, then asks for changes.
// AGENT-GUARD: the secret lives only in m_secret: no property returns it, and
// results, transcripts, errors and store records are redacted (tests assert
// it against results, captured log output and the saved store file).

#include "google_tasks_jobs.h"

#include <qindatk/local_productivity_store.h>

#include <QHash>
#include <QObject>
#include <QPointer>
#include <QVariantMap>

namespace QindaOffice::Mail {

class GoogleTasksProvider : public QObject {
    Q_OBJECT
    Q_PROPERTY(QindaTK::LocalProductivityStore *store READ store WRITE setStore NOTIFY configChanged)
    Q_PROPERTY(QString accountId MEMBER m_accountId NOTIFY configChanged)
    Q_PROPERTY(QString baseUrl MEMBER m_baseUrl NOTIFY configChanged)
    Q_PROPERTY(int timeoutMs MEMBER m_timeoutMs NOTIFY configChanged)
    Q_PROPERTY(bool autoSave MEMBER m_autoSave NOTIFY configChanged)
    Q_PROPERTY(bool allowInsecureAuth MEMBER m_allowInsecureAuth NOTIFY configChanged)
    Q_PROPERTY(bool hasSecret READ hasSecret NOTIFY secretChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY stateChanged)
    Q_PROPERTY(QString state READ state NOTIFY stateChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY stateChanged)
public:
    // The category a kept-aside copy of an edit lost in a conflict gets.
    static constexpr const char *kConflictCategory = "Sync conflict";

    explicit GoogleTasksProvider(QObject *parent = nullptr);
    ~GoogleTasksProvider() override;

    QindaTK::LocalProductivityStore *store() const { return m_store; }
    void setStore(QindaTK::LocalProductivityStore *store);
    bool hasSecret() const { return !m_secret.isEmpty(); }
    bool busy() const { return m_pending > 0; }
    QString state() const { return m_state; }
    QString lastError() const { return m_lastError; }

    Q_INVOKABLE void setSecret(const QString &secret, const QString &mechanism = QStringLiteral("bearer"));
    Q_INVOKABLE void clearSecret();
    // Pulls every list, then pushes local edits and new tasks.
    Q_INVOKABLE bool sync(const QString &requestId);
    // Deletes a synced task on the server, then locally.
    Q_INVOKABLE bool removeRemote(const QString &requestId, const QString &collection, const QString &recordId);

signals:
    void configChanged();
    void secretChanged();
    void stateChanged();
    void syncFinished(const QString &requestId, const QVariantMap &result);
    void changeFinished(const QString &requestId, const QVariantMap &result);

private:
    enum class Signal { Sync, Change };
    bool owns(const QVariantMap &row) const;
    QVariantMap findRecord(const QString &id) const;
    GoogleTasks::LocalTask localTask(const QVariantMap &row) const;
    bool runSync(const QStringList &requestIds);
    bool start(Signal signal, const QStringList &requestIds, GoogleTasks::Job job);
    void apply(const QVariantMap &result);
    QVariantMap fetchedRow(const QVariantMap &entry, const QVariantMap &existing, QHash<QString, int> *nextOrder) const;
    QVariantMap pushedRow(const QVariantMap &entry, QVariantMap row) const;
    QVariantMap persist(QVariantMap result);
    void deliver(Signal signal, const QString &requestId, QVariantMap result);

    QPointer<QindaTK::LocalProductivityStore> m_store;
    QString m_accountId, m_baseUrl = QStringLiteral("https://tasks.googleapis.com/tasks/v1");
    int m_timeoutMs = 15000;
    bool m_autoSave = true, m_allowInsecureAuth = false;
    QString m_secret;
    QHash<QString, QString> m_markers;      // listId -> updatedMin
    int m_pending = 0;
    bool m_syncRunning = false;
    QStringList m_queuedSyncs;              // requests that arrived while a sync ran
    QString m_state = QStringLiteral("idle"), m_lastError;
};

} // namespace QindaOffice::Mail
