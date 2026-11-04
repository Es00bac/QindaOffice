// SPDX-License-Identifier: GPL-3.0-or-later
// From Text/CSV: the table, its query and Refresh (text_query.h, M108,
// D-125).

#include "text_query.h"

#include "sheet.h"
#include "table_design.h"
#include "table_edit.h"
#include "workbook.h"

#include <algorithm>

namespace QindaOffice::Calc {

const TextQuery *findTextQuery(const Workbook &book, qint32 queryId)
{
    for (const TextQuery &query : book.textQueries) {
        if (query.id == queryId) {
            return &query;
        }
    }
    return nullptr;
}

std::optional<std::pair<qint32, qsizetype>> tableOfQuery(const Workbook &book, qint32 queryId)
{
    for (qint32 s = 0; s < book.sheetCount(); ++s) {
        const QList<TableSpec> &tables = book.sheetAt(s).tables();
        for (qsizetype t = 0; t < tables.size(); ++t) {
            if (tables.at(t).queryId == queryId) {
                return std::pair<qint32, qsizetype>{s, t};
            }
        }
    }
    return std::nullopt;
}

bool removeTextQuery(Workbook &book, qint32 queryId)
{
    const auto at = std::find_if(book.textQueries.begin(), book.textQueries.end(), [queryId](const TextQuery &q) { return q.id == queryId; });
    if (at == book.textQueries.end()) {
        return false;
    }
    book.textQueries.erase(at);
    for (qint32 s = 0; s < book.sheetCount(); ++s) {
        QList<TableSpec> tables = book.sheetAt(s).tables();
        bool changed = false;
        for (TableSpec &table : tables) {
            if (table.queryId == queryId) {
                table.queryId = 0;
                changed = true;
            }
        }
        if (changed) {
            book.sheetAt(s).setTables(tables);
        }
    }
    return true;
}

namespace {

// A table name from a file's base name: letters, digits, periods and
// underscores; "_" in front of a first character a name cannot start with.
QString tableNameFrom(const Workbook &book, const QString &base)
{
    QString name;
    for (const QChar c : base) {
        name.append(c.isLetterOrNumber() || c == QLatin1Char('_') || c == QLatin1Char('.') ? c : QLatin1Char('_'));
    }
    if (name.isEmpty()) {
        name = QStringLiteral("Table");
    }
    if (!name.at(0).isLetter() && name.at(0) != QLatin1Char('_')) {
        name.prepend(QLatin1Char('_'));
    }
    QString candidate = name;
    for (int n = 2; !tableNameProblem(book, candidate, QString()).isEmpty() && n < 1000; ++n) {
        candidate = (n == 2 ? QStringLiteral("_") + name : name) + (n == 2 ? QString() : QStringLiteral("_%1").arg(n));
    }
    return candidate;
}

qint32 style(Workbook &book, qint32 base, const QString &formatCode)
{
    const CellStyle *current = book.style(base);
    CellStyle s = current != nullptr ? *current : CellStyle{};
    s.numberFormat = formatCode;
    return book.addStyle(s);
}

QString rangeLabel(const CellRange &range)
{
    return range.topLeft == range.bottomRight ? addrText(range.topLeft)
                                              : addrText(range.topLeft) + QLatin1Char(':') + addrText(range.bottomRight);
}

bool occupied(const Sheet &sheet, const CellRange &rect)
{
    for (const auto &[key, cell] : sheet.cells().asKeyValueRange()) {
        const CellAddr at{qint32(key & 0xffffffffu), qint32(key >> 32)};
        if (rect.contains(at) && (!isBlank(cell.value) || cell.ast)) {
            return true;
        }
    }
    return false;
}

// The kept columns of a typed table (the ones the file's field types do not skip).
QList<int> keptColumns(const TextTable &table)
{
    QList<int> kept;
    for (int c = 0; c < table.columns.size(); ++c) {
        if (!table.columns.at(c).skip) {
            kept.append(c);
        }
    }
    return kept;
}

// Writes `table` with its top-left at `at`: the header row when `withHeader`,
// then the rows. Blank values clear the cell.
void writeTable(Workbook &book, qint32 sheet, const CellAddr &at, const TextTable &table, const QList<int> &kept, bool withHeader)
{
    Sheet &target = book.sheetAt(sheet);
    book.beginBatch();
    const qint32 first = at.row + (withHeader ? 1 : 0);
    if (withHeader) {
        for (int k = 0; k < kept.size(); ++k) {
            book.setCellValue(sheet, {at.row, at.col + k}, Value(table.columns.at(kept.at(k)).name));
        }
    }
    for (qint32 r = 0; r < table.rows.size(); ++r) {
        for (int k = 0; k < kept.size(); ++k) {
            const CellAddr cell{first + r, at.col + k};
            book.setCellValue(sheet, cell, table.rows.at(r).at(kept.at(k)));
            const QString &code = table.columns.at(kept.at(k)).formatCode;
            if (!code.isEmpty()) {
                target.setStyleIdAt(cell, style(book, target.styleIdAt(cell), code));
            }
        }
    }
    book.endBatch();
}

TextImportResult fail(const QString &message)
{
    TextImportResult r;
    r.error = message;
    return r;
}

} // namespace

TextImportResult importTextQuery(Workbook &book, qint32 sheetIndex, const CellAddr &at, const QString &decoded, TextQuery query)
{
    if (sheetIndex < 0 || sheetIndex >= book.sheetCount()) {
        return fail(QStringLiteral("There is no sheet to load the data into."));
    }
    const QList<QStringList> rows = splitDelimited(decoded, query.format);
    if (rows.isEmpty() || rows.first().isEmpty()) {
        return fail(QStringLiteral("The file has no data to load."));
    }
    const TextTable table = typeTable(rows, query.format, query.fieldTypes);
    const QList<int> kept = keptColumns(table);
    if (kept.isEmpty()) {
        return fail(QStringLiteral("Every column of the file is left out."));
    }
    const qint32 height = std::max<qint32>(1, qint32(table.rows.size()));
    const CellRange range{at, {at.row + height, at.col + qint32(kept.size()) - 1}};
    if (range.bottomRight.row >= Sheet::kMaxRows || range.bottomRight.col >= Sheet::kMaxCols) {
        return fail(QStringLiteral("The data does not fit on the sheet from that cell."));
    }
    if (occupied(book.sheetAt(sheetIndex), range)) {
        return fail(QStringLiteral("The cells %1 already hold data. Load into an empty place, or a new sheet.")
                        .arg(rangeLabel(range)));
    }
    writeTable(book, sheetIndex, at, table, kept, true);
    QString error;
    if (!createTable(book, sheetIndex, range, &error)) {
        return fail(error);
    }
    const QList<TableSpec> &tables = book.sheetAt(sheetIndex).tables();
    qsizetype index = -1;
    for (qsizetype t = 0; t < tables.size(); ++t) {
        if (tables.at(t).range == range) {
            index = t;
        }
    }
    if (index < 0) {
        return fail(QStringLiteral("The table could not be made."));
    }
    // The table takes the connection's name, as Excel's does.
    const QString wanted = tableNameFrom(book, query.name);
    if (!renameTable(book, sheetIndex, index, wanted, &error)) {
        return fail(error);
    }
    qint32 id = 1;
    for (const TextQuery &existing : std::as_const(book.textQueries)) {
        id = std::max(id, existing.id + 1);
    }
    query.id = id;
    query.fieldCount = qint32(kept.size());
    QList<TableSpec> edited = book.sheetAt(sheetIndex).tables();
    edited[index].queryId = id;
    book.sheetAt(sheetIndex).setTables(edited);
    book.textQueries.append(query);
    TextImportResult result;
    result.sheet = sheetIndex;
    result.range = range;
    result.tableName = edited.at(index).name;
    result.queryId = id;
    result.rowCount = qint32(table.rows.size());
    return result;
}

TextImportResult refreshTextQuery(Workbook &book, qint32 queryId, const QString &decoded)
{
    const TextQuery *found = findTextQuery(book, queryId);
    const auto where = tableOfQuery(book, queryId);
    if (found == nullptr || !where.has_value()) {
        return fail(QStringLiteral("The connection has no table to refresh."));
    }
    const TextQuery query = *found;
    const qint32 sheetIndex = where->first;
    const qsizetype tableIndex = where->second;
    const TableSpec table = book.sheetAt(sheetIndex).tables().at(tableIndex);
    const QList<QStringList> rows = splitDelimited(decoded, query.format);
    if (rows.isEmpty() || rows.first().isEmpty()) {
        return fail(QStringLiteral("The file has no data to load."));
    }
    const TextTable typed = typeTable(rows, query.format, query.fieldTypes);
    const QList<int> kept = keptColumns(typed);
    const qint32 tableWidth = table.range.bottomRight.col - table.range.topLeft.col + 1;
    const qint32 fields = std::min<qint32>(query.fieldCount > 0 ? query.fieldCount : tableWidth, tableWidth);
    const bool extras = tableWidth > fields;
    if (kept.size() != fields && extras) {
        return fail(QStringLiteral("The file now has %1 columns but the table has %2 filled from it and more of its own to the right. "
                                   "Delete the extra columns, or restore the file's columns, and refresh again.")
                        .arg(kept.size()).arg(fields));
    }
    const qint32 width = extras ? tableWidth : qint32(kept.size());
    const qint32 oldBody = table.range.bottomRight.row - table.range.topLeft.row - (table.totalsRow ? 1 : 0);
    const qint32 newBody = std::max<qint32>(1, qint32(typed.rows.size()));
    const CellRange newRange{table.range.topLeft, {table.range.topLeft.row + newBody + (table.totalsRow ? 1 : 0), table.range.topLeft.col + width - 1}};
    if (newRange.bottomRight.row >= Sheet::kMaxRows || newRange.bottomRight.col >= Sheet::kMaxCols) {
        return fail(QStringLiteral("The data does not fit on the sheet below the table."));
    }
    // A bigger table must not overwrite what is under (or beside) it.
    const CellRange growth{{std::min(table.range.bottomRight.row, newRange.bottomRight.row) + 1, table.range.topLeft.col},
                           {newRange.bottomRight.row, newRange.bottomRight.col}};
    if (newBody > oldBody && occupied(book.sheetAt(sheetIndex), growth)) {
        return fail(QStringLiteral("The file now has %1 more rows than fit above the data in %2. Move that data, and refresh again.")
                        .arg(newBody - oldBody).arg(rangeLabel(growth)));
    }
    if (width > tableWidth && occupied(book.sheetAt(sheetIndex), {{table.range.topLeft.row, table.range.bottomRight.col + 1},
                                                                  {newRange.bottomRight.row, newRange.bottomRight.col}})) {
        return fail(QStringLiteral("The file now has more columns than fit beside the table."));
    }
    QString error;
    // The query's columns and rows are emptied, the table resized, the rows written.
    const CellRange oldData{{table.range.topLeft.row + 1, table.range.topLeft.col},
                            {table.range.topLeft.row + oldBody, table.range.topLeft.col + std::max<qint32>(fields, 1) - 1}};
    book.beginBatch();
    for (qint32 r = oldData.topLeft.row; r <= oldData.bottomRight.row; ++r) {
        for (qint32 c = oldData.topLeft.col; c <= oldData.bottomRight.col; ++c) {
            book.setCellValue(sheetIndex, {r, c}, Value());
        }
    }
    book.endBatch();
    if (newRange != table.range && !resizeTable(book, sheetIndex, tableIndex, newRange, &error)) {
        return fail(error);
    }
    // Columns that left (the file got narrower): their old header cells go.
    if (!extras && qint32(kept.size()) < tableWidth) {
        for (qint32 r = table.range.topLeft.row; r <= table.range.bottomRight.row; ++r) {
            for (qint32 c = table.range.topLeft.col + qint32(kept.size()); c <= table.range.bottomRight.col; ++c) {
                book.setCellValue(sheetIndex, {r, c}, Value());
            }
        }
    }
    // The header names stay as they are while the width is the same (a renamed column survives).
    const bool rewriteHeader = qint32(kept.size()) != fields || !query.format.header;
    writeTable(book, sheetIndex, {table.range.topLeft.row + (rewriteHeader ? 0 : 1), table.range.topLeft.col}, typed, kept, rewriteHeader);
    static_cast<void>(syncTableHeaders(book, sheetIndex));
    for (TextQuery &stored : book.textQueries) {
        if (stored.id == queryId) {
            stored.fieldCount = qint32(kept.size());
        }
    }
    const TableSpec &now = book.sheetAt(sheetIndex).tables().at(tableIndex);
    TextImportResult result;
    result.sheet = sheetIndex;
    result.range = now.range;
    result.tableName = now.name;
    result.queryId = queryId;
    result.rowCount = qint32(typed.rows.size());
    return result;
}

} // namespace QindaOffice::Calc
