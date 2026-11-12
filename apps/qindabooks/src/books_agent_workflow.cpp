// SPDX-License-Identifier: GPL-3.0-or-later
#include "books_agent.h"
#include "books_host.h"
#include "books_document.h"
#include <QFileInfo>
#include <QQuickWindow>

namespace QindaOffice::Apps::Books {
namespace {
QString s(const char *text) { return QString::fromLatin1(text); }
QJsonObject text() { return {{s("type"), s("string")}, {s("maxLength"), 4096}}; }
QJsonObject schema(const QJsonObject &properties, const QJsonArray &required = {}) {
    return {{s("type"), s("object")}, {s("properties"), properties},
        {s("required"), required}, {s("additionalProperties"), false}};
}
QJsonObject done(const QJsonValue &result = QJsonObject{}) {
    return {{s("status"), s("completed")}, {s("result"), result}};
}
QJsonObject refused(const QString &reason) {
    return {{s("status"), s("validation_failed")}, {s("message"), reason}};
}
} // namespace

QJsonArray BooksAgent::workflowActions() const
{
    const QString blocked = blockedReason();
    const QJsonObject discard{{s("type"), s("boolean")}, {s("enum"), QJsonArray{true}}};
    const QJsonObject closeChoice{{s("type"), s("string")}, {s("enum"), QJsonArray{s("save"), s("discard"), s("cancel")}}};
    const auto action = [&](const char *id, const char *description, const QJsonObject &input,
                            bool readOnly, bool allowDialog = false) {
        const QString reason = readOnly || allowDialog ? QString() : blocked;
        return QJsonObject{{s("id"), s(id)}, {s("description"), s(description)}, {s("inputSchema"), input},
            {s("readOnly"), readOnly}, {s("enabled"), reason.isEmpty()}, {s("disabled_reason"), reason}};
    };
    return {
        action("books.navigate", "Navigate to an accountant destination from inspect.destinations. Uses the same persistent navigation actions as the human UI.",
               schema({{s("destination"), text()}}, {s("destination")}), false),
        action("books.selectDocument", "Select an existing transaction and make it the current print source.",
               schema({{s("id"), QJsonObject{{s("type"), s("integer")}, {s("minimum"), 1}, {s("maximum"), 9007199254740991.0}}}}, {s("id")}), false),
        action("books.selectParty", "Select a customer/vendor in its native center and expose that selection to subsequent human transaction forms.",
               schema({{s("id"), QJsonObject{{s("type"), s("integer")}, {s("minimum"), 1}, {s("maximum"), 9007199254740991.0}}}}, {s("id")}), false),
        action("books.activateCommand", "Activate a persistent human UI command by an ID from inspect.commands. This opens the normal UI; it does not fill or confirm a dialog. Use domain operations for financial work. Agent grants cannot be changed by this action.",
               schema({{s("id"), text()}}, {s("id")}), false),
        action("books.dismissDialog", "Explicitly discard the named active modal dialog. Requires discard=true; its unfinished input is lost. Refresh inspect after dismissal.",
               schema({{s("object_name"), text()}, {s("discard"), discard}},
                      {s("object_name"), s("discard")}), false, true),
        action("books.openCompany", "Request the ordinary Open workflow for a local company file. An occupied window opens another ordinary window. Discover/inspect the target afterward; this receipt confirms the request, not a successful load.",
               schema({{s("fileUrl"), text()}}, {s("fileUrl")}), false),
        action("books.saveAs", "Save a consistent company copy at a new local file URL and switch this window to it. Existing targets are refused.",
               schema({{s("fileUrl"), text()}}, {s("fileUrl")}), false),
        action("books.closeCompany", "Close this company window using its normal Save/Discard/Cancel flow. choice is required. A save of an untitled company may request a file destination.",
               schema({{s("choice"), closeChoice}}, {s("choice")}), false),
        action("books.jobs", "List connection jobs known to this company window (up to 128, session-local). A running job is not a completed sync/payment-link result.", schema({}), true),
        action("books.job", "Read one connection job's running state or final service outcome. Job IDs come from syncConnections/createPaymentLink.",
               schema({{s("id"), text()}}, {s("id")}), true),
        action("books.company", "Read current company settings and navigation state. Full transaction/report queries are separate discoverable operations.", schema({}), true)
    };
}

QJsonObject BooksAgent::executeWorkflow(const QString &action, const QJsonObject &arguments)
{
    if (action == s("books.printers") || action == s("books.setPrintSource") ||
        action == s("books.exportPrintSource") || action == s("books.print"))
        return executePrint(action, arguments);
    if (action == s("books.company")) return done(state());
    if (action == s("books.jobs")) {
        QJsonArray jobs;
        for (const auto &id : m_jobOrder) jobs.append(QJsonObject{{s("id"), id}, {s("state"), m_jobs.value(id).value(s("state"))}});
        return done(jobs);
    }
    if (action == s("books.job")) {
        const auto id = arguments.value(s("id")).toString();
        return m_jobs.contains(id) ? done(m_jobs.value(id)) : refused(s("Unknown job ID in this company session"));
    }
    if (action == s("books.dismissDialog")) {
        if (m_executing || m_host->isLoading()) return refused(s("An operation is in progress"));
        const auto name = arguments.value(s("object_name")).toString();
        if (name.isEmpty() || !arguments.value(s("discard")).toBool()) return refused(s("Name a dialog and explicitly set discard=true"));
        if (const auto *window = m_host->window()) {
            for (auto *object : window->findChildren<QObject *>()) {
                if (object->objectName() == name && object->property("visible").toBool() &&
                    (object->property("modal").toBool() || object->property("modality").toInt() != Qt::NonModal)) {
                    if (!QMetaObject::invokeMethod(object, "reject", Qt::DirectConnection) &&
                        !QMetaObject::invokeMethod(object, "close", Qt::DirectConnection)) return refused(s("This modal cannot be dismissed"));
                    return done(QJsonObject{{s("dismissed"), name}});
                }
            }
        }
        return refused(s("No active modal dialog has that object_name"));
    }
    if (!blockedReason().isEmpty()) return refused(blockedReason());
    if (action == s("books.navigate")) {
        const QString destination = arguments.value(s("destination")).toString();
        if (!m_host->navigate(destination)) return refused(s("Unknown destination; read inspect.destinations"));
        return done(QJsonObject{{s("destination"), m_host->currentDestination()}, {s("view"), m_host->currentView()}});
    }
    if (action == s("books.selectDocument")) {
        const qint64 id = arguments.value(s("id")).toInteger();
        if (m_host->books()->document(id).isEmpty()) return refused(s("Unknown transaction ID"));
        m_host->setSelectedDocumentId(id);
        m_host->setPrintSource(s("document"), id);
        return done(QJsonObject{{s("selected_document_id"), id}});
    }
    if (action == s("books.selectParty")) {
        const qint64 id = arguments.value(s("id")).toInteger();
        return m_host->selectParty(id) ? done(QJsonObject{{s("selected_party_id"), id}}) : refused(s("Choose an existing customer/vendor ID"));
    }
    if (action == s("books.activateCommand")) {
        const QString id = arguments.value(s("id")).toString();
        if (id.startsWith(s("agent"))) return refused(s("Agent access can only be granted by the human or launch flags"));
        auto *entry = m_host->action(id);
        if (!entry || !entry->isEnabled() || !entry->isVisible()) return refused(s("The command is unknown, hidden or disabled"));
        entry->trigger();
        return done(QJsonObject{{s("activated"), id}});
    }
    if (action == s("books.openCompany") || action == s("books.saveAs")) {
        const QUrl url(arguments.value(s("fileUrl")).toString());
        if (!url.isLocalFile() || !QFileInfo(url.toLocalFile()).isAbsolute() || url.hasQuery() || url.hasFragment()) return refused(s("Use a file:///absolute/path.qbooks URL with percent-encoded special characters"));
        const QFileInfo target(url.toLocalFile());
        if (action == s("books.openCompany")) {
            if (!target.isFile()) return refused(s("Company file does not exist"));
            m_host->openPathsChosen({url});
            return done(QJsonObject{{s("open_requested"), true}, {s("fileUrl"), url.toString()}});
        }
        if (!m_host->books()->hasCompany()) return refused(s("No company open"));
        if (target.suffix() != s("qbooks")) return refused(s("Save As destination must have a .qbooks suffix"));
        if (target.exists() || target.isSymLink()) return refused(s("Save As requires a new destination"));
        m_host->saveAsPathChosen(url, s("QindaBooks company (*.qbooks)"));
        if (m_host->booksDocument()->canonicalPath().isEmpty() ||
            m_host->booksDocument()->canonicalPath() != QFileInfo(target.absoluteFilePath()).canonicalFilePath())
            return refused(s("Save As failed; the current company was not switched"));
        return done(QJsonObject{{s("path"), m_host->booksDocument()->canonicalPath()}});
    }
    if (action == s("books.closeCompany")) {
        const auto choice = arguments.value(s("choice")).toString();
        if (choice == s("cancel")) return done(QJsonObject{{s("closed"), false}});
        if (!m_host->requestClose()) m_host->resolveClose(choice);
        return done(QJsonObject{{s("close_requested"), true}});
    }
    return refused(s("Unknown QindaBooks operation"));
}
} // namespace QindaOffice::Apps::Books
