// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Excel's legacy text queries (M108, D-125): the connections of
// xl/connections.xml that carry a <textPr> (Data ▸ From Text (Legacy), and
// what QindaCalc's Data ▸ From Text/CSV leaves), tied to a table by the
// queryTable part that hangs from the table part. They are read into
// Workbook::textQueries and TableSpec::queryId and written back from the
// model; every other connection (Power Query, ODBC, web) stays in the
// carried copy, byte for byte.
//
// Read (attachTextQueries, after the sheets' tables are set): each queryTable
// part of a table names a connectionId; the connection with a textPr and that
// id becomes a TextQuery (the file, File Origin, delimiters, qualifier, start
// row, field types, refresh on load, interval) and its id is listed in
// WorkbookSource::textConnections. A text import into a plain range has no
// table and is not modelled: it stays carried.
//
// Write (writeTextQueries, the carry stage's last pass): the connections of
// WorkbookSource::textConnections leave the carried connections part, the
// model's queries join it (numbered after the ones that stay), and each
// gets its queryTable part, wired from its table part (whose
// tableType="queryTable" and connectionId tablePartXml wrote). Query tables
// of the dropped connections are not carried (xlsx_carry_sheet.cpp).
//
// AGENT-CONTRACT: the model is the only source of truth for a text query: one
// removed in QindaCalc is gone from the saved file, and none is read from
// the data file by a load or a save.

#include "xlsx_manifest.h"

#include "ooxml_package.h"

#include <QByteArray>
#include <QHash>
#include <QSet>
#include <QString>

namespace QXlsx {
class ZipReader;
}

namespace QindaOffice::Calc::IO {

void attachTextQueries(QXlsx::ZipReader *zip, Workbook *wb); // zip null: nothing to read

[[nodiscard]] bool writeTextQueries(QHash<QString, QByteArray> *parts, const PatchManifest &manifest, const Ooxml::Package *carried,
                                    QString *error);

// <connection> of a text query as Excel writes one, numbered `fileId` (exposed for tests).
[[nodiscard]] QByteArray textConnectionXml(const TextQuery &query, int fileId);
// The queryTable part for a query's table (exposed for tests).
[[nodiscard]] QByteArray queryTableXml(const TextQuery &query, int fileId, const QStringList &fieldNames);

} // namespace QindaOffice::Calc::IO
