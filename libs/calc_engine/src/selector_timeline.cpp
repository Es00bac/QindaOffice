// SPDX-License-Identifier: GPL-3.0-or-later
#include "selector.h"
#include "functions/functions.h"
#include <QLocale>
#include <QObject>
#include <algorithm>
#include <cmath>

namespace QindaOffice::Calc {
TimelineRange timelineBucketRange(const QDate &date, TimelineLevel level)
{
    if (!date.isValid()) return {};
    switch (level) {
    case TimelineLevel::Year: return {QDate(date.year(), 1, 1), QDate(date.year(), 12, 31)};
    case TimelineLevel::Quarter: {
        const int month = ((date.month() - 1) / 3) * 3 + 1;
        const QDate first(date.year(), month, 1);
        const QDate finalMonth(date.year(), month + 2, 1);
        return {first, QDate(finalMonth.year(), finalMonth.month(), finalMonth.daysInMonth())};
    }
    case TimelineLevel::Month: return {QDate(date.year(), date.month(), 1), QDate(date.year(), date.month(), date.daysInMonth())};
    case TimelineLevel::Day: return {date, date};
    }
    return {};
}

QList<TimelineBucket> timelineBuckets(const QList<SelectorItem> &items, TimelineLevel level,
                                      const QDate &first, qsizetype count,
                                      const std::optional<TimelineRange> &selection)
{
    QList<TimelineBucket> buckets;
    if (!first.isValid() || count <= 0) return buckets;
    QList<QDate> available;
    QList<QDate> selected;
    for (const auto &item : items) {
        const auto *number = std::get_if<double>(&item.value);
        if (number && std::isfinite(*number)) {
            const QDate date = dateFromSerial(std::floor(*number));
            if (date.isValid() && item.hasData) available.append(date);
            if (date.isValid() && item.selected) selected.append(date);
        }
    }
    std::sort(available.begin(), available.end());
    std::sort(selected.begin(), selected.end());
    auto next = first;
    const QLocale locale;
    for (qsizetype i = 0; i < count && next.isValid(); ++i) {
        TimelineBucket bucket;
        bucket.dates = timelineBucketRange(next, level);
        if (!bucket.dates.first.isValid() || !bucket.dates.last.isValid()) break;
        const auto at = std::lower_bound(available.cbegin(), available.cend(), bucket.dates.first);
        bucket.hasData = at != available.cend() && *at <= bucket.dates.last;
        const auto chosen = std::lower_bound(selected.cbegin(), selected.cend(), bucket.dates.first);
        bucket.selected = selection ? (selection->first <= bucket.dates.last && selection->last >= bucket.dates.first)
                                    : (chosen != selected.cend() && *chosen <= bucket.dates.last);
        const auto date = bucket.dates.first;
        switch (level) {
        case TimelineLevel::Year:
            bucket.caption = QString::number(date.year());
            break;
        case TimelineLevel::Quarter:
            bucket.caption = QObject::tr("Q%1").arg((date.month() - 1) / 3 + 1);
            bucket.groupCaption = QString::number(date.year());
            break;
        case TimelineLevel::Month:
            bucket.caption = locale.standaloneMonthName(date.month(), QLocale::ShortFormat);
            bucket.groupCaption = QString::number(date.year());
            break;
        case TimelineLevel::Day:
            bucket.caption = QString::number(date.day());
            bucket.groupCaption = locale.toString(date, QStringLiteral("MMMM yyyy"));
            break;
        }
        buckets.append(bucket);
        next = bucket.dates.last.addDays(1);
    }
    return buckets;
}
} // namespace QindaOffice::Calc
