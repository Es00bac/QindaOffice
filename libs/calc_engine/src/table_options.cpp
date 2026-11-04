// SPDX-License-Identifier: GPL-3.0-or-later
// Table Style Options and style lookup (table_options.h, M107, D-124).

#include "table_options.h"

#include "table_edit.h"
#include "theme_colors.h"
#include "workbook.h"

#include <QCoreApplication>

namespace QindaOffice::Calc {

namespace {

QString tr(const char *text)
{
    return QCoreApplication::translate("Tables", text);
}

bool hasContent(const Sheet &sheet, const CellAddr &addr)
{
    const Cell *cell = sheet.cellAt(addr);
    return cell != nullptr && !isBlank(cell->value);
}

} // namespace

bool tableOptionIsOn(const TableSpec &table, TableOption option)
{
    switch (option) {
    case TableOption::HeaderRow: return table.headerRow;
    case TableOption::FirstColumn: return table.firstColumn;
    case TableOption::LastColumn: return table.lastColumn;
    case TableOption::BandedRows: return table.rowStripes;
    case TableOption::BandedColumns: return table.colStripes;
    case TableOption::FilterButton: return table.autoFilter && table.headerRow;
    }
    return false;
}

bool setTableOption(Workbook &book, qint32 sheetIndex, qsizetype index, TableOption option, bool on, QString *error)
{
    const auto fail = [error](const QString &message) {
        if (error != nullptr) {
            *error = message;
        }
        return false;
    };
    Sheet &sheet = book.sheetAt(sheetIndex);
    if (index < 0 || index >= sheet.tables().size()) {
        return false;
    }
    QList<TableSpec> tables = sheet.tables();
    TableSpec table = tables.at(index);
    switch (option) {
    case TableOption::FirstColumn:
        table.firstColumn = on;
        break;
    case TableOption::LastColumn:
        table.lastColumn = on;
        break;
    case TableOption::BandedRows:
        table.rowStripes = on;
        break;
    case TableOption::BandedColumns:
        table.colStripes = on;
        break;
    case TableOption::FilterButton:
        if (on && !table.headerRow) {
            return fail(tr("Turn on the Header Row first: the filter buttons sit in it."));
        }
        table.autoFilter = on;
        break;
    case TableOption::HeaderRow: {
        if (table.headerRow == on) {
            return true;
        }
        const qint32 left = table.range.topLeft.col;
        const qint32 right = table.range.bottomRight.col;
        if (!on) {
            if (table.range.bottomRight.row - table.range.topLeft.row < (table.totalsRow ? 2 : 1)) {
                return fail(tr("A table needs at least one row of data."));
            }
            // The names stay with the table; the header cells are emptied and leave it.
            QStringList names;
            for (qint32 col = left; col <= right; ++col) {
                names.append(table.columnNames.value(col - left).isEmpty() ? toText(book.cellValue(sheetIndex, table.range.topLeft.row, col))
                                                                              : table.columnNames.value(col - left));
            }
            table.columnNames = names;
            book.beginBatch();
            for (qint32 col = left; col <= right; ++col) {
                book.setCellValue(sheetIndex, {table.range.topLeft.row, col}, Value());
            }
            book.endBatch();
            table.range.topLeft.row += 1;
            table.headerRow = false;
            table.autoFilter = false;
        } else {
            const qint32 above = table.range.topLeft.row - 1;
            if (above < 0) {
                return fail(tr("There is no room above the table for a header row."));
            }
            for (qint32 col = left; col <= right; ++col) {
                if (hasContent(sheet, {above, col}) || sheet.mergeCovering({above, col}) != nullptr || sheet.tableCovering({above, col}) != nullptr) {
                    return fail(tr("The row above the table is in use: make room for the header row first."));
                }
            }
            table.range.topLeft.row = above;
            table.headerRow = true;
            table.autoFilter = true;
            tables[index] = table;
            sheet.setTables(tables);
            book.beginBatch();
            for (qint32 col = left; col <= right; ++col) {
                const QString name = table.columnNames.value(col - left);
                book.setCellValue(sheetIndex, {above, col}, Value(name.isEmpty() ? QStringLiteral("Column%1").arg(col - left + 1) : name));
            }
            book.endBatch();
            static_cast<void>(syncTableHeaders(book, sheetIndex));
            book.refreshStructuredRefs();
            return true;
        }
        break;
    }
    }
    tables[index] = table;
    sheet.setTables(tables);
    book.refreshStructuredRefs();
    return true;
}

bool createStyledTable(Workbook &book, qint32 sheetIndex, const CellRange &range, const QString &styleName, QString *error)
{
    Sheet &sheet = book.sheetAt(sheetIndex);
    const qsizetype before = sheet.tables().size();
    if (!createTable(book, sheetIndex, range, error)) {
        return false;
    }
    if (sheet.tables().size() > before) {
        QList<TableSpec> tables = sheet.tables();
        tables.last().styleName = styleName;
        sheet.setTables(tables);
    }
    return true;
}

std::optional<TableStyleDef> findTableStyle(const Workbook &book, const QString &name)
{
    if (name.isEmpty()) {
        return std::nullopt;
    }
    for (const TableStyleDef &custom : book.formats.tableStyles.custom) {
        if (custom.forTable && custom.name.compare(name, Qt::CaseInsensitive) == 0) {
            return custom;
        }
    }
    return builtinTableStyle(name, themePalette(book.source.themeXml));
}

} // namespace QindaOffice::Calc
