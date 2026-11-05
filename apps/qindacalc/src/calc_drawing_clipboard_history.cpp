// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_drawing_clipboard_history.h"
#include "calc_undo.h"
#include "spreadsheet_document.h"
#include <QPointer>
#include <QSignalBlocker>
#include <QUndoStack>
namespace QindaOffice::Apps::QindaCalc {
// Capture BOTH histories before observers run. Otherwise an observer of the
// first window could alter the second workbook and become part of its move.
// Each document retains its own Undo history, as all ordinary office windows do.
void recordDrawingMove(SpreadsheetDocument *source, const WorkbookSnapshot &sourceBefore,
                SpreadsheetDocument *destination, const WorkbookSnapshot &destinationBefore, const QString &label)
{
    const auto sourceAfter = takeSnapshot(*source->workbook(), source->activeSheet());
    const auto destinationAfter = takeSnapshot(*destination->workbook(), destination->activeSheet());
    const bool sourceDirty = source->isDirty(), destinationDirty = destination->isDirty();
    {
        const QSignalBlocker a(source), b(destination), c(source->undoStack()), d(destination->undoStack());
        source->undoStack()->push(new WorkbookUndoCommand(source, sourceBefore, sourceAfter, label));
        destination->undoStack()->push(new WorkbookUndoCommand(destination, destinationBefore, destinationAfter, label));
        source->setDirty(!source->undoStack()->isClean()); destination->setDirty(!destination->undoStack()->isClean());
    }
    const auto notify = [](QPointer<SpreadsheetDocument> doc, bool wasDirty) {
        if (!doc) return;
        QPointer<QUndoStack> stack(doc->undoStack());
        emit stack->indexChanged(stack->index());
        if (stack) emit stack->canUndoChanged(stack->canUndo());
        if (stack) emit stack->canRedoChanged(stack->canRedo());
        if (stack) emit stack->undoTextChanged(stack->undoText());
        if (stack) emit stack->redoTextChanged(stack->redoText());
        if (stack) emit stack->cleanChanged(stack->isClean());
        if (doc && doc->isDirty() != wasDirty) emit doc->dirtyChanged(doc->isDirty());
        if (doc) emit doc->contentChanged();
        if (doc) emit doc->structureChanged();
    };
    const QPointer<SpreadsheetDocument> target(destination);
    notify(source, sourceDirty); notify(target, destinationDirty);
}
}
