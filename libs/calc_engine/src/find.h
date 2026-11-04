// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Find and Replace with Excel's options (M106, D-123): Within Sheet or
// Workbook, Search By Rows or By Columns, Look in Formulas / Values / Notes,
// Match case, Match entire cell contents, the wildcards `?` (one character),
// `*` (any run) and `~` (the next one is itself: `~?`, `~*`, `~~`), and Format
// — find the cells that look a certain way (M99's cell format model).
//
// A cell is searched as: its formula or typed input (Formulas), the text it
// shows with its number format (Values), or its note's text (Notes). A search
// with no text and a format finds cells by format alone, blank ones too.
// Replace works on the typed input of the cells found, so a formula's
// references can be replaced like text; the document applies the edits as one
// undo step. Qt Core only.

#include "cell_style.h"
#include "value.h"

#include <QList>
#include <QRegularExpression>
#include <QString>

#include <optional>

namespace QindaOffice::Calc {

class Workbook;

// What a cell's format must say: every aspect that is set must match. Excel's
// Find Format and Replace Format's "Choose Format From Cell" make these.
struct FormatFilter {
    std::optional<QString> numberFormat;
    std::optional<bool> bold;
    std::optional<bool> italic;
    std::optional<bool> underline;
    std::optional<bool> strikeout;
    std::optional<Rgb> fontColor; // the colour it paints
    std::optional<Rgb> fillColor;
    std::optional<int> alignment; // kAlign… (cell_style.h)
    std::optional<bool> wrap;

    [[nodiscard]] bool isEmpty() const;
    // `style` null is the default look.
    [[nodiscard]] bool matches(const CellStyle *style) const;
    // Every aspect the style has set (bold, a colour, an alignment, a number format other than General…).
    [[nodiscard]] static FormatFilter fromStyle(const CellStyle &style);
};

struct FindOptions {
    enum class LookIn { Formulas, Values, Notes };
    QString what;
    bool matchCase = false;
    bool entireCell = false;
    LookIn lookIn = LookIn::Formulas;
    bool byRows = true;
    bool wholeWorkbook = false; // Within: Workbook (else Sheet)
    FormatFilter format;
};

struct FindHit {
    qint32 sheet = -1;
    CellAddr addr;
    [[nodiscard]] bool isValid() const { return sheet >= 0 && addr.isValid(); }
    bool operator==(const FindHit &) const = default;
};

// A `?` `*` `~` pattern as a regular expression (anchored when `entireCell`).
[[nodiscard]] QRegularExpression wildcardExpression(const QString &pattern, bool matchCase, bool entireCell);
// The text a cell is searched as for `lookIn`.
[[nodiscard]] QString searchTextOf(const Workbook &book, qint32 sheet, const CellAddr &addr, FindOptions::LookIn lookIn);

// Every match in the scope, sheets in order, cells by rows or columns; at most `limit`.
[[nodiscard]] QList<FindHit> findAll(const Workbook &book, qint32 activeSheet, const FindOptions &options, qsizetype limit = 100000);
// The first match after `from` (before it, backward), wrapping round the scope.
[[nodiscard]] std::optional<FindHit> findNext(const Workbook &book, const FindHit &from, const FindOptions &options, bool forward);

// What Replace All does: for each cell found, the input text it takes.
struct ReplaceEdit {
    qint32 sheet = 0;
    CellAddr addr;
    QString input;
};
[[nodiscard]] QList<ReplaceEdit> replaceEdits(const Workbook &book, qint32 activeSheet, const FindOptions &options, const QString &with);
// The input text of one cell after replacing; nullopt when the text does not match.
[[nodiscard]] std::optional<QString> replacedInput(const Workbook &book, const FindHit &hit, const FindOptions &options, const QString &with);

} // namespace QindaOffice::Calc
