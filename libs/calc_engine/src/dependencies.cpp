// SPDX-License-Identifier: GPL-3.0-or-later
#include "dependencies.h"

#include <algorithm>

namespace QindaOffice::Calc {

namespace {
constexpr qint32 kBandRows = 256;
}

bool targetCovers(const DepTarget &target, const CellKey &key)
{
    return target.sheet == key.sheet() && target.range.contains({key.row(), key.col()});
}

qint64 DependencyGraph::bandKey(qint32 sheet, qint32 bandRow)
{
    return (qint64(quint64(quint16(sheet))) << 48) | (qint64(quint64(quint32(bandRow))) << 24);
}

void DependencyGraph::updateCell(const CellKey &cell, const QVector<DepTarget> &targets)
{
    removeCell(cell);
    m_targets.insert(cell, targets);
    QSet<qint64> bands;
    for (const DepTarget &target : targets) {
        if (!target.range.isValid()) {
            continue;
        }
        const qint32 firstBand = target.range.topLeft.row / kBandRows;
        const qint32 lastBand = target.range.bottomRight.row / kBandRows;
        for (qint32 b = firstBand; b <= lastBand; ++b) {
            bands.insert(bandKey(target.sheet, b));
        }
        if (target.range.cellCount() == 1) {
            const CellKey dep(target.sheet, target.range.topLeft.row, target.range.topLeft.col);
            m_dependents[dep].insert(cell);
        }
    }
    m_cellBands.insert(cell, bands);
    for (const qint64 band : bands) {
        m_bandDependents[band].insert(cell);
    }
}

void DependencyGraph::removeCell(const CellKey &cell)
{
    const auto targetsIt = m_targets.find(cell);
    if (targetsIt != m_targets.end()) {
        for (const DepTarget &target : targetsIt.value()) {
            if (target.range.isValid() && target.range.cellCount() == 1) {
                const CellKey dep(target.sheet, target.range.topLeft.row,
                                  target.range.topLeft.col);
                auto it = m_dependents.find(dep);
                if (it != m_dependents.end()) {
                    it->remove(cell);
                    if (it->isEmpty()) {
                        m_dependents.erase(it);
                    }
                }
            }
        }
        m_targets.erase(targetsIt);
    }
    const auto bandsIt = m_cellBands.find(cell);
    if (bandsIt != m_cellBands.end()) {
        for (const qint64 band : bandsIt.value()) {
            auto it = m_bandDependents.find(band);
            if (it != m_bandDependents.end()) {
                it->remove(cell);
                if (it->isEmpty()) {
                    m_bandDependents.erase(it);
                }
            }
        }
        m_cellBands.erase(bandsIt);
    }
    m_volatile.remove(cell);
}

void DependencyGraph::clear()
{
    m_dependents.clear();
    m_targets.clear();
    m_bandDependents.clear();
    m_cellBands.clear();
    m_volatile.clear();
}

qint64 DependencyGraph::bandOf(const CellKey &cell)
{
    return bandKey(cell.sheet(), cell.row() / kBandRows);
}

const QSet<CellKey> *DependencyGraph::bandDependents(qint64 band) const
{
    const auto it = m_bandDependents.constFind(band);
    return it != m_bandDependents.constEnd() ? &it.value() : nullptr;
}

const QVector<DepTarget> *DependencyGraph::targetsFor(const CellKey &cell) const
{
    const auto it = m_targets.constFind(cell);
    return it != m_targets.constEnd() ? &it.value() : nullptr;
}

QSet<CellKey> DependencyGraph::directDependentsOf(const CellKey &cell) const
{
    QSet<CellKey> out;
    const auto it = m_dependents.constFind(cell);
    if (it != m_dependents.constEnd()) {
        out |= it.value();
    }
    const qint32 band = cell.row() / kBandRows;
    const auto bandIt = m_bandDependents.constFind(bandKey(cell.sheet(), band));
    if (bandIt != m_bandDependents.constEnd()) {
        out |= bandIt.value();
    }
    return out;
}

QVector<DepTarget> DependencyGraph::targetsOf(const CellKey &cell) const
{
    return m_targets.value(cell);
}

QSet<CellKey> DependencyGraph::dependentsOf(const QSet<CellKey> &edited) const
{
    QSet<CellKey> closure = edited;
    QVector<CellKey> frontier(edited.constBegin(), edited.constEnd());
    while (!frontier.isEmpty()) {
        QVector<CellKey> next;
        for (const CellKey &cell : frontier) {
            // The band index is a superset of the single-cell map, so one
            // borrowed set covers both — and nothing is allocated per cell.
            const QSet<CellKey> *deps = bandDependents(bandOf(cell));
            if (deps == nullptr) {
                continue;
            }
            for (const CellKey &dep : *deps) {
                if (!closure.contains(dep)) {
                    closure.insert(dep);
                    next.append(dep);
                }
            }
        }
        frontier = std::move(next);
    }
    return closure;
}

void DependencyGraph::addVolatile(const CellKey &cell)
{
    m_volatile.insert(cell);
}

void DependencyGraph::removeVolatile(const CellKey &cell)
{
    m_volatile.remove(cell);
}

QVector<CellKey> topoOrder(const QSet<CellKey> &dirty, const DependencyGraph &graph,
                           QSet<CellKey> *cycles)
{
    // Build exact edges: for each dirty cell, its dependents refine to those
    // whose recorded targets actually cover it.
    QHash<CellKey, int> indegree;
    QMultiHash<CellKey, CellKey> edges;
    // Group the dirty cells by band first, so a band's candidate set and
    // each candidate's target list are looked up once for the whole band
    // rather than once per cell in it.
    QHash<qint64, QVector<CellKey>> dirtyByBand;
    for (const CellKey &cell : dirty) {
        dirtyByBand[DependencyGraph::bandOf(cell)].append(cell);
    }
    for (auto it = dirtyByBand.constBegin(); it != dirtyByBand.constEnd(); ++it) {
        const QSet<CellKey> *candidates = graph.bandDependents(it.key());
        if (candidates == nullptr) {
            continue;
        }
        for (const CellKey &candidate : *candidates) {
            if (!dirty.contains(candidate)) {
                continue;
            }
            const QVector<DepTarget> *targets = graph.targetsFor(candidate);
            if (targets == nullptr) {
                continue;
            }
            for (const CellKey &cell : it.value()) {
                const bool covers = std::any_of(targets->cbegin(), targets->cend(),
                                                [&cell](const DepTarget &t) {
                                                    return targetCovers(t, cell);
                                                });
                if (covers) {
                    edges.insert(cell, candidate);
                    indegree[candidate] += 1;
                }
            }
        }
    }
    QVector<CellKey> queue;
    for (const CellKey &cell : dirty) {
        if (indegree.value(cell) == 0) {
            queue.append(cell);
        }
    }
    QVector<CellKey> order;
    order.reserve(dirty.size());
    while (!queue.isEmpty()) {
        const CellKey cell = queue.takeLast();
        order.append(cell);
        const auto range = edges.equal_range(cell);
        for (auto it = range.first; it != range.second; ++it) {
            const CellKey dependent = it.value();
            if (--indegree[dependent] == 0) {
                queue.append(dependent);
            }
        }
    }
    if (cycles != nullptr) {
        cycles->clear();
        if (order.size() != dirty.size()) {
            for (const CellKey &cell : dirty) {
                if (indegree.value(cell) > 0) {
                    cycles->insert(cell);
                }
            }
        }
    }
    return order;
}

QVector<CycleComponent> orderComponents(const QSet<CellKey> &nodes, const DependencyGraph &graph)
{
    // dependency -> dependent edges among `nodes`.
    QHash<CellKey, QVector<CellKey>> readers;
    QHash<qint64, QVector<CellKey>> byBand;
    for (const CellKey &cell : nodes) {
        byBand[DependencyGraph::bandOf(cell)].append(cell);
    }
    for (auto band = byBand.constBegin(); band != byBand.constEnd(); ++band) {
        const QSet<CellKey> *candidates = graph.bandDependents(band.key());
        if (candidates == nullptr) {
            continue;
        }
        for (const CellKey &candidate : *candidates) {
            const QVector<DepTarget> *targets = nodes.contains(candidate) ? graph.targetsFor(candidate) : nullptr;
            if (targets == nullptr) {
                continue;
            }
            for (const CellKey &cell : band.value()) {
                if (std::any_of(targets->cbegin(), targets->cend(),
                                [&cell](const DepTarget &t) { return targetCovers(t, cell); })) {
                    readers[cell].append(candidate);
                }
            }
        }
    }
    // Tarjan's algorithm, iteratively (a chain of a hundred thousand
    // dependents must not recurse). A component is closed after everything
    // it reaches, so the components come out downstream first.
    QVector<CellKey> roots(nodes.constBegin(), nodes.constEnd());
    std::sort(roots.begin(), roots.end(), [](const CellKey &a, const CellKey &b) { return a.packed < b.packed; });
    QHash<CellKey, int> order;
    QHash<CellKey, int> low;
    QSet<CellKey> onStack;
    QVector<CellKey> stack;
    QVector<CycleComponent> out;
    int counter = 0;
    struct Frame {
        CellKey cell;
        qsizetype next = 0;
    };
    for (const CellKey &root : std::as_const(roots)) {
        if (order.contains(root)) {
            continue;
        }
        QVector<Frame> calls{{root, 0}};
        order.insert(root, counter);
        low.insert(root, counter++);
        stack.append(root);
        onStack.insert(root);
        while (!calls.isEmpty()) {
            Frame &frame = calls.last();
            const QVector<CellKey> next = readers.value(frame.cell);
            if (frame.next < next.size()) {
                const CellKey reader = next.at(frame.next++);
                if (!order.contains(reader)) {
                    order.insert(reader, counter);
                    low.insert(reader, counter++);
                    stack.append(reader);
                    onStack.insert(reader);
                    calls.append({reader, 0});
                } else if (onStack.contains(reader)) {
                    low[frame.cell] = qMin(low.value(frame.cell), order.value(reader));
                }
                continue;
            }
            const CellKey done = frame.cell;
            calls.removeLast();
            if (!calls.isEmpty()) {
                low[calls.last().cell] = qMin(low.value(calls.last().cell), low.value(done));
            }
            if (low.value(done) != order.value(done)) {
                continue;
            }
            CycleComponent component;
            for (;;) {
                const CellKey member = stack.takeLast();
                onStack.remove(member);
                component.cells.append(member);
                if (member == done) {
                    break;
                }
            }
            std::sort(component.cells.begin(), component.cells.end(),
                      [](const CellKey &a, const CellKey &b) { return a.packed < b.packed; });
            component.cyclic = component.cells.size() > 1 || readers.value(done).contains(done);
            out.append(std::move(component));
        }
    }
    std::reverse(out.begin(), out.end()); // upstream first
    return out;
}

} // namespace QindaOffice::Calc
