// SPDX-License-Identifier: GPL-3.0-or-later
#include "pivot_items.h"
#include "selector_remap.h"

#include "pivot_cache.h"
#include "pivot_compute.h"
#include "pivot_edit_internal.h"
#include "pivot_item_formula.h"
#include "sheet.h"
#include "workbook.h"

#include <QObject>
#include <algorithm>

namespace QindaOffice::Calc {
namespace {
bool fail(QString *error, const QString &message)
{
    if (error) *error = message;
    return false;
}

bool overlaps(const CellRange &a, const CellRange &b)
{
    return a.isValid() && b.isValid() && a.topLeft.row <= b.bottomRight.row && a.bottomRight.row >= b.topLeft.row
        && a.topLeft.col <= b.bottomRight.col && a.bottomRight.col >= b.topLeft.col;
}

bool commitCache(Workbook &book, const PivotCache &mappingBase, const PivotCache &changed, QString *error)
{
    const auto *original = pivotCacheOf(book, changed.id);
    if (original && *original == changed) return true;
    SelectorRemap selectors;
    if (original && !prepareSelectorRemap(book, *original, mappingBase, changed, false, &selectors, error)) return false;
    QList<PivotInternal::Prepared> prepared;
    for (const auto &ref : PivotInternal::pivotsOfCache(book, changed.id)) {
        auto pivot = pivotRemap(*pivotOf(book, ref), mappingBase, changed);
        pivotNormalize(pivot, changed);
        remapSelectorFilters(pivot, changed, selectors);
        const auto next = PivotInternal::prepare(book, ref, pivot, changed, false, error);
        if (!next) return false;
        for (const auto &other : prepared) {
            if (ref.sheet == other.ref.sheet && overlaps(next->render->extent, other.render->extent))
                return fail(error, QObject::tr("The calculated items would make connected PivotTables overlap."));
        }
        prepared.append(*next);
    }
    auto *cache = PivotInternal::mutableCache(book, changed.id);
    if (!cache) return false;
    book.beginBatch();
    *cache = changed;
    commitSelectorRemap(book, selectors);
    for (const auto &one : prepared) PivotInternal::commit(book, one);
    book.endBatch();
    return true;
}

const PivotCache *sourceCache(const Workbook &book, const PivotRef &ref)
{
    const auto *pivot = pivotOf(book, ref);
    const auto *cache = pivot ? pivotCacheOf(book, pivot->cacheId) : nullptr;
    return pivot && pivot->modelled && cache && cache->modelled ? cache : nullptr;
}

bool calculatedTarget(const PivotCache &cache, qint32 field, qint32 item)
{
    return field >= 0 && field < cache.fields.size() && item >= 0 && item < cache.fields.at(field).items.size()
        && cache.fields.at(field).calculated.contains(item);
}

QList<PivotItemScope> normalizedScope(QList<PivotItemScope> scope)
{
    for (auto &one : scope) {
        std::sort(one.items.begin(), one.items.end());
        one.items.erase(std::unique(one.items.begin(), one.items.end()), one.items.end());
    }
    std::sort(scope.begin(), scope.end(), [](const auto &a, const auto &b) { return a.field < b.field; });
    return scope;
}
}

bool setPivotCalculatedItem(Workbook &book, const PivotRef &ref, qint32 field, qint32 item,
                            const QString &name, const QString &formula, QString *error)
{
    const auto *original = sourceCache(book, ref);
    const auto *pivot = pivotOf(book, ref);
    if (!original || field < 0 || field >= original->fields.size() || (item >= 0 && !calculatedTarget(*original, field, item)))
        return fail(error, QObject::tr("Choose a source field and a calculated item to edit."));
    if (!pivot->rowFields.contains(field) && !pivot->colFields.contains(field))
        return fail(error, QObject::tr("Place the field on Rows or Columns before adding a calculated item."));
    if (name.trimmed().isEmpty() || name.size() > 255 || formula.trimmed().isEmpty())
        return fail(error, QObject::tr("Enter an item name (at most 255 characters) and a formula."));
    for (qsizetype i = 0; i < original->fields.at(field).items.size(); ++i) {
        if (i != item && pivotItemCaption(*original, field, qint32(i)).compare(name, Qt::CaseInsensitive) == 0)
            return fail(error, QObject::tr("An item in this field already has that name."));
    }
    PivotCache mappingBase = *original;
    PivotCache changed = *original;
    auto &target = changed.fields[field];
    if (item < 0) {
        item = qint32(target.items.size());
        target.items.append(name);
        target.calculated.insert(item);
    } else {
        if (toText(target.items.at(item)) != name) {
            for (auto &rule : changed.calculatedItems)
                rule.formula = rewritePivotItemFormula(*original, rule.formula, field, item, name);
            mappingBase.fields[field].items[item] = name; // retain hidden/manual-order identity through rename
        }
        target.items[item] = name;
    }
    const QList<PivotItemScope> scope{{field, {item}, true}};
    qsizetype rule = -1;
    for (qsizetype i = 0; i < changed.calculatedItems.size(); ++i)
        if (changed.calculatedItems.at(i).dataField < 0 && changed.calculatedItems.at(i).scope == scope) rule = i;
    if (rule < 0) changed.calculatedItems.append({-1, formula.trimmed(), scope, {}});
    else changed.calculatedItems[rule].formula = formula.trimmed();
    return commitCache(book, mappingBase, changed, error);
}

bool removePivotCalculatedItem(Workbook &book, const PivotRef &ref, qint32 field, qint32 item, QString *error)
{
    const auto *original = sourceCache(book, ref);
    if (!original || !calculatedTarget(*original, field, item)) return fail(error, QObject::tr("Choose a calculated item to remove."));
    PivotCache changed = *original;
    auto &target = changed.fields[field];
    target.items.removeAt(item);
    QSet<qint32> calculated;
    for (const qint32 old : target.calculated) if (old != item) calculated.insert(old > item ? old - 1 : old);
    target.calculated = calculated;
    for (auto &record : target.records) if (record > item) --record;
    QList<PivotCalculatedItem> kept;
    for (auto rule : changed.calculatedItems) {
        bool empty = false;
        QList<PivotItemScope> scope;
        for (auto one : rule.scope) {
            if (one.field == field) {
                one.items.removeAll(item);
                if (one.items.isEmpty()) { if (one.selected) empty = true; continue; }
                for (auto &member : one.items) if (member > item) --member;
            }
            scope.append(one);
        }
        if (empty) continue;
        rule.scope = scope;
        bool hasTarget = false;
        for (const auto &one : scope)
            if (one.selected) for (const qint32 member : one.items) hasTarget = hasTarget || calculatedTarget(changed, one.field, member);
        if (!hasTarget) continue;
        rule.formula = rewritePivotItemFormula(*original, rule.formula, field, item, std::nullopt);
        kept.append(rule);
    }
    changed.calculatedItems = kept;
    return commitCache(book, *original, changed, error);
}

bool setPivotItemRule(Workbook &book, const PivotRef &ref, const QList<PivotItemScope> &scope,
                      qint32 dataField, const QString &formula, QString *error)
{
    if (formula.trimmed().isEmpty() && dataField < 0 && scope.size() == 1 && scope.first().items.size() == 1)
        return removePivotCalculatedItem(book, ref, scope.first().field, scope.first().items.first(), error);
    return setPivotItemRules(book, ref, {{scope, dataField, formula}}, error);
}

bool setPivotItemRules(Workbook &book, const PivotRef &ref, const QList<PivotItemRuleEdit> &edits, QString *error)
{
    const auto *original = sourceCache(book, ref);
    if (!original || edits.isEmpty()) return false;
    PivotCache changed = *original;
    for (const auto &edit : edits) {
        const auto normalized = normalizedScope(edit.scope);
        qsizetype rule = -1;
        for (qsizetype i = 0; i < changed.calculatedItems.size(); ++i)
            if (changed.calculatedItems.at(i).dataField == edit.dataField && normalizedScope(changed.calculatedItems.at(i).scope) == normalized) rule = i;
        if (edit.formula.trimmed().isEmpty()) {
            if (rule < 0) continue;
            if (edit.dataField < 0 && normalized.size() == 1 && normalized.first().items.size() == 1)
                return fail(error, QObject::tr("Use Delete Calculated Item to remove its default formula."));
            changed.calculatedItems.removeAt(rule);
        } else if (rule < 0) changed.calculatedItems.append({edit.dataField, edit.formula.trimmed(), normalized, {}});
        else changed.calculatedItems[rule].formula = edit.formula.trimmed();
    }
    if (changed == *original) return true;
    return commitCache(book, *original, changed, error);
}

bool movePivotItemRule(Workbook &book, const PivotRef &ref, qint32 from, qint32 to, QString *error)
{
    const auto *original = sourceCache(book, ref);
    if (!original || from < 0 || to < 0 || from >= original->calculatedItems.size() || to >= original->calculatedItems.size() || from == to) return false;
    PivotCache changed = *original;
    changed.calculatedItems.move(from, to);
    return commitCache(book, *original, changed, error);
}

std::optional<PivotItemCellRule> pivotItemCellRule(const Workbook &book, const PivotRef &ref, const CellAddr &cell)
{
    const auto *cache = sourceCache(book, ref);
    const auto *pivot = pivotOf(book, ref);
    if (!cache || !pivot->render || !pivot->result || pivot->render->empty) return {};
    const auto &render = *pivot->render;
    const auto &result = *pivot->result;
    const qint32 row = cell.row - render.body.topLeft.row - render.firstDataRow;
    const qint32 col = cell.col - render.body.topLeft.col - render.firstDataCol;
    if (row < 0 || row >= render.rowLines.size() || col < 0 || col >= render.colLines.size()) return {};
    const auto &rowLine = render.rowLines.at(row);
    const auto &colLine = render.colLines.at(col);
    if (!rowLine.hasValues || !colLine.hasValues
        || (!result.rows.fields.isEmpty() && rowLine.type != PivotLine::Type::Data)
        || (!result.cols.fields.isEmpty() && colLine.type != PivotLine::Type::Data)) return {};
    PivotItemCellRule selection;
    QHash<qint32, qint32> coordinates;
    bool calculated = false;
    for (const auto &[axis, line] : {QPair{&result.rows, &rowLine}, QPair{&result.cols, &colLine}}) {
        if (line->node < 0 || line->node >= axis->nodes.size()) return {};
        const auto &path = axis->nodes.at(line->node).path;
        if (path.size() != axis->fields.size()) return {};
        for (qsizetype f = 0; f < path.size(); ++f) {
            const qint32 field = axis->fields.at(f);
            const qint32 item = path.at(f);
            selection.scope.append({field, {item}, true});
            coordinates.insert(field, item);
            calculated = calculated || calculatedTarget(*cache, field, item);
        }
    }
    if (!calculated) return {};
    qint32 data = rowLine.dataIndex >= 0 ? rowLine.dataIndex : colLine.dataIndex;
    if (data < 0 && pivot->dataFields.size() == 1) data = 0;
    if (data < 0 || data >= pivot->dataFields.size()) return {};
    selection.dataField = pivot->dataFields.at(data).field;
    selection.scope = normalizedScope(selection.scope);
    for (qsizetype i = cache->calculatedItems.size(); i > 0; --i) {
        const auto &rule = cache->calculatedItems.at(i - 1);
        if (rule.dataField >= 0 && rule.dataField != selection.dataField) continue;
        bool matches = true;
        for (const auto &scope : rule.scope)
            matches = matches && coordinates.contains(scope.field) && scope.items.contains(coordinates.value(scope.field)) == scope.selected;
        if (matches) {
            selection.ruleIndex = qint32(i - 1);
            selection.formula = rule.formula;
            break;
        }
    }
    return selection;
}
} // namespace QindaOffice::Calc
