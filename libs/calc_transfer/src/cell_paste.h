// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Paste Special and the Paste gallery (M106, D-123): which parts of a
// ClipBlock go where. The Paste Special dialog's "Paste" list, its Operation,
// Skip blanks and Transpose, Paste Link, and the Home ▸ Paste gallery's
// entries are all one PasteOptions; pasteClipInto writes it into a workbook
// in place (the document wraps it in an undo step and the protection guards).
//
// AGENT-CONTRACT: pasteClipInto checks everything that can refuse BEFORE it
// changes anything — a refusal leaves the workbook untouched — and says why
// in Excel's words. It never starts or ends an undo step.

#include "cell_clip.h"
#include <memory>

namespace QindaOffice::CalcTransfer {

// The dialog's "Paste" choices, in its order, then the gallery's extra one.
enum class PasteWhat {
    All,
    AllSourceTheme,
    Formulas,
    Values,
    Formats,
    CommentsAndNotes,
    Validation,
    AllExceptBorders,
    ColumnWidths,
    FormulasAndNumberFormats,
    ValuesAndNumberFormats,
    AllMergingConditionalFormats,
    ValuesAndSourceFormatting, // the gallery's Values & Source Formatting
};

enum class PasteOperation { None, Add, Subtract, Multiply, Divide };

struct PasteOptions {
    PasteWhat what = PasteWhat::All;
    PasteOperation operation = PasteOperation::None;
    bool skipBlanks = false;
    bool transpose = false;
    bool link = false;             // Paste Link: formulas referring to the source cells
    bool keepColumnWidths = false; // the gallery's Keep Source Column Widths
    bool operator==(const PasteOptions &) const = default;
};

// What a choice brings along.
struct PasteParts {
    bool contents = false;     // formulas, or values when asValues
    bool asValues = false;
    bool numberFormat = false;
    bool otherFormats = false; // font, fill, alignment, protection
    bool borders = false;
    bool conditional = false;
    bool keepTargetConditional = false; // merge the source's rules with the target's
    bool merges = false;
    bool comments = false;
    bool validation = false;
    bool hyperlinks = false;
    bool columnWidths = false;
    bool sourceTheme = false;  // theme colours become the source's own colours
    bool replaceComments = false; // a source cell without a note removes the target's
};
[[nodiscard]] PasteParts partsOf(const PasteOptions &options);

struct PasteOutcome {
    bool ok = false;
    QString refusal;        // Excel's message when nothing was pasted
    CalcEng::CellRange area; // what was written (valid when ok)
};

// The area a paste of `clip` at `target` would fill: the block (turned over
// for Transpose) at the target's top-left, repeated when the target is an
// exact multiple of it; may run past the sheet.
[[nodiscard]] CalcEng::CellRange pasteArea(const ClipBlock &clip, const CalcEng::CellRange &target, const PasteOptions &options);

// Immutable preparation separates every refusal from the write. The caller
// owns authorization and freshness; apply on the same workbook before any
// overlapping edit. Disjoint destinations may compose when incoming author
// identities agree (grouped Paste and tiles from one AutoFill source).
class PreparedPaste {
public:
    [[nodiscard]] CalcEng::CellRange area() const;
private:
    struct Data;
    std::shared_ptr<const Data> m_data;
    explicit PreparedPaste(std::shared_ptr<const Data> data);
    friend std::optional<PreparedPaste> preparePaste(const CalcEng::Workbook &, qint32,
        const CalcEng::CellRange &, const ClipBlock &, const PasteOptions &, const QString &, bool, QString *);
    friend void applyPreparedPaste(CalcEng::Workbook &, const PreparedPaste &);
};
[[nodiscard]] std::optional<PreparedPaste> preparePaste(const CalcEng::Workbook &, qint32 sheet,
    const CalcEng::CellRange &target, const ClipBlock &, const PasteOptions &, const QString &documentId,
    bool interfaceOnly = false, QString *error = nullptr);
// No authorization, user callbacks or failure paths; all checks happened in
// preparePaste. Joins an outer calculation batch when present.
void applyPreparedPaste(CalcEng::Workbook &, const PreparedPaste &);

// Writes the clip into `sheet` of `book`. `documentId` says which document
// the workbook is (Paste Link needs it equal to the clip's).
[[nodiscard]] PasteOutcome pasteClipInto(CalcEng::Workbook &book, qint32 sheet, const CalcEng::CellRange &target,
                                         const ClipBlock &clip, const PasteOptions &options, const QString &documentId,
                                         bool interfaceOnly = false);
// Read-only preflight; cell/password authorization remains with the caller.
// interfaceOnly is for an already-authorized VBA UserInterfaceOnly session.
[[nodiscard]] QString pasteClipRefusal(const CalcEng::Workbook &, qint32 sheet, const CalcEng::CellRange &target,
    const ClipBlock &, const PasteOptions &, const QString &documentId, bool interfaceOnly = false);

// Preflight the conversation part of a paste. A refusal leaves both inputs
// unchanged. Called before the first cell is written; result commits with it.
[[nodiscard]] QString preparePasteThreads(const CalcEng::Sheet &sheet, const ClipBlock &clip,
                                           const CalcEng::CellRange &area, const PasteOptions &options,
                                           CalcEng::CommentThreads *result, bool interfaceOnly = false);

// What the Paste Options button offers after a paste (labels and the options
// each stands for), in Excel's order.
struct PasteChoice {
    QString id;      // stable: "keepSource", "destinationTheme", "values", ...
    QString label;
    PasteOptions options;
};
[[nodiscard]] QList<PasteChoice> pasteChoices();

} // namespace QindaOffice::CalcTransfer
