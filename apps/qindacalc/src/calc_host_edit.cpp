// SPDX-License-Identifier: GPL-3.0-or-later
// CalcHost's share of the shell's edit commands (split from calc_host.cpp
// in M78 to keep both inside the line budget): Undo / Redo over the
// document's stack, Cut / Copy / Paste through the clipboard seam
// (calc_clipboard.h), Select All, and the zoom commands.

#include "calc_host.h"

#include "calc_clipboard.h"
#include "calc_picture_clipboard.h"
#include "calc_shape_clipboard.h"
#include "spreadsheet_item.h"
#include "standard_actions.h"

#include <QClipboard>
#include <QGuiApplication>
#include <QMimeData>
#include <QUndoStack>

namespace QindaOffice::Apps::QindaCalc {

using Quick::ActionEntry;
namespace ActionId = Quick::ActionId;

// ---- the shell's edit commands ----------------------------------------------------

void CalcHost::wireEditCommands()
{
    ActionEntry *undo = action(QString::fromLatin1(ActionId::kEditUndo));
    ActionEntry *redo = action(QString::fromLatin1(ActionId::kEditRedo));
    undo->setEnabled(false);
    redo->setEnabled(false);
    connect(m_document->undoStack(), &QUndoStack::canUndoChanged, undo, &ActionEntry::setEnabled);
    connect(m_document->undoStack(), &QUndoStack::canRedoChanged, redo, &ActionEntry::setEnabled);
    connect(undo, &ActionEntry::triggered, this, [this] {
        if (m_shapes->textEditing()) { m_shapes->undoText(); return; }
        m_document->undoStack()->undo();
        refreshGrid();
    });
    connect(redo, &ActionEntry::triggered, this, [this] {
        if (m_shapes->textEditing()) { m_shapes->undoText(true); return; }
        m_document->undoStack()->redo();
        refreshGrid();
    });

    action(QString::fromLatin1(ActionId::kEditCut))->setEnabled(true);
    action(QString::fromLatin1(ActionId::kEditCopy))->setEnabled(true);
    // A selection of whole rows or columns carries its heights / widths (M106).
    const auto shapeOfSelection = [this] {
        const SpreadsheetItem::SelectionKind kind = m_grid != nullptr ? m_grid->selectionKind() : SpreadsheetItem::CellSelection;
        return kind == SpreadsheetItem::RowSelection ? ClipShape::Rows
            : kind == SpreadsheetItem::ColumnSelection ? ClipShape::Columns : ClipShape::Cells;
    };
    // Cut needs adjacent cells. Copy accepts areas that collapse to a rectangle.
    const auto severalAreas = [this] {
        if (m_grid != nullptr && m_grid->isMultiSelection()) {
            showStatusMessage(tr("This action won't work on multiple selections."), 8000);
            return true;
        }
        return false;
    };
    connect(action(QString::fromLatin1(ActionId::kEditCut)), &ActionEntry::triggered, this, [this, shapeOfSelection, severalAreas] {
        if (m_selectors && !m_selectors->current().isNull()) return;
        if (m_shapes->textEditing()) { m_shapes->copyText(true); return; }
        if (m_shapes->selected()) {
            QString error; copyShapeToClipboard(m_document, m_shapes->current(), true, &error);
            if (!error.isEmpty()) showStatusMessage(error, 8000);
            return;
        }
        if (m_pictures->selected()) {
            QString error; copyPictureToClipboard(m_document, m_pictures->current(), true, &error);
            if (!error.isEmpty()) showStatusMessage(error, 8000);
            return;
        }
        if (severalAreas()) {
            return;
        }
        cutRangeToClipboard(m_document, selection(), shapeOfSelection());
        refreshGrid();
    });
    connect(action(QString::fromLatin1(ActionId::kEditCopy)), &ActionEntry::triggered, this, [this, shapeOfSelection] {
        QString error;
        if (m_selectors && !m_selectors->current().isNull()) return;
        if (m_shapes->textEditing()) { m_shapes->copyText(false); return; }
        if (m_shapes->selected()) {
            copyShapeToClipboard(m_document, m_shapes->current(), false, &error);
            if (!error.isEmpty()) showStatusMessage(error, 8000);
            return;
        }
        if (m_pictures->selected()) {
            copyPictureToClipboard(m_document, m_pictures->current(), false, &error);
            if (!error.isEmpty()) showStatusMessage(error, 8000);
            return;
        }
        const auto areas = m_grid ? m_grid->selectionAreas() : QList<CalcEng::CellRange>{selection()};
        if (!copyAreasToClipboard(m_document,areas,shapeOfSelection(),&error)) showStatusMessage(error,8000);
    });
    // Paste's enabled state follows the clipboard (CalcEditing::syncPaste).
    ActionEntry *paste = action(QString::fromLatin1(ActionId::kEditPaste));
    const auto updatePaste = [this, paste] {
        const QMimeData *mime = QGuiApplication::clipboard()->mimeData();
        const bool selector = m_selectors && !m_selectors->current().isNull();
        paste->setEnabled(mime != nullptr && (!selector || clipboardHasShape(mime) || clipboardHasPicture(mime))
                          && (mime->hasText() || mime->hasHtml()
                              || mime->hasFormat(QString::fromLatin1(richCellsMimeType())) || clipboardHasShape(mime) || clipboardHasPicture(mime)));
    };
    updatePaste();
    connect(QGuiApplication::clipboard(), &QClipboard::dataChanged, this, updatePaste);
    connect(paste, &ActionEntry::triggered, this, [this] { m_editing->paste(); });
    action(QString::fromLatin1(ActionId::kEditSelectAll))->setEnabled(true);
    connect(action(QString::fromLatin1(ActionId::kEditSelectAll)), &ActionEntry::triggered, this,
            [this] {
                if (m_selectors && !m_selectors->current().isNull()) {
                    const auto error = m_selectors->clear(); if (!error.isEmpty()) showStatusMessage(error, 8000); return;
                }
                if (m_grid != nullptr) {
                    m_grid->selectUsedRange();
                }
            });
    for (const char *id : {ActionId::kViewZoomIn, ActionId::kViewZoomOut, ActionId::kViewZoomReset}) {
        action(QString::fromLatin1(id))->setEnabled(true);
    }
    connect(action(QString::fromLatin1(ActionId::kViewZoomIn)), &ActionEntry::triggered, this,
            [this] { if (m_grid != nullptr) m_grid->setZoom(m_grid->zoom() * 1.25); });
    connect(action(QString::fromLatin1(ActionId::kViewZoomOut)), &ActionEntry::triggered, this,
            [this] { if (m_grid != nullptr) m_grid->setZoom(m_grid->zoom() / 1.25); });
    connect(action(QString::fromLatin1(ActionId::kViewZoomReset)), &ActionEntry::triggered, this,
            [this] { if (m_grid != nullptr) m_grid->setZoom(1.0); });
}

} // namespace QindaOffice::Apps::QindaCalc
