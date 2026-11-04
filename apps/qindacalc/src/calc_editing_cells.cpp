// SPDX-License-Identifier: GPL-3.0-or-later
// CalcEditing's cells (calc_editing.h, M106, D-123): Insert and Delete Cells
// (Ctrl+Shift++ and Ctrl+-; over whole rows or columns they insert or delete
// those, as Excel's do), Insert Copied Cells / Insert Cut Cells, and a
// selection dragged by its border.

#include "calc_editing.h"

#include "calc_clipboard.h"
#include "calc_host.h"
#include "spreadsheet_document.h"
#include "spreadsheet_item.h"
#include "standard_actions.h"

#include "sheet.h"

#include <QClipboard>
#include <QGuiApplication>
#include <QKeySequence>
#include <QMimeData>
#include <algorithm>

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;
using Quick::ActionEntry;
using Quick::MenuNode;
namespace ActionId = Quick::ActionId;

void CalcEditing::createCellsActions(Quick::ActionModel *model)
{
    // AGENT-NOTE (D-123): Excel's Insert and Delete keys are for CELLS — over whole rows or
    // columns they insert or delete those — so the row commands give theirs up, and Zoom Out
    // (Ctrl+-, the toolkit's key) moves to Ctrl+Shift+- in this window: an ambiguous
    // shortcut fires neither.
    for (const char *id : {ActionId::kCalcInsertRows, ActionId::kCalcDeleteRows}) {
        if (ActionEntry *entry = model->entry(QString::fromLatin1(id))) {
            entry->setShortcut({});
        }
    }
    if (ActionEntry *zoomOut = model->entry(QString::fromLatin1(ActionId::kViewZoomOut))) {
        zoomOut->setShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+-")));
    }
    const auto make = [this, model](const char *id, const QString &text, const QKeySequence &shortcut, const char *icon,
                                    const std::function<void()> &run) {
        ActionEntry *entry = model->add(QString::fromLatin1(id), text, shortcut, QString::fromLatin1(icon));
        connect(entry, &ActionEntry::triggered, this, [this, run] {
            if (!m_host->m_syncing) {
                run();
            }
        });
    };
    make(ActionId::kCalcInsertCells, tr("Insert &Cells…"), QKeySequence(QStringLiteral("Ctrl+Shift++")), "between-horizontal-start", [this] {
        const auto selected = areas();
        SpreadsheetItem *grid = m_host->grid();
        const bool rows = (grid && grid->selectionKind() == SpreadsheetItem::RowSelection)
            || std::all_of(selected.cbegin(), selected.cend(), [](const auto &a) { return a.topLeft.col == 0 && a.bottomRight.col == Sheet::kMaxCols-1; });
        const bool columns = (grid && grid->selectionKind() == SpreadsheetItem::ColumnSelection)
            || std::all_of(selected.cbegin(), selected.cend(), [](const auto &a) { return a.topLeft.row == 0 && a.bottomRight.row == Sheet::kMaxRows-1; });
        if (rows || columns) editLines(rows, true);
        else emit cellsDialogRequested(QStringLiteral("insert"));
    });
    make(ActionId::kCalcDeleteCells, tr("&Delete Cells…"), QKeySequence(QStringLiteral("Ctrl+-")), "between-horizontal-end", [this] {
        const auto selected = areas();
        SpreadsheetItem *grid = m_host->grid();
        const bool rows = (grid && grid->selectionKind() == SpreadsheetItem::RowSelection)
            || std::all_of(selected.cbegin(), selected.cend(), [](const auto &a) { return a.topLeft.col == 0 && a.bottomRight.col == Sheet::kMaxCols-1; });
        const bool columns = (grid && grid->selectionKind() == SpreadsheetItem::ColumnSelection)
            || std::all_of(selected.cbegin(), selected.cend(), [](const auto &a) { return a.topLeft.row == 0 && a.bottomRight.row == Sheet::kMaxRows-1; });
        if (rows || columns) editLines(rows, false);
        else emit cellsDialogRequested(QStringLiteral("delete"));
    });
    make(ActionId::kCalcInsertCopiedCells, tr("Insert Co&pied Cells…"), {}, "copy-plus",
         [this] { emit cellsDialogRequested(QStringLiteral("insertCopied")); });
    make(ActionId::kCalcInsertCutCells, tr("Insert C&ut Cells…"), {}, "scissors",
         [this] { emit cellsDialogRequested(QStringLiteral("insertCut")); });
}

void CalcEditing::insertCellsMenus(Quick::MenuTree *tree)
{
    const auto a = [](const char *id) { return MenuNode::action(QString::fromLatin1(id)); };
    const QString rows = QString::fromLatin1(ActionId::kCalcInsertRows);
    tree->insertInto(QStringLiteral("calcInsertMenu"), rows, a(ActionId::kCalcInsertCells));
    tree->insertInto(QStringLiteral("calcInsertMenu"), rows, a(ActionId::kCalcInsertCopiedCells));
    tree->insertInto(QStringLiteral("calcInsertMenu"), rows, a(ActionId::kCalcInsertCutCells));
    tree->insertInto(QStringLiteral("calcInsertMenu"), QString::fromLatin1(ActionId::kCalcDeleteRows), a(ActionId::kCalcDeleteCells));
}

void CalcEditing::syncCells(Quick::ActionModel *model)
{
    const bool cells = !m_host->sheet().isChartSheet();
    // Insert Copied Cells / Insert Cut Cells need cells on the clipboard that came from a
    // copy / a cut (another program's table is a copy).
    const QMimeData *mime = QGuiApplication::clipboard()->mimeData();
    bool has = mime != nullptr && (mime->hasText() || mime->hasHtml() || mime->hasFormat(QString::fromLatin1(richCellsMimeType())));
    const bool cut = has && clipboardIsCut();
    model->setEnabled(QString::fromLatin1(ActionId::kCalcInsertCells), cells);
    model->setEnabled(QString::fromLatin1(ActionId::kCalcDeleteCells), cells);
    model->setEnabled(QString::fromLatin1(ActionId::kCalcInsertCopiedCells), cells && has && !cut);
    model->setEnabled(QString::fromLatin1(ActionId::kCalcInsertCutCells), cells && has && cut);
}

QVariantMap CalcEditing::cellsDialogState(const QString &mode) const
{
    const CellRange range = m_host->selection();
    QVariantMap out;
    out.insert(QStringLiteral("mode"), mode);
    out.insert(QStringLiteral("range"), range.topLeft == range.bottomRight
                                            ? addrText(range.topLeft)
                                            : QStringLiteral("%1:%2").arg(addrText(range.topLeft), addrText(range.bottomRight)));
    return out;
}

QString CalcEditing::applyCells(const QString &mode, int choice)
{
    SpreadsheetDocument *doc = m_host->m_document;
    const CellRange range = m_host->selection();
    QString refused;
    const QMetaObject::Connection connection =
        connect(doc, &SpreadsheetDocument::editRefused, this, [&refused](const QString &why) { refused = why; });
    bool done = false;
    if (mode == QLatin1String("insert") || mode == QLatin1String("delete")) {
        const bool insert = mode == QLatin1String("insert");
        if (choice == 2 || choice == 3) done = editLines(choice == 2, insert);
        else if (areas().size() > 1) refused = tr("Select one rectangle to shift cells, or choose entire rows or columns.");
        else if (choice == 0 || choice == 1) {
            done = insert ? doc->insertCells(range, choice == 0 ? CellShiftKind::InsertRight : CellShiftKind::InsertDown)
                          : doc->deleteCells(range, choice == 0 ? CellShiftKind::DeleteLeft : CellShiftKind::DeleteUp);
        }
    } else {
        if (areas().size() > 1) refused = tr("Select one destination rectangle to insert copied or cut cells.");
        else {
            const PasteOutcome outcome = pasteClipboardInto(doc, range, {}, choice == 0 ? CellShiftKind::InsertRight : CellShiftKind::InsertDown);
            done = outcome.ok;
            refused = outcome.refusal;
        }
    }
    disconnect(connection);
    m_host->refreshGrid();
    return done ? QString() : refused.isEmpty() ? tr("The cells could not be edited.") : refused;
}

bool CalcEditing::editLines(bool rows, bool insert)
{
    auto selected = areas();
    auto *grid = m_host->grid();
    // Header gestures currently store used-range geometry. Expand their logical
    // whole-line extent before projecting onto the other axis.
    if (grid) for (auto &area : selected) {
        if (grid->selectionKind() == SpreadsheetItem::RowSelection) { area.topLeft.col = 0; area.bottomRight.col = Sheet::kMaxCols-1; }
        if (grid->selectionKind() == SpreadsheetItem::ColumnSelection) { area.topLeft.row = 0; area.bottomRight.row = Sheet::kMaxRows-1; }
    }
    QList<CellRange> after;
    if (!m_host->m_document->editLines(selected, rows, insert, &after)) return false;
    if (grid && !after.isEmpty()) {
        CellAddr active = after.first().topLeft;
        const CellAddr prior{grid->cursorRow(), grid->cursorCol()};
        for (qsizetype i = 0; i < selected.size() && i < after.size(); ++i) if (selected.at(i).contains(prior)) {
            active = {prior.row + after.at(i).topLeft.row - selected.at(i).topLeft.row,
                      prior.col + after.at(i).topLeft.col - selected.at(i).topLeft.col};
            if (!after.at(i).contains(active)) active = after.at(i).topLeft;
            break;
        }
        grid->setSelectionState(after, active);
    }
    m_host->refreshGrid();
    return true;
}

void CalcEditing::moveDragged(const CellRange &source, const CellAddr &to, bool copy, bool insert)
{
    SpreadsheetDocument *doc = m_host->m_document;
    if (!doc->moveCells(source, to, copy, insert)) {
        m_host->refreshGrid();
        return;
    }
    const qint32 dr = to.row - source.topLeft.row;
    const qint32 dc = to.col - source.topLeft.col;
    if (SpreadsheetItem *grid = m_host->grid()) {
        grid->setCursorCell(to.row, to.col);
        grid->setCursorCell(source.bottomRight.row + dr, source.bottomRight.col + dc, true);
    }
    m_host->refreshGrid();
}

} // namespace QindaOffice::Apps::QindaCalc
