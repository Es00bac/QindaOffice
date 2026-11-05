// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_host.h"
#include "calc_charts.h"
#include "pivot_items.h"
#include "spreadsheet_item.h"

namespace QindaOffice::Apps::QindaCalc {
using namespace CalcEng;
namespace {
QString quoted(QString text)
{
    text.replace(QLatin1Char('\''), QStringLiteral("''"));
    return QLatin1Char('\'') + text + QLatin1Char('\'');
}

QList<CellAddr> valueCells(const Workbook &book, const PivotRef &ref, qint32 sheet, const QList<CellRange> &areas)
{
    const auto *pivot = pivotOf(book, ref);
    if (!pivot || ref.sheet != sheet) return {};
    QList<CellAddr> cells;
    QSet<quint64> seen;
    for (const auto &area : areas) {
        if (!area.isValid() || !pivot->extent.contains(area.topLeft) || !pivot->extent.contains(area.bottomRight)
            || area.cellCount() > 1000000) return {};
        for (qint32 r = area.topLeft.row; r <= area.bottomRight.row; ++r)
            for (qint32 c = area.topLeft.col; c <= area.bottomRight.col; ++c) {
                const CellAddr cell{r, c};
                if (!pivotItemCellRule(book, ref, cell)) return {};
                const quint64 key = (quint64(quint32(r)) << 32) | quint32(c);
                if (!seen.contains(key)) { seen.insert(key); cells.append(cell); }
            }
    }
    return cells;
}

QString scopeCaption(const PivotCache &cache, const PivotCalculatedItem &rule)
{
    QStringList pieces;
    for (const auto &scope : rule.scope) {
        QStringList items;
        for (const qint32 item : scope.items) items.append(pivotItemCaption(cache, scope.field, item));
        pieces.append(QObject::tr("%1: %2%3").arg(cache.fields.at(scope.field).name,
            scope.selected ? QString() : QObject::tr("not "), items.join(QStringLiteral(", "))));
    }
    return pieces.join(QStringLiteral(" / "));
}
}

QVariantList CalcHost::pivotItemFields() const
{
    QVariantList fields;
    const auto &book = *m_document->workbook();
    const auto *pivot = pivotOf(book, currentPivot());
    const auto *cache = pivot ? pivotCacheOf(book, pivot->cacheId) : nullptr;
    if (!cache || !pivot->modelled) return fields;
    QSet<qint32> seen;
    for (const qint32 field : pivot->rowFields + pivot->colFields) {
        if (field < 0 || field >= cache->fields.size() || seen.contains(field)) continue;
        seen.insert(field);
        const auto &source = cache->fields.at(field);
        if (!source.database || source.grouped()) continue;
        QVariantList items;
        for (const qint32 item : pivot->fields.at(field).order) {
            if (item < 0 || item >= source.items.size()) continue;
            QString formula;
            if (source.calculated.contains(item)) {
                for (const auto &rule : cache->calculatedItems)
                    if (rule.dataField < 0 && rule.scope.size() == 1 && rule.scope.first().field == field
                        && rule.scope.first().selected && rule.scope.first().items.size() == 1
                        && rule.scope.first().items.first() == item) formula = rule.formula;
            }
            const auto name = pivotItemCaption(*cache, field, item);
            items.append(QVariantMap{{QStringLiteral("index"), item}, {QStringLiteral("name"), name},
                {QStringLiteral("calculated"), source.calculated.contains(item)}, {QStringLiteral("formula"), formula},
                {QStringLiteral("reference"), quoted(source.name) + QLatin1Char('[') + quoted(name) + QLatin1Char(']')}});
        }
        fields.append(QVariantMap{{QStringLiteral("index"), field}, {QStringLiteral("name"), source.name}, {QStringLiteral("items"), items}});
    }
    return fields;
}

QVariantList CalcHost::pivotItemRules() const
{
    QVariantList rows;
    const auto &book = *m_document->workbook();
    const auto *pivot = pivotOf(book, currentPivot());
    const auto *cache = pivot ? pivotCacheOf(book, pivot->cacheId) : nullptr;
    if (!cache || !pivot->modelled) return rows;
    for (qsizetype i = 0; i < cache->calculatedItems.size(); ++i) {
        const auto &rule = cache->calculatedItems.at(i);
        const auto scope = scopeCaption(*cache, rule);
        const auto value = rule.dataField >= 0 ? cache->fields.at(rule.dataField).name : tr("All values");
        rows.append(QVariantMap{{QStringLiteral("index"), int(i)}, {QStringLiteral("scope"), scope},
            {QStringLiteral("value"), value}, {QStringLiteral("formula"), rule.formula},
            {QStringLiteral("label"), tr("%1. %2 (%3)").arg(i + 1).arg(scope, value)}});
    }
    return rows;
}

QVariantMap CalcHost::pivotItemSelection() const
{
    QVariantMap selection{{QStringLiteral("field"), pivotFieldAtCursor()}, {QStringLiteral("item"), -1},
        {QStringLiteral("count"), 0}, {QStringLiteral("formula"), QString()}};
    const auto &book = *m_document->workbook();
    const auto ref = currentPivot();
    const auto *pivot = pivotOf(book, ref);
    const auto *cache = pivot ? pivotCacheOf(book, pivot->cacheId) : nullptr;
    if (!cache || !pivot->modelled || !m_grid || (m_charts && m_charts->current() >= 0)) return selection;
    const auto cells = valueCells(book, ref, m_document->activeSheet(), m_grid->selectionAreas());
    selection.insert(QStringLiteral("count"), cells.size());
    if (!cells.isEmpty()) {
        const auto rule = pivotItemCellRule(book, ref, cells.first());
        selection.insert(QStringLiteral("formula"), rule->formula);
        for (const auto &scope : rule->scope) {
            const qint32 item = scope.items.first();
            if (cache->fields.at(scope.field).calculated.contains(item)) {
                selection.insert(QStringLiteral("field"), scope.field);
                selection.insert(QStringLiteral("item"), item);
                break;
            }
        }
    } else {
        const auto info = pivotCellInfo(book, ref, cursor());
        if (info.label && info.field >= 0 && info.field < cache->fields.size()
            && cache->fields.at(info.field).calculated.contains(info.item)) selection.insert(QStringLiteral("item"), info.item);
    }
    return selection;
}

QString CalcHost::runPivotItemCommand(const std::function<bool()> &operation)
{
    const auto edited = currentPivot();
    QString error;
    const auto listener = connect(m_document, &SpreadsheetDocument::editRefused, this, [&](const QString &message) { error = message; });
    const bool done = operation();
    disconnect(listener);
    if (done && m_grid && edited.sheet == m_document->activeSheet() && (!m_charts || m_charts->current() < 0)) {
        const auto &book = *m_document->workbook();
        if (const auto *pivot = pivotOf(book, edited); pivot && pivotAt(book, edited.sheet, cursor()) != edited)
            m_grid->setCursorCell(pivot->location);
    }
    refreshGrid();
    syncFromCursor();
    emit pivotChanged();
    return done ? QString() : error.isEmpty() ? tr("The calculated item could not be changed.") : error;
}

QString CalcHost::applyPivotCalculatedItem(int field, int item, const QString &name, const QString &formula)
{
    const auto ref = currentPivot();
    return runPivotItemCommand([&] { return m_document->setPivotCalculatedItem(ref, field, item, name, formula); });
}
QString CalcHost::deletePivotCalculatedItem(int field, int item)
{
    const auto ref = currentPivot();
    return runPivotItemCommand([&] { return m_document->removePivotCalculatedItem(ref, field, item); });
}
QString CalcHost::applyPivotItemCellFormula(const QString &formula)
{
    const auto ref = currentPivot();
    if (!m_grid || (m_charts && m_charts->current() >= 0)) return tr("Select calculated-item value cells first.");
    const auto cells = valueCells(*m_document->workbook(), ref, m_document->activeSheet(), m_grid->selectionAreas());
    if (cells.isEmpty()) return tr("Select only calculated-item value cells, without labels or totals.");
    QList<QPair<CellAddr, QString>> edits;
    for (const auto &cell : cells) edits.append({cell, formula});
    return runPivotItemCommand([&] { return m_document->setPivotItemCellFormulas(ref, edits); });
}
QString CalcHost::movePivotItemFormula(int from, int to)
{
    const auto ref = currentPivot();
    return runPivotItemCommand([&] { return m_document->movePivotItemRule(ref, from, to); });
}
} // namespace QindaOffice::Apps::QindaCalc
