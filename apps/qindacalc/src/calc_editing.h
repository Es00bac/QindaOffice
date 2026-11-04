// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// QindaCalc's everyday editing tools (M106, D-123), the host side: Paste
// Special and the Paste gallery with the floating Paste Options button, the
// fill handle's AutoFill Options, the Fill menu with Series and Custom
// Lists, Insert / Delete Cells, Go To and Go To Special, Find and Replace,
// the Clear menu, and sheet grouping. CalcHost owns one (the way it owns the
// Solver and the sparklines); the window's dialogs (CalcEditingDialogs.qml)
// and the grid's floating buttons talk to it through the invokables below.
// Every change goes through SpreadsheetDocument, one undo step each.
//
// Files: calc_editing.cpp (actions, menus, state), calc_editing_paste.cpp,
// calc_editing_fill.cpp, calc_editing_cells.cpp, calc_editing_goto.cpp,
// calc_editing_find.cpp, calc_editing_group.cpp.

#include "calc_clip_block.h"
#include "calc_fill_ops.h"
#include "calc_paste.h"

#include <QObject>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include <optional>

namespace QindaOffice::Quick {
class ActionModel;
class MenuTree;
}

namespace QindaOffice::Apps::QindaCalc {

class CalcHost;
class SpreadsheetItem;

class CalcEditing final : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Owned by CalcHost.")
    // The floating Paste Options button: {visible, row0, col0, row1, col1,
    // choice} — the pasted range and the choice in force (calc_paste.h).
    Q_PROPERTY(QVariantMap pasteButton READ pasteButton NOTIFY floatingChanged)
    // The floating AutoFill Options button: {visible, row0, col0, row1, col1,
    // choice} like pasteButton, and its menu's entries as menu nodes.
    Q_PROPERTY(QVariantMap fillButton READ fillButton NOTIFY floatingChanged)
    Q_PROPERTY(QVariantList fillOptionNodes READ fillOptionNodes CONSTANT)
    // The Paste Options menu's entries as menu nodes [{kind:"action", id}].
    Q_PROPERTY(QVariantList pasteOptionNodes READ pasteOptionNodes CONSTANT)
public:
    explicit CalcEditing(CalcHost *host);

    void createActions(Quick::ActionModel *model);
    // The areas a formatting or clearing command acts on: every area of the selection.
    [[nodiscard]] QList<CalcEng::CellRange> areas() const;
    // The grid's gestures: the fill handle and drag-and-drop (CalcHost::attachGrid).
    void attachGrid(SpreadsheetItem *grid);
    void insertMenus(Quick::MenuTree *tree);
    // Enabled states for the cursor and the clipboard.
    void sync(Quick::ActionModel *model);

    // ---- Paste (calc_editing_paste.cpp) ----
    // Ctrl+V: paste the clipboard into the selection, everything it carries.
    void paste();
    // Paste with `options`; the answer is "" or Excel's refusal.
    QString pasteWith(const PasteOptions &options);
    [[nodiscard]] QVariantMap pasteButton() const;
    [[nodiscard]] QVariantList pasteOptionNodes() const;
    // Paste Special's state: {source: "qindacalc"|"html"|"text"|"", canLink,
    // rows, cols} and its answer ("" or a refusal): `what` is a PasteWhat
    // index in the dialog's order, `operation` a PasteOperation index.
    Q_INVOKABLE QVariantMap pasteSpecialState() const;
    Q_INVOKABLE QString applyPasteSpecial(int what, int operation, bool skipBlanks, bool transpose, bool link);
    // The Paste Options button chose `id` (pasteChoices): the last paste is
    // taken back and made again that way.
    Q_INVOKABLE QString repaste(const QString &id);
    Q_INVOKABLE void dismissPasteButton();

    // ---- Fill (calc_editing_fill.cpp) ----
    // The fill handle: dragged from `source` over `extended` (Ctrl held: the
    // opposite of the plain drag), or double-clicked (down to the end of the
    // data beside it).
    void autoFillDragged(const CalcEng::CellRange &source, const CalcEng::CellRange &extended, bool ctrl);
    void autoFillDoubleClicked(const CalcEng::CellRange &source);
    [[nodiscard]] QVariantMap fillButton() const;
    [[nodiscard]] QVariantList fillOptionNodes() const;
    // AutoFill Options chose `id`: the fill is taken back and made again that way.
    Q_INVOKABLE QString refill(const QString &id);
    Q_INVOKABLE void dismissFillButton();
    // Edit ▸ Fill ▸ Series…: {rows, cols, single, byRows (the default)}, and its answer
    // ("" or why not): {byRows, type 0..3 (Linear, Growth, Date, AutoFill), unit 0..3
    // (Day, Weekday, Month, Year), trend, step, stop ("" none)}.
    Q_INVOKABLE QVariantMap seriesState() const;
    Q_INVOKABLE QString applySeries(const QVariantMap &options);
    // Options ▸ Edit Custom Lists…: [{entries: [..], builtin}]; a list typed as
    // "a, b, c" (or one entry a line), imported from cells ("A1:A9"; a row, else the
    // first column), removed. The answers are "" or why not.
    Q_INVOKABLE QVariantList customLists() const;
    Q_INVOKABLE QString addCustomList(const QString &entries);
    Q_INVOKABLE QString importCustomList(const QString &range);
    Q_INVOKABLE QString removeCustomList(int index);

    bool editLines(bool rows, bool insert);

    // ---- Select (calc_editing_select.cpp): Go To, Go To Special, the Clear menu ----
    // Go To's lists: {names: [...], recent: [...]}; a reference, a name or several references
    // ("A1:B2,D4") typed: "" or "Reference isn't valid." The selection becomes those areas.
    Q_INVOKABLE QVariantMap goToState() const;
    Q_INVOKABLE QString goTo(const QString &reference);
    // Go To Special: {range, single}; the answer "" or "No cells were found." — options {kind
    // (SelectKind's order: Notes, Constants, Formulas, Blanks, Current region, Current array,
    // Objects, Row differences, Column differences, Precedents, Dependents, Last cell, Visible
    // cells only, Conditional formats, Data validation), numbers, text, logicals, errors,
    // allLevels, same}.
    Q_INVOKABLE QVariantMap goToSpecialState() const;
    Q_INVOKABLE QString applyGoToSpecial(const QVariantMap &options);

    // ---- Find (calc_editing_find.cpp) ----
    // Options {what, matchCase, entireCell, lookIn (0 Formulas, 1 Values, 2 Notes), byRows,
    // workbook, format: {numberFormat, bold, italic, underline, strikeout, fontColor, fillColor,
    // alignment, wrap}, replaceFormat: {the same}}.
    Q_INVOKABLE QVariantMap findState() const;
    Q_INVOKABLE bool findNextWith(const QVariantMap &options, bool forward);
    Q_INVOKABLE bool findAgain(bool forward);
    // Find All: [{book, sheet, sheetName, name, cell, row, col, value, formula}].
    Q_INVOKABLE QVariantList findAllWith(const QVariantMap &options);
    Q_INVOKABLE void showHit(int sheet, int row, int col);
    Q_INVOKABLE void selectHits(const QVariantList &hits);
    // Replace: the match under the cursor is replaced and the next one found; "" or why not.
    Q_INVOKABLE QString replaceNext(const QVariantMap &options, const QString &with);
    // Replace All: one undo step; how many cells changed.
    Q_INVOKABLE int replaceAllWith(const QVariantMap &options, const QString &with);
    // Choose Format From Cell: the cursor cell's look as a format filter.
    Q_INVOKABLE QVariantMap formatOfCursor() const;

    // ---- Sheet groups (calc_editing_group.cpp) ----
    // A click on a sheet tab (CalcSheetTabs.qml): with Ctrl the sheet joins the group or leaves it,
    // with Shift the run from the active sheet to it is grouped, plain it is shown (a group it is
    // not part of ends). The keys are those held at the click (QGuiApplication::keyboardModifiers).
    Q_INVOKABLE void sheetTabActivated(int viewIndex);
    Q_INVOKABLE bool grouped() const;
    // Fill ▸ Across Worksheets: what 0 All, 1 Contents, 2 Formats; "" or why not.
    Q_INVOKABLE QString applyFillAcross(int what);

    // ---- Cells (calc_editing_cells.cpp) ----
    // The selection dragged by its border (the grid's moveRequested): moved, copied (Ctrl)
    // or inserted (Shift).
    void moveDragged(const CalcEng::CellRange &source, const CalcEng::CellAddr &to, bool copy, bool insert);
    // The Insert / Delete dialogs: `mode` is "insert", "delete", "insertCopied" or "insertCut";
    // `choice` 0 shift right (left), 1 shift down (up), 2 entire row, 3 entire column. The
    // answer is "" or Excel's refusal.
    Q_INVOKABLE QVariantMap cellsDialogState(const QString &mode) const;
    Q_INVOKABLE QString applyCells(const QString &mode, int choice);

signals:
    void floatingChanged();
    void seriesRequested();
    void customListsRequested();
    // Insert / Delete Cells and Insert Copied / Cut Cells ask which way the cells shift.
    void cellsDialogRequested(const QString &mode);
    void goToRequested();
    void goToSpecialRequested();
    void fillAcrossRequested();
    // Paste Special's dialog (Ctrl+Alt+V).
    void pasteSpecialRequested();

private:
    friend class CalcHost;
    void createPasteActions(Quick::ActionModel *model);
    void syncPaste(Quick::ActionModel *model);
    void showPasteButton(const CalcEng::CellRange &area, const QString &choice);
    void watchUndo();
    void createFillActions(Quick::ActionModel *model);
    void syncFill(Quick::ActionModel *model);
    void insertFillMenus(Quick::MenuTree *tree);
    void createSelectActions(Quick::ActionModel *model);
    void insertSelectMenus(Quick::MenuTree *tree);
    void syncSelect(Quick::ActionModel *model);
    void createGroupActions(Quick::ActionModel *model);
    void syncGroup(Quick::ActionModel *model);
    void createCellsActions(Quick::ActionModel *model);
    void insertCellsMenus(Quick::MenuTree *tree);
    void syncCells(Quick::ActionModel *model);
    void rememberFill(const FillRequest &request, const FillOutcome &outcome, const QString &choice);
    [[nodiscard]] QList<CalcEng::FillSource> firstLineOf(const CalcEng::CellRange &source, bool vertical) const;

    CalcHost *m_host;
    // The last paste, for the Paste Options button: what was pasted, where,
    // and the undo position just after it (the button lives while it is current).
    struct LastPaste {
        ClipBlock clip;
        CalcEng::CellRange target;
        CalcEng::CellRange area;
        QString choice;
        int undoIndex = -1;
    };
    std::optional<LastPaste> m_lastPaste;
    // The last AutoFill, for its Options button.
    struct LastFill {
        FillRequest request;
        CalcEng::CellRange area;
        FillDirection direction = FillDirection::Down;
        QString choice;
        int undoIndex = -1;
    };
    std::optional<LastFill> m_lastFill;
    bool m_replaying = false;   // an Options button undoing and redoing its own step (repaste, refill)
    QStringList m_recentGoTo;   // Go To's previous references, the latest first
    QVariantMap m_findOptions;  // the last Find, for F3
};

} // namespace QindaOffice::Apps::QindaCalc
