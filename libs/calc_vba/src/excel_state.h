// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// The state every Excel object of a session shares (excel_session.h):
// the workbook, the view (active sheet, selection), Application's
// settings, the clipboard of Range.Copy, and the helpers the objects use —
// sheet lookup by identity, the change guard (read-only while a UDF runs,
// protection, the run's first change) and Worksheet_Change after a change.
// Internal to calc_vba.

#include "excel_session.h"

#include "vba_builtins.h"
#include "vba_object.h"

#include <QHash>

#include <optional>

namespace QindaOffice::CalcVba {

using Vba::Args;
using Vba::ArgList;
using Vba::Object;
using Vba::Value;
using Vba::raise;

inline constexpr qint32 kMaxRow = 1048575;
inline constexpr qint32 kMaxCol = 16383;

class SessionHost;
struct UserAccessIdentity;

struct SessionState : std::enable_shared_from_this<SessionState> {
    Calc::Workbook *wb = nullptr;
    SessionUi ui;
    std::unique_ptr<SessionHost> host;
    std::unique_ptr<Vba::Interpreter> vm;

    qint32 activeSheet = 0;
    Calc::CellRange selection{{0, 0}, {0, 0}};
    QList<Calc::CellRange> selectionAreas{{{0, 0}, {0, 0}}};
    Calc::CellAddr activeCell{0, 0};
    struct SheetView { QList<Calc::CellRange> areas; Calc::CellAddr active; };
    QHash<QUuid, SheetView> sheetViews;

    bool screenUpdating = true;
    bool enableEvents = true;
    bool displayAlerts = true;
    bool manualCalc = false; // xlCalculationManual: the engine's batch is open
    QString statusBar;
    bool readOnly = false;   // a user-defined function is running
    qint32 callerSheet = -1; // Application.Caller of the running UDF
    Calc::CellAddr callerCell;
    // AGENT-GUARD: `changed` is per top-level run (beginRun clears it) —
    // the first change of every run calls ui.aboutToChange, which takes the
    // run's undo snapshot. Workbook.Saved keeps its own answer in `saved`.
    bool changed = false;
    std::optional<bool> saved; // ThisWorkbook.Saved = … during this run
    int eventDepth = 0;
    QString lastProblem;
    QSet<QByteArray> editRangeGrants; // standalone session only; document hosts own their own grants
    QHash<QString, std::weak_ptr<UserAccessIdentity>> userAccessObjects;
    // Session-only UI protection. A full metadata match is required, and the
    // host prunes on every external edit so Undo cannot revive a stale mode.
    QHash<QUuid, Calc::SheetProtection> interfaceOnly;
    [[nodiscard]] const Calc::Sheet *sheetByIdentity(const QUuid &) const;
    [[nodiscard]] bool userInterfaceOnly(const Calc::Sheet *) const;
    [[nodiscard]] bool macroProtected(const Calc::Sheet *) const;
    [[nodiscard]] bool macroContentsProtected(const Calc::Sheet *) const;
    void beforeFormatChange(const Calc::Sheet *, const Calc::CellRange &, bool actionLocked);
    [[nodiscard]] QByteArray editRangeGrantKey(const Calc::Sheet *, const Calc::ProtectedRange &) const;
    void invalidateEditRangeGrants(const Calc::Sheet *);
    void pruneEditRangeGrants();

    struct Clip {
        QUuid sheetIdentity; // pending Cut never retargets a deleted/recreated sheet
        Calc::CellRange range;
        bool cut = false;
        std::shared_ptr<const CalcTransfer::ClipBlock> copy;
        Calc::RangeRevision revision; // source coordinates at Cut, follows structural edits
    } clip;
    QByteArray clipboardMoveToken; // scoped to consuming a host-authorized Cut
    [[nodiscard]] QString clipboardDocumentId() const {
        return ui.clipboardDocumentId ? ui.clipboardDocumentId() : QString::number(quintptr(wb));
    }
    // The last Find, for FindNext / FindPrevious.
    struct Search {
        QString what;
        bool whole = false;
        bool matchCase = false;
        bool formulas = false;
        bool byColumns = false;
        QUuid sheetIdentity;
        QList<Calc::CellRange> within;
        Calc::RangeRevision revision;
    } search;

    // ---- helpers (excel_state.cpp) ----
    [[nodiscard]] qint32 indexOf(const Calc::Sheet *sheet) const;
    [[nodiscard]] Calc::Sheet &sheet(const Calc::Sheet *sheet) const; // error 424 when it is gone
    [[nodiscard]] const Calc::Sheet *activeSheetPtr() const;
    // Before a change: refused while a UDF runs, on a protected sheet's
    // locked cells, on a chart sheet; the run's first change tells the app.
    void beforeChange(const Calc::Sheet *sheet, const Calc::CellRange &range, bool cellsOnly = true, bool allowEditRanges = true);
    // AGENT-CONTRACT (calc_vba / CalcMacros, D-139): multi-area writers check
    // every area and array boundary before beginChange takes the snapshot.
    // Authorization may prompt; cancellation must not create an Undo step.
    void checkChange(const Calc::Sheet *, const Calc::CellRange &, bool cellsOnly = true, bool allowEditRanges = true);
    void beginChange();
    void beforeStructureChange(const Calc::Sheet *sheet);
    // After cells changed: Worksheet_Change (and Workbook_SheetChange).
    void afterChange(const Calc::Sheet *sheet, const Calc::CellRange &range);
    void afterAreaChange(const Calc::Sheet *, const QList<Calc::CellRange> &);
    void noteViewChanged();
    bool selectionChanged(const Calc::Sheet *, const QList<Calc::CellRange> &, Vba::RunResult *);

    std::shared_ptr<Object> range(const Calc::Sheet *sheet, const Calc::CellRange &r);
    std::shared_ptr<Object> multiRange(const Calc::Sheet *, const QList<Calc::CellRange> &);
    std::shared_ptr<Object> sheetObject(const Calc::Sheet *sheet);
    std::shared_ptr<Object> workbookObject();
    std::shared_ptr<Object> applicationObject();
    std::shared_ptr<Object> sheetsObject(bool worksheetsOnly);
    std::shared_ptr<Object> namesObject();

    // "A1", "$A$1:B5", "A:C", "3:3", "Sheet2!B2", "'My Sheet'!A1", a defined
    // name; `onSheet` for unqualified addresses. Error 1004 otherwise.
    [[nodiscard]] QPair<const Calc::Sheet *, Calc::CellRange> parseAddress(const QString &text, const Calc::Sheet *onSheet) const;
    // A Range argument: a Range object or an address string.
    [[nodiscard]] QPair<const Calc::Sheet *, Calc::CellRange> rangeArg(const Value &v, const Calc::Sheet *onSheet) const;
    [[nodiscard]] QPair<const Calc::Sheet *, QList<Calc::CellRange>> parseAreas(const QString &, const Calc::Sheet *) const;
    [[nodiscard]] QPair<const Calc::Sheet *, QList<Calc::CellRange>> areaArg(const Value &, const Calc::Sheet *) const;
    // The workbook's code name module of a sheet ("" when none).
    [[nodiscard]] QString moduleOf(const Calc::Sheet *sheet) const;
    // Runs `procedure` of `module` if it exists (events).
    bool runHandler(const QString &module, const QString &procedure, const Args &args, Vba::RunResult *result);
};

// ---- conversions (excel_convert.cpp) ----
[[nodiscard]] Value toVba(const Calc::Value &v);
[[nodiscard]] Calc::Value toCalc(const Value &v);
[[nodiscard]] qint64 errorCode(Calc::Err e);         // xlErrNA = 2042, …
[[nodiscard]] Calc::Err errorFromCode(qint64 code);
// VBA's colour Long (R + G·256 + B·65536) and the cell model's RGB.
[[nodiscard]] qint64 colorLong(const Calc::Rgb &rgb);
[[nodiscard]] Calc::Rgb rgbOf(qint64 color);
// Excel's 56-colour default palette (ColorIndex 1–56).
[[nodiscard]] Calc::Rgb paletteColor(int index);
[[nodiscard]] int paletteIndex(const Calc::Rgb &rgb);
// Formula text between A1 and R1C1 style, relative to `at`.
[[nodiscard]] QString formulaToR1C1(const QString &a1, const Calc::CellAddr &at);
[[nodiscard]] QString formulaFromR1C1(const QString &r1c1, const Calc::CellAddr &at);
// "$A$1" style address of a range.
[[nodiscard]] QString addressText(const Calc::CellRange &r, bool absRow, bool absCol, bool r1c1 = false,
                                  const Calc::CellAddr &relativeTo = {});
// The application constant (xlUp, xlValues, …) of that upper-case name.
[[nodiscard]] bool excelConstant(const QString &key, Value *out);

} // namespace QindaOffice::CalcVba
