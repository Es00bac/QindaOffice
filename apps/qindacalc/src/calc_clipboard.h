// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// QindaCalc clipboard (M12; M99 formats; M106, D-123, Paste Special): copy,
// cut and paste over the system clipboard. Three representations travel
// together, so every program gets the richest one it understands:
//  - application/x-qindacalc-cells: a ClipBlock as JSON (calc_clip_block.h) —
//    formulas, formats, runs, notes, links, rules, widths — for a paste
//    inside QindaCalc, in this window, another or another process;
//  - text/html: the cells as a formatted <table>, the way Excel and
//    LibreOffice put them (calc_clip_html.cpp), for QindaWrite, LibreOffice,
//    a browser or a mail composer;
//  - text/plain: tab-separated DISPLAY text (D-006: pasting into an editor
//    must not produce "=A1*2").
// A paste reads them in that order of preference: the rich form, a table in
// text/html (another program's, its formatting kept), else the text typed in.

#include "calc_clip_block.h"
#include "calc_paste.h"
#include "structure_cells.h"

namespace CalcEng = QindaOffice::Calc;
namespace QindaOffice::Apps::QindaCalc {

class SpreadsheetDocument;

// Copies `range` of the active sheet. `shape` says whether it was made from
// whole rows or columns (their heights / widths go along).
void copyRangeToClipboard(SpreadsheetDocument *document, const CalcEng::CellRange &range,
                          ClipShape shape = ClipShape::Cells);
bool copyAreasToClipboard(SpreadsheetDocument *, const QList<CalcEng::CellRange> &, ClipShape = ClipShape::Cells, QString *error = nullptr);
// Publishes an already detached copy (VBA uses the same rich/HTML/text formats).
void copyBlockToClipboard(const ClipBlock &);
// Starts a pending move. The source stays intact until a successful Paste.
bool cutRangeToClipboard(SpreadsheetDocument *document, const CalcEng::CellRange &range,
                         ClipShape shape = ClipShape::Cells, qint32 sourceSheet = -1);

// What is on the clipboard as a block of cells (isEmpty when it holds nothing
// grid-shaped) and where it came from.
enum class ClipboardSource { None, QindaCalc, Html, Text };
[[nodiscard]] ClipBlock clipboardBlock(ClipboardSource *source = nullptr);

// Pastes the clipboard at `at` — everything it carries (Paste). Returns false
// when the clipboard holds nothing grid-shaped or the paste is refused.
bool pasteClipboardAt(SpreadsheetDocument *document, const CalcEng::CellAddr &at);
// Paste Special: into `target` (the selection) with `options`. On a refusal
// `refusal` is Excel's message (the document has also said it).
bool pasteClipboard(SpreadsheetDocument *document, const CalcEng::CellRange &target, const PasteOptions &options,
                    QString *refusal = nullptr);

// The shared clipboard entry point for plain Paste and Insert Copied/Cut Cells.
// Pending cuts move within their workbook, consume the capability on success,
// and preserve it on refusal. A source edit cancels the capability.
[[nodiscard]] PasteOutcome pasteClipboardInto(SpreadsheetDocument *document, const CalcEng::CellRange &target,
                                              const PasteOptions &options,
                                              std::optional<CalcEng::CellShiftKind> insert = std::nullopt);
[[nodiscard]] CalcEng::CellRange pendingCutRange(const SpreadsheetDocument *document, qint32 sheet);
void cancelPendingCut();
struct ClipboardCutSource { qint32 sheet = -1; CalcEng::CellRange range; QByteArray token; };
// A process-local deletion capability, never reconstructed from serialized MIME.
[[nodiscard]] std::optional<ClipboardCutSource> pendingCutSource(const SpreadsheetDocument *);
void consumePendingCut(const QByteArray &token);

// MIME type of the rich representation (exposed for tests).
[[nodiscard]] const char *richCellsMimeType();
// Whether what is on the clipboard was cut (not copied) here — Insert Cut Cells.
[[nodiscard]] bool clipboardIsCut();

} // namespace QindaOffice::Apps::QindaCalc
