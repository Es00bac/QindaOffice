// SPDX-License-Identifier: GPL-3.0-or-later
// Data ▸ From Text/CSV: the file the owner chose, its preview under the
// dialog's settings, and Load (calc_queries.h, M108, D-125). The detection,
// splitting, typing and the table are calc_engine's (text_query.h).

#include "calc_queries.h"

#include "calc_data_support.h"
#include "calc_host.h"

#include "structure.h"
#include "text_query.h"

#include <QFile>
#include <QFileInfo>

#include <algorithm>

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;
using namespace DataSupport;

namespace {

constexpr qint64 kLargestFile = 256LL * 1024 * 1024;

QString kindName(ColumnKind kind)
{
    switch (kind) {
    case ColumnKind::Number: return QStringLiteral("number");
    case ColumnKind::Percent: return QStringLiteral("percent");
    case ColumnKind::Date: return QStringLiteral("date");
    case ColumnKind::DateTime: return QStringLiteral("datetime");
    case ColumnKind::Boolean: return QStringLiteral("boolean");
    case ColumnKind::Text: break;
    }
    return QStringLiteral("text");
}

// A sheet name from a query name: Excel's 31 characters, none of [ ] : * ? / \.
QString sheetNameFrom(const Workbook &book, const QString &base)
{
    QString name;
    for (const QChar c : base) {
        name.append(QStringLiteral("[]:*?/\\").contains(c) ? QLatin1Char('_') : c);
    }
    name = name.left(31).trimmed();
    if (name.isEmpty()) {
        name = QStringLiteral("Sheet");
    }
    QString candidate = name;
    for (int n = 2; book.sheetIndex(candidate) >= 0; ++n) {
        const QString suffix = QStringLiteral(" (%1)").arg(n);
        candidate = name.left(31 - suffix.size()) + suffix;
    }
    return candidate;
}

} // namespace

QVariantMap CalcQueries::formatToMap(const TextFormat &f)
{
    return {{QStringLiteral("codePage"), f.codePage},       {QStringLiteral("tab"), f.tab},
            {QStringLiteral("semicolon"), f.semicolon},     {QStringLiteral("comma"), f.comma},
            {QStringLiteral("space"), f.space},             {QStringLiteral("other"), f.other},
            {QStringLiteral("consecutive"), f.consecutive}, {QStringLiteral("qualifier"), f.qualifier},
            {QStringLiteral("firstRow"), f.firstRow},       {QStringLiteral("header"), f.header},
            {QStringLiteral("detection"), f.detection}};
}

TextFormat CalcQueries::formatFrom(const QVariantMap &v) const
{
    TextFormat f;
    f.codePage = v.value(QStringLiteral("codePage"), 65001).toInt();
    f.tab = v.value(QStringLiteral("tab")).toBool();
    f.semicolon = v.value(QStringLiteral("semicolon")).toBool();
    f.comma = v.value(QStringLiteral("comma"), true).toBool();
    f.space = v.value(QStringLiteral("space")).toBool();
    f.other = v.value(QStringLiteral("other")).toString().left(1);
    f.consecutive = v.value(QStringLiteral("consecutive")).toBool();
    f.qualifier = v.value(QStringLiteral("qualifier"), QStringLiteral("\"")).toString().left(1);
    f.firstRow = std::max(1, v.value(QStringLiteral("firstRow"), 1).toInt());
    f.header = v.value(QStringLiteral("header"), true).toBool();
    f.detection = std::clamp(v.value(QStringLiteral("detection"), 1).toInt(), 0, 2);
    return f;
}

void CalcQueries::closeFile()
{
    m_openPath.clear();
    m_openBytes.clear();
}

QVariantMap CalcQueries::openFile(const QUrl &file)
{
    closeFile();
    const QString path = file.isLocalFile() ? file.toLocalFile() : file.toString();
    QFile f(path);
    if (path.isEmpty() || !f.open(QIODevice::ReadOnly)) {
        return {{QStringLiteral("ok"), false}, {QStringLiteral("error"), tr("The file could not be opened: %1").arg(path)}};
    }
    if (f.size() > kLargestFile) {
        return {{QStringLiteral("ok"), false}, {QStringLiteral("error"), tr("The file is larger than 256 MB, which is more than a worksheet can use.")}};
    }
    m_openBytes = f.readAll();
    m_openPath = path;
    const int codePage = detectCodePage(m_openBytes);
    const TextFormat format = detectTextFormat(decodeText(m_openBytes, codePage), codePage);
    QVariantList origins;
    for (const FileOrigin &origin : fileOrigins()) {
        origins.append(QVariantMap{{QStringLiteral("codePage"), origin.codePage}, {QStringLiteral("name"), origin.name}});
    }
    const QVariantMap formatMap = formatToMap(format);
    return {{QStringLiteral("ok"), true},
            {QStringLiteral("path"), path},
            {QStringLiteral("fileName"), QFileInfo(path).fileName()},
            {QStringLiteral("size"), m_openBytes.size()},
            {QStringLiteral("origins"), origins},
            {QStringLiteral("format"), formatMap},
            {QStringLiteral("preview"), previewWith(formatMap)}};
}

QVariantMap CalcQueries::previewWith(const QVariantMap &values) const
{
    if (m_openBytes.isEmpty()) {
        return {{QStringLiteral("error"), tr("Choose a file first.")}};
    }
    const TextFormat format = formatFrom(values);
    constexpr int kShown = 200;
    const QString text = decodeText(m_openBytes, format.codePage);
    const QList<QStringList> rows = splitDelimited(text, format, kShown + 1);
    if (rows.isEmpty()) {
        return {{QStringLiteral("error"), tr("There is no data in the file under these settings.")}, {QStringLiteral("columns"), QVariantList()},
                {QStringLiteral("rows"), QVariantList()}};
    }
    const TextTable typed = typeTable(rows, format);
    QVariantList columns;
    for (const TextColumn &column : typed.columns) {
        columns.append(QVariantMap{{QStringLiteral("name"), column.name}, {QStringLiteral("kind"), kindName(column.kind)}});
    }
    QVariantList shown;
    for (qsizetype r = format.header ? 1 : 0; r < rows.size() && shown.size() < kShown; ++r) {
        shown.append(QVariant(rows.at(r)));
    }
    return {{QStringLiteral("error"), QString()},
            {QStringLiteral("columns"), columns},
            {QStringLiteral("rows"), shown},
            {QStringLiteral("truncated"), rows.size() - (format.header ? 1 : 0) > kShown}};
}

QString CalcQueries::load(const QVariantMap &answer)
{
    if (m_openBytes.isEmpty()) {
        return tr("Choose a file first.");
    }
    SpreadsheetDocument *document = m_host->spreadsheetDocument();
    const TextFormat format = formatFrom(answer);
    const QString text = decodeText(m_openBytes, format.codePage);
    TextQuery query;
    query.name = answer.value(QStringLiteral("name")).toString().trimmed();
    if (query.name.isEmpty()) {
        query.name = QFileInfo(m_openPath).completeBaseName();
    }
    query.sourceFile = m_openPath;
    query.format = format;
    query.refreshOnOpen = answer.value(QStringLiteral("refreshOnOpen")).toBool();
    query.refreshMinutes = std::max(0, answer.value(QStringLiteral("minutes")).toInt());

    const bool newSheet = answer.value(QStringLiteral("where"), 0).toInt() == 0;
    CellAddr place{0, 0};
    qint32 source = document->activeSheet();
    if (newSheet) {
        if (document->refuseStructureChange()) {
            return {};
        }
    } else {
        QString sheetName;
        const std::optional<CellRange> where = parseRange(answer.value(QStringLiteral("location")).toString(), &sheetName);
        if (!where.has_value()) {
            return tr("Type the cell the table starts in, such as $A$1.");
        }
        place = where->topLeft;
        if (!sheetName.isEmpty()) {
            source = document->workbook()->sheetIndex(sheetName);
            if (source < 0) {
                return tr("There is no sheet named \"%1\".").arg(sheetName);
            }
        }
        if (document->refuseCellEdit({place, place})) {
            return {};
        }
    }
    QString error;
    TextImportResult result;
    const qint32 active = document->activeSheet();
    document->editWorkbook(
        tr("Load Text"),
        [&](Workbook &book, qint32 *current) {
            qint32 target = source;
            if (newSheet) {
                if (!insertSheetAt(book, active, sheetNameFrom(book, query.name))) {
                    return QObject::tr("The new sheet could not be added.");
                }
                target = active; // inserted at the open sheet's place
                *current = target;
            }
            result = importTextQuery(book, target, place, text, query);
            if (!result.error.isEmpty()) {
                return result.error;
            }
            // A new sheet gets columns wide enough for what is in them.
            if (newSheet) {
                Sheet &sheet = book.sheetAt(target);
                for (qint32 c = result.range.topLeft.col; c <= result.range.bottomRight.col; ++c) {
                    qsizetype longest = 0;
                    for (qint32 r = result.range.topLeft.row; r <= std::min(result.range.bottomRight.row, result.range.topLeft.row + 60); ++r) {
                        longest = std::max<qsizetype>(longest, toText(book.cellValue(target, r, c)).size());
                    }
                    sheet.setColumnWidth(c, std::clamp<qreal>(qreal(longest) * 7.0 + 28.0, 72.0, 320.0));
                }
            }
            return QString();
        },
        newSheet, &error);
    if (!error.isEmpty()) {
        return error;
    }
    m_status.insert(result.queryId, tr("Loaded"));
    m_refreshed.insert(result.queryId, QDateTime::currentDateTime());
    if (query.refreshOnOpen || query.refreshMinutes > 0) {
        m_automatic = true; // the owner set it here: that is the answer
        if (query.refreshMinutes > 0) {
            m_timer.start();
        }
    }
    emit queriesChanged();
    m_host->showStatusMessage(tr("Loaded %n row(s) into the table %1.", nullptr, result.rowCount).arg(result.tableName), 8000);
    closeFile();
    return {};
}

} // namespace QindaOffice::Apps::QindaCalc
