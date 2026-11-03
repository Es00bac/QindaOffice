// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// What stands in front of the '!' of a reference (M103, D-119): a sheet, the
// two ends of a 3-D span (Sheet1:Sheet3!A1), another workbook ([1]Sheet1!A1,
// [Book2.xlsx]Sheet1!A1, '/data/[Book2.xlsx]Sheet1'!A1) or both
// ([1]Sheet1:Sheet3!A1), and the same for an external defined name
// ([1]!Total).
//
// AGENT-NOTE: Excel quotes the whole qualifier once, around the book, the
// path and both sheet names together ('Jan 2026:Dec 2026'!B2,
// '[1]Q1 Sales'!A1), and quotes it when ANY part needs it — never two quoted
// names with a colon between. Sheet names cannot hold ':' '[' ']' '/' '\'
// in Excel, which is what makes the split below unambiguous.

#include "value.h"

#include <optional>

namespace QindaOffice::Calc {

struct SheetQualifier {
    QString path;   // "/data/" in '/data/[Book2.xlsx]Sheet1' (on-screen spellings only)
    QString book;   // inside the brackets: "1" (a file) or "Book2.xlsx"; empty = this workbook
    QString first;  // the sheet; empty for a workbook-level name
    QString last;   // the last sheet of a 3-D span; empty otherwise
    [[nodiscard]] bool external() const { return !book.isEmpty(); }
};

// Splits the text of a SheetName / QuotedSheetName token (quotes already
// removed, '' already undone). nullopt for text no qualifier can be.
[[nodiscard]] std::optional<SheetQualifier> splitSheetQualifier(const QString &text);

// Puts a qualifier on a parsed reference (sheet, sheetEnd, book, bookFile).
// An explicit "[0]" is this workbook; a span whose ends are the same sheet is
// that one sheet, as Excel types it.
void applySheetQualifier(RangeRef *ref, const SheetQualifier &qualifier);

// The qualifier as text, quoted as Excel does ("Sheet1:Sheet3",
// "'Jan 2026:Dec 2026'", "[1]Sheet1", "'/data/[Book2.xlsx]Sheet1'"), without
// the '!'.
[[nodiscard]] QString sheetQualifierText(const RangeRef &ref);
[[nodiscard]] QString sheetQualifierText(const SheetQualifier &qualifier);

// A reference's qualifier as a SheetQualifier.
[[nodiscard]] SheetQualifier qualifierOf(const RangeRef &ref);

// A name node's text for an external name: "[1]!Total", "[1]Sheet1!Total"
// (a name scoped to a sheet of the book); and the pieces back.
[[nodiscard]] QString externalNameText(const SheetQualifier &qualifier, const QString &name);
struct ExternalNameParts {
    SheetQualifier qualifier;
    QString name;
};
[[nodiscard]] std::optional<ExternalNameParts> splitExternalName(const QString &text);

} // namespace QindaOffice::Calc
