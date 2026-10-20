// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Which remote a task of an account is written through: the account's CalDAV
// calendar (VTODO) or, since D-114, its Google Tasks. MailService's task
// write-through and delete use this one lookup.
//
// AGENT-CONTRACT: both providers answer `sync(requestId)` (pushes the
// account's dirty/new task records and pulls) and `removeRemote(requestId,
// "tasks", recordId)`; `service` is the AccountRuntime::run() service name.

#include "account_runtime.h"

namespace QindaOffice::Apps::Mail {

struct TaskRemote {
    AccountRuntime *runtime = nullptr;
    QString service;            // caldav | gtasks
    QPointer<QObject> provider;
    [[nodiscard]] bool valid() const { return runtime != nullptr && provider != nullptr; }
};

[[nodiscard]] TaskRemote taskRemoteOf(AccountRuntime *runtime);

} // namespace QindaOffice::Apps::Mail
