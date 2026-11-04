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
        // Whole rows or columns selected: insert those, no question asked.
        SpreadsheetItem *grid = m_host->grid();
        const CellRange range = m_host->selection();
        if (grid != nullptr && grid->selectionKind() == SpreadsheetItem::RowSelection) {
            m_host->m_document->insertRows(range.topLeft.row, range.bottomRight.row - range.topLeft.row + 1);
            m_host->refreshGrid();
        } else if (grid != nullptr && grid->selectionKind() == SpreadsheetItem::ColumnSelection) {
            m_host->m_document->insertColumns(range.topLeft.col, range.bottomRight.col - range.topLeft.col + 1);
            m_host->refreshGrid();
        } else {
            emit cellsDialogRequested(QStringLiteral("insert"));
        }
    });
    make(ActionId::kCalcDeleteCells, tr("&Delete Cells…"), QKeySequence(QStringLiteral("Ctrl+-")), "between-horizontal-end", [this] {
        SpreadsheetItem *grid = m_host->grid();
        const CellRange range = m_host->selection();
        if (grid != nullptr && grid->selectionKind() == SpreadsheetItem::RowSelection) {
            m_host->m_document->removeRows(range.topLeft.row, range.bottomRight.row - range.topLeft.row + 1);
            m_host->refreshGrid();
        } else if (grid != nullptr && grid->selectionKind() == SpreadsheetItem::ColumnSelection) {
            m_host->m_document->removeColumns(range.topLeft.col, range.bottomRight.col - range.topLeft.col + 1);
            m_host->refreshGrid();
        } else {
            emit cellsDialogRequested(QStringLiteral("delete"));
        }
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
    if (mode == QLatin1String("insert")) {
        if (choice == 0 || choice == 1) {
            done = doc->insertCells(range, choice == 0 ? CellShiftKind::InsertRight : CellShiftKind::InsertDown);
        } else if (choice == 2) {
            doc->insertRows(range.topLeft.row, range.bottomRight.row - range.topLeft.row + 1);
            done = true;
        } else {
            doc->insertColumns(range.topLeft.col, range.bottomRight.col - range.topLeft.col + 1);
            done = true;
        }
    } else if (mode == QLatin1String("delete")) {
        if (choice == 0 || choice == 1) {
            done = doc->deleteCells(range, choice == 0 ? CellShiftKind::DeleteLeft : CellShiftKind::DeleteUp);
        } else if (choice == 2) {
            doc->removeRows(range.topLeft.row, range.bottomRight.row - range.topLeft.row + 1);
            done = true;
        } else {
            doc->removeColumns(range.topLeft.col, range.bottomRight.col - range.topLeft.col + 1);
            done = true;
        }
    } else {
        const PasteOutcome outcome = pasteClipboardInto(doc, range, {}, choice == 0 ? CellShiftKind::InsertRight : CellShiftKind::InsertDown);
        done = outcome.ok;
        if (!outcome.refusal.isEmpty()) {
            refused = outcome.refusal;
        }
    }
    disconnect(connection);
    m_host->refreshGrid();
    return done ? QString() : refused;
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
