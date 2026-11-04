// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// What a Copy keeps, so any Paste — plain, Paste Special, the Paste gallery,
// Insert Copied Cells, a drag — has everything it needs (M106, D-123): each
// cell's value or formula, runs, format, note and link, the columns' widths
// and rows' heights, merged cells, and the validation and conditional-format
// rules that cover the block (clipped to it). A ClipBlock is a detached
// copy: later edits to the source do not reach it.
//
// Three producers fill it: captureClip (a range of a workbook), clipFromHtml
// (a table another program put on the clipboard, calc_clip_html.cpp) and
// clipFromText (tab-separated text). clipToJson / clipFromJson carry it
// between QindaCalc windows and processes as application/x-qindacalc-cells;
// clipToHtml and clipToText are what other programs get.
//
// AGENT-CONTRACT: ranges inside a ClipBlock are RELATIVE to the block's
// top-left cell; `source` alone is absolute. A block says whether it knows
// its cells' formats (`formatsKnown`): tab-separated text does not, so a
// paste of it never clears the target's look.

#include "cell_style.h"
#include "hyperlink.h"
#include "sheet_rules.h"
#include "value.h"
#include "workbook.h"

#include <QJsonObject>
#include <QList>
#include <QString>

#include <optional>

namespace CalcEng = QindaOffice::Calc;
namespace QindaOffice::Apps::QindaCalc {

class SpreadsheetDocument;

struct ClipCell {
    bool present = false;                      // the cell held a value or a formula
    CalcEng::Value value;                      // what it shows (a formula's result too)
    QString formula;                           // without '='; empty for a literal
    bool dynamicArray = false;
    CalcEng::RichTextPtr rich;
    std::optional<CalcEng::CellStyle> style;   // none: the default look
    std::optional<CalcEng::CellComment> comment;
    std::optional<CalcEng::Hyperlink> link;    // range relative to the block's cell: always one cell
    QString text;                              // the text it displays (TSV, HTML)
};

// A legacy array formula whose whole block was copied.
struct ClipArray {
    CalcEng::CellRange block; // relative
    QString formula;
};

// How a copy was made: whole rows or columns carry heights / widths along
// even for a plain paste (as Excel's do).
enum class ClipShape { Cells, Rows, Columns };

struct ClipBlock {
    QString documentId;          // the document it came from (Paste Link needs the same one)
    QString sheetName;
    CalcEng::CellRange source;   // where it came from, absolute (invalid for text and HTML)
    qint32 rows = 0;
    qint32 cols = 0;
    QList<ClipCell> cells;       // row-major, rows × cols
    QList<qreal> colWidths;      // per column; 0: the default width
    QList<qreal> rowHeights;     // per row; 0: the default height
    ClipShape shape = ClipShape::Cells;
    QList<CalcEng::CellRange> merges;
    QList<CalcEng::ValidationRule> validations;  // one rectangle each
    QList<CalcEng::CondFormatRule> condFormats;  // one rectangle each, formulas anchored at it
    QList<ClipArray> arrays;
    CalcEng::CommentThreads threads; // anchors relative; detached source package
    bool formatsKnown = true;
    bool cut = false;

    [[nodiscard]] bool isEmpty() const { return rows <= 0 || cols <= 0 || cells.size() != qsizetype(rows) * cols; }
    [[nodiscard]] const ClipCell &at(qint32 row, qint32 col) const { return cells.at(qsizetype(row) * cols + col); }
    [[nodiscard]] ClipCell &at(qint32 row, qint32 col) { return cells[qsizetype(row) * cols + col]; }
    // The document id a copy made here carries.
    [[nodiscard]] static QString idOf(const SpreadsheetDocument *document);
};

// ---- producers -------------------------------------------------------------------

// The active sheet's `range` as it is now.
[[nodiscard]] ClipBlock captureClip(const SpreadsheetDocument &document, const CalcEng::CellRange &range,
                                    ClipShape shape = ClipShape::Cells);
// Tab-separated text (quoted fields allowed): each field typed in, so "=1+2"
// is a formula and "12" a number.
[[nodiscard]] ClipBlock clipFromText(const QString &text);
// The first table of an HTML fragment (calc_clip_html.cpp); empty when it has none.
[[nodiscard]] ClipBlock clipFromHtml(const QString &html);

// A detached subset; messages keep identity until paste assigns fresh IDs.
[[nodiscard]] CalcEng::CommentThreads clipThreads(const CalcEng::CommentThreads &state, const CalcEng::CellRange &range);

// ---- consumers ---------------------------------------------------------------------

[[nodiscard]] QString clipToText(const ClipBlock &clip);
[[nodiscard]] QString clipToHtml(const ClipBlock &clip);
[[nodiscard]] QByteArray clipToJson(const ClipBlock &clip);
// Empty block (isEmpty) when the bytes are not a clip.
[[nodiscard]] ClipBlock clipFromJson(const QByteArray &json);

// `rows` × `cols` of `clip` from (row0, col0) as a block of its own (AutoFill's
// last, partial tile): cells, widths, merges, rules and arrays that lie inside,
// the rules' formulas re-anchored, `source` moved to match.
[[nodiscard]] ClipBlock subClip(const ClipBlock &clip, qint32 row0, qint32 col0, qint32 rows, qint32 cols);

// The text a cell shows (its number format applied), as the grid draws it.
[[nodiscard]] QString cellDisplayText(const CalcEng::Workbook &book, qint32 sheet, const CalcEng::CellAddr &addr);

// A rule's `ranges` clipped to `block` and re-expressed relative to it, one
// rule per piece, its formulas re-anchored at the piece (the helpers behind
// captureClip; exposed for the tests).
[[nodiscard]] QList<CalcEng::CondFormatRule> clipCondFormats(const QList<CalcEng::CondFormatRule> &rules,
                                                             const CalcEng::CellRange &block);
[[nodiscard]] QList<CalcEng::ValidationRule> clipValidations(const QList<CalcEng::ValidationRule> &rules,
                                                             const CalcEng::CellRange &block);

} // namespace QindaOffice::Apps::QindaCalc
