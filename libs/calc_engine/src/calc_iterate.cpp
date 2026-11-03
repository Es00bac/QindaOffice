// SPDX-License-Identifier: GPL-3.0-or-later
// Calculation modes, circular references and "precision as displayed"
// (M104, D-121; calc_settings.h, workbook.h).
//
// AGENT-NOTE (what the engine did with cycles before M104): topoOrder
// (dependencies.cpp) leaves over every cell a cycle holds AND every cell that
// reads one; recalcPass wrote Err::Circular (shown "Err:522") into all of
// them. That stays the answer while iterative calculation is OFF — Excel's
// own answer there is a warning and a 0, but an error value says the cell
// is wrong where a 0 hides it. With iteration ON the leftover is cut into
// strongly connected components (orderComponents): each real cycle is
// calculated again and again — in sheet, row, column order, each cell
// reading the newest value of the others, Excel's Gauss-Seidel sweep — until
// no cell of it moved by more than Maximum Change or Maximum Iterations
// sweeps were made; cells that merely read a cycle are calculated once,
// after it, from its final values.
// AGENT-GUARD: with iteration on, the cycle's cells are recalculated by
// EVERY calculation (they are dirty like volatile cells): a counter
// =A1+1 steps by the iteration count each time Excel calculates, which is
// what workbooks that use one expect.

#include "workbook.h"

#include "eval.h"
#include "number_format.h"
#include "row_visibility.h"

#include <QSet>

#include <algorithm>
#include <cmath>

namespace QindaOffice::Calc {

void Workbook::setCalcSettings(const CalcSettings &settings)
{
    const bool wasManual = m_calc.mode == CalcSettings::Mode::Manual;
    m_calc = settings;
    m_calc.iterateCount = qBound(1, m_calc.iterateCount, 32767);
    m_calc.iterateDelta = std::isfinite(m_calc.iterateDelta) ? qMax(0.0, m_calc.iterateDelta) : 0.001;
    if (wasManual && m_calc.mode != CalcSettings::Mode::Manual && needsCalculation() && !m_bulkLoading) {
        calculateNow();
    }
}

void Workbook::calculateNow()
{
    // The stale cells are already the dependents' closure; volatile cells
    // always join. Data tables are worked out here in every mode.
    const QSet<CellKey> stale = m_stale;
    calculateSet(stale, true, true);
    m_stale.clear();
    m_tablesStale = false;
}

void Workbook::calculateSheet(qint32 sheet)
{
    QSet<CellKey> mine;
    for (const CellKey &key : std::as_const(m_stale)) {
        if (key.sheet() == sheet) {
            mine.insert(key);
        }
    }
    QSet<CellKey> volatileHere;
    for (const CellKey &key : m_dependencies.volatileCells()) {
        if (key.sheet() == sheet) {
            volatileHere.insert(key);
        }
    }
    mine |= volatileHere;
    calculateSet(mine, false, false);
    for (const CellKey &key : std::as_const(mine)) {
        m_stale.remove(key);
    }
}

void Workbook::calculateSet(const QSet<CellKey> &cells, bool withVolatile, bool withTables)
{
    m_condCache.clear();
    QSet<CellKey> seeds = cells;
    if (withVolatile) {
        seeds |= m_dependencies.volatileCells();
    }
    if (m_calc.iterate) {
        seeds |= m_cycleCells;
    }
    // Calculate Now works out what reads a volatile cell too.
    QSet<CellKey> dirty = withVolatile ? m_dependencies.dependentsOf(seeds) : seeds;
    dirty |= seeds;
    QSet<CellKey> spillChanged;
    evaluateDirty(dirty, &spillChanged);
    finishCalculation(std::move(spillChanged), withTables);
}

void Workbook::evaluateDirty(const QSet<CellKey> &dirty, QSet<CellKey> *spillChanged)
{
    QSet<CellKey> leftover;
    const QVector<CellKey> order = topoOrder(dirty, m_dependencies, &leftover);
    for (const CellKey &key : order) {
        evaluateCell(key, spillChanged);
        m_cycleCells.remove(key);
    }
    settleCycles(leftover, spillChanged);
}

void Workbook::finishCalculation(QSet<CellKey> spillChanged, bool withTables)
{
    // AGENT-NOTE (M66, D-075): the cells a pass spilled into or cleared seed
    // the next pass until nothing changes.
    constexpr int kMaxSpillRounds = 16;
    for (int round = 0; round < kMaxSpillRounds && !spillChanged.isEmpty(); ++round) {
        QSet<CellKey> next;
        recalcPass(spillChanged, false, &next);
        spillChanged = std::move(next);
    }
    const auto totals = rowVisibilityTotals(*this);
    QSet<CellKey> visibilityChanged;
    if (!totals.isEmpty()) {
        recalcPass(totals, true, &visibilityChanged);
    }
    if (!m_computingTables) {
        if (withTables) {
            recomputeDataTables();
            m_tablesStale = false;
        } else {
            for (qint32 s = 0; s < sheetCount() && !m_tablesStale; ++s) {
                m_tablesStale = !sheetAt(s).dataTables().isEmpty();
            }
        }
    }
}

void Workbook::evaluateCell(const CellKey &key, QSet<CellKey> *spillChanged)
{
    Sheet &sheet = sheetAt(key.sheet());
    Cell *cell = sheet.cellAt({key.row(), key.col()});
    if (cell == nullptr || !cell->ast) {
        return;
    }
    if (!m_stale.isEmpty()) {
        m_stale.remove(key);
    }
    EvalContext ctx{this, key.sheet(), {key.row(), key.col()}};
    const CellRange block = cell->arrayRange;
    if (!cell->dynamicArray && !block.isValid()) {
        // A formula Excel stored without the dynamic-array mark keeps its
        // implicit intersection (M69, D-078).
        ctx.mode = ArrayMode::Legacy;
        cell->value = evalNode(cell->ast, ctx);
    } else {
        // Dynamic arrays and legacy array formulas evaluate as arrays: a
        // function wanting one value is applied to each element (lifting).
        ctx.mode = ArrayMode::Dynamic;
        // AGENT-GUARD: hold the AST and never touch `cell` again here —
        // spilling inserts cells, which may rehash the sheet under it.
        const NodePtr ast = cell->ast;
        if (block.isValid()) {
            applyArrayBlock(key.sheet(), {key.row(), key.col()}, block, evalArg(ast, ctx), spillChanged);
        } else {
            applySpill(key.sheet(), {key.row(), key.col()}, evalArg(ast, ctx), spillChanged);
        }
    }
    if (!m_calc.fullPrecision) {
        roundToDisplayed(key);
    }
}

void Workbook::settleCycles(const QSet<CellKey> &leftover, QSet<CellKey> *spillChanged)
{
    if (leftover.isEmpty()) {
        return;
    }
    const QVector<CycleComponent> components = orderComponents(leftover, m_dependencies);
    for (const CycleComponent &component : components) {
        for (const CellKey &key : component.cells) {
            if (component.cyclic) {
                m_cycleCells.insert(key);
            } else {
                m_cycleCells.remove(key);
            }
        }
        if (!m_calc.iterate) {
            continue;
        }
        if (component.cyclic) {
            iterateComponent(component.cells, spillChanged);
        } else {
            // Reads a cycle: once, from the values it settled on.
            for (const CellKey &key : component.cells) {
                evaluateCell(key, spillChanged);
            }
        }
    }
    if (m_calc.iterate) {
        return;
    }
    // Iteration off: the cycle and everything that reads it is an error.
    for (const CellKey &key : leftover) {
        if (Cell *cell = sheetAt(key.sheet()).cellAt({key.row(), key.col()})) {
            cell->value = Err::Circular;
        }
        dropSpill(key, spillChanged);
    }
}

void Workbook::iterateComponent(QVector<CellKey> cells, QSet<CellKey> *spillChanged)
{
    const auto numeric = [](const Value &value, double *out) {
        if (const auto *number = std::get_if<double>(&value)) {
            *out = *number;
            return true;
        }
        if (isBlank(value)) {
            *out = 0;
            return true;
        }
        return false;
    };
    for (int sweep = 0; sweep < m_calc.iterateCount; ++sweep) {
        double biggest = 0;
        for (const CellKey &key : std::as_const(cells)) {
            const Cell *before = sheetAt(key.sheet()).cellAt({key.row(), key.col()});
            const Value old = before != nullptr ? before->value : Value();
            evaluateCell(key, spillChanged);
            const Cell *after = sheetAt(key.sheet()).cellAt({key.row(), key.col()});
            const Value now = after != nullptr ? after->value : Value();
            double a = 0;
            double b = 0;
            if (numeric(old, &a) && numeric(now, &b)) {
                biggest = qMax(biggest, std::abs(b - a));
            } else if (!(old == now)) {
                biggest = std::numeric_limits<double>::infinity();
            }
        }
        if (biggest <= m_calc.iterateDelta) {
            break;
        }
    }
}

QList<QList<CellKey>> Workbook::circularReferences() const
{
    QList<QList<CellKey>> out;
    if (m_cycleCells.isEmpty()) {
        return out;
    }
    const QVector<CycleComponent> components = orderComponents(m_cycleCells, m_dependencies);
    for (const CycleComponent &component : components) {
        if (component.cyclic) {
            out.append(QList<CellKey>(component.cells.cbegin(), component.cells.cend()));
        }
    }
    std::sort(out.begin(), out.end(), [](const QList<CellKey> &a, const QList<CellKey> &b) {
        return a.first().packed < b.first().packed;
    });
    return out;
}

void Workbook::roundToDisplayed(const CellKey &key)
{
    Sheet &sheet = sheetAt(key.sheet());
    const auto roundAt = [this, &sheet](const CellAddr &addr) {
        Cell *cell = sheet.cellAt(addr);
        auto *number = cell != nullptr ? std::get_if<double>(&cell->value) : nullptr;
        if (number == nullptr) {
            return;
        }
        if (const CellStyle *cellStyle = style(sheet.styleIdAt(addr)); cellStyle != nullptr) {
            *number = NumberFormat(cellStyle->numberFormat).roundedToDisplay(*number);
        }
    };
    roundAt({key.row(), key.col()});
    if (const auto spill = m_spills.constFind(key); spill != m_spills.constEnd() && !spill->blocked) {
        for (qint32 r = spill->extent.topLeft.row; r <= spill->extent.bottomRight.row; ++r) {
            for (qint32 c = spill->extent.topLeft.col; c <= spill->extent.bottomRight.col; ++c) {
                if (CellAddr{r, c} != CellAddr{key.row(), key.col()}) {
                    roundAt({r, c});
                }
            }
        }
    }
}

qsizetype Workbook::setPrecisionAsDisplayed(bool on)
{
    qsizetype changed = 0;
    m_calc.fullPrecision = !on;
    if (!on) {
        return 0;
    }
    // Constants first, permanently; then every formula is worked out again
    // from them (and rounded as it is written).
    QSet<CellKey> all;
    for (qint32 s = 0; s < sheetCount(); ++s) {
        Sheet &sheet = sheetAt(s);
        QList<quint64> keys = sheet.cells().keys();
        for (const quint64 packed : std::as_const(keys)) {
            const CellAddr addr{qint32(packed & 0xffffffffu), qint32(packed >> 32)};
            const Cell *cell = std::as_const(sheet).cellAt(addr);
            if (cell == nullptr) {
                continue;
            }
            if (cell->ast) {
                all.insert(CellKey(s, addr.row, addr.col));
                continue;
            }
            const auto *number = std::get_if<double>(&cell->value);
            const CellStyle *cellStyle = number != nullptr && !cell->isSpilled() ? style(sheet.styleIdAt(addr)) : nullptr;
            if (cellStyle == nullptr) {
                continue;
            }
            const double rounded = NumberFormat(cellStyle->numberFormat).roundedToDisplay(*number);
            if (rounded != *number) {
                // AGENT-GUARD: ensureCell, not cellAt(): the undo snapshot shares the cells' hash
                // (implicit sharing) and only a non-const access detaches it — cellAt()'s pointer
                // is const_cast from a constFind, so writing through it would change the snapshot's
                // copy too and Undo would keep the rounded number.
                sheet.ensureCell(addr).value = rounded;
                ++changed;
                all.insert(CellKey(s, addr.row, addr.col));
            }
        }
    }
    recalc(all);
    return changed;
}

} // namespace QindaOffice::Calc
