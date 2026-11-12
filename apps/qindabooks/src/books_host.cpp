// SPDX-License-Identifier: GPL-3.0-or-later
// BooksHost: the company document, the workspace, and the print source.
#include "books_host.h"
#include "books_agent.h"

#include "books_document.h"
#include "check_print.h"
#include "company_file.h"
#include "form_renderer.h"
#include "page_output.h"
#include "printable_document.h"
#include "report_output.h"
#include "standard_actions.h"

#include <QPrinter>
#include <QTimer>

namespace QindaOffice::Apps::Books {

using namespace ::QindaOffice::Books;
namespace ActionId = Quick::ActionId;

namespace {

// The alignment of the printer a job goes to; a PDF (preview, Export PDF)
// has no printer and is never shifted (check_alignment.h).
CheckAlignment alignmentFor(QPrinter *printer)
{
    if (printer == nullptr || printer->outputFormat() != QPrinter::NativeFormat) {
        return CheckAlignment{};
    }
    return CheckAlignmentStore().alignment(printer->printerName());
}

} // namespace

BooksHost::BooksHost()
    : m_document(new BooksDocument)
{
    setDocument(m_document);
    m_service = new BooksService(m_document, this);
    m_payroll = new PayrollService(m_service, this);
    createActions();
    insertMenus();
    createNavigationActions();
    setAgentProvider(new BooksAgent(this));
    // Books' grant includes its complete accounting/output/connection API,
    // beyond the cell-edit scope of the first Calc provider (D-157).
    action(QStringLiteral("agentRead"))->setText(tr("Allow Local Agents to Read This Company"));
    action(QStringLiteral("agentEdit"))->setText(tr("Allow Local Agents to Control This Company"));
    connect(m_service, &BooksService::companyChanged, this, [this] {
        // A different company: whatever was selected or printable belonged
        // to the old one.
        setSelectedDocumentId(0);
        setSelectedPartyId(0);
        clearPrintSource();
        emit titleChanged(); // the path (and so the title) moved
        syncEnablement();
        // M71: the tax dates of the next two weeks, once the window settles.
        QTimer::singleShot(0, m_payroll, &PayrollService::remindDueDates);
    });
    // What is printable can change under the selection (a check voided).
    connect(m_service, &BooksService::changed, this, [this] { syncEnablement(); });
    finalizeHost();
    syncEnablement();
    // A window still without a company once start-up settles (File ▸ New
    // Company, a bare launch) asks for the setup wizard; an Open or a CLI
    // path loads synchronously before this runs.
    QTimer::singleShot(0, this, [this] {
        if (!m_service->hasCompany()) {
            emit companySetupRequested();
        }
    });
}

BooksHost::~BooksHost() = default;

QString BooksHost::filterString() const
{
    return tr("QindaBooks company (*.qbooks);;All files (*)");
}

void BooksHost::documentReplaced()
{
    syncEnablement();
}

QStringList BooksHost::viewKeys()
{
    return {QStringLiteral("dashboard"), QStringLiteral("sales"),      QStringLiteral("expenses"),
            QStringLiteral("banking"),   QStringLiteral("accounting"), QStringLiteral("reports"),
            QStringLiteral("time"), // M68
            QStringLiteral("payroll")}; // M71
}

void BooksHost::setCurrentView(const QString &view)
{
    if (!viewKeys().contains(view)) {
        return;
    }
    if (m_view != view) {
        m_view = view;
        for (const auto &value : destinations()) {
            const auto destination = value.toMap();
            if (destination.value(QStringLiteral("view")).toString() == view) {
                m_destination = destination.value(QStringLiteral("id")).toString();
                emit currentDestinationChanged();
                break;
            }
        }
        emit currentViewChanged();
    }
    // Keep the radio group in step when QML (a sidebar click) sets the view.
    QString id = view;
    id[0] = id[0].toUpper();
    if (Quick::ActionEntry *entry = action(QStringLiteral("booksView") + id + QStringLiteral("Action"))) {
        entry->setChecked(true);
    }
}

void BooksHost::setSelectedPartyId(qint64 id)
{
    if (m_selectedPartyId == id) return;
    m_selectedPartyId = id;
    emit selectedPartyIdChanged();
}

bool BooksHost::selectParty(qint64 id)
{
    const auto party = m_service->party(id);
    const auto kind = party.value(QStringLiteral("kind")).toString();
    if (kind != QLatin1String("customer") && kind != QLatin1String("vendor")) return false;
    navigate(kind == QLatin1String("customer") ? QStringLiteral("customers") : QStringLiteral("vendors"));
    setSelectedPartyId(id);
    emit partySelectionRequested(kind, id);
    return true;
}

void BooksHost::setSelectedDocumentId(qint64 id)
{
    if (m_selectedDocumentId == id) {
        return;
    }
    m_selectedDocumentId = id;
    emit selectedDocumentIdChanged();
    syncEnablement();
}

QVariantMap BooksHost::printSource() const
{
    QVariant id = m_printDocumentId;
    if (m_printKind == QLatin1String("report")) id = m_printReportId;
    else if (m_printKind == QLatin1String("alignment")) id = m_printPrinter;
    else if (m_printKind == QLatin1String("checks")) {
        QVariantList ids;
        for (const auto value : m_printDocumentIds) ids.append(value);
        id = ids;
    }
    return {{QStringLiteral("kind"), m_printKind}, {QStringLiteral("id"), id}, {QStringLiteral("options"), m_printOptions}};
}

void BooksHost::setPrintSource(const QString &kind, const QVariant &id, const QVariantMap &options)
{
    m_printKind.clear();
    m_printReportId.clear();
    m_printDocumentId = 0;
    m_printDocumentIds.clear();
    m_printPrinter.clear();
    m_printOptions = options;
    m_printLandscape = false;
    if (kind == QLatin1String("report") && m_service->hasCompany()) {
        m_printKind = kind;
        m_printReportId = id.toString();
        if (const std::optional<ReportTable> table = m_service->buildReport(m_printReportId, options)) {
            CompanyFile &file = *m_service->file();
            const ReportStyle style = ReportPdf::styleFor(file);
            m_printLandscape = ReportPdf::prefersLandscape(*table, defaultPageSize(style.locale), style);
        }
    } else if ((kind == QLatin1String("document") || kind == QLatin1String("statement")) && m_service->hasCompany()) {
        m_printKind = kind;
        m_printDocumentId = Format::id(id);
        // M63: a check prints as the check it is, onto check stock.
        if (kind == QLatin1String("document") && isPrintableCheck(*m_service->file(), m_printDocumentId)) {
            m_printKind = QStringLiteral("check");
        }
    } else if (kind == QLatin1String("check") && m_service->hasCompany()
               && isPrintableCheck(*m_service->file(), Format::id(id))) {
        m_printKind = kind;
        m_printDocumentId = Format::id(id);
    } else if (kind == QLatin1String("checks") && m_service->hasCompany()) {
        // M68: a Print Checks run — every id must print as a check.
        for (const QVariant &v : id.toList()) {
            if (!isPrintableCheck(*m_service->file(), Format::id(v))) {
                m_printDocumentIds.clear();
                break;
            }
            m_printDocumentIds << Format::id(v);
        }
        if (!m_printDocumentIds.isEmpty()) {
            m_printKind = kind;
        }
    } else if (kind == QLatin1String("alignment") && m_service->hasCompany()) {
        m_printKind = kind;
        m_printPrinter = id.toString();
    }
    emit printSourceChanged();
    syncEnablement();
}

Quick::PrintRenderCallback BooksHost::printRenderCallback() const
{
    CompanyFile *file = m_service != nullptr ? m_service->file() : nullptr;
    if (file == nullptr || m_printKind.isEmpty()) {
        return {};
    }
    // Built when the job is created (Print / Preview / Export PDF), so it
    // shows the books as they are now; the painter is the same one the
    // service's PDF export uses (D-046: paper and PDF cannot drift).
    PagePainter painter;
    if (m_printKind == QLatin1String("report")) {
        const std::optional<ReportTable> table = m_service->buildReport(m_printReportId, m_printOptions);
        if (!table) {
            return {};
        }
        painter = ReportPdf::painter(*table, ReportPdf::styleFor(*file));
    } else if (m_printKind == QLatin1String("statement")) {
        // The period the dialog showed, resolved as BooksService::statement does.
        const QVariantMap shown = m_service->statement(m_printDocumentId, m_printOptions.value(QStringLiteral("from")).toString(),
                                                       m_printOptions.value(QStringLiteral("to")).toString());
        PrintableDocument printable;
        if (!shown.value(QStringLiteral("ok")).toBool()
            || !buildPrintableStatement(*file, m_printDocumentId, Format::date(shown.value(QStringLiteral("from"))),
                                        Format::date(shown.value(QStringLiteral("to"))), &printable)) {
            return {};
        }
        painter = FormRenderer::painter(printable);
    } else if (m_printKind == QLatin1String("check") || m_printKind == QLatin1String("checks")) {
        QList<PrintableCheck> checks;
        for (const qint64 id : m_printKind == QLatin1String("check") ? QList<qint64>{m_printDocumentId} : m_printDocumentIds) {
            PrintableCheck check;
            if (!buildPrintableCheck(*file, id, &check)) {
                return {}; // voided since it was chosen
            }
            checks << check;
        }
        // M68: the printer's alignment, looked up when the job paints.
        return [checks](QPrinter *printer, QPainter *qp) {
            CheckRenderer::paint(printer, qp, checks, alignmentFor(printer).offset());
        };
    } else if (m_printKind == QLatin1String("alignment")) {
        const PrintableCheck sample = CheckRenderer::sampleCheck(*file, m_service->todayDate());
        return [sample](QPrinter *printer, QPainter *qp) {
            const CheckAlignment a = alignmentFor(printer);
            CheckRenderer::paintAlignmentTest(printer, qp, a.offset(), a.printer, a.describe(), sample);
        };
    } else {
        PrintableDocument printable;
        if (!buildPrintableDocument(*file, m_printDocumentId, &printable)) {
            return {};
        }
        painter = FormRenderer::painter(printable);
    }
    return asPrintCallback<QPrinter>(std::move(painter));
}

} // namespace QindaOffice::Apps::Books
