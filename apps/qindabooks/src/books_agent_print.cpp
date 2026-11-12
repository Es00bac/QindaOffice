// SPDX-License-Identifier: GPL-3.0-or-later
#include "books_agent.h"
#include "books_host.h"
#include "print_service.h"
#include "report_table.h"
#include <QFileInfo>
#include <QPrinterInfo>

namespace QindaOffice::Apps::Books {
namespace {
QString s(const char *text) { return QString::fromLatin1(text); }
QJsonObject string() { return {{s("type"), s("string")}, {s("maxLength"), 4096}}; }
QJsonObject integer(int low, int high) { return {{s("type"), s("integer")}, {s("minimum"), low}, {s("maximum"), high}}; }
QJsonObject schema(const QJsonObject &properties, const QJsonArray &required = {}) {
    return {{s("type"), s("object")}, {s("properties"), properties}, {s("required"), required}, {s("additionalProperties"), false}};
}
QJsonObject refused(const QString &reason) { return {{s("status"), s("validation_failed")}, {s("message"), reason}}; }
QJsonObject done(const QJsonValue &result) { return {{s("status"), s("completed")}, {s("result"), result}}; }
} // namespace

QJsonArray BooksAgent::printActions() const
{
    const QJsonObject kind{{s("type"), s("string")}, {s("enum"), QJsonArray{s(""), s("report"), s("document"), s("statement"), s("check"), s("checks"), s("alignment")}}};
    const QJsonObject numericId{{s("type"), s("integer")}, {s("minimum"), 0}, {s("maximum"), 9007199254740991.0}};
    const QJsonObject identifier{{s("anyOf"), QJsonArray{string(), numericId,
        QJsonObject{{s("type"), s("array")}, {s("items"), numericId}, {s("maxItems"), 1000}}}}};
    const auto action = [&](const char *id, const char *description, const QJsonObject &input, bool readOnly = false) {
        const auto reason = readOnly ? QString() : blockedReason();
        return QJsonObject{{s("id"), s(id)}, {s("description"), s(description)}, {s("inputSchema"), input},
            {s("readOnly"), readOnly}, {s("enabled"), reason.isEmpty()}, {s("disabled_reason"), reason}};
    };
    return {
        action("books.printers", "List native printer names and the system default. No job is submitted.", schema({}), true),
        action("books.setPrintSource", "Choose the same report, document, customer statement, check queue or alignment source as the human print dialog. kind='' clears it; id is a report ID, document/customer ID, check-ID array or printer name as appropriate.",
            schema({{s("kind"), kind}, {s("id"), identifier},
                {s("options"), QJsonObject{{s("type"), s("object")}, {s("maxProperties"), 32}}}}, {s("kind"), s("id")})),
        action("books.exportPrintSource", "Export the current native print source to a local PDF. Includes check batches/statements and uses the human print renderer.",
            schema({{s("fileUrl"), string()}}, {s("fileUrl")})),
        action("books.print", "Submit the current native print source to an explicitly named printer. This has a physical printing effect. Submission is not confirmation of paper output; confirmCheckPrint remains a separate operation.",
            schema({{s("printerName"), string()}, {s("copies"), integer(1, 999)},
                {s("fromPage"), integer(0, 100000)}, {s("toPage"), integer(0, 100000)},
                {s("landscape"), QJsonObject{{s("type"), s("boolean")}}}}, {s("printerName")}))
    };
}

QJsonObject BooksAgent::executePrint(const QString &action, const QJsonObject &arguments)
{
    if (action == s("books.printers")) {
        QJsonArray printers;
        for (const auto &printer : QPrinterInfo::availablePrinters()) printers.append(QJsonObject{
            {s("name"), printer.printerName()}, {s("description"), printer.description()}, {s("default"), printer.isDefault()}});
        return done(printers);
    }
    if (!blockedReason().isEmpty()) return refused(blockedReason());
    if (!m_host->books()->hasCompany()) return refused(s("No company open"));
    if (action == s("books.setPrintSource")) {
        const auto kind = arguments[s("kind")].toString();
        const auto id = arguments[s("id")];
        const auto options = arguments[s("options")].toObject().toVariantMap();
        if (kind == s("report")) {
            QString error;
            if (!m_host->books()->buildReport(id.toString(), options, &error)) return refused(error);
        } else if (kind == s("document") && m_host->books()->document(id.toVariant().toLongLong()).isEmpty())
            return refused(s("Unknown document"));
        else if (kind == s("statement") && m_host->books()->party(id.toVariant().toLongLong())[s("kind")].toString() != s("customer"))
            return refused(s("A statement needs a customer ID"));
        m_host->setPrintSource(kind, id.toVariant(), options);
        if (!kind.isEmpty() && m_host->printSourceKind().isEmpty()) return refused(s("The source cannot be printed"));
        return done(QJsonObject{{s("kind"), m_host->printSourceKind()}});
    }
    if (m_host->printSourceKind().isEmpty()) return refused(s("Select a print source first"));
    auto *job = m_host->createPrintJob();
    if (!job) return refused(s("No printable source"));
    if (action == s("books.exportPrintSource")) {
        const QUrl url(arguments[s("fileUrl")].toString());
        if (!url.isLocalFile() || !QFileInfo(url.toLocalFile()).isAbsolute() || url.hasQuery() || url.hasFragment())
            return refused(s("Use a percent-encoded file:///absolute/path.pdf URL"));
        if (!job->exportPdf(url.toLocalFile())) return refused(job->lastError());
        return done(QJsonObject{{s("path"), url.toLocalFile()}});
    }
    const auto name = arguments[s("printerName")].toString();
    bool known = false;
    for (const auto &printer : QPrinterInfo::availablePrinters()) known |= printer.printerName() == name;
    if (!known) return refused(s("Choose an available printer from books.printers"));
    job->setPrinterName(name);
    job->setCopies(arguments[s("copies")].toInt(1));
    job->setFromPage(arguments[s("fromPage")].toInt(0));
    job->setToPage(arguments[s("toPage")].toInt(0));
    if (arguments.contains(s("landscape"))) job->setLandscape(arguments[s("landscape")].toBool());
    if (!job->print()) return refused(job->lastError());
    return done(QJsonObject{{s("submitted"), true}, {s("printerName"), name}, {s("copies"), job->copies()}});
}
} // namespace QindaOffice::Apps::Books
