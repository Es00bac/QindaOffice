// SPDX-License-Identifier: GPL-3.0-or-later
#include "pivot_source_filters.h"
#include <QObject>
#include <cmath>

namespace QindaOffice::Calc {
QString pivotSourceItemKey(const Value &value)
{
    if (const auto *text = std::get_if<QString>(&value)) return QStringLiteral("s:") + text->toCaseFolded();
    if (const auto *number = std::get_if<double>(&value)) return QStringLiteral("n:") + QString::number(*number == 0 ? 0 : *number, 'g', 17);
    return QString::number(value.index()) + QLatin1Char(':') + toText(value);
}
PivotSourceFilterDomain preparePivotSourceFilters(const PivotCache &cache, const PivotTable &pivot,
                                                  const QList<PivotSourceFilter> &filters)
{
    PivotSourceFilterDomain domain;
    domain.sourceAllowed.fill(true, cache.recordCount);
    for (const auto &filter : filters) {
        qint32 field = -1;
        for (qsizetype f = 0; f < cache.fields.size(); ++f)
            if (cache.fields.at(f).name.compare(filter.field, Qt::CaseInsensitive) == 0) field = qint32(f);
        if (field < 0) {
            domain.problem = QObject::tr("The connected selector's source field “%1” is missing.").arg(filter.field);
            return domain;
        }
        const bool timeline = filter.dateFrom.has_value() || filter.dateUntil.has_value();
        const bool raw = filter.rawValues || timeline;
        if (filter.all && !timeline) continue;
        const bool axis = pivot.rowFields.contains(field) || pivot.colFields.contains(field);
        const auto values = raw ? cache.fields.at(field).items : pivotDisplayItems(cache, field);
        const auto records = raw ? cache.fields.at(field).records : pivotRecordItems(cache, field);
        QSet<QString> chosen;
        for (const auto &value : filter.selected) chosen.insert(pivotSourceItemKey(value));
        QSet<qint32> hidden;
        for (qsizetype i = 0; i < values.size(); ++i) {
            bool pass = filter.all || chosen.contains(pivotSourceItemKey(values.at(i)));
            if (timeline) {
                const auto *number = std::get_if<double>(&values.at(i));
                pass = number && std::isfinite(*number) && (!filter.dateFrom || *number >= *filter.dateFrom)
                    && (!filter.dateUntil || *number < *filter.dateUntil);
            }
            if (!pass) hidden.insert(qint32(i));
        }
        if (axis && !raw) domain.hiddenAxisItems[field].unite(hidden);
        else {
            for (qint32 r = 0; r < cache.recordCount; ++r) {
                const qint32 item = records.value(r, -1);
                domain.sourceAllowed[r] = domain.sourceAllowed.at(r) && item >= 0 && item < values.size() && !hidden.contains(item);
            }
        }
    }
    return domain;
}
} // namespace QindaOffice::Calc
