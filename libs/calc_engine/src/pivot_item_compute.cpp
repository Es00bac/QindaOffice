// SPDX-License-Identifier: GPL-3.0-or-later
#include "pivot_item_compute.h"

#include "pivot_calculated.h"
#include "pivot_dates.h"
#include "pivot_item_formula.h"
#include "pivot_source_filters.h"

#include <QObject>
#include <algorithm>

namespace QindaOffice::Calc {
bool pivotItemFunctionAllowed(PivotFunction function)
{
    return std::find(kPivotItemFunctions.begin(), kPivotItemFunctions.end(), function) != kPivotItemFunctions.end();
}

QString pivotItemsProblem(const PivotCache &cache, const PivotTable &pivot)
{
    if (cache.calculatedItems.isEmpty()) return {};
    for (const auto &data : pivot.dataFields) {
        if (!pivotItemFunctionAllowed(data.function))
            return QObject::tr("Calculated items do not support Average, standard deviation or variance summaries.");
        if (pivot.rowFields.contains(data.field) || pivot.colFields.contains(data.field) || pivot.pageFields.contains(data.field))
            return QObject::tr("A field cannot be both an axis and a value field when the report has calculated items.");
    }
    for (const auto &field : pivot.fields) {
        if (!field.customSubtotals.isEmpty()) return QObject::tr("Remove custom subtotals before using calculated items.");
    }
    for (qsizetype f = 0; f < cache.fields.size(); ++f) {
        const auto &field = cache.fields.at(f);
        if (field.calculated.isEmpty()) continue;
        if (!field.database) return QObject::tr("A calculated item needs a source-data field.");
        if (field.grouped()) return QObject::tr("Ungroup the field before adding a calculated item.");
        if (pivot.pageFields.contains(qint32(f))) return QObject::tr("A field containing calculated items cannot be a report filter.");
        for (const qint32 member : field.records)
            if (field.calculated.contains(member))
                return QObject::tr("A source-data record cannot refer to a calculated item.");
        QHash<QString, qint32> names;
        for (const auto &value : field.items) ++names[toText(value).toCaseFolded()];
        for (const qint32 item : field.calculated) {
            if (item < 0 || item >= field.items.size()) return QObject::tr("A calculated item has an invalid cache member.");
            if (names.value(toText(field.items.at(item)).toCaseFolded()) > 1)
                return QObject::tr("A source item now has the same name as calculated item “%1”. Rename or remove the calculated item first.").arg(toText(field.items.at(item)));
        }
    }
    for (const auto &rule : cache.calculatedItems) {
        if (rule.dataField < -1 || rule.dataField >= cache.fields.size())
            return QObject::tr("The calculated-item value field is not available.");
        bool calculatedTarget = false;
        QSet<qint32> fields;
        for (const auto &scope : rule.scope) {
            if (scope.field < 0 || scope.field >= cache.fields.size() || fields.contains(scope.field) || scope.items.isEmpty())
                return QObject::tr("The calculated-item scope is not valid.");
            fields.insert(scope.field);
            const qsizetype itemCount = pivotDisplayItems(cache, scope.field).size();
            for (const qint32 item : scope.items) {
                if (item < 0 || item >= itemCount) return QObject::tr("The calculated-item scope refers to a missing item.");
                calculatedTarget = calculatedTarget || (scope.selected && cache.fields.at(scope.field).calculated.contains(item));
            }
        }
        if (!calculatedTarget) return QObject::tr("A calculated-item formula must name its calculated member.");
        const auto formula = compilePivotItemFormula(cache, rule.formula);
        if (!formula.isValid()) return formula.problem;
    }
    return {};
}

namespace {
bool pageAccepts(const PivotCache &cache, const PivotTable &pivot, qint32 record,
                 const QHash<qint32, QVector<qint32>> &pageRecords)
{
    for (const qint32 field : pivot.pageFields) {
        if (field < 0 || field >= cache.fields.size() || field >= pivot.fields.size()) continue;
        const auto &settings = pivot.fields.at(field);
        const qint32 item = pageRecords.value(field).value(record, -1);
        if (settings.multipleSelection ? settings.hidden.contains(item) : settings.pageItem >= 0 && settings.pageItem != item) return false;
    }
    return true;
}

class ItemSolver {
public:
    const PivotCache &cache;
    const PivotTable &pivot;
    QList<qint32> fields;
    QHash<qint32, qint32> positions;
    QHash<QVector<qint32>, QVector<PivotAcc>> source;
    QList<QList<qint32>> members;
    QList<PivotItemFormula> programs;
    QHash<QVector<qint32>, Value> memo;
    QSet<QVector<qint32>> evaluating;
    QString problem;
    const PivotResult *positionDomain = nullptr;
    PivotSourceFilterDomain selectors;

    ItemSolver(const PivotCache &input, const PivotTable &report, const PivotResult *domain)
        : cache(input), pivot(report), positionDomain(domain), selectors(preparePivotSourceFilters(input, report, report.sourceFilters))
    {
        for (const qint32 field : pivot.rowFields + pivot.colFields) {
            if (field < 0 || field >= cache.fields.size() || field >= pivot.fields.size() || positions.contains(field)) continue;
            positions.insert(field, qint32(fields.size()));
            fields.append(field);
            members.append(QList<qint32>{});
        }
        for (const auto &rule : cache.calculatedItems) programs.append(compilePivotItemFormula(cache, rule.formula));
    }

    void readSource()
    {
        QList<QVector<qint32>> records;
        for (const qint32 field : fields) records.append(pivotRecordItems(cache, field));
        QHash<qint32, QVector<qint32>> pageRecords;
        for (const qint32 field : pivot.pageFields) pageRecords.insert(field, pivotRecordItems(cache, field));
        QList<QSet<qint32>> seenMembers(fields.size());
        const bool calculatedFields = std::any_of(cache.fields.begin(), cache.fields.end(), [](const auto &f) { return !f.formula.isEmpty(); });
        QHash<QVector<qint32>, QVector<PivotAcc>> fieldSums;
        for (qint32 row = 0; row < cache.recordCount; ++row) {
            if (!selectors.sourceAllowed.value(row, true) || !pageAccepts(cache, pivot, row, pageRecords)) continue;
            QVector<qint32> coordinate;
            coordinate.reserve(fields.size());
            for (qsizetype f = 0; f < fields.size(); ++f) {
                const qint32 item = records.at(f).value(row, -1);
                coordinate.append(item);
                if (!seenMembers[f].contains(item)) { seenMembers[f].insert(item); members[f].append(item); }
            }
            auto &accs = source[coordinate];
            accs.resize(pivot.dataFields.size());
            for (qsizetype d = 0; d < pivot.dataFields.size(); ++d)
                accs[d].add(pivotRecordValue(cache, pivot.dataFields.at(d).field, row));
            if (calculatedFields) {
                auto &sums = fieldSums[coordinate];
                sums.resize(cache.fields.size());
                for (qsizetype f = 0; f < cache.fields.size(); ++f)
                    if (cache.fields.at(f).database) sums[f].add(pivotRecordValue(cache, qint32(f), row));
            }
        }
        for (const auto &[coordinate, sums] : fieldSums.asKeyValueRange()) {
            for (qsizetype d = 0; d < pivot.dataFields.size(); ++d) {
                const qint32 field = pivot.dataFields.at(d).field;
                if (field < 0 || field >= cache.fields.size() || cache.fields.at(field).formula.isEmpty()) continue;
                source[coordinate][d] = PivotAcc{};
                source[coordinate][d].add(pivotCalculatedValue(cache, field, sums));
            }
        }
        for (qsizetype f = 0; f < fields.size(); ++f) {
            auto calculated = cache.fields.at(fields.at(f)).calculated.values();
            std::sort(calculated.begin(), calculated.end());
            for (const qint32 item : calculated) if (!members[f].contains(item)) members[f].append(item);
        }
    }

    bool calculated(const QVector<qint32> &coordinate) const
    {
        for (qsizetype f = 0; f < fields.size(); ++f)
            if (cache.fields.at(fields.at(f)).calculated.contains(coordinate.at(f))) return true;
        return false;
    }

    QList<qint32> visibleOrder(qint32 field, const QVector<qint32> &coordinate) const
    {
        const auto &settings = pivot.fields.at(field);
        QList<qint32> order;
        const auto natural = pivotNaturalOrder(cache, field);
        const auto *domain = positionDomain ? positionDomain : pivot.result.get();
        if (!positionDomain && settings.sort == PivotSort::Manual) order = settings.order;
        else if (!positionDomain && settings.sortData < 0) {
            order = natural;
            if (settings.sort == PivotSort::Descending) std::reverse(order.begin(), order.end());
        } else if (domain) {
            // The report's currently displayed order is the positional
            // reference domain, including a value-sort inside its parent path.
            for (const auto *axis : {&domain->rows, &domain->cols}) {
                const qsizetype level = axis->fields.indexOf(field);
                if (level < 0) continue;
                QVector<qint32> parentPath;
                for (qsizetype i = 0; i < level; ++i)
                    parentPath.append(coordinate.value(positions.value(axis->fields.at(i), -1), -1));
                const qint32 parent = axis->byPath.value(parentPath, -1);
                if (parent >= 0 && parent < axis->nodes.size())
                    for (const qint32 child : axis->nodes.at(parent).children) order.append(axis->nodes.at(child).item);
            }
        }
        if (!positionDomain) {
            if (order.isEmpty()) order = settings.order;
            for (const qint32 item : natural) if (!order.contains(item)) order.append(item);
        }
        const auto items = pivotDisplayItems(cache, field);
        const auto hidden = selectors.hiddenAxisItems.value(field);
        order.removeIf([&](qint32 item) {
            if (item < 0 || item >= items.size() || settings.hidden.contains(item) || hidden.contains(item)) return true;
            for (const auto &filter : settings.filters) {
                if (filter.kind == PivotFilter::Kind::Label && !pivotLabelAccepts(filter, items.at(item), pivotItemCaption(cache, field, item))) return true;
                if (filter.kind == PivotFilter::Kind::Date && !pivotDateAccepts(filter, items.at(item))) return true;
            }
            return false;
        });
        return order;
    }

    bool applies(const PivotCalculatedItem &rule, const QVector<qint32> &coordinate, qint32 data) const
    {
        if (rule.dataField >= 0 && rule.dataField != pivot.dataFields.at(data).field) return false;
        for (const auto &scope : rule.scope) {
            const qint32 pos = positions.value(scope.field, -1);
            if (pos < 0 || scope.items.contains(coordinate.at(pos)) != scope.selected) return false;
        }
        return true;
    }

    Value solve(const QVector<qint32> &coordinate, qint32 data, size_t statistic)
    {
        if (!calculated(coordinate)) {
            const auto found = source.constFind(coordinate);
            return found == source.constEnd() ? Value(0.0) : pivotFinalize(found->at(data), kPivotItemFunctions.at(statistic));
        }
        QVector<qint32> key = coordinate;
        key.append(data);
        key.append(qint32(statistic));
        if (memo.contains(key)) return memo.value(key);
        if (evaluating.contains(key) || evaluating.size() >= 128) {
            problem = QObject::tr("The calculated-item formulas contain a circular reference.");
            return Err::Ref;
        }
        evaluating.insert(key);
        Value value = 0.0;
        for (qsizetype i = cache.calculatedItems.size(); i > 0; --i) {
            if (!applies(cache.calculatedItems.at(i - 1), coordinate, data)) continue;
            value = evaluatePivotItemFormula(programs.at(i - 1), [&](const PivotItemTuple &tuple) -> Value {
                auto replaced = coordinate;
                for (const auto &reference : tuple) {
                    const qint32 position = positions.value(reference.field, -1);
                    if (position < 0) return Err::Ref;
                    qint32 item = reference.item;
                    if (reference.kind != PivotItemReference::Kind::Named) {
                        const auto order = visibleOrder(reference.field, coordinate);
                        qint64 index = qint64(reference.item) - 1;
                        if (reference.kind == PivotItemReference::Kind::Relative) {
                            const qint32 current = qint32(order.indexOf(coordinate.at(position)));
                            if (current < 0) return Err::Ref;
                            index = qint64(current) + reference.item;
                        }
                        if (index < 0 || index >= order.size()) return Err::Ref;
                        item = order.at(index);
                    }
                    replaced[position] = item;
                }
                return solve(replaced, data, statistic);
            });
            break;
        }
        if (!isNumber(value) && !isErr(value)) value = 0.0;
        evaluating.remove(key);
        memo.insert(key, value);
        return value;
    }
};
}

PivotComputedItemRecords computePivotItemRecords(const PivotCache &cache, const PivotTable &pivot,
                                                  const PivotResult *positionDomain)
{
    PivotComputedItemRecords output;
    if (cache.calculatedItems.isEmpty()) return output;
    output.problem = pivotItemsProblem(cache, pivot);
    if (!output.problem.isEmpty()) return output;
    ItemSolver solver(cache, pivot, positionDomain);
    if (!solver.selectors.problem.isEmpty()) { output.problem = solver.selectors.problem; return output; }
    output.fields = solver.fields;
    if (solver.fields.isEmpty() || pivot.dataFields.isEmpty()) return output;
    if (std::none_of(solver.fields.begin(), solver.fields.end(), [&](qint32 field) { return !cache.fields.at(field).calculated.isEmpty(); })) return output;
    for (const auto &program : solver.programs)
        for (const auto &tuple : program.references)
            for (const auto &reference : tuple) output.positionReferences = output.positionReferences || reference.kind != PivotItemReference::Kind::Named;
    solver.readSource();
    qint64 combinations = qMax(qsizetype(1), pivot.dataFields.size());
    for (const auto &members : solver.members) {
        combinations *= members.size();
        if (combinations > 1000000) {
            output.problem = QObject::tr("The calculated items produce too many report combinations to materialize.");
            return output;
        }
    }
    if (combinations == 0) return output;
    QVector<qsizetype> cursor(solver.fields.size(), 0);
    for (;;) {
        QVector<qint32> coordinate;
        coordinate.reserve(solver.fields.size());
        for (qsizetype f = 0; f < solver.fields.size(); ++f) coordinate.append(solver.members.at(f).at(cursor.at(f)));
        if (solver.calculated(coordinate)) {
            PivotComputedItemRecord record;
            record.items = coordinate;
            record.values.resize(pivot.dataFields.size());
            for (qint32 data = 0; data < pivot.dataFields.size(); ++data)
                for (size_t statistic = 0; statistic < kPivotItemFunctions.size(); ++statistic)
                    record.values[data][statistic] = solver.solve(coordinate, data, statistic);
            output.records.append(record);
        }
        if (!solver.problem.isEmpty()) break;
        qsizetype f = cursor.size();
        while (f > 0) {
            --f;
            if (++cursor[f] < solver.members.at(f).size()) break;
            cursor[f] = 0;
        }
        if (f == 0 && cursor.first() == 0) break;
    }
    output.problem = solver.problem;
    return output;
}

PivotItemValues combinePivotItemTotals(const PivotAcc &source, const PivotItemAccumulators &calculated)
{
    PivotItemValues values;
    for (size_t i = 0; i < kPivotItemFunctions.size(); ++i) {
        const auto function = kPivotItemFunctions.at(i);
        const auto &extra = calculated.at(i);
        Value base = pivotFinalize(source, function);
        if (isErr(base) || extra.hasError) { values[i] = isErr(base) ? base : Value(extra.error); continue; }
        const double original = std::get<double>(base);
        switch (function) {
        case PivotFunction::Sum: case PivotFunction::Count: case PivotFunction::CountNums:
            values[i] = original + extra.sum;
            break;
        case PivotFunction::Min: values[i] = source.nums == 0 ? extra.min : extra.nums == 0 ? original : qMin(original, extra.min); break;
        case PivotFunction::Max: values[i] = source.nums == 0 ? extra.max : extra.nums == 0 ? original : qMax(original, extra.max); break;
        case PivotFunction::Product: values[i] = extra.nums == 0 ? original : source.nums == 0 ? extra.product : original * extra.product; break;
        default: values[i] = Err::Value; break;
        }
    }
    return values;
}
} // namespace QindaOffice::Calc
