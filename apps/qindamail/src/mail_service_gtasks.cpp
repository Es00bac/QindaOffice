// SPDX-License-Identifier: GPL-3.0-or-later
// MailService: Google Tasks on the Tasks board (D-114) - the account a new
// task goes to, the task remote lookup shared with CalDAV, and the sync's
// notices. The sync itself runs from syncRuntime (mail_service_sync.cpp), the
// write-through from writeThrough/deleteTask over taskRemoteOf().
#include "mail_service.h"

#include "google_tasks_provider.h"
#include "task_remote.h"

namespace QindaOffice::Apps::Mail {

namespace {
constexpr const char *kNoticedProperty = "_gtasksConsentNoticed";
constexpr const char *kCalendarNoticedProperty = "_gcalConsentNoticed";
}

TaskRemote taskRemoteOf(AccountRuntime *runtime)
{
    if (runtime == nullptr) return {};
    // AGENT-GUARD: check Google Tasks before CalDAV so a legacy Gmail CalDAV
    // account with Google Tasks enabled never tries to push tasks to CalDAV.
    if (QindaOffice::Mail::GoogleTasksProvider *google = runtime->googleTasks())
        return {runtime, QStringLiteral("gtasks"), google};
    for (const CalendarBinding &binding : runtime->calendars()) {
        if (binding.service == QLatin1String("caldav") && binding.provider != nullptr)
            return {runtime, binding.service, binding.provider};
    }
    return {};
}

QVariantList MailService::taskTargets() const
{
    QVariantList targets{QVariantMap{{QStringLiteral("id"), QString()}, {QStringLiteral("name"), tr("On this computer")}}};
    for (const AccountRuntime *rt : std::as_const(m_runtimes)) {
        if (rt->googleTasks() == nullptr) continue;
        targets.append(QVariantMap{{QStringLiteral("id"), rt->id()},
                                   {QStringLiteral("name"), tr("%1 (Google Tasks)").arg(accountName(rt->id()))}});
    }
    return targets;
}

QString MailService::taskTarget() const
{
    const QString id = setting(QStringLiteral("taskTarget")).toString();
    const AccountRuntime *rt = runtime(id);
    return rt != nullptr && rt->googleTasks() != nullptr ? id : QString();
}

void MailService::setTaskTarget(const QString &accountId)
{
    const AccountRuntime *rt = runtime(accountId);
    const QString chosen = rt != nullptr && rt->googleTasks() != nullptr ? accountId : QString();
    if (chosen == taskTarget()) return;
    saveSetting(QStringLiteral("taskTarget"), chosen);
    emit taskTargetChanged();
}

void MailService::noteGoogleTasks(AccountRuntime *rt, const QVariantMap &result)
{
    if (rt == nullptr) return;
    const QStringList kept = result.value(QStringLiteral("conflictNames")).toStringList();
    if (!kept.isEmpty()) {
        emit notify(tr("Tasks changed in two places"),
                    tr("Google's version of %1 was kept; your changes are saved as tasks on this computer in the "
                       "category “%2”.").arg(kept.join(QStringLiteral(", ")),
                                             QLatin1String(QindaOffice::Mail::GoogleTasksProvider::kConflictCategory)),
                    QStringLiteral("warning"));
    }
    if (result.value(QStringLiteral("state")).toString() == QLatin1String("accepted")) {
        rt->setProperty(kNoticedProperty, false);
    } else if (result.value(QStringLiteral("consentRequired")).toBool()) {
        // Said once per run of the account: the sync retries every cycle.
        if (!rt->property(kNoticedProperty).toBool()) {
            rt->setProperty(kNoticedProperty, true);
            emit notify(tr("Google Tasks needs permission"), result.value(QStringLiteral("error")).toString(),
                        QStringLiteral("warning"));
        }
    }
}

void MailService::noteGoogleCalendar(AccountRuntime *rt, const QVariantMap &result)
{
    if (rt == nullptr) return;
    if (result.value(QStringLiteral("state")).toString() == QLatin1String("accepted")) {
        rt->setProperty(kCalendarNoticedProperty, false);
    } else if (result.value(QStringLiteral("consentRequired")).toBool()) {
        if (!rt->property(kCalendarNoticedProperty).toBool()) {
            rt->setProperty(kCalendarNoticedProperty, true);
            emit notify(tr("Google Calendar needs permission"), result.value(QStringLiteral("error")).toString(),
                        QStringLiteral("warning"));
        }
    }
}

} // namespace QindaOffice::Apps::Mail
