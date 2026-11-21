// SPDX-License-Identifier: GPL-3.0-or-later
#include "account_runtime.h"

#include "carddav_provider.h"
#include "contact_store.h"
#include "imap_extras.h"
#include "imap_source_fetcher.h"
#include "smtp_redirector.h"

#include "exchange_mailbox.h"
#include "managesieve_provider.h"

#include "ews_calendar_provider.h"
#include "google_calendar_provider.h"
#include "google_tasks_provider.h"
#include "graph_calendar_provider.h"
#include "oauth2_session.h"
#include "provider_calls.h"

#include <qindatk/caldav_provider.h>
#include <qindatk/ics_calendar_provider.h>
#include <qindatk/imap_mail_provider.h>
#include <qindatk/local_attachment_store.h>
#include <qindatk/local_productivity_store.h>
#include <qindatk/pop3_mail_provider.h>
#include <qindatk/smtp_mail_provider.h>

#include <QJsonObject>
#include <QTimeZone>
#include <QUrl>

namespace QindaOffice::Apps::Mail {

using QindaOffice::Mail::CalendarEntry;
using QindaOffice::Mail::MailAccount;

namespace {

QString systemZone()
{
    return QString::fromLatin1(QTimeZone::systemTimeZoneId());
}

bool isDefaultEntry(const QString &id)
{
    return id.isEmpty() || id == QLatin1String("default") || id == QLatin1String("primary")
        || id == QLatin1String("calendar");
}

} // namespace

AccountRuntime::AccountRuntime(const MailAccount &account, const RuntimeContext &context, QObject *parent)
    : QObject(parent)
    , m_account(account)
    , m_context(context)
{
    build();
}

AccountRuntime::~AccountRuntime() = default;

bool AccountRuntime::isImap() const
{
    return m_account.hasMail() && m_account.incoming.protocol == QLatin1String("imap");
}

bool AccountRuntime::isPop3() const
{
    return m_account.hasMail() && m_account.incoming.protocol == QLatin1String("pop3");
}

void AccountRuntime::build()
{
    const auto &in = m_account.incoming;
    const auto &out = m_account.outgoing;
    const QString incomingUser = in.userName.isEmpty() ? m_account.emailAddress : in.userName;
    if (isPop3()) {
        m_pop3 = new QindaTK::Pop3MailProvider(this);
        m_pop3->setProperty("host", in.host);
        m_pop3->setProperty("port", in.port);
        m_pop3->setProperty("security", in.security);
        m_pop3->setProperty("userName", incomingUser);
        m_pop3->setProperty("accountId", m_account.id);
        m_pop3->setProperty("leaveOnServer", in.leaveOnServer);
        m_pop3->setProperty("deleteAfterDays", in.deleteAfterDays);
        m_pop3->setStore(m_context.store);
        m_pop3->setAttachmentStore(m_context.attachments);
        m_context.calls->watch(m_pop3);
    }
    if (m_account.hasMail() && !out.isEmpty()) {
        m_smtp = new QindaTK::SmtpMailProvider(this);
        m_smtp->setProperty("host", out.host);
        m_smtp->setProperty("port", out.port);
        m_smtp->setProperty("security", out.security);
        const bool shared = out.sameCredentialsAsIncoming && !in.isEmpty();
        m_smtp->setProperty("userName", shared ? incomingUser
                                               : (out.userName.isEmpty() ? m_account.emailAddress : out.userName));
        m_smtp->setProperty("fromAddress", m_account.emailAddress);
        m_smtp->setProperty("fromName", m_account.fullName);
        m_smtp->setAttachmentStore(m_context.attachments);
        m_context.calls->watch(m_smtp);
    }
    buildCalendars();
    if (m_account.hasContacts() && !(isGmailAppPassword() && usesOAuth(QStringLiteral("carddav")))) {
        // M76: the account's CardDAV address books, synced with the account.
        m_carddav = new QindaOffice::Mail::CardDavProvider(this);
        const auto &contacts = m_account.contacts;
        m_carddav->setProperty("accountId", m_account.id);
        m_carddav->setProperty("url", contacts.url);
        m_carddav->setProperty("userName", contacts.userName.isEmpty() ? m_account.emailAddress : contacts.userName);
        QVariantList books;
        for (const QindaOffice::Mail::AddressBookEntry &book : contacts.addressBooks) {
            books.append(QVariantMap{{QStringLiteral("id"), book.id}, {QStringLiteral("url"), book.url},
                                     {QStringLiteral("name"), book.name}, {QStringLiteral("enabled"), book.enabled}});
        }
        m_carddav->setProperty("addressBooks", books);
        m_carddav->setStore(m_context.contacts);
        m_context.calls->watch(m_carddav);
    }

    if (m_account.hasGoogleTasks() && !isGmailAppPassword()) {
        // D-114: the Tasks board syncs with this account's Google Tasks.
        m_googleTasks = new QindaOffice::Mail::GoogleTasksProvider(this);
        m_googleTasks->setProperty("accountId", m_account.id);
        m_googleTasks->setStore(m_context.store);
        m_context.calls->watch(m_googleTasks);
    }

    // AGENT-GUARD: a mail-only Gmail account (isGmailAppPassword, D-112) must
    // not configure OAuth for its kept calendar settings: without a client ID
    // that error alone marks the account needsSignIn at start (startRuntime).
    const bool wantsOAuth = !m_account.oauth.provider.isEmpty()
        && (usesOAuth(QStringLiteral("imap")) || usesOAuth(QStringLiteral("pop3")) || usesOAuth(QStringLiteral("smtp"))
            || (!isGmailAppPassword() && usesOAuth(m_account.calendar.protocol))
            || (m_carddav != nullptr && usesOAuth(QStringLiteral("carddav")))
            || m_googleTasks != nullptr);
    if (wantsOAuth) {
        m_oauth = new QindaOffice::Mail::OAuth2Session(this);
        m_oauth->setSecrets(m_context.secrets);
        const QVariantMap configured = m_oauth->configure(m_account.toVariantMap());
        if (!configured.value(QStringLiteral("ok")).toBool()) {
            m_oauthError = configured.value(QStringLiteral("error")).toString();
        }
        m_context.calls->watch(m_oauth);
    }
}

void AccountRuntime::buildCalendars()
{
    const auto &settings = m_account.calendar;
    const QString protocol = settings.protocol;
    if (protocol == QLatin1String("none") || protocol.isEmpty()) {
        return;
    }
    if (isGmailAppPassword() && usesOAuth(protocol)) {
        return;   // mail only (D-112): Google's CalDAV takes OAuth tokens alone
    }
    QList<CalendarEntry> entries;
    for (const CalendarEntry &entry : settings.calendars) {
        if (entry.enabled) {
            entries.append(entry);
        }
    }
    if (entries.isEmpty() && settings.calendars.isEmpty()) {
        CalendarEntry entry;
        // Google Calendar v3 uses "primary" as the stable id for the account's
        // default calendar, so calendarId stays "<accountId>:primary" before
        // and after multi-calendar discovery.
        entry.id = protocol == QLatin1String("gcal") ? QStringLiteral("primary") : QStringLiteral("default");
        entries.append(entry);
    }
    const QString user = settings.userName.isEmpty() ? m_account.emailAddress : settings.userName;
    for (const CalendarEntry &entry : std::as_const(entries)) {
        CalendarBinding binding;
        binding.entryId = entry.id;
        binding.id = m_account.id + QLatin1Char(':') + entry.id;
        binding.name = entry.name.isEmpty() ? m_account.displayName : entry.name;
        binding.color = entry.color;
        binding.service = protocol;
        binding.readOnly = entry.extra.value(QStringLiteral("readOnly")).toBool();
        QString url = entry.url.isEmpty() ? settings.url : entry.url;
        if (url.startsWith(QLatin1Char('/'))) {
            url = QUrl(settings.url).resolved(QUrl(url)).toString();
        }
        QObject *provider = nullptr;
        if (protocol == QLatin1String("caldav")) {
            auto *caldav = new QindaTK::CalDavProvider(this);
            caldav->setProperty("collectionUrl", url);
            caldav->setProperty("userName", user);
            caldav->setStore(m_context.store);
            provider = caldav;
        } else if (protocol == QLatin1String("ics")) {
            auto *ics = new QindaTK::IcsCalendarProvider(this);
            // A file: URL is an import source (MailService imports it once
            // into this calendar); only network feeds are synced.
            if (!QUrl(url).isLocalFile()) {
                ics->setProperty("feedUrl", url);
            }
            ics->setProperty("userName", settings.userName);
            ics->setStore(m_context.store);
            binding.readOnly = !QUrl(url).isLocalFile();
            provider = ics;
        } else if (protocol == QLatin1String("ews")) {
            auto *ews = new QindaOffice::Mail::EwsCalendarProvider(this);
            ews->setProperty("url", settings.url);
            ews->setProperty("userName", user);
            ews->setProperty("folderId", isDefaultEntry(entry.id) ? QString() : entry.id);
            ews->setStore(m_context.store);
            provider = ews;
        } else if (protocol == QLatin1String("graph")) {
            auto *graph = new QindaOffice::Mail::GraphCalendarProvider(this);
            graph->setProperty("graphCalendarId", isDefaultEntry(entry.id) ? QString() : entry.id);
            graph->setStore(m_context.store);
            provider = graph;
        } else if (protocol == QLatin1String("gcal")) {
            auto *gcal = new QindaOffice::Mail::GoogleCalendarProvider(this);
            gcal->setProperty("googleCalendarId", isDefaultEntry(entry.id) ? QStringLiteral("primary") : entry.id);
            gcal->setStore(m_context.store);
            provider = gcal;
        }
        if (provider == nullptr) {
            continue;
        }
        provider->setProperty("accountId", m_account.id);
        provider->setProperty("calendarId", binding.id);
        provider->setProperty("defaultZone", systemZone());
        m_context.calls->watch(provider);
        binding.provider = provider;
        m_calendars.append(binding);
    }
}

QindaTK::ImapMailProvider *AccountRuntime::imap(const QString &mailbox)
{
    if (!isImap()) {
        return nullptr;
    }
    const QString name = mailbox.isEmpty() ? QStringLiteral("INBOX") : mailbox;
    if (QindaTK::ImapMailProvider *existing = m_imap.value(name)) {
        return existing;
    }
    const auto &in = m_account.incoming;
    auto *provider = new QindaTK::ImapMailProvider(this);
    provider->setProperty("host", in.host);
    provider->setProperty("port", in.port);
    provider->setProperty("security", in.security);
    provider->setProperty("userName", in.userName.isEmpty() ? m_account.emailAddress : in.userName);
    provider->setProperty("accountId", m_account.id);
    provider->setProperty("mailbox", name);
    const QString archive = specialMailbox(QStringLiteral("archive"));
    provider->setProperty("archiveMailbox", archive.isEmpty() ? QStringLiteral("Archive") : archive);
    provider->setStore(m_context.store);
    provider->setAttachmentStore(m_context.attachments);
    m_context.calls->watch(provider);
    m_imap.insert(name, provider);
    return provider;
}

ImapSourceFetcher *AccountRuntime::sourceFetcher()
{
    if (!isImap()) return nullptr;
    if (m_sourceFetcher == nullptr) {
        const auto &in = m_account.incoming;
        m_sourceFetcher = new ImapSourceFetcher(
            {in.host, in.port, in.security, in.userName.isEmpty() ? m_account.emailAddress : in.userName, 20000}, this);
        m_context.calls->watch(m_sourceFetcher);
    }
    return m_sourceFetcher;
}

ImapExtras *AccountRuntime::imapExtras()
{
    if (!isImap()) return nullptr;
    if (m_imapExtras == nullptr) {
        const auto &in = m_account.incoming;
        m_imapExtras = new ImapExtras(
            {in.host, in.port, in.security, in.userName.isEmpty() ? m_account.emailAddress : in.userName, 20000}, this);
        m_context.calls->watch(m_imapExtras);
    }
    return m_imapExtras;
}

QindaOffice::Mail::ManageSieveProvider *AccountRuntime::sieve()
{
    if (!isImap()) return nullptr;
    if (m_sieve == nullptr) {
        // The account's "sieve" {host, port, security} (kept as an unknown
        // field of accounts.json) wins; else ManageSieve's port on the IMAP host.
        const QVariantMap own = m_account.extra.value(QStringLiteral("sieve")).toObject().toVariantMap();
        const auto &in = m_account.incoming;
        QindaOffice::Mail::ManageSieveProvider::Server server;
        server.host = own.value(QStringLiteral("host"), in.host).toString();
        server.port = own.value(QStringLiteral("port"), 4190).toInt();
        server.security = own.value(QStringLiteral("security"),
                                    in.security == QLatin1String("none") ? QStringLiteral("none") : QStringLiteral("starttls")).toString();
        server.userName = in.userName.isEmpty() ? m_account.emailAddress : in.userName;
        m_sieve = new QindaOffice::Mail::ManageSieveProvider(server, this);
        m_context.calls->watch(m_sieve);
    }
    return m_sieve;
}

QString AccountRuntime::mailboxService() const
{
    if (m_account.kind == QLatin1String(QindaOffice::Mail::kKindMicrosoft365)) return QStringLiteral("graph");
    if (m_account.kind == QLatin1String(QindaOffice::Mail::kKindExchange) && m_account.calendar.protocol == QLatin1String("ews")
        && !m_account.calendar.url.isEmpty())
        return QStringLiteral("ews");
    return {};
}

QindaOffice::Mail::ExchangeMailbox *AccountRuntime::mailbox()
{
    const QString service = mailboxService();
    if (service.isEmpty()) return nullptr;
    if (m_mailbox == nullptr) {
        m_mailbox = new QindaOffice::Mail::ExchangeMailbox(this);
        m_mailbox->setProperty("service", service);
        m_mailbox->setProperty("mailbox", m_account.emailAddress);
        if (service == QLatin1String("ews")) {
            m_mailbox->setProperty("url", m_account.calendar.url);
            m_mailbox->setProperty("userName", m_account.calendar.userName.isEmpty() ? m_account.emailAddress
                                                                                    : m_account.calendar.userName);
        }
        m_context.calls->watch(m_mailbox);
    }
    return m_mailbox;
}

SmtpRedirector *AccountRuntime::redirector()
{
    if (m_smtp == nullptr) return nullptr;
    if (m_redirector == nullptr) {
        const auto &out = m_account.outgoing;
        SmtpRedirector::Server server;
        server.host = out.host;
        server.port = out.port;
        server.security = out.security;
        server.userName = m_smtp->property("userName").toString();
        server.fromAddress = m_account.emailAddress;
        m_redirector = new SmtpRedirector(server, this);
        m_context.calls->watch(m_redirector);
    }
    return m_redirector;
}

const CalendarBinding *AccountRuntime::calendar(const QString &calendarId) const
{
    for (const CalendarBinding &binding : m_calendars) {
        if (binding.id == calendarId) {
            return &binding;
        }
    }
    return nullptr;
}

void AccountRuntime::setStatus(const QString &status, const QString &error)
{
    if (status == m_status && error == m_lastError) {
        return;
    }
    m_status = status;
    m_lastError = error;
    emit statusChanged();
}

void AccountRuntime::markSynced()
{
    m_lastSync = QDateTime::currentDateTimeUtc();
    emit statusChanged();
}

void AccountRuntime::noteResult(const QVariantMap &result)
{
    const QString state = result.value(QStringLiteral("state")).toString();
    const QString error = result.value(QStringLiteral("error")).toString();
    if (state == QLatin1String("accepted")) {
        setStatus(QStringLiteral("idle"));
    } else if (state == QLatin1String("offline")) {
        setStatus(QStringLiteral("offline"), error);
    } else if (isAuthRejection(result)) {
        setStatus(QStringLiteral("needsSignIn"), error);
    } else {
        setStatus(QStringLiteral("error"), error);
    }
}

void AccountRuntime::adjustPending(int delta)
{
    m_pending = qMax(0, m_pending + delta);
    emit pendingChanged();
}

void AccountRuntime::setMailboxes(const QVariantList &mailboxes)
{
    m_mailboxes = mailboxes;
    // The archive role may have been learned from SPECIAL-USE just now.
    const QString archive = specialMailbox(QStringLiteral("archive"));
    for (QindaTK::ImapMailProvider *provider : std::as_const(m_imap)) {
        provider->setProperty("archiveMailbox", archive.isEmpty() ? QStringLiteral("Archive") : archive);
    }
}

QString AccountRuntime::specialMailbox(const QString &role) const
{
    if (role == QLatin1String("inbox")) {
        return QStringLiteral("INBOX");
    }
    for (const QVariant &value : m_mailboxes) {
        const QVariantMap mailbox = value.toMap();
        if (mailbox.value(QStringLiteral("specialUse")).toString() == role
            && mailbox.value(QStringLiteral("selectable"), true).toBool()) {
            return mailbox.value(QStringLiteral("name")).toString();
        }
    }
    // Gmail labels its archive mailbox with \All (localized "[Gmail]/All Mail"
    // or "[Google Mail]/..."), not \Archive; match that before the English fallback.
    if (role == QLatin1String("archive") && m_account.kind == QLatin1String(QindaOffice::Mail::kKindGmail)) {
        for (const QVariant &value : m_mailboxes) {
            const QVariantMap mailbox = value.toMap();
            if (mailbox.value(QStringLiteral("specialUse")).toString() == QLatin1String("all")
                && mailbox.value(QStringLiteral("selectable"), true).toBool()) {
                return mailbox.value(QStringLiteral("name")).toString();
            }
        }
    }
    const auto &folders = m_account.specialFolders;
    if (role == QLatin1String("sent")) return folders.sent;
    if (role == QLatin1String("drafts")) return folders.drafts;
    if (role == QLatin1String("trash")) return folders.trash;
    if (role == QLatin1String("archive")) return folders.archive;
    if (role == QLatin1String("junk")) return folders.junk;
    return {};
}

bool AccountRuntime::serverFilesSentMail() const
{
    return m_account.kind == QLatin1String(QindaOffice::Mail::kKindGmail)
        || m_account.kind == QLatin1String(QindaOffice::Mail::kKindMicrosoft365);
}

} // namespace QindaOffice::Apps::Mail
