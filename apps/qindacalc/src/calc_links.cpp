// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_links.h"

#include "calc_host.h"
#include "standard_actions.h"
#include "xlsx_bridge.h"

#include <QDir>
#include <QFileInfo>

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;
using Quick::ActionEntry;
namespace ActionId = Quick::ActionId;

CalcLinks::CalcLinks(CalcHost *host)
    : QObject(host)
    , m_host(host)
{
}

QString CalcLinks::documentPath() const
{
    return m_host->spreadsheetDocument()->canonicalPath();
}

int CalcLinks::count() const
{
    return int(m_host->spreadsheetDocument()->workbook()->externalLinks.size());
}

void CalcLinks::createActions(Quick::ActionModel *model)
{
    ActionEntry *entry = model->add(QString::fromLatin1(ActionId::kCalcEditLinks), tr("Edit &Links…"), {},
                                    QStringLiteral("link-2"));
    connect(entry, &ActionEntry::triggered, this, [this] {
        if (!m_host->m_syncing) {
            emit editLinksRequested();
        }
    });
}

void CalcLinks::insertMenus(Quick::MenuTree *tree)
{
    tree->appendTo(QStringLiteral("calcDataMenu"), Quick::MenuNode::action(QString::fromLatin1(ActionId::kCalcEditLinks)));
}

void CalcLinks::sync(Quick::ActionModel *model)
{
    // Excel greys Edit Links out in a workbook that has none.
    model->setEnabled(QString::fromLatin1(ActionId::kCalcEditLinks), count() > 0);
    if (count() == 0) {
        setPrompt(false);
    }
    emit linksChanged();
}

void CalcLinks::setPrompt(bool on)
{
    if (m_prompt != on) {
        m_prompt = on;
        emit updatePromptChanged();
    }
}

void CalcLinks::documentOpened()
{
    const auto &links = m_host->spreadsheetDocument()->workbook()->externalLinks;
    setPrompt(std::any_of(links.begin(), links.end(), [](const ExternalLink &link) { return link.kind == ExternalLink::Kind::Workbook; }));
    m_host->actions()->setEnabled(QString::fromLatin1(ActionId::kCalcEditLinks), !links.isEmpty());
    emit linksChanged();
}

QString CalcLinks::sourcePath(const ExternalLink &link, const QString &documentPath)
{
    QString path = externalLinkPath(link);
    const QString lower = path.toLower();
    if (path.isEmpty() || lower.startsWith(QLatin1String("http:")) || lower.startsWith(QLatin1String("https:"))
        || lower.startsWith(QLatin1String("ftp:"))) {
        return {};
    }
    if (path.size() >= 3 && path.at(0).isLetter() && path.at(1) == QLatin1Char(':')) {
        return path; // C:\Data\Book2.xlsx: named as written, so a missing file says so
    }
    path.replace(QLatin1Char('\\'), QLatin1Char('/'));
    if (QDir::isAbsolutePath(path)) {
        return QDir::cleanPath(path);
    }
    if (documentPath.isEmpty()) {
        return {};
    }
    return QDir::cleanPath(QFileInfo(documentPath).absolutePath() + QLatin1Char('/') + path);
}

QString CalcLinks::statusText(const ExternalLink &link)
{
    if (link.kind != ExternalLink::Kind::Workbook) {
        return tr("Not supported");
    }
    switch (link.status) {
    case ExternalLink::Status::Ok:
        return tr("OK");
    case ExternalLink::Status::SourceNotFound:
        return tr("Source not found");
    case ExternalLink::Status::SheetNotFound:
        return tr("Sheet not found");
    case ExternalLink::Status::NotUpdated:
        break;
    }
    return tr("Not updated");
}

QVariantList CalcLinks::sources() const
{
    QVariantList out;
    const auto &links = m_host->spreadsheetDocument()->workbook()->externalLinks;
    for (qsizetype i = 0; i < links.size(); ++i) {
        const ExternalLink &link = links.at(i);
        const bool workbook = link.kind == ExternalLink::Kind::Workbook;
        QString kind = QStringLiteral("pending");
        if (!workbook) {
            kind = QStringLiteral("unsupported");
        } else if (link.status == ExternalLink::Status::Ok) {
            kind = QStringLiteral("ok");
        } else if (link.status != ExternalLink::Status::NotUpdated) {
            kind = QStringLiteral("error");
        }
        QStringList sheets;
        for (const ExternalSheetCache &cache : link.caches) {
            sheets.append(link.sheetNames.value(cache.sheetId));
        }
        out.append(QVariantMap{
            {QStringLiteral("index"), int(i)},
            {QStringLiteral("source"), workbook ? externalLinkPath(link)
                                                : (link.kind == ExternalLink::Kind::Ole ? tr("OLE link") : tr("DDE link"))},
            {QStringLiteral("type"), workbook ? tr("Worksheet") : (link.kind == ExternalLink::Kind::Ole ? tr("OLE") : tr("DDE"))},
            {QStringLiteral("update"), tr("Manual")},
            {QStringLiteral("status"), statusText(link)},
            {QStringLiteral("kind"), kind},
            {QStringLiteral("updatable"), workbook},
            {QStringLiteral("sheets"), sheets.join(QStringLiteral(", "))},
        });
    }
    return out;
}

namespace {

// Reads the source of link `index` through calc_io, or says why not.
SpreadsheetDocument::LinkSource readerFor(const SpreadsheetDocument *document)
{
    return [document](qint32 index, Workbook *out, QString *error) {
        const ExternalLink &link = document->workbook()->externalLinks.at(index);
        const QString name = externalLinkFileName(link);
        const QString path = CalcLinks::sourcePath(link, document->canonicalPath());
        if (path.isEmpty() || !QFileInfo::exists(path)) {
            *error = CalcLinks::tr("%1: the source file was not found.").arg(name);
            return false;
        }
        const QString lower = path.toLower();
        if (!lower.endsWith(QLatin1String(".xlsx")) && !lower.endsWith(QLatin1String(".xlsm"))) {
            *error = CalcLinks::tr("%1: values can be updated from .xlsx and .xlsm workbooks only.").arg(name);
            return false;
        }
        QString readError;
        if (!IO::readXlsxFile(path, out, &readError)) {
            *error = CalcLinks::tr("%1: the source file could not be read (%2).").arg(name, readError);
            return false;
        }
        return true;
    };
}

} // namespace

QString CalcLinks::updateValues(const QVariantList &indexes)
{
    QList<qint32> wanted;
    for (const QVariant &index : indexes) {
        wanted.append(qint32(index.toInt()));
    }
    QStringList problems;
    SpreadsheetDocument *document = m_host->spreadsheetDocument();
    const int updated = document->updateExternalLinks(wanted, readerFor(document), &problems);
    setPrompt(false);
    m_host->refreshGrid();
    m_host->syncFromCursor();
    emit m_host->cursorChanged();
    emit linksChanged();
    if (!problems.isEmpty()) {
        return problems.join(QLatin1Char(' '));
    }
    return updated == int(wanted.size()) ? QString() : tr("Nothing to update.");
}

QUrl CalcLinks::sourceFolder(int index) const
{
    const auto &links = m_host->spreadsheetDocument()->workbook()->externalLinks;
    QString folder = index >= 0 && index < links.size() ? QFileInfo(sourcePath(links.at(index), documentPath())).absolutePath() : QString();
    if (folder.isEmpty() || !QFileInfo(folder).isDir()) {
        folder = documentPath().isEmpty() ? QDir::homePath() : QFileInfo(documentPath()).absolutePath();
    }
    return QUrl::fromLocalFile(folder);
}

QString CalcLinks::changeSource(int index, const QUrl &file)
{
    const QString path = file.toLocalFile();
    if (path.isEmpty()) {
        return tr("Choose a workbook file on this computer.");
    }
    // Kept relative to this workbook when the file lies beside it or below,
    // else as the absolute file address Excel writes.
    QString target = externalTargetForPath(path);
    if (!documentPath().isEmpty()) {
        const QString relative = QDir(QFileInfo(documentPath()).absolutePath()).relativeFilePath(path);
        if (!relative.startsWith(QLatin1String("..")) && !QDir::isAbsolutePath(relative)) {
            target = externalTargetForPath(relative);
        }
    }
    SpreadsheetDocument *document = m_host->spreadsheetDocument();
    QString problem;
    if (!document->changeExternalSource(index, target, readerFor(document), &problem)) {
        return tr("This link cannot be changed.");
    }
    setPrompt(false);
    m_host->refreshGrid();
    m_host->syncFromCursor();
    emit m_host->cursorChanged();
    emit linksChanged();
    return problem;
}

QString CalcLinks::openSource(int index)
{
    const auto &links = m_host->spreadsheetDocument()->workbook()->externalLinks;
    if (index < 0 || index >= links.size() || links.at(index).kind != ExternalLink::Kind::Workbook) {
        return tr("This link has no workbook to open.");
    }
    const QString path = sourcePath(links.at(index), documentPath());
    if (path.isEmpty() || !QFileInfo::exists(path)) {
        return tr("%1: the source file was not found.").arg(externalLinkFileName(links.at(index)));
    }
    emit m_host->openPathsRequested({path});
    return {};
}

QString CalcLinks::breakLink(int index)
{
    SpreadsheetDocument *document = m_host->spreadsheetDocument();
    QString refused;
    const auto connection = connect(document, &SpreadsheetDocument::editRefused, this, [&refused](const QString &why) { refused = why; });
    const bool done = document->breakExternalLink(index);
    disconnect(connection);
    m_host->refreshGrid();
    m_host->syncFromCursor();
    emit m_host->cursorChanged();
    emit linksChanged();
    if (done) {
        return {};
    }
    return refused.isEmpty() ? tr("This link cannot be broken.") : refused;
}

void CalcLinks::answerPrompt(bool update)
{
    if (!update) {
        setPrompt(false);
        return;
    }
    QVariantList all;
    const auto &links = m_host->spreadsheetDocument()->workbook()->externalLinks;
    for (qsizetype i = 0; i < links.size(); ++i) {
        if (links.at(i).kind == ExternalLink::Kind::Workbook) {
            all.append(int(i));
        }
    }
    const QString problems = updateValues(all);
    if (!problems.isEmpty()) {
        m_host->showStatusMessage(problems, 12000);
    }
}

} // namespace QindaOffice::Apps::QindaCalc
