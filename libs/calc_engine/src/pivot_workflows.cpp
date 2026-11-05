// SPDX-License-Identifier: GPL-3.0-or-later
#include "pivot_workflows.h"

#include "number_format.h"
#include "pivot_cache.h"
#include "pivot_compute.h"
#include "pivot_edit_internal.h"
#include "sheet.h"
#include "workbook.h"

#include <QObject>
#include <algorithm>

namespace QindaOffice::Calc {
namespace {
QString previewOf(const PivotCache &cache, const PivotTable &pivot)
{
    const auto result = computePivot(cache, pivot);
    const auto render = layoutPivot(cache, pivot, result, {0, 0});
    QStringList rows;
    const qint32 endRow = qMin(render.extent.bottomRight.row, qint32(8));
    const qint32 endCol = qMin(render.extent.bottomRight.col, qint32(4));
    for (qint32 r = 0; r <= endRow; ++r) {
        QStringList row;
        for (qint32 c = 0; c <= endCol; ++c) {
            const auto *cell = render.cellAt({r, c});
            row.append(cell ? formatWithCode(cell->value, cell->numberFormat).text : QString());
        }
        rows.append(row.join(QStringLiteral("  |  ")));
    }
    if (render.extent.bottomRight.row > endRow) rows.append(QObject::tr("…"));
    return rows.join(QLatin1Char('\n'));
}

QString sheetName(QString label, const QSet<QString> &used)
{
    for (QChar &c : label) {
        if (QStringLiteral("[]:*?/\\").contains(c) || c.unicode() < 32) c = QLatin1Char('_');
    }
    label = label.trimmed();
    while (label.startsWith(QLatin1Char('\''))) label.remove(0, 1);
    while (label.endsWith(QLatin1Char('\''))) label.chop(1);
    if (label.isEmpty()) label = QObject::tr("Report");
    label = label.left(31);
    if (!label.isEmpty() && label.back().isHighSurrogate()) label.chop(1);
    while (label.endsWith(QLatin1Char('\''))) label.chop(1);
    QString name = label;
    for (int n = 2; used.contains(name.toCaseFolded()); ++n) {
        const QString suffix = QStringLiteral(" (%1)").arg(n);
        QString prefix = label.left(31 - suffix.size());
        if (!prefix.isEmpty() && prefix.back().isHighSurrogate()) prefix.chop(1);
        name = prefix + suffix;
    }
    return name;
}
}

QList<PivotRecommendation> recommendPivots(const Workbook &book, const PivotSource &source, QString *error)
{
    const auto cache = readPivotSource(book, source, error);
    if (!cache) return {};
    QList<qint32> dimensions;
    QList<qint32> measures;
    for (qsizetype f = 0; f < cache->fields.size(); ++f) {
        const auto &field = cache->fields.at(f);
        bool numeric = false;
        bool text = false;
        for (const auto &value : field.items) {
            numeric |= isNumber(value);
            text |= std::holds_alternative<QString>(value);
        }
        if (numeric && !text && !NumberFormat(field.numberFormat).isDateTime()) measures.append(qint32(f));
        else dimensions.append(qint32(f));
    }
    // Prefer concise categories to identifier columns, while retaining stable
    // source order among equally useful fields.
    std::stable_sort(dimensions.begin(), dimensions.end(), [&](qint32 a, qint32 b) {
        return cache->fields.at(a).items.size() < cache->fields.at(b).items.size();
    });
    if (dimensions.isEmpty() && !measures.isEmpty()) {
        dimensions.append(measures.takeFirst());
    }
    if (dimensions.isEmpty()) return {};
    const bool count = measures.isEmpty();
    if (count) measures.append(dimensions.first());
    QList<PivotRecommendation> out;
    for (const qint32 dimension : dimensions) {
        for (const qint32 measure : measures) {
            PivotTable pivot;
            pivot.fields.resize(cache->fields.size());
            pivotPlaceField(pivot, *cache, dimension, PivotArea::Rows);
            pivotPlaceField(pivot, *cache, measure, PivotArea::Values);
            if (count) pivot.dataFields[0].function = PivotFunction::Count;
            pivot.dataFields[0].name.clear();
            pivot.dataFields[0].name = pivotDefaultDataName(*cache, pivot, measure, pivot.dataFields[0].function);
            const QString title = QObject::tr("%1 by %2").arg(pivot.dataFields[0].name, cache->fields.at(dimension).name);
            out.append({title, pivot, previewOf(*cache, pivot)});
            if (out.size() >= 8) return out;
        }
    }
    if (dimensions.size() >= 2 && !count && out.size() < 8) {
        PivotTable pivot = out.first().layout;
        pivotPlaceField(pivot, *cache, dimensions.at(1), PivotArea::Columns);
        const QString title = QObject::tr("%1 by %2 and %3").arg(pivot.dataFields.first().name,
            cache->fields.at(dimensions.first()).name, cache->fields.at(dimensions.at(1)).name);
        out.append({title, pivot, previewOf(*cache, pivot)});
    }
    return out;
}

QList<PivotRef> createPivotReportPages(Workbook &book, const PivotRef &ref, qint32 field, QString *error)
{
    const auto refuse = [&](const QString &message) {
        if (error) *error = message;
        return QList<PivotRef>{};
    };
    const auto *source = pivotOf(book, ref);
    const auto *cache = source ? pivotCacheOf(book, source->cacheId) : nullptr;
    if (!source || !cache || !source->modelled || !cache->modelled || !source->pageFields.contains(field)
        || field < 0 || field >= source->fields.size()) {
        return refuse(QObject::tr("Choose a field in the PivotTable's Filters area."));
    }
    // Do not retain pointers into the workbook while adding sheets.
    const PivotTable original = *source;
    const PivotCache savedCache = *cache;
    QSet<QString> names;
    names.insert(QStringLiteral("history")); // Excel reserves this worksheet name
    QSet<QString> pivotNames;
    for (qint32 s = 0; s < book.sheetCount(); ++s) {
        names.insert(book.sheetName(s).toCaseFolded());
        for (const auto &p : book.sheetAt(s).pivots()) pivotNames.insert(p.name.toCaseFolded());
    }
    QStringList sheetNames;
    QList<PivotInternal::Prepared> prepared;
    const auto items = pivotDisplayItems(savedCache, field);
    for (qint32 item = 0; item < items.size(); ++item) {
        if (original.fields.at(field).hidden.contains(item)) continue;
        PivotTable pivot = original;
        pivot.id = QUuid::createUuid();
        pivot.sourcePart.clear();
        pivot.readFingerprint.clear();
        pivot.extensions.clear();
        pivot.customFormats = false;
        pivot.extent = {};
        pivot.location = {qMax(qint32(2), qint32(pivot.pageFields.size()) + 1), 0};
        pivot.fields[field].multipleSelection = false;
        pivot.fields[field].pageItem = item;
        pivot.fields[field].hidden.clear();
        int n = 1;
        do { pivot.name = QStringLiteral("PivotTable%1").arg(n++); } while (pivotNames.contains(pivot.name.toCaseFolded()));
        pivotNames.insert(pivot.name.toCaseFolded());
        auto result = std::make_shared<PivotResult>(computePivot(savedCache, pivot));
        if (!result->calculationProblem.isEmpty()) return refuse(result->calculationProblem);
        auto render = std::make_shared<PivotRender>(layoutPivot(savedCache, pivot, *result, pivot.location));
        if (render->extent.bottomRight.row >= Sheet::kMaxRows || render->extent.bottomRight.col >= Sheet::kMaxCols)
            return refuse(QObject::tr("A report filter page does not fit on a worksheet."));
        pivot.location = render->body.topLeft;
        pivot.extent = render->extent;
        prepared.append({{book.sheetCount() + qint32(prepared.size()), 0}, pivot, result, render});
        const QString name = sheetName(pivotItemCaption(savedCache, field, item), names);
        names.insert(name.toCaseFolded());
        sheetNames.append(name);
    }
    if (prepared.isEmpty()) return refuse(QObject::tr("The report filter has no visible items."));
    QList<PivotRef> refs;
    for (qsizetype i = 0; i < prepared.size(); ++i) {
        book.addSheet(sheetNames.at(i)).mutablePivots().append(PivotTable{});
        PivotInternal::commit(book, prepared.at(i));
        for (auto &selector : book.selectorCaches)
            if (selector.pivotIds.contains(original.id)) selector.pivotIds.append(prepared.at(i).pivot.id);
        refs.append(prepared.at(i).ref);
    }
    return refs;
}
} // namespace QindaOffice::Calc
