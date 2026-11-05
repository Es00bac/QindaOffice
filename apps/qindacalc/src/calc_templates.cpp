// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_templates.h"
#include "calc_host.h"
#include "calc_links.h"
#include "calc_undo.h"
#include "calc_options.h"
#include "standard_actions.h"
#include "template_loader.h"
#include "xlsx_bridge.h"
#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>
#include <QSet>
namespace QindaOffice::Apps::QindaCalc {
namespace {
bool supported(const QString &path)
{
    const auto suffix = QFileInfo(path).suffix().toLower();
    return suffix == u"xltx" || suffix == u"xltm" || suffix == u"xlsx" || suffix == u"xlsm" || suffix == u"csv" || suffix == u"tsv";
}
}
CalcTemplates::CalcTemplates(CalcHost *host) : QObject(host), m_host(host)
{
    connect(&CalcOptions::instance(), &CalcOptions::changed, this,
        [this, folder = CalcOptions::instance().personalTemplateFolder()]() mutable {
            const auto next = CalcOptions::instance().personalTemplateFolder();
            if (next != folder) { folder = next; m_host->refreshTemplateActions(); }
        });
}
QList<Quick::TemplateEntry> CalcTemplates::catalogue()
{
    auto candidates = Quick::templatesFor(QStringLiteral("QindaCalc"));
    const auto folder = CalcOptions::instance().personalTemplateFolder();
    if (!folder.isEmpty()) candidates += Quick::templatesIn(folder);
    QList<Quick::TemplateEntry> result; QSet<QString> paths;
    for (const auto &entry : candidates) {
        const auto canonical = QFileInfo(entry.path).canonicalFilePath();
        if (canonical.isEmpty() || paths.contains(canonical) || !supported(entry.path)) continue;
        paths.insert(canonical); result.append({entry.name, canonical});
    }
    return result;
}
void CalcTemplates::createActions()
{
    namespace Id = Quick::ActionId;
    const auto add = [this](const char *id, const QString &label, const char *icon, auto signal) {
        auto *action = m_host->actions()->add(QString::fromLatin1(id), label, {}, QString::fromLatin1(icon));
        connect(action, &Quick::ActionEntry::triggered, this, signal);
    };
    add(Id::kCalcNewFromTemplate, tr("New from Template…"), "files", &CalcTemplates::galleryRequested);
    add(Id::kCalcBrowseTemplate, tr("Browse for Template…"), "folder-open", &CalcTemplates::browseRequested);
    add(Id::kCalcSaveTemplate, tr("Save as Template…"), "save", &CalcTemplates::saveRequested);
}
void CalcTemplates::insertMenus()
{
    using Quick::MenuNode; namespace Id = Quick::ActionId;
    for (const char *id : {Id::kCalcNewFromTemplate, Id::kCalcBrowseTemplate, Id::kCalcSaveTemplate})
        m_host->menuTree()->insertInto(QStringLiteral("fileMenu"), QString::fromLatin1(Id::kFileCloseWindow),
                                     MenuNode::action(QString::fromLatin1(id)));
}
void CalcTemplates::anchorSources(Calc::Workbook &book, const QString &sourcePath)
{
    for (auto &link : book.externalLinks) {
        if (link.kind != Calc::ExternalLink::Kind::Workbook) continue;
        if (!link.targetType.isEmpty() && !link.targetType.endsWith(QLatin1String("/externalLinkPath"))) continue;
        const QUrl url = QUrl::fromEncoded(link.target.toUtf8());
        if (!url.scheme().isEmpty() && url.scheme().compare(QStringLiteral("file"), Qt::CaseInsensitive) != 0) continue;
        const auto resolved = CalcLinks::sourcePath(link, sourcePath);
        if (!QDir::isAbsolutePath(resolved)) continue; // remote/unsupported targets stay untouched
        const auto target = Calc::externalTargetForPath(resolved);
        if (target != link.target) { link.target = target; link.modified = true; }
    }
    for (auto &query : book.textQueries) {
        const QUrl url = QUrl::fromEncoded(query.sourceFile.toUtf8());
        if (!url.scheme().isEmpty() && url.scheme().compare(QStringLiteral("file"), Qt::CaseInsensitive) != 0) continue;
        Calc::ExternalLink source; source.target = query.sourceFile;
        const auto resolved = CalcLinks::sourcePath(source, sourcePath);
        if (QDir::isAbsolutePath(resolved)) query.sourceFile = resolved;
    }
    // Cell hyperlinks retain their relative-to-active-workbook semantics.
    // Opaque connections and relationships are not interpreted here.
}
QVariantList CalcTemplates::entries() const
{
    m_host->refreshTemplateActions();
    QVariantList result;
    QSet<QString> paths;
    for (const auto &entry : catalogue()) {
        if (paths.contains(entry.path) || !supported(entry.path)) continue;
        paths.insert(entry.path);
        result.append(QVariantMap{{QStringLiteral("name"), entry.name},
            {QStringLiteral("url"), QUrl::fromLocalFile(entry.path)}, {QStringLiteral("path"), entry.path}});
    }
    return result;
}
QString CalcTemplates::open(const QUrl &file)
{
    if (!file.isLocalFile() || !QFileInfo(file.toLocalFile()).isReadable() || !supported(file.toLocalFile()))
        return tr("Choose a readable Excel template, workbook, or CSV/TSV starter.");
    emit m_host->newTemplateWindowRequested(file.toLocalFile());
    return {};
}
QString CalcTemplates::save(const QUrl &file) const
{
    if (!file.isLocalFile()) return tr("Choose a local destination for the template.");
    const auto suffix = QFileInfo(file.toLocalFile()).suffix().toLower();
    if (suffix != u"xltx" && suffix != u"xltm") return tr("Use .xltx for a template or .xltm for a template with macros.");
    if (hasMacros() && suffix != u"xltm") return tr("This workbook contains macros. Use .xltm to keep them in the template.");
    if (QFileInfo(file.toLocalFile()).canonicalFilePath() == m_host->spreadsheetDocument()->canonicalPath()
        && !m_host->spreadsheetDocument()->canonicalPath().isEmpty())
        return tr("Choose a different file from the open workbook.");
    if (!m_host->prepareDocumentOutput()) return tr("Finish the pending edit before saving a template.");
    auto *document = m_host->spreadsheetDocument(); auto *book = document->workbook();
    if (book->calcSettings().mode == Calc::CalcSettings::Mode::Manual && book->calcSettings().calcOnSave && book->needsCalculation()) {
        book->calculateNow(); document->notifyContentChanged();
    }
    Calc::Workbook exported;
    // A disposable export keeps cached formula/VBA values without invoking
    // the live provider or rebuilding dependencies just to change addresses.
    restoreSnapshotForPlanning(&exported, takeSnapshot(*book, document->activeSheet()));
    exported.setActiveTab(document->activeSheet());
    exported.setDocumentPath(document->canonicalPath());
    anchorSources(exported, document->canonicalPath());
    QString error; QStringList warnings;
    if (!Calc::IO::writeXlsxFile(exported, file.toLocalFile(), &error, &warnings)) return error;
    m_host->refreshTemplateActions();
    m_host->showStatusMessage(warnings.isEmpty() ? tr("Template saved to %1").arg(file.toLocalFile()) : warnings.join(QLatin1Char(' ')), 12000);
    return {};
}
QUrl CalcTemplates::directory() const
{
    const auto configured = CalcOptions::instance().personalTemplateFolder();
    const auto path = configured.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
        + QStringLiteral("/qindaoffice/templates/QindaCalc") : configured;
    QDir().mkpath(path);
    return QUrl::fromLocalFile(path);
}
bool CalcTemplates::hasMacros() const { return m_host->spreadsheetDocument()->workbook()->vba.present(); }
}
