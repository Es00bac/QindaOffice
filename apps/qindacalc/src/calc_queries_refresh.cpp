// SPDX-License-Identifier: GPL-3.0-or-later
// Refresh, Refresh All and the Connections dialog's model (calc_queries.h,
// M108, D-125).

#include "calc_queries.h"

#include "calc_host.h"

#include "text_query.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>

#include <algorithm>

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;

QString CalcQueries::filePathOf(const TextQuery &query) const
{
    const QString path = query.sourceFile.trimmed();
    if (path.isEmpty()) {
        return {};
    }
    const QString document = m_host->spreadsheetDocument()->canonicalPath();
    const QString folder = document.isEmpty() ? QString() : QFileInfo(document).absolutePath();
    // A Windows path (C:\data\x.csv, \\server\share\x.csv) is not a path here: the
    // file may sit beside the workbook, where moving both together leaves it.
    const bool windows = path.contains(QLatin1Char('\\')) || (path.size() > 1 && path.at(1) == QLatin1Char(':'));
    if (windows) {
        const qsizetype cut = std::max(path.lastIndexOf(QLatin1Char('\\')), path.lastIndexOf(QLatin1Char('/')));
        return folder.isEmpty() ? QString() : QDir::cleanPath(folder + QLatin1Char('/') + path.mid(cut + 1));
    }
    if (QDir::isAbsolutePath(path)) {
        return path;
    }
    // A relative path is taken from the workbook's folder (an unsaved workbook has none).
    return folder.isEmpty() ? QString() : QDir::cleanPath(folder + QLatin1Char('/') + path);
}

QString CalcQueries::refreshOne(Workbook &book, qint32 id)
{
    const TextQuery *query = findTextQuery(book, id);
    if (query == nullptr) {
        return tr("This connection no longer exists.");
    }
    const QString name = query->name;
    const QString path = filePathOf(*query);
    QFile file(path);
    if (path.isEmpty() || !file.open(QIODevice::ReadOnly)) {
        return tr("“%1”: the file could not be read%2.").arg(name, path.isEmpty() ? QString() : QStringLiteral(" (%1)").arg(path));
    }
    const QString text = decodeText(file.readAll(), query->format.codePage);
    const TextImportResult result = refreshTextQuery(book, id, text);
    return result.error.isEmpty() ? QString() : tr("“%1”: %2").arg(name, result.error);
}

QString CalcQueries::refreshQueries(const QList<qint32> &ids, const QString &undoText)
{
    SpreadsheetDocument *document = m_host->spreadsheetDocument();
    if (ids.isEmpty()) {
        return tr("There are no connections to refresh.");
    }
    // A protected sheet refuses the edit of its table's cells, as Excel does.
    for (const qint32 id : ids) {
        if (const auto where = tableOfQuery(*document->workbook(), id)) {
            if (document->refuseCellEdit(document->workbook()->sheetAt(where->first).tables().at(where->second).range)) {
                return {};
            }
        }
    }
    QStringList failures;
    QHash<qint32, QString> outcome;
    int refreshed = 0;
    QString error;
    const bool done = document->editWorkbook(
        undoText,
        [&](Workbook &book, qint32 *) {
            for (const qint32 id : ids) {
                const QString problem = refreshOne(book, id);
                outcome.insert(id, problem);
                if (problem.isEmpty()) {
                    ++refreshed;
                } else {
                    failures.append(problem);
                }
            }
            return refreshed > 0 ? QString() : failures.join(QLatin1Char('\n'));
        },
        false, &error);
    const QDateTime now = QDateTime::currentDateTime();
    for (auto it = outcome.constBegin(); it != outcome.constEnd(); ++it) {
        m_status.insert(it.key(), it.value().isEmpty() ? tr("Refreshed") : it.value());
        if (it.value().isEmpty()) {
            m_refreshed.insert(it.key(), now);
        }
    }
    emit queriesChanged();
    if (!done) {
        return error;
    }
    if (failures.isEmpty()) {
        m_host->showStatusMessage(refreshed == 1 ? tr("Refreshed the connection.") : tr("Refreshed %n connection(s).", nullptr, refreshed), 6000);
    }
    return failures.join(QLatin1Char('\n'));
}

QString CalcQueries::refresh(int id)
{
    return refreshQueries({qint32(id)}, tr("Refresh"));
}

QString CalcQueries::refreshAll()
{
    QList<qint32> ids;
    for (const TextQuery &query : m_host->spreadsheetDocument()->workbook()->textQueries) {
        ids.append(query.id);
    }
    return refreshQueries(ids, tr("Refresh All"));
}

QVariantList CalcQueries::connections() const
{
    const Workbook &book = *m_host->spreadsheetDocument()->workbook();
    QVariantList rows;
    for (const TextQuery &query : book.textQueries) {
        QString table;
        QString sheetName;
        int rowCount = 0;
        if (const auto where = tableOfQuery(book, query.id)) {
            const TableSpec &spec = book.sheetAt(where->first).tables().at(where->second);
            table = spec.name;
            sheetName = book.sheetAt(where->first).name();
            rowCount = std::max(0, spec.range.bottomRight.row - spec.range.topLeft.row - (spec.totalsRow ? 1 : 0));
        }
        const QString status = m_status.value(query.id);
        const bool failed = !status.isEmpty() && status != tr("Refreshed") && status != tr("Loaded");
        QString shown = tr("Not refreshed in this session");
        if (!status.isEmpty()) {
            shown = failed ? status
                           : tr("%1 at %2").arg(status, m_refreshed.value(query.id).toString(QStringLiteral("HH:mm")));
        }
        rows.append(QVariantMap{{QStringLiteral("id"), query.id},
                                {QStringLiteral("name"), query.name},
                                {QStringLiteral("description"), query.description},
                                {QStringLiteral("file"), query.sourceFile},
                                {QStringLiteral("table"), table},
                                {QStringLiteral("sheet"), sheetName},
                                {QStringLiteral("rows"), rowCount},
                                {QStringLiteral("status"), shown},
                                {QStringLiteral("kind"), failed ? QStringLiteral("error") : status.isEmpty() ? QStringLiteral("pending") : QStringLiteral("ok")},
                                {QStringLiteral("refreshOnOpen"), query.refreshOnOpen},
                                {QStringLiteral("minutes"), query.refreshMinutes}});
    }
    return rows;
}

QVariantMap CalcQueries::properties(int id) const
{
    const TextQuery *query = findTextQuery(*m_host->spreadsheetDocument()->workbook(), id);
    if (query == nullptr) {
        return {};
    }
    QStringList delimiters;
    if (query->format.tab) delimiters << tr("Tab");
    if (query->format.semicolon) delimiters << tr("Semicolon");
    if (query->format.comma) delimiters << tr("Comma");
    if (query->format.space) delimiters << tr("Space");
    if (!query->format.other.isEmpty()) delimiters << query->format.other;
    return {{QStringLiteral("id"), query->id},
            {QStringLiteral("name"), query->name},
            {QStringLiteral("description"), query->description},
            {QStringLiteral("file"), query->sourceFile},
            {QStringLiteral("refreshOnOpen"), query->refreshOnOpen},
            {QStringLiteral("minutes"), query->refreshMinutes},
            {QStringLiteral("codePage"), query->format.codePage},
            {QStringLiteral("delimiters"), delimiters.join(QStringLiteral(", "))}};
}

QString CalcQueries::saveProperties(int id, const QVariantMap &values)
{
    const QString name = values.value(QStringLiteral("name")).toString().trimmed();
    if (name.isEmpty()) {
        return tr("The connection needs a name.");
    }
    const int minutes = values.value(QStringLiteral("minutes")).toInt();
    if (minutes < 0 || minutes > 32767) {
        return tr("Refresh every needs a number of minutes from 1 to 32767.");
    }
    const bool onOpen = values.value(QStringLiteral("refreshOnOpen")).toBool();
    const QString description = values.value(QStringLiteral("description")).toString();
    QString error;
    const bool changed = m_host->spreadsheetDocument()->editWorkbook(
        tr("Connection Properties"),
        [this, id, name, description, onOpen, minutes](Workbook &book, qint32 *) {
            for (TextQuery &query : book.textQueries) {
                if (query.id == id) {
                    query.name = name;
                    query.description = description;
                    query.refreshOnOpen = onOpen;
                    query.refreshMinutes = minutes;
                    return QString();
                }
            }
            return tr("This connection no longer exists.");
        },
        false, &error);
    if (!changed) {
        return error;
    }
    // A refresh setting the owner just made is their answer to the question.
    if (onOpen || minutes > 0) {
        m_automatic = true;
        setPrompt(false);
        m_refreshed.insert(id, QDateTime::currentDateTime());
        if (minutes > 0) {
            m_timer.start();
        }
    }
    emit queriesChanged();
    return {};
}

void CalcQueries::remove(int id)
{
    m_host->spreadsheetDocument()->editWorkbook(tr("Remove Connection"), [id](Workbook &book, qint32 *) {
        return removeTextQuery(book, id) ? QString() : QObject::tr("This connection no longer exists.");
    });
    m_status.remove(id);
    m_refreshed.remove(id);
    emit queriesChanged();
}

} // namespace QindaOffice::Apps::QindaCalc
