// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QByteArray>
#include <QStringList>
namespace QindaOffice::Calc { class Sheet; class Workbook; }
namespace QindaOffice::Calc::IO {
// Base SpreadsheetML and Excel 2010 protected-range definitions. x14 ranges
// are written in the equivalent standard form, including their strong hashes.
void readProtectedRanges(const QByteArray &sheetXml, Sheet *sheet);
[[nodiscard]] QByteArray protectedRangesXml(const Sheet &sheet);
// Old journal records did not model these definitions. Read the retained
// source once, map its structural journal once, and never replace known edits.
void hydrateProtectedRanges(Workbook *book, QStringList *warnings = nullptr);
} // namespace QindaOffice::Calc::IO
