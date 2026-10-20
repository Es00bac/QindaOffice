// SPDX-License-Identifier: GPL-3.0-or-later
#include "drive_hub.h"

#include <QJsonDocument>
#include <QNetworkAccessManager>

namespace QindaOffice::Cloud {

DriveHub::DriveHub(QObject *parent)
    : QObject(parent)
    , m_network(new QNetworkAccessManager(this))
{
}

void DriveHub::setAccountsPath(const QString &path)
{
    m_accounts = DriveAccounts(path);
    m_loaded = false;
}

void DriveHub::setCacheRoot(const QString &root)
{
    m_cache = DriveCache(root);
}

void DriveHub::setEndpoints(const QUrl &api, const QUrl &upload)
{
    m_api = api;
    m_upload = upload;
    for (Slot &slot : m_slots) {
        if (slot.client != nullptr) slot.client->setEndpoints(api, upload);
    }
}

bool DriveHub::reloadAccounts()
{
    m_loaded = true;
    m_accounts.reload();
    return !m_accounts.accounts().isEmpty();
}

DriveHub::Slot *DriveHub::slotFor(const QString &accountId)
{
    if (!m_loaded) reloadAccounts();
    for (const Mail::MailAccount &account : m_accounts.accounts()) {
        if (account.id != accountId) continue;
        const QByteArray fingerprint = QJsonDocument(account.toJson()).toJson(QJsonDocument::Compact);
        Slot &slot = m_slots[accountId];
        if (slot.session != nullptr && slot.fingerprint == fingerprint) return &slot;
        // New or changed account (QindaMail edited it): start a fresh session.
        delete slot.client;
        delete slot.session;
        slot.fingerprint = fingerprint;
        slot.session = new DriveSession(account, m_backend, this);
        if (m_hook) m_hook(slot.session);
        slot.client = new DriveClient(slot.session, m_network, this);
        if (!m_api.isEmpty()) slot.client->setEndpoints(m_api, m_upload);
        return &slot;
    }
    return nullptr;
}

DriveSession *DriveHub::session(const QString &accountId)
{
    const Slot *slot = slotFor(accountId);
    return slot != nullptr ? slot->session : nullptr;
}

DriveClient *DriveHub::client(const QString &accountId)
{
    const Slot *slot = slotFor(accountId);
    return slot != nullptr ? slot->client : nullptr;
}

} // namespace QindaOffice::Cloud
