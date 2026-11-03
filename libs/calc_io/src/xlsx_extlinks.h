// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Excel's externalLink parts (M103, D-119): the workbook's links to other
// workbooks read into Workbook::externalLinks, and written back.
//
// Read (readExternalLinks, declared in xlsx_read_features.h and called by
// readWorkbookFeatures before any cell is read): each <externalReference> of
// xl/workbook.xml, in order (a formula's
// [n] is the nth), becomes an ExternalLink with the file the externalLinkPath
// relationship names, the other workbook's sheet names and defined names, and
// the cells Excel cached for each sheet. Nothing is read from the other
// workbook's file.
//
// Write: runs last in the carry stage (xlsx_carry_write.cpp), after every
// relationship part has been flushed. A link the session did not change is
// copied from the carried package byte for byte — its part and its
// relationships — under the next number; a link that was refreshed, pointed
// at another file or made here is written from the model, schema-valid, with
// the sheetDataSet Excel writes (only the cells formulas use, t="str" /
// "b" / "e" cells, refreshError kept). The <externalReferences> element
// goes directly after </sheets>, in model order, so [n] keeps meaning the
// same workbook.
//
// AGENT-CONTRACT: the model's order is the file's order. A part that cannot
// be copied or understood is warned about and the link keeps its place with
// the target alone; the numbers of later links never shift.

#include "xlsx_manifest.h"

#include "ooxml_package.h"

#include <QByteArray>
#include <QHash>
#include <QString>
#include <QStringList>

namespace QindaOffice::Calc::IO {

// `carried` is the reduced source package (WorkbookSource::carried) or null.
[[nodiscard]] bool writeExternalLinks(QHash<QString, QByteArray> *parts, const PatchManifest &manifest,
                                      const Ooxml::Package *carried, QString *error);

// The externalLink part of a link, as Excel writes one (exposed for tests).
[[nodiscard]] QByteArray externalLinkXml(const ExternalLink &link);

} // namespace QindaOffice::Calc::IO
