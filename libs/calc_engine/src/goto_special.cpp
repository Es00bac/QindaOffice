// SPDX-License-Identifier: GPL-3.0-or-later
#include "drawing_objects.h"
#include "goto_special.h"

#include "data_tools.h"
#include "range_math.h"
#include "sheet.h"
#include "workbook.h"
#include "drawing_objects.h"
#include "drawing_geometry.h"

#include <QSet>

#include <algorithm>
#include <map>

namespace QindaOffice::Calc {

namespace {

constexpr qint64 kMaxScan = 3'000'000; // cells looked at in one command

CellAddr cellOf(quint64 packed)
{
    return {qint32(packed & 0xffffffffu), qint32(packed >> 32)};
}

// The cells to look at: the used range of the sheet (a single selected cell) or the selection.
struct Scope {
    QList<CellRange> areas;
    bool wholeSheet = false;
};

CellRange usedRangeOf(const Sheet &sheet)
{
    qint32 maxRow = -1;
    qint32 maxCol = -1;
    for (const auto &[packed, cell] : sheet.cells().asKeyValueRange()) {
        Q_UNUSED(cell);
        maxRow = std::max(maxRow, cellOf(packed).row);
        maxCol = std::max(maxCol, cellOf(packed).col);
    }
    for (const auto &[packed, id] : sheet.styleIds().asKeyValueRange()) {
        Q_UNUSED(id);
        maxRow = std::max(maxRow, cellOf(packed).row);
        maxCol = std::max(maxCol, cellOf(packed).col);
    }
    return maxRow < 0 ? CellRange{} : CellRange{{0, 0}, {maxRow, maxCol}};
}

bool inScope(const Scope &scope, const CellAddr &addr)
{
    for (const CellRange &area : scope.areas) {
        if (area.contains(addr)) {
            return true;
        }
    }
    return false;
}

bool typeCounts(const Value &value, const GoToSpecial &spec)
{
    return (isNumber(value) && spec.numbers) || (isText(value) && spec.text) || (isBool(value) && spec.logicals)
        || (isErr(value) && spec.errors);
}

GoToResult finish(QList<CellAddr> cells)
{
    GoToResult out;
    std::sort(cells.begin(), cells.end(), [](const CellAddr &a, const CellAddr &b) { return a.row != b.row ? a.row < b.row : a.col < b.col; });
    cells.erase(std::unique(cells.begin(), cells.end()), cells.end());
    out.cellCount = cells.size();
    if (cells.isEmpty()) {
        out.message = QStringLiteral("No cells were found.");
        return out;
    }
    out.areas = rectanglesOf(cells);
    if (out.areas.size() > kMaxSelectionAreas) {
        out.areas = out.areas.mid(0, kMaxSelectionAreas);
        out.truncated = true;
    }
    out.ok = true;
    return out;
}

GoToResult fromAreas(const QList<CellRange> &areas)
{
    GoToResult out;
    if (areas.isEmpty()) {
        out.message = QStringLiteral("No cells were found.");
        return out;
    }
    out.ok = true;
    out.areas = areas.mid(0, kMaxSelectionAreas);
    out.truncated = areas.size() > kMaxSelectionAreas;
    for (const CellRange &area : areas) {
        out.cellCount += area.cellCount();
    }
    return out;
}

// What a formula's references read: the cells of `sheet` its dependency targets cover.
QList<CellRange> precedentsOf(Workbook &book, qint32 sheet, const CellAddr &addr, const CellRange &used)
{
    QList<CellRange> out;
    const QVector<DepTarget> targets = book.dependencies().targetsOf(CellKey(sheet, addr.row, addr.col));
    for (const DepTarget &target : targets) {
        if (target.sheet != sheet) {
            continue;
        }
        if (const auto clipped = used.isValid() ? intersectRanges(target.range, used) : std::optional<CellRange>(target.range)) {
            out.append(*clipped);
        }
    }
    return out;
}

} // namespace

QList<CellRange> rectanglesOf(const QList<CellAddr> &cells)
{
    // Runs along each row; a run with the same columns as the run above it, in the next row, grows that block.
    std::map<qint32, QList<std::pair<qint32, qint32>>> runs; // row → [(first, last)]
    QList<CellAddr> sorted = cells;
    std::sort(sorted.begin(), sorted.end(), [](const CellAddr &a, const CellAddr &b) { return a.row != b.row ? a.row < b.row : a.col < b.col; });
    for (const CellAddr &addr : std::as_const(sorted)) {
        auto &row = runs[addr.row];
        if (!row.isEmpty() && row.last().second + 1 == addr.col) {
            row.last().second = addr.col;
        } else if (row.isEmpty() || row.last().second < addr.col) {
            row.append({addr.col, addr.col});
        }
    }
    QList<CellRange> blocks;
    std::map<std::pair<qint32, qint32>, qsizetype> open; // columns → the block still growing downward
    qint32 previousRow = -2;
    for (const auto &[row, rowRuns] : runs) {
        std::map<std::pair<qint32, qint32>, qsizetype> next;
        for (const auto &run : rowRuns) {
            const auto above = open.find(run);
            if (previousRow == row - 1 && above != open.end()) {
                blocks[above->second].bottomRight.row = row;
                next[run] = above->second;
            } else {
                blocks.append(CellRange{{row, run.first}, {row, run.second}});
                next[run] = blocks.size() - 1;
            }
        }
        open = std::move(next);
        previousRow = row;
    }
    return blocks;
}

GoToResult goToSpecial(Workbook &book, qint32 sheetIndex, const QList<CellRange> &selection, const CellAddr &active,
                       const GoToSpecial &spec)
{
    GoToResult none;
    none.message = QStringLiteral("No cells were found.");
    const Sheet &sheet = book.sheetAt(sheetIndex);
    const CellRange used = usedRangeOf(sheet);
    Scope scope;
    const bool single = selection.size() == 1 && selection.first().cellCount() == 1;
    if (single || selection.isEmpty()) {
        scope.wholeSheet = true;
        if (used.isValid()) {
            scope.areas.append(used);
        }
    } else {
        scope.areas = selection;
    }
    qint64 scopeCells = 0;
    for (const CellRange &area : std::as_const(scope.areas)) {
        scopeCells += area.cellCount();
    }

    switch (spec.kind) {
    case SelectKind::Notes: {
        QList<CellAddr> cells;
        for (const auto &[packed, comment] : sheet.comments().asKeyValueRange()) {
            Q_UNUSED(comment);
            if (inScope(scope, cellOf(packed))) {
                cells.append(cellOf(packed));
            }
        }
        return finish(cells);
    }
    case SelectKind::Constants:
    case SelectKind::Formulas: {
        QList<CellAddr> cells;
        const bool formulas = spec.kind == SelectKind::Formulas;
        for (const auto &[packed, cell] : sheet.cells().asKeyValueRange()) {
            const CellAddr addr = cellOf(packed);
            if (!inScope(scope, addr) || cell.isSpilled()) {
                continue;
            }
            if (formulas ? cell.hasFormula() : (!cell.hasFormula() && !isBlank(cell.value))) {
                if (typeCounts(cell.value, spec) || (formulas && isBlank(cell.value) && spec.text)) {
                    cells.append(addr);
                }
            }
        }
        return finish(cells);
    }
    case SelectKind::Blanks: {
        if (scopeCells > kMaxScan) {
            GoToResult tooMany;
            tooMany.message = QStringLiteral("That selection is too big to look through for blank cells.");
            return tooMany;
        }
        QList<CellAddr> cells;
        for (const CellRange &area : std::as_const(scope.areas)) {
            for (qint32 r = area.topLeft.row; r <= area.bottomRight.row; ++r) {
                for (qint32 c = area.topLeft.col; c <= area.bottomRight.col; ++c) {
                    const Cell *cell = sheet.cellAt({r, c});
                    if (cell == nullptr || (isBlank(cell->value) && !cell->hasFormula())) {
                        cells.append({r, c});
                    }
                }
            }
        }
        return finish(cells);
    }
    case SelectKind::CurrentRegion: {
        const CellRange region = currentRegion(sheet, active);
        return region.isValid() ? fromAreas({region}) : none;
    }
    case SelectKind::CurrentArray: {
        if (const auto block = book.arrayBlockAt(sheetIndex, active)) {
            return fromAreas({*block});
        }
        const CellAddr anchor = book.spillAnchorOf(sheetIndex, active);
        if (anchor.isValid()) {
            if (const auto spill = book.spillAt(sheetIndex, anchor)) {
                return fromAreas({spill->extent});
            }
        }
        return none;
    }
    case SelectKind::Objects: {
        // The picture and chart objects are not cells: their anchors are.
        QList<CellAddr> cells;
        for (const DrawingAnchor &drawing : drawingAnchors(book)) {
            if (drawing.sheet != sheetIndex || drawing.hidden) continue;
            DrawingAnchor placed = drawing;
            if (placed.placement == DrawingAnchor::Placement::Free)
                setDrawingFrame(placed, sheet, drawingFrame(placed, sheet), {}, true);
            cells.append({placed.anchorRow, placed.anchorCol});
        }
        return finish(cells);
    }
    case SelectKind::RowDifferences:
    case SelectKind::ColumnDifferences: {
        // Each row (column) of the selection against its cell in the active cell's column (row).
        const bool rows = spec.kind == SelectKind::RowDifferences;
        QList<CellAddr> cells;
        const auto same = [&](const CellAddr &a, const CellAddr &b) {
            const Cell *ca = sheet.cellAt(a);
            const Cell *cb = sheet.cellAt(b);
            const bool fa = ca != nullptr && ca->hasFormula();
            const bool fb = cb != nullptr && cb->hasFormula();
            if (fa != fb) {
                return false;
            }
            if (fa) { // the same formula, written for its own cell
                return nodeText(shiftNode(ca->ast, b.row - a.row, b.col - a.col)) == nodeText(cb->ast);
            }
            return compareValues(ca != nullptr ? ca->value : Value(), cb != nullptr ? cb->value : Value()) == 0;
        };
        for (const CellRange &area : std::as_const(scope.areas)) {
            if (scope.wholeSheet) {
                break; // differences need a selection of several cells
            }
            for (qint32 r = area.topLeft.row; r <= area.bottomRight.row; ++r) {
                for (qint32 c = area.topLeft.col; c <= area.bottomRight.col; ++c) {
                    const CellAddr compare = rows ? CellAddr{r, active.col} : CellAddr{active.row, c};
                    if (!(rows ? c == active.col : r == active.row) && area.contains(compare) && !same({r, c}, compare)) {
                        cells.append({r, c});
                    }
                }
            }
        }
        return finish(cells);
    }
    case SelectKind::Precedents: {
        // The cells the formulas in the selection read, directly or through every formula on the way.
        QList<CellRange> found;
        QSet<quint64> visited;
        QList<CellAddr> queue;
        for (const CellRange &area : std::as_const(selection)) {
            for (const auto &[packed, cell] : sheet.cells().asKeyValueRange()) {
                if (cell.hasFormula() && area.contains(cellOf(packed))) {
                    queue.append(cellOf(packed));
                }
            }
        }
        while (!queue.isEmpty()) {
            const CellAddr at = queue.takeLast();
            if (visited.contains(at.key())) {
                continue;
            }
            visited.insert(at.key());
            for (const CellRange &range : precedentsOf(book, sheetIndex, at, used)) {
                found.append(range);
                if (spec.allLevels) {
                    for (const auto &[packed, cell] : sheet.cells().asKeyValueRange()) {
                        if (cell.hasFormula() && range.contains(cellOf(packed)) && !visited.contains(packed)) {
                            queue.append(cellOf(packed));
                        }
                    }
                }
            }
        }
        QList<CellAddr> cells;
        for (const CellRange &range : std::as_const(found)) {
            for (qint32 r = range.topLeft.row; r <= range.bottomRight.row && cells.size() < kMaxScan; ++r) {
                for (qint32 c = range.topLeft.col; c <= range.bottomRight.col; ++c) {
                    cells.append({r, c});
                }
            }
        }
        return finish(cells);
    }
    case SelectKind::Dependents: {
        // The formulas whose references cover the selection's cells; again through those, for every level.
        QList<CellRange> frontier = selection;
        QSet<quint64> reached;
        QList<CellAddr> cells;
        while (!frontier.isEmpty()) {
            QList<CellRange> next;
            for (const auto &[packed, cell] : sheet.cells().asKeyValueRange()) {
                if (!cell.hasFormula() || reached.contains(packed)) {
                    continue;
                }
                const CellAddr at = cellOf(packed);
                for (const DepTarget &target : book.dependencies().targetsOf(CellKey(sheetIndex, at.row, at.col))) {
                    bool hit = false;
                    if (target.sheet == sheetIndex) {
                        for (const CellRange &area : std::as_const(frontier)) {
                            hit = hit || rangesOverlap(target.range, area);
                        }
                    }
                    if (hit) {
                        reached.insert(packed);
                        cells.append(at);
                        next.append(CellRange{at, at});
                        break;
                    }
                }
            }
            frontier = spec.allLevels ? next : QList<CellRange>{};
        }
        return finish(cells);
    }
    case SelectKind::LastCell:
        return used.isValid() ? fromAreas({{used.bottomRight, used.bottomRight}}) : none;
    case SelectKind::VisibleCellsOnly: {
        if (scopeCells > kMaxScan) {
            return none;
        }
        const QSet<qint32> filtered = sheet.filteredOutRows();
        QList<CellAddr> cells;
        for (const CellRange &area : std::as_const(scope.areas)) {
            for (qint32 r = area.topLeft.row; r <= area.bottomRight.row; ++r) {
                if (sheet.isRowHidden(r) || filtered.contains(r)) {
                    continue;
                }
                for (qint32 c = area.topLeft.col; c <= area.bottomRight.col; ++c) {
                    if (!sheet.isColumnHidden(c)) {
                        cells.append({r, c});
                    }
                }
            }
        }
        return finish(cells);
    }
    case SelectKind::ConditionalFormats:
    case SelectKind::DataValidation: {
        const bool formats = spec.kind == SelectKind::ConditionalFormats;
        // The rules that cover a cell, as their positions in the list.
        const auto signature = [&](const CellAddr &addr) {
            QList<int> rules;
            if (formats) {
                for (qsizetype i = 0; i < sheet.condFormats().size(); ++i) {
                    if (sheet.condFormats().at(i).covers(addr)) {
                        rules.append(int(i));
                    }
                }
            } else {
                for (qsizetype i = 0; i < sheet.validations().size(); ++i) {
                    if (sheet.validations().at(i).covers(addr)) {
                        rules.append(int(i));
                    }
                }
            }
            return rules;
        };
        const QList<int> wanted = spec.same ? signature(active) : QList<int>{};
        if (spec.same && wanted.isEmpty()) {
            return none;
        }
        QList<CellRange> rects;
        if (formats) {
            for (const CondFormatRule &rule : sheet.condFormats()) {
                rects += rule.ranges();
            }
        } else {
            for (const ValidationRule &rule : sheet.validations()) {
                rects += QList<CellRange>{rule.range} + rule.moreRanges;
            }
        }
        QList<CellAddr> cells;
        for (const CellRange &rect : std::as_const(rects)) {
            // One cell selected: the rules of the whole sheet, wherever their cells are.
            for (const CellRange &area : scope.wholeSheet ? QList<CellRange>{rect} : scope.areas) {
                const auto both = intersectRanges(rect, area);
                if (!both.has_value()) {
                    continue;
                }
                for (qint32 r = both->topLeft.row; r <= both->bottomRight.row && cells.size() < kMaxScan; ++r) {
                    for (qint32 c = both->topLeft.col; c <= both->bottomRight.col; ++c) {
                        if (!spec.same || signature({r, c}) == wanted) {
                            cells.append({r, c});
                        }
                    }
                }
            }
        }
        // A rule sheet-wide (the whole column) reaches only what the scope holds.
        return finish(cells);
    }
    }
    return none;
}

} // namespace QindaOffice::Calc
