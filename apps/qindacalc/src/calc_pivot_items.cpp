// SPDX-License-Identifier: GPL-3.0-or-later
#include "spreadsheet_document.h"
#include "calc_undo.h"
#include "pivot_items.h"
#include "sheet.h"

namespace QindaOffice::Apps::QindaCalc {
using namespace CalcEng;

bool SpreadsheetDocument::finishPivotCacheEdit(const WorkbookSnapshot &before, bool done, const QString &text, const QString &error)
{
    if (done && before.pivotCaches == m_workbook.pivotCaches) return true;
    return finishPivotEdit(before, done, text, error);
}

bool SpreadsheetDocument::setPivotCalculatedItem(const PivotRef &ref, qint32 field, qint32 item,
                                                 const QString &name, const QString &formula)
{
    if (refusePivotOperation(ref, true)) return false;
    const auto before = takeSnapshot(m_workbook, m_activeSheet);
    QString error;
    const bool done = CalcEng::setPivotCalculatedItem(m_workbook, ref, field, item, name.trimmed(), formula, &error);
    return finishPivotCacheEdit(before, done, tr("Calculated Item"), error);
}

bool SpreadsheetDocument::removePivotCalculatedItem(const PivotRef &ref, qint32 field, qint32 item)
{
    if (refusePivotOperation(ref, true)) return false;
    const auto before = takeSnapshot(m_workbook, m_activeSheet);
    QString error;
    const bool done = CalcEng::removePivotCalculatedItem(m_workbook, ref, field, item, &error);
    return finishPivotCacheEdit(before, done, tr("Delete Calculated Item"), error);
}

bool SpreadsheetDocument::setPivotItemCellFormulas(const PivotRef &ref, const QList<QPair<CellAddr, QString>> &edits)
{
    if (edits.isEmpty() || refusePivotOperation(ref, true)) return false;
    QList<PivotItemRuleEdit> rules;
    for (const auto &[cell, formula] : edits) {
        const auto target = pivotItemCellRule(m_workbook, ref, cell);
        if (!target) {
            emit editRefused(tr("Select only calculated-item value cells. Subtotals, grand totals and labels cannot have their own formulas."));
            return false;
        }
        rules.append({target->scope, target->dataField, formula});
    }
    const auto before = takeSnapshot(m_workbook, m_activeSheet);
    QString error;
    const bool done = CalcEng::setPivotItemRules(m_workbook, ref, rules, &error);
    return finishPivotCacheEdit(before, done, tr("Calculated Item Cell Formulas"), error);
}

bool SpreadsheetDocument::tryPivotItemInput(const QList<QPair<CellAddr, QString>> &edits)
{
    if (edits.isEmpty()) return false;
    const auto ref = pivotAt(m_workbook, m_activeSheet, edits.first().first);
    if (!ref.isValid()) return false;
    for (const auto &[cell, input] : edits)
        if (!input.trimmed().startsWith(QLatin1Char('=')) || !pivotItemCellRule(m_workbook, ref, cell)) return false;
    if (editingSheets().size() > 1) emit editRefused(tr("Ungroup the sheets before entering calculated-item cell formulas."));
    else setPivotItemCellFormulas(ref, edits);
    return true;
}

bool SpreadsheetDocument::movePivotItemRule(const PivotRef &ref, qint32 from, qint32 to)
{
    if (refusePivotOperation(ref, true)) return false;
    const auto before = takeSnapshot(m_workbook, m_activeSheet);
    QString error;
    const bool done = CalcEng::movePivotItemRule(m_workbook, ref, from, to, &error);
    return finishPivotCacheEdit(before, done, tr("Calculated Item Solve Order"), error);
}

bool SpreadsheetDocument::listPivotFormulas(const PivotRef &ref)
{
    const auto *pivot = pivotOf(m_workbook, ref);
    const auto *found = pivot ? pivotCacheOf(m_workbook, pivot->cacheId) : nullptr;
    if (!found || !pivot->modelled || refuseStructureChange()) return false;
    const auto cache = *found;
    const auto before = takeSnapshot(m_workbook, m_activeSheet);
    const qint32 target = insertSheetBeforeActive();
    QString base = tr("Pivot formulas");
    for (auto &ch : base) if (QStringLiteral("[]:*?/\\").contains(ch)) ch = QLatin1Char('_');
    base = base.left(31);
    while (base.startsWith(QLatin1Char('\''))) base.remove(0, 1);
    while (base.endsWith(QLatin1Char('\''))) base.chop(1);
    if (base.isEmpty()) base = QStringLiteral("Pivot formulas");
    QString name = base;
    for (int number = 2; m_workbook.sheetIndex(name) >= 0; ++number) {
        const auto suffix = QString::number(number);
        name = base.left(31 - suffix.size()) + suffix;
    }
    m_workbook.renameSheetAt(target, name);
    QList<QStringList> rows{{tr("Type"), tr("Field / items"), tr("Value field"), tr("Formula"), tr("Solve order")}};
    for (const auto &field : cache.fields)
        if (!field.formula.isEmpty()) rows.append({tr("Calculated field"), field.name, field.name, field.formula, {}});
    for (qsizetype i = 0; i < cache.calculatedItems.size(); ++i) {
        const auto &rule = cache.calculatedItems.at(i);
        QStringList scope;
        for (const auto &part : rule.scope) {
            QStringList items;
            for (const qint32 item : part.items) items.append(pivotItemCaption(cache, part.field, item));
            scope.append(tr("%1: %2%3").arg(cache.fields.at(part.field).name, part.selected ? QString() : tr("not "), items.join(QStringLiteral(", "))));
        }
        rows.append({tr("Calculated item"), scope.join(QStringLiteral(" / ")),
            rule.dataField >= 0 ? cache.fields.at(rule.dataField).name : tr("All values"), rule.formula, QString::number(i + 1)});
    }
    CellStyle heading;
    heading.bold = true;
    const qint32 style = m_workbook.addStyle(heading);
    m_workbook.beginBatch();
    for (qsizetype r = 0; r < rows.size(); ++r)
        for (qsizetype c = 0; c < rows.at(r).size(); ++c) {
            const auto &text = rows.at(r).at(c);
            const Value value = c == 4 && r > 0 && !text.isEmpty() ? Value(text.toDouble()) : Value(text);
            m_workbook.setCellValue(target, {qint32(r), qint32(c)}, value);
            if (r == 0) m_workbook.sheetAt(target).setStyleIdAt({0, qint32(c)}, style);
        }
    m_workbook.endBatch();
    for (qint32 c = 0; c < 5; ++c) m_workbook.sheetAt(target).setColumnWidth(c, c == 3 ? 360 : c == 1 ? 260 : 150);
    finishPivotEdit(before, true, tr("List PivotTable Formulas"), {});
    emit structureChanged();
    return true;
}
} // namespace QindaOffice::Apps::QindaCalc
