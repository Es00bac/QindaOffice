// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_block_plan.h"
#include "calc_undo.h"
#include "insertion_formats.h"
#include "range_math.h"
#include <QObject>
namespace QindaOffice::Apps::QindaCalc
{
using namespace CalcEng;
using namespace CalcTransfer;
namespace
{
bool inserting(CellShiftKind kind) { return kind == CellShiftKind::InsertRight || kind == CellShiftKind::InsertDown; }
QString shiftRefusal(const Workbook &book, const CellShiftEdit &edit)
{
    const auto why = cellShiftRefusal(book, edit);
    if (!why.isEmpty())
        return why;
    const auto &p = book.sheetAt(edit.sheet).protection();
    const bool horizontal = edit.kind == CellShiftKind::InsertRight || edit.kind == CellShiftKind::DeleteLeft;
    const bool locked = inserting(edit.kind) ? (horizontal ? p.insertColumns : p.insertRows)
                                             : (horizontal ? p.deleteColumns : p.deleteRows);
    return protectedActionRefusal(book, edit.sheet, locked, QObject::tr("insert or delete cells"));
}
Workbook planningCopy(const Workbook &book, const std::optional<CellMove> &move = {})
{
    Workbook trial;
    restoreSnapshotForPlanning(&trial, takeSnapshot(book, 0));
    trial.setDocumentPath(book.documentPath());
    // Preserve displayed spill boundaries without evaluating their providers.
    // A source anchor explicitly being moved is exempt: the live preflight
    // already permits that anchor to move and its children will respill.
    for (qint32 index = 0; index < book.sheetCount(); ++index)
        for (auto it = book.sheetAt(index).cells().cbegin(); it != book.sheetAt(index).cells().cend(); ++it) {
            if (!it->hasFormula())
                continue;
            const CellAddr at{qint32(it.key() & 0xffffffffu), qint32(it.key() >> 32)};
            if (move && move->sheet == index && move->from.contains(at))
                continue;
            if (const auto spill = book.spillExtent(index, at))
                trial.sheetAt(index).ensureCell(at).arrayRange = *spill;
        }
    return trial;
}
QString moveBounds(const Workbook &book, const CellMove &move)
{
    const auto target = move.targetSheet < 0 ? move.sheet : move.targetSheet;
    if (move.sheet < 0 || move.sheet >= book.sheetCount() || target < 0 || target >= book.sheetCount() ||
        !move.from.isValid() || !move.to.isValid())
        return QObject::tr("There is nothing to move.");
    if (move.from.bottomRight.row >= Sheet::kMaxRows || move.from.bottomRight.col >= Sheet::kMaxCols ||
        qint64(move.to.row) + move.from.bottomRight.row - move.from.topLeft.row >= Sheet::kMaxRows ||
        qint64(move.to.col) + move.from.bottomRight.col - move.from.topLeft.col >= Sheet::kMaxCols)
        return QObject::tr("The cells would run past the end of the worksheet.");
    return {};
}
} // namespace
void appendCellShift(WorkbookEditPlan &plan, const CellShiftEdit &edit)
{
    plan.reindex = true;
    if (!inserting(edit.kind))
        plan.access.append({edit.sheet, edit.block});
    auto formats = std::make_shared<std::optional<InsertionFormats>>();
    plan.checks.append([edit, formats](const Workbook &book) {
        const auto why = shiftRefusal(book, edit);
        if (!why.isEmpty())
            return why;
        if (inserting(edit.kind)) {
            QString error;
            *formats = insertionFormats(book.sheetAt(edit.sheet), edit.block, edit.kind == CellShiftKind::InsertDown,
                                        false, false, &error);
            if (!*formats)
                return error;
        }
        return QString();
    });
    plan.writes.append([edit, formats](Workbook &book) {
        applyCellShift(book, edit);
        if (inserting(edit.kind)) {
            Q_ASSERT(formats->has_value());
            (*formats)->apply(book.sheetAt(edit.sheet));
        }
        return true;
    });
}
void appendInsertedCopy(WorkbookEditPlan &plan, qint32 index, const ClipBlock &clip, const CellAddr &at,
                        CellShiftKind kind, const QString &documentId)
{
    plan.reindex = true;
    // Insertion permission does not authorize writing copied contents into a
    // protected selection. Resolve its range grants before anything shifts.
    if (!clip.isEmpty() && clip.rows <= Sheet::kMaxRows && clip.cols <= Sheet::kMaxCols && at.isValid()
        && qint64(at.row) + clip.rows <= Sheet::kMaxRows && qint64(at.col) + clip.cols <= Sheet::kMaxCols)
        plan.access.append({index, pasteArea(clip, {at, at}, {})});
    auto prepared = std::make_shared<std::optional<PreparedPaste>>();
    auto shifted = std::make_shared<std::optional<CellShiftEdit>>();
    auto formats = std::make_shared<std::optional<InsertionFormats>>();
    plan.checks.append([=](const Workbook &book) {
        if (!inserting(kind) || clip.isEmpty() || clip.rows > Sheet::kMaxRows || clip.cols > Sheet::kMaxCols ||
            qint64(clip.rows) * clip.cols > 4'000'000 || !at.isValid() ||
            qint64(at.row) + clip.rows > Sheet::kMaxRows || qint64(at.col) + clip.cols > Sheet::kMaxCols)
            return QObject::tr("The copied cells cannot be inserted at this location.");
        const auto area = pasteArea(clip, {at, at}, {});
        *shifted = CellShiftEdit{index, area, kind};
        const auto why = shiftRefusal(book, **shifted);
        if (!why.isEmpty())
            return why;
        formats->reset();
        if (!clip.formatsKnown) {
            QString formatError;
            *formats = insertionFormats(book.sheetAt(index), area, kind == CellShiftKind::InsertDown, false, false,
                                        &formatError);
            if (!*formats)
                return formatError;
        }
        auto trial = planningCopy(book);
        applyCellShift(trial, **shifted);
        if (*formats)
            (*formats)->apply(trial.sheetAt(index));
        QString error;
        *prepared = preparePaste(trial, index, {at, at}, clip, {}, documentId, false, &error);
        return error;
    });
    plan.writes.append([prepared, shifted, formats](Workbook &book) {
        Q_ASSERT(prepared->has_value() && shifted->has_value());
        applyCellShift(book, **shifted);
        if (*formats)
            (*formats)->apply(book.sheetAt((*shifted)->sheet));
        applyPreparedPaste(book, **prepared);
        return true;
    });
}
void appendCellMove(WorkbookEditPlan &plan, const CellMove &move, std::optional<CellShiftKind> insert)
{
    plan.reindex = true;
    // Bounds are checked before these access requirements are visited.
    const auto target = move.targetSheet < 0 ? move.sheet : move.targetSheet;
    const bool bounded = move.from.isValid() && move.to.isValid() && move.from.bottomRight.row < Sheet::kMaxRows &&
                         move.from.bottomRight.col < Sheet::kMaxCols &&
                         qint64(move.to.row) + move.from.bottomRight.row - move.from.topLeft.row < Sheet::kMaxRows &&
                         qint64(move.to.col) + move.from.bottomRight.col - move.from.topLeft.col < Sheet::kMaxCols;
    const auto dest =
        bounded ? translatedRange(move.from, move.to.row - move.from.topLeft.row, move.to.col - move.from.topLeft.col)
                : CellRange{};
    plan.access.append({move.sheet, move.from});
    plan.access.append({target, dest});
    auto shifted = std::make_shared<std::optional<CellShiftEdit>>();
    auto moving = std::make_shared<CellMove>(move);
    plan.checks.append([=](const Workbook &book) {
        if (const auto why = moveBounds(book, move); !why.isEmpty())
            return why;
        *moving = move;
        shifted->reset();
        // Source-only check uses the live cached spill classification. It must
        // happen before the planning copy freezes other spill footprints.
        if (const auto why = cellMoveRefusal(book, {move.sheet, move.from, move.from.topLeft}); !why.isEmpty())
            return why;
        if (!insert)
            return cellMoveRefusal(book, move);
        if (!inserting(*insert))
            return QObject::tr("Invalid insertion direction.");
        *shifted = CellShiftEdit{target, dest, *insert};
        if (const auto why = shiftRefusal(book, **shifted); !why.isEmpty())
            return why;
        if (target == move.sheet) {
            const bool horizontal = *insert == CellShiftKind::InsertRight;
            const CellRange moved =
                horizontal
                    ? CellRange{{dest.topLeft.row, dest.topLeft.col}, {dest.bottomRight.row, Sheet::kMaxCols - 1}}
                    : CellRange{{dest.topLeft.row, dest.topLeft.col}, {Sheet::kMaxRows - 1, dest.bottomRight.col}};
            if (rangeContains(moved, move.from))
                moving->from = horizontal ? translatedRange(move.from, 0, dest.bottomRight.col - dest.topLeft.col + 1)
                                          : translatedRange(move.from, dest.bottomRight.row - dest.topLeft.row + 1, 0);
            else if (rangesOverlap(moved, move.from) || rangesOverlap(dest, move.from))
                return QObject::tr("The insertion would split the cells being moved.");
        }
        auto trial = planningCopy(book, move);
        applyCellShift(trial, **shifted);
        return cellMoveRefusal(trial, *moving);
    });
    plan.writes.append([shifted, moving](Workbook &book) {
        if (*shifted)
            applyCellShift(book, **shifted);
        applyCellMove(book, *moving);
        return true;
    });
}
} // namespace QindaOffice::Apps::QindaCalc
