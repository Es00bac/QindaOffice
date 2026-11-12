// SPDX-License-Identifier: GPL-3.0-or-later
#include "books_agent.h"
#include "books_host.h"
#include "books_document.h"
#include "company_file.h"
#include "agent_schema.h"
#include <QJsonDocument>
#include <QFileInfo>
#include <QQuickItem>
#include <QQuickWindow>
#include <QScopedValueRollback>
#include <QDate>

namespace QindaOffice::Apps::Books {
namespace {
QJsonObject refused(const QString &message) {
    return {{QStringLiteral("status"), QStringLiteral("validation_failed")},
            {QStringLiteral("message"), message}};
}
QString invalidDate(const QJsonValue &value, const QString &path = {}, int depth = 0) {
    if (value.isArray()) {
        const auto rows = value.toArray();
        for (qsizetype i = 0; i < rows.size(); ++i) {
            const auto error = invalidDate(rows[i], path + QStringLiteral("[%1]").arg(i), depth + 1);
            if (!error.isEmpty()) return error;
        }
    } else if (value.isObject()) {
        const auto object = value.toObject();
        static const QSet<QString> dateFields{QStringLiteral("date"), QStringLiteral("dueDate"),
            QStringLiteral("from"), QStringLiteral("to"), QStringLiteral("asOf"), QStringLiteral("fromIso"),
            QStringLiteral("toIso"), QStringLiteral("asOfIso"), QStringLiteral("dateIso"), QStringLiteral("isoDate"),
            QStringLiteral("payDateIso"), QStringLiteral("statementDateIso"), QStringLiteral("weekStart"),
            QStringLiteral("payDate"), QStringLiteral("periodStart"), QStringLiteral("periodEnd"),
            QStringLiteral("hireDate"), QStringLiteral("releaseDate"), QStringLiteral("openingDate"),
            QStringLiteral("start"), QStringLiteral("end"), QStringLiteral("startDate"), QStringLiteral("nextDate")};
        for (auto it = object.begin(); it != object.end(); ++it) {
            const auto field = path + QLatin1Char('.') + it.key();
            const bool record = depth <= 1 || path.endsWith(QStringLiteral(".document"));
            if (record && dateFields.contains(it.key())) {
                if (!it.value().isString()) return field + QStringLiteral(": dates must be ISO text");
                const auto text = it.value().toString();
                if (text.isEmpty()) continue;
                const auto date = QDate::fromString(text, Qt::ISODate);
                if (!date.isValid() || date.toString(Qt::ISODate) != text)
                    return field + QStringLiteral(": use a valid ISO yyyy-MM-dd date");
            }
            // These are arbitrary account/header dictionaries, not records
            // with date fields. An account may legitimately be named "date".
            if (it.key() == QLatin1String("accountMap") || it.key() == QLatin1String("mapping")) continue;
            const auto error = invalidDate(it.value(), field, depth + 1);
            if (!error.isEmpty()) return error;
        }
    }
    return {};
}
} // namespace

BooksAgent::BooksAgent(BooksHost *host) : AgentProvider(host), m_host(host)
{
    registerServices();
    connect(host->books(), &BooksService::changed, this, &AgentProvider::touch);
    connect(host->books(), &BooksService::todayChanged, this, &AgentProvider::changed);
    connect(host->books(), &BooksService::connectionsChanged, this, &AgentProvider::changed);
    connect(host, &BooksHost::currentViewChanged, this, &AgentProvider::changed);
    connect(host, &BooksHost::currentDestinationChanged, this, &AgentProvider::changed);
    connect(host, &BooksHost::selectedDocumentIdChanged, this, &AgentProvider::changed);
    connect(host, &BooksHost::selectedPartyIdChanged, this, &AgentProvider::changed);
    connect(host, &BooksHost::printSourceChanged, this, &AgentProvider::touch);
    connect(host->books(), &BooksService::companyChanged, this, [this] {
        m_jobs.clear();
        m_jobOrder.clear();
        m_notices = {};
    });
    connect(host->books(), &BooksService::notify, this,
        [this](const QString &title, const QString &text, const QString &variant) {
            const bool truncated = text.size() > 8192 || title.size() > 512;
            m_notices.append(QJsonObject{{QStringLiteral("sequence"), QString::number(++m_noticeSequence)},
                {QStringLiteral("title"), title.left(512)}, {QStringLiteral("text"), truncated ? QString() : text},
                {QStringLiteral("variant"), variant}, {QStringLiteral("truncated"), truncated}});
            while (m_notices.size() > 32) m_notices.removeFirst();
            emit changed();
        });
    connect(host->books(), &BooksService::connectionSyncFinished, this, &BooksAgent::jobFinished);
    connect(host->books(), &BooksService::paymentLinkFinished, this, &BooksAgent::jobFinished);
}

QJsonArray BooksAgent::workflow() const
{
    QJsonArray result;
    if (const auto *window = m_host->window()) {
        const auto objects = window->findChildren<QObject *>();
        for (const auto *object : objects) {
            if (!object->property("visible").toBool() ||
                (!object->property("modal").toBool() && object->property("modality").toInt() == Qt::NonModal)) continue;
            result.append(QJsonObject{{QStringLiteral("object_name"), object->objectName()},
                                      {QStringLiteral("title"), object->property("title").toString()}});
        }
    }
    return result;
}

QString BooksAgent::blockedReason() const
{
    if (!m_registrationErrors.isEmpty()) return QStringLiteral("Agent service registration failed");
    if (m_executing) return QStringLiteral("An agent operation is already executing");
    if (m_host->isLoading()) return QStringLiteral("Company file is loading");
    if (!workflow().isEmpty()) return QStringLiteral("Finish the active dialog, or explicitly discard it with books.dismissDialog");
    return {};
}

QJsonObject BooksAgent::state() const
{
    const auto *books = m_host->books();
    QJsonArray commands;
    QJsonArray jobs;
    for (const auto &id : m_jobOrder) jobs.append(QJsonObject{
        {QStringLiteral("id"), id}, {QStringLiteral("state"), m_jobs.value(id).value(QStringLiteral("state"))}});
    for (const auto *entry : m_host->actions()->entries()) {
        commands.append(QJsonObject{{QStringLiteral("id"), entry->id()},
            {QStringLiteral("text"), entry->plainText()}, {QStringLiteral("enabled"), entry->isEnabled()},
            {QStringLiteral("checked"), entry->isChecked()}, {QStringLiteral("shortcut"), entry->shortcutText()}});
    }
    return {{QStringLiteral("type"), QStringLiteral("books")},
        {QStringLiteral("interface_version"), 1},
        {QStringLiteral("title"), m_host->title()},
        {QStringLiteral("path"), m_host->booksDocument()->canonicalPath()},
        {QStringLiteral("has_company"), books->hasCompany()},
        {QStringLiteral("dirty"), m_host->isDirty()},
        {QStringLiteral("loading"), m_host->isLoading()},
        {QStringLiteral("today"), books->today()},
        {QStringLiteral("currency"), books->currency()},
        {QStringLiteral("settings"), QJsonObject::fromVariantMap(books->settings())},
        {QStringLiteral("lock_date"), books->lockDate()},
        {QStringLiteral("active_view"), m_host->currentView()},
        {QStringLiteral("destination"), m_host->currentDestination()},
        {QStringLiteral("destinations"), QJsonArray::fromVariantList(BooksHost::destinations())},
        {QStringLiteral("selected_document_id"), m_host->selectedDocumentId()},
        {QStringLiteral("selected_party_id"), m_host->selectedPartyId()},
        {QStringLiteral("print_source_kind"), m_host->printSourceKind()},
        {QStringLiteral("print_source"), QJsonObject::fromVariantMap(m_host->printSource())},
        {QStringLiteral("modals"), workflow()},
        {QStringLiteral("commands"), commands},
        {QStringLiteral("syncing"), books->syncingConnections()},
        {QStringLiteral("job_ids"), QJsonArray::fromStringList(m_jobOrder)},
        {QStringLiteral("jobs"), jobs},
        {QStringLiteral("notifications"), m_notices},
        {QStringLiteral("registration_errors"), QJsonArray::fromStringList(m_registrationErrors)},
        {QStringLiteral("accounting_corrections"), QStringLiteral("Posts commit immediately. Correct them using audited void/replacement operations; there is no generic undo.")}};
}

QJsonArray BooksAgent::actions() const
{
    auto result = m_services.actions();
    const QString blocked = blockedReason();
    for (qsizetype i = 0; i < result.size(); ++i) {
        auto action = result[i].toObject();
        const auto id = action.value(QStringLiteral("id")).toString();
        QString reason;
        if (!m_registrationErrors.isEmpty()) reason = QStringLiteral("Agent service registration failed");
        else if (!m_host->books()->hasCompany() && !m_withoutCompany.contains(id)) reason = QStringLiteral("Open or create a company first");
        else if (!action.value(QStringLiteral("readOnly")).toBool()) reason = blocked;
        if (!reason.isEmpty()) {
            action.insert(QStringLiteral("enabled"), false);
            action.insert(QStringLiteral("disabled_reason"), reason);
        }
        if (action.value(QStringLiteral("readOnly")).toBool()) {
            auto schema = action.value(QStringLiteral("inputSchema")).toObject();
            auto properties = schema.value(QStringLiteral("properties")).toObject();
            properties.insert(QStringLiteral("_page"), QJsonObject{
                {QStringLiteral("type"), QStringLiteral("object")},
                {QStringLiteral("additionalProperties"), false},
                {QStringLiteral("properties"), QJsonObject{
                    {QStringLiteral("offset"), QJsonObject{{QStringLiteral("type"), QStringLiteral("integer")}, {QStringLiteral("minimum"), 0}, {QStringLiteral("maximum"), 2147483647}}},
                    {QStringLiteral("limit"), QJsonObject{{QStringLiteral("type"), QStringLiteral("integer")}, {QStringLiteral("minimum"), 1}, {QStringLiteral("maximum"), 1000}}},
                    {QStringLiteral("path"), QJsonObject{{QStringLiteral("type"), QStringLiteral("string")}, {QStringLiteral("maxLength"), 64}}}}}});
            schema.insert(QStringLiteral("properties"), properties);
            action.insert(QStringLiteral("inputSchema"), schema);
        }
        result[i] = action;
    }
    // The workflow actions live separately from the accounting services.
    for (const auto &entry : workflowActions()) result.append(entry);
    for (const auto &entry : printActions()) result.append(entry);
    return result;
}

void BooksAgent::jobFinished(const QString &id, const QVariantMap &result)
{
    // Services queue completion after returning the request ID. A missing
    // ID belongs to another initiator or a company we have since replaced.
    if (!m_jobs.contains(id)) return;
    auto outcome = serviceResult(result, {}, true);
    if (!result.value(QStringLiteral("ok")).toBool() &&
        (result.value(QStringLiteral("imported")).toInt() > 0 || result.value(QStringLiteral("applied")).toInt() > 0 ||
         result.value(QStringLiteral("matched")).toInt() > 0 || result.value(QStringLiteral("posted")).toInt() > 0)) {
        outcome.insert(QStringLiteral("status"), QStringLiteral("partial"));
        outcome.insert(QStringLiteral("message"), QStringLiteral("The sync committed some work and reported errors; inspect the returned counts and errors"));
    }
    m_jobs.insert(id, QJsonObject{{QStringLiteral("id"), id},
        {QStringLiteral("state"), QStringLiteral("finished")},
        {QStringLiteral("outcome"), outcome}});
    while (m_jobOrder.size() > 128) m_jobs.remove(m_jobOrder.takeFirst());
    emit changed();
}

QJsonObject BooksAgent::execute(const QString &action, const QJsonObject &arguments)
{
    QJsonObject descriptor;
    for (const auto &value : actions())
        if (value.toObject().value(QStringLiteral("id")).toString() == action) descriptor = value.toObject();
    if (descriptor.isEmpty()) return refused(QStringLiteral("Unknown QindaBooks operation"));
    if (!descriptor.value(QStringLiteral("enabled")).toBool()) return refused(descriptor.value(QStringLiteral("disabled_reason")).toString());
    const auto error = QindaTK::validateAgentJson(arguments, descriptor.value(QStringLiteral("inputSchema")).toObject());
    if (!error.isEmpty()) return refused(error);
    const auto dateError = invalidDate(arguments);
    if (!dateError.isEmpty()) return refused(dateError);
    if (!m_services.contains(action)) return executeWorkflow(action, arguments);
    const bool readOnly = m_services.isReadOnly(action);
    if (!readOnly && !blockedReason().isEmpty()) return refused(blockedReason());
    if (!m_host->books()->hasCompany() && !m_withoutCompany.contains(action)) return refused(QStringLiteral("No company open"));
    QScopedValueRollback<bool> executing(m_executing, true);
    const bool asynchronous = action == QLatin1String("books.syncConnections") || action == QLatin1String("books.createPaymentLink");
    if (asynchronous && m_jobOrder.size() >= 128) {
        QString finished;
        for (const auto &id : m_jobOrder)
            if (m_jobs.value(id).value(QStringLiteral("state")).toString() == QLatin1String("finished")) { finished = id; break; }
        if (finished.isEmpty()) return refused(QStringLiteral("128 connection jobs are still running; wait for completion before starting another"));
        m_jobOrder.removeAll(finished);
        m_jobs.remove(finished);
    }
    auto args = arguments;
    const auto page = args.take(QStringLiteral("_page")).toObject();
    if (args.contains(QStringLiteral("fileUrl"))) {
        const QUrl url(args.value(QStringLiteral("fileUrl")).toString());
        const bool scratch = action == QLatin1String("books.createCompany") && url.isEmpty();
        if (!scratch && (!url.isLocalFile() || !QFileInfo(url.toLocalFile()).isAbsolute() || url.hasQuery() || url.hasFragment()))
            return refused(QStringLiteral("fileUrl must be a local file:///absolute/path URL, with special characters percent-encoded"));
    }
    const QPointer<::QindaOffice::Books::CompanyFile> file = m_host->books()->file();
    const QString user = file ? file->userName() : QString();
    // AGENT-GUARD: connection/keyring calls can pump waitFor's event loop.
    // Never lend the global ledger actor to unrelated timer/network work.
    const bool auditScoped = !readOnly && !asynchronous && action != QLatin1String("books.connectMercury")
        && action != QLatin1String("books.connectStripe") && action != QLatin1String("books.disconnect");
    if (file && auditScoped) file->setUserName(QStringLiteral("agent/local:") + action);
    const auto before = generation();
    const auto noticeBefore = m_noticeSequence;
    const auto called = m_services.invoke(action, args);
    if (file && auditScoped) file->setUserName(user);
    if (!called.ok) return refused(called.error);
    if (asynchronous) {
        const QString id = called.value.toString();
        if (id.isEmpty()) return refused(QStringLiteral("The connection operation could not start"));
        if (!m_jobs.contains(id)) {
            m_jobOrder.append(id);
            m_jobs.insert(id, {{QStringLiteral("id"), id}, {QStringLiteral("state"), QStringLiteral("running")}});
        }
        return {{QStringLiteral("status"), QStringLiteral("completed")},
            {QStringLiteral("message"), QStringLiteral("Operation accepted; query books.job for the final outcome")},
            {QStringLiteral("result"), m_jobs.value(id)}};
    }
    auto receipt = serviceResult(called.value, page, readOnly);
    QJsonArray notices;
    for (const auto &value : m_notices)
        if (value.toObject().value(QStringLiteral("sequence")).toString().toULongLong() > noticeBefore) notices.append(value);
    if (!notices.isEmpty()) receipt.insert(QStringLiteral("notifications"), notices);
    if (!readOnly && generation() != before && receipt.value(QStringLiteral("status")).toString() != QLatin1String("completed")) {
        receipt.insert(QStringLiteral("status"), QStringLiteral("partial"));
        receipt.insert(QStringLiteral("message"), QStringLiteral("Changes committed before the service reported a failure. Inspect the company and audit trail before correcting it. ")
            + receipt.value(QStringLiteral("message")).toString());
    }
    return receipt;
}
} // namespace QindaOffice::Apps::Books
