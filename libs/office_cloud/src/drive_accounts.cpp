// SPDX-License-Identifier: GPL-3.0-or-later
#include "drive_accounts.h"

#include "account_store.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

namespace QindaOffice::Cloud {

DriveAccounts::DriveAccounts(QString path)
    : m_path(path.isEmpty() ? Mail::AccountStore::defaultPath() : std::move(path))
{
}

void DriveAccounts::reload()
{
    m_accounts.clear();
    m_error.clear();
    m_anyGoogle = false;
    QFile file(m_path);
    m_fileExists = file.exists();
    if (!m_fileExists) return;
    if (!file.open(QIODevice::ReadOnly)) {
        m_error = QStringLiteral("Cannot read the mail accounts file: %1").arg(file.errorString());
        return;
    }
    QJsonParseError parse;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &parse);
    if (parse.error != QJsonParseError::NoError || !doc.isObject()) {
        m_error = QStringLiteral("The mail accounts file could not be read; open QindaMail to repair it.");
        return;
    }
    for (const QJsonValue &value : doc.object().value(QLatin1String("accounts")).toArray()) {
        if (!value.isObject()) continue;
        const Mail::MailAccount account = Mail::MailAccount::fromJson(value.toObject());
        if (account.id.isEmpty()) continue;
        if (account.usesGoogleSignIn()) m_anyGoogle = true;
        if (account.hasGoogleDrive()) m_accounts.append(account);
    }
}

QString DriveAccounts::emptyExplanation() const
{
    if (!m_accounts.isEmpty()) return {};
    if (!m_error.isEmpty()) return m_error;
    if (m_anyGoogle) {
        return QStringLiteral("Google Drive is turned off for your Google account. In QindaMail, edit the account "
                              "and turn on Google Drive, then sign in again.");
    }
    return QStringLiteral("Add your Google account in QindaMail with Google Drive turned on.");
}

} // namespace QindaOffice::Cloud
