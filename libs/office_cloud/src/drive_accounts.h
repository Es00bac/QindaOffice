// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// The Google accounts that turned Drive on. READ-ONLY view of QindaMail's
// accounts.json ($XDG_CONFIG_HOME/qindaoffice/mail/accounts.json).
//
// AGENT-GUARD: this class never writes the file and never quarantines it.
// AccountStore::reload() moves an unparseable file aside; here that would
// be a document app destroying QindaMail's configuration, so an unreadable
// file is just "no Drive accounts" with `lastError` saying why.

#include "mail_account.h"

#include <QList>
#include <QString>

namespace QindaOffice::Cloud {

class DriveAccounts {
public:
    // Empty path = AccountStore::defaultPath(). Reads nothing until reload().
    explicit DriveAccounts(QString path = {});

    [[nodiscard]] QString path() const { return m_path; }
    // Re-reads the file; called on demand (every time the dialog opens).
    void reload();
    [[nodiscard]] const QList<Mail::MailAccount> &accounts() const { return m_accounts; }
    [[nodiscard]] QString lastError() const { return m_error; }
    // Why there is nothing to pick, as the dialog explains it. Empty when
    // at least one account has Drive on.
    [[nodiscard]] QString emptyExplanation() const;

private:
    QString m_path;
    QList<Mail::MailAccount> m_accounts;
    QString m_error;
    bool m_fileExists = false;
    bool m_anyGoogle = false;
};

} // namespace QindaOffice::Cloud
