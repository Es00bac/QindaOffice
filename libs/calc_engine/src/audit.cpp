// SPDX-License-Identifier: GPL-3.0-or-later
// Formula auditing's queries (audit.h, M104, D-121).

#include "audit.h"

#include "eval.h"
#include "sheet.h"

#include <QSet>

#include <algorithm>

namespace QindaOffice::Calc {

namespace {

// Enough arrows for any sheet a person reads; a chain longer than this is
// cut (Excel draws thousands, no one follows them).
constexpr qsizetype kMaxArrows = 20000;
// The formula cells of one range a deeper level looks through.
constexpr qint64 kMaxRangeCells = 50000;

bool hasError(const Workbook &book, qint32 sheet, const CellRange &range)
{
    for (const auto &[addr, value] : book.nonBlankCellsIn(sheet, range)) {
        Q_UNUSED(addr);
        if (isErr(value)) {
            return true;
        }
    }
    return false;
}

// The formula cells inside `range` (cells with an AST), in reading order.
QVector<CellKey> formulaCellsIn(const Workbook &book, qint32 sheet, const CellRange &range)
{
    QVector<CellKey> out;
    if (!range.isValid() || sheet < 0 || sheet >= book.sheetCount()) {
        return out;
    }
    const Sheet &s = book.sheetAt(sheet);
    if (range.cellCount() <= kMaxRangeCells) {
        for (qint32 r = range.topLeft.row; r <= range.bottomRight.row; ++r) {
            for (qint32 c = range.topLeft.col; c <= range.bottomRight.col; ++c) {
                const Cell *cell = s.cellAt({r, c});
                if (cell != nullptr && cell->ast) {
                    out.append(CellKey(sheet, r, c));
                }
            }
        }
        return out;
    }
    for (auto it = s.cells().constBegin(); it != s.cells().constEnd(); ++it) {
        const CellAddr addr{qint32(it.key() & 0xffffffffu), qint32(it.key() >> 32)};
        if (it.value().ast && range.contains(addr)) {
            out.append(CellKey(sheet, addr.row, addr.col));
        }
    }
    std::sort(out.begin(), out.end(), [](const CellKey &a, const CellKey &b) { return a.packed < b.packed; });
    return out;
}

bool addArrow(QList<AuditArrow> *arrows, const AuditArrow &arrow)
{
    if (arrows->size() >= kMaxArrows || arrows->contains(arrow)) {
        return false;
    }
    arrows->append(arrow);
    return true;
}

} // namespace

CellRange usedExtent(const Workbook &book, qint32 sheet)
{
    if (sheet < 0 || sheet >= book.sheetCount()) {
        return {};
    }
    qint32 rows = -1;
    qint32 cols = -1;
    for (auto it = book.sheetAt(sheet).cells().constBegin(); it != book.sheetAt(sheet).cells().constEnd(); ++it) {
        if (isBlank(it.value().value) && !it.value().ast) {
            continue;
        }
        rows = qMax(rows, qint32(it.key() & 0xffffffffu));
        cols = qMax(cols, qint32(it.key() >> 32));
    }
    return rows < 0 ? CellRange{} : CellRange{{0, 0}, {rows, cols}};
}

QVector<DepTarget> precedentsOf(const Workbook &book, const CellKey &cell)
{
    QVector<DepTarget> out;
    if (cell.sheet() < 0 || cell.sheet() >= book.sheetCount()) {
        return out;
    }
    const Cell *c = book.sheetAt(cell.sheet()).cellAt({cell.row(), cell.col()});
    if (c == nullptr || !c->ast) {
        return out;
    }
    const EvalContext ctx{&book, cell.sheet(), {cell.row(), cell.col()}};
    QHash<qint32, CellRange> extents;
    for (DepTarget target : collectTargets(c->ast, ctx)) {
        if (!target.range.isValid() || target.sheet < 0 || target.sheet >= book.sheetCount()) {
            continue;
        }
        // A whole column or row reaches the end of the sheet: cut to what is used.
        if (target.range.cellCount() > kMaxRangeCells) {
            if (!extents.contains(target.sheet)) {
                extents.insert(target.sheet, usedExtent(book, target.sheet));
            }
            const CellRange used = extents.value(target.sheet);
            if (!used.isValid()) {
                continue;
            }
            target.range.bottomRight.row = qMin(target.range.bottomRight.row, used.bottomRight.row);
            target.range.bottomRight.col = qMin(target.range.bottomRight.col, used.bottomRight.col);
            if (!target.range.isValid()) {
                continue;
            }
        }
        const bool seen = std::any_of(out.cbegin(), out.cend(), [&target](const DepTarget &known) {
            return known.sheet == target.sheet && known.range == target.range;
        });
        if (!seen) {
            out.append(target);
        }
    }
    return out;
}

QVector<CellKey> dependentsOfCell(const Workbook &book, const CellKey &cell)
{
    QVector<CellKey> out;
    const DependencyGraph &graph = book.dependencies();
    for (const CellKey &candidate : graph.directDependentsOf(cell)) {
        const QVector<DepTarget> *targets = graph.targetsFor(candidate);
        if (targets != nullptr
            && std::any_of(targets->cbegin(), targets->cend(), [&cell](const DepTarget &t) { return targetCovers(t, cell); })) {
            out.append(candidate);
        }
    }
    std::sort(out.begin(), out.end(), [](const CellKey &a, const CellKey &b) { return a.packed < b.packed; });
    return out;
}

QList<AuditArrow> tracePrecedents(const Workbook &book, const CellKey &root, int level)
{
    QList<AuditArrow> arrows;
    QVector<CellKey> frontier{root};
    QSet<CellKey> expanded;
    for (int step = 0; step < level && !frontier.isEmpty(); ++step) {
        QVector<CellKey> next;
        for (const CellKey &cell : std::as_const(frontier)) {
            if (expanded.contains(cell)) {
                continue;
            }
            expanded.insert(cell);
            for (const DepTarget &target : precedentsOf(book, cell)) {
                AuditArrow arrow;
                arrow.fromSheet = target.sheet;
                arrow.from = target.range;
                arrow.to = cell;
                arrow.error = hasError(book, target.sheet, target.range);
                arrow.otherSheet = target.sheet != cell.sheet();
                addArrow(&arrows, arrow);
                next += formulaCellsIn(book, target.sheet, target.range);
            }
        }
        frontier = next;
    }
    return arrows;
}

QList<AuditArrow> traceDependents(const Workbook &book, const CellKey &root, int level)
{
    QList<AuditArrow> arrows;
    QVector<CellKey> frontier{root};
    QSet<CellKey> expanded;
    for (int step = 0; step < level && !frontier.isEmpty(); ++step) {
        QVector<CellKey> next;
        for (const CellKey &cell : std::as_const(frontier)) {
            if (expanded.contains(cell)) {
                continue;
            }
            expanded.insert(cell);
            for (const CellKey &reader : dependentsOfCell(book, cell)) {
                AuditArrow arrow;
                arrow.fromSheet = cell.sheet();
                arrow.from = {{cell.row(), cell.col()}, {cell.row(), cell.col()}};
                arrow.to = reader;
                arrow.error = isErr(book.cellValue(cell.sheet(), cell.row(), cell.col()));
                arrow.otherSheet = cell.sheet() != reader.sheet();
                addArrow(&arrows, arrow);
                next.append(reader);
            }
        }
        frontier = next;
    }
    return arrows;
}

QList<AuditArrow> traceError(const Workbook &book, const CellKey &root, QList<CellKey> *source)
{
    QList<AuditArrow> arrows;
    if (source != nullptr) {
        source->clear();
    }
    if (!isErr(book.cellValue(root.sheet(), root.row(), root.col()))) {
        return arrows;
    }
    QVector<CellKey> stack{root};
    QSet<CellKey> visited;
    while (!stack.isEmpty()) {
        const CellKey cell = stack.takeLast();
        if (visited.contains(cell)) {
            continue;
        }
        visited.insert(cell);
        bool carried = false;
        for (const DepTarget &target : precedentsOf(book, cell)) {
            AuditArrow arrow;
            arrow.fromSheet = target.sheet;
            arrow.from = target.range;
            arrow.to = cell;
            arrow.error = hasError(book, target.sheet, target.range);
            arrow.otherSheet = target.sheet != cell.sheet();
            addArrow(&arrows, arrow);
            if (!arrow.error) {
                continue;
            }
            carried = true;
            for (const auto &[addr, value] : book.nonBlankCellsIn(target.sheet, target.range)) {
                if (isErr(value)) {
                    stack.append(CellKey(target.sheet, addr.row, addr.col));
                }
            }
        }
        if (!carried && source != nullptr) {
            source->append(cell);
        }
    }
    return arrows;
}

int precedentDepth(const Workbook &book, const CellKey &root)
{
    qsizetype known = 0;
    for (int level = 1; level <= 64; ++level) {
        const qsizetype count = tracePrecedents(book, root, level).size();
        if (count == known) {
            return level - 1;
        }
        known = count;
    }
    return 64;
}

int dependentDepth(const Workbook &book, const CellKey &root)
{
    qsizetype known = 0;
    for (int level = 1; level <= 64; ++level) {
        const qsizetype count = traceDependents(book, root, level).size();
        if (count == known) {
            return level - 1;
        }
        known = count;
    }
    return 64;
}

} // namespace QindaOffice::Calc
