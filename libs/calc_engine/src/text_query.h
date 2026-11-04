// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Data ▸ Get & Transform Data ▸ From Text/CSV, and the connection it leaves
// behind (M108, D-125). A text file is read as the owner's action — never
// otherwise — decoded from its File Origin, split on the delimiters the
// preview shows, typed column by column and written as a TABLE; the settings
// are kept as a legacy text query (Excel's connection with a textPr and a
// queryTable part) so Refresh and Refresh All read the file again and replace
// the table's rows. Nothing here reads a file: the caller owns the bytes.
//
// Typing (Data Type Detection "based on the first 200 rows" / "entire
// dataset" / none): a column of whole and decimal numbers is numbers, of
// percentages is percentages, of ISO or M/D/YYYY dates is dates, of TRUE /
// FALSE is booleans, anything else is text. A number with a leading zero
// ("007", "01234") keeps its text so identifiers survive. A field that starts
// with = + - @ and is not a number stays text — a CSV cell is never a formula.
//
// AGENT-CONTRACT: the caller owns undo (the whole Workbook is snapshotted
// around importTextQuery / refreshTextQuery) and the file reading.
//
// Qt Core only.

#include "value.h"

#include <QByteArray>
#include <QList>
#include <QString>
#include <QStringList>

#include <optional>

namespace QindaOffice::Calc {

class Workbook;

// The File Origin list Excel offers (Windows code page numbers).
struct FileOrigin {
    int codePage = 65001;
    QString name;
};
[[nodiscard]] QList<FileOrigin> fileOrigins();

// A byte-order mark or valid UTF-8 (all-ASCII included) is 65001 / 1200 /
// 1201; anything else is Western European (Windows), 1252.
[[nodiscard]] int detectCodePage(const QByteArray &bytes);
// The bytes as text in that code page, a byte-order mark dropped; Latin-1
// when the platform has no decoder for it.
[[nodiscard]] QString decodeText(const QByteArray &bytes, int codePage);

// What the preview dialog edits.
struct TextFormat {
    int codePage = 65001;
    bool tab = false;
    bool semicolon = false;
    bool comma = true;
    bool space = false;
    QString other;              // one more delimiter character
    bool consecutive = false;   // treat consecutive delimiters as one
    QString qualifier = QStringLiteral("\""); // one character, empty for none
    int firstRow = 1;           // start import at row (1-based)
    bool header = true;         // the first imported row names the columns
    int detection = 1;          // 0 none (text), 1 first 200 rows, 2 entire dataset
    bool operator==(const TextFormat &) const = default;
};

// The delimiter most lines agree on (comma, semicolon, tab, pipe, space), the
// double quote, and a header when the first row has no numbers over columns
// that do.
[[nodiscard]] TextFormat detectTextFormat(const QString &text, int codePage);

// Rows of fields: the qualifier protects delimiters and line breaks and a
// doubled qualifier is one; rows are padded to the widest; trailing empty
// rows are dropped. `maxRows` -1: all (after `firstRow`).
[[nodiscard]] QList<QStringList> splitDelimited(const QString &text, const TextFormat &format, int maxRows = -1);

enum class ColumnKind : quint8 { Text, Number, Percent, Date, DateTime, Boolean };

struct TextColumn {
    QString name;
    ColumnKind kind = ColumnKind::Text;
    QString formatCode;   // the number format that shows the kind ("yyyy-mm-dd", "0%"); empty: General
    bool skip = false;    // a column the file's field types leave out
};

struct TextTable {
    QList<TextColumn> columns;
    QList<QList<Value>> rows;   // data rows, one Value per column (skipped ones included)
};

// `fieldTypes`: the file's textField types per column ("text", "skip", else
// detected) — what an Excel-made query kept.
[[nodiscard]] TextTable typeTable(const QList<QStringList> &rows, const TextFormat &format, const QStringList &fieldTypes = {});

// The connection: how the file is read, where it lands, when it refreshes.
struct TextQuery {
    qint32 id = 0;               // unique in the workbook; the table names it (TableSpec::queryId)
    QString name;                // the connection's name: the file's base name
    QString description;
    QString sourceFile;          // the path the owner chose, as stored
    TextFormat format;
    QStringList fieldTypes;      // the file's textField types, kept for a refresh
    int fieldCount = 0;          // the table columns the query fills (the first ones); more are the owner's
    bool refreshOnOpen = false;  // Refresh data when opening the file
    int refreshMinutes = 0;      // Refresh every N minutes (0: off)
    bool operator==(const TextQuery &) const = default;
};

struct TextImportResult {
    QString error;
    qint32 sheet = -1;
    CellRange range;      // the table: header row and data
    QString tableName;
    qint32 queryId = 0;
    int rowCount = 0;     // data rows
};

// Writes the table at `at` on `sheet` (header row there, data below), makes
// it a table named after the query, registers `query` (a fresh id; the
// table's TableSpec::queryId) and returns where it went. Nothing changes
// when `error` is set (a range off the sheet, over a table, a merged cell,
// or over data the caller did not clear).
[[nodiscard]] TextImportResult importTextQuery(Workbook &book, qint32 sheet, const CellAddr &at, const QString &decoded, TextQuery query);

// Refresh: the file's rows replace the table's data rows. The table grows or
// shrinks to fit; it is refused rather than overwrite cells below it.
[[nodiscard]] TextImportResult refreshTextQuery(Workbook &book, qint32 queryId, const QString &decoded);

// Properties ▸ Remove: the connection goes, the table and its data stay.
bool removeTextQuery(Workbook &book, qint32 queryId);

[[nodiscard]] const TextQuery *findTextQuery(const Workbook &book, qint32 queryId);
// Where the query's table is: sheet index and the table's index on it.
[[nodiscard]] std::optional<std::pair<qint32, qsizetype>> tableOfQuery(const Workbook &book, qint32 queryId);

} // namespace QindaOffice::Calc
