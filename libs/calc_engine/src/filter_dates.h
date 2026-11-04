// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Dates in AutoFilter (M108, D-125): which number formats show a date, the
// date periods of Excel's Date Filters menu (Tomorrow … Year to Date, Next
// Quarter, All Dates in the Period ▸ Quarter 2 / March), and the date groups
// a column's checked dates compress to (<dateGroupItem>).
//
// A period is evaluated against a `today` the caller passes, so a test can
// fix the day; the app passes QDate::currentDate(). Weeks run Sunday to
// Saturday, as Excel's filters count them.
//
// Qt Core only.

#include "filter_model.h"

#include <QDate>
#include <QString>

#include <optional>
#include <utility>

namespace QindaOffice::Calc {

// True when a number format code shows a date or a time: it holds one of the
// letters y, m, d, h, s, or AM/PM, outside quotes, escapes and [brackets]
// (which are colours and conditions), apart from [h], [m] and [s].
[[nodiscard]] bool isDateFormatCode(const QString &code);

// ST_DynamicFilterType names that are periods of dates (everything but
// null, aboveAverage and belowAverage).
[[nodiscard]] bool isDatePeriodType(const QString &type);
// Whether `date` is in the period `type` ("today", "nextQuarter", "yearToDate",
// "Q3", "M11" …) seen from `today`.
[[nodiscard]] bool datePeriodContains(const QString &type, const QDate &date, const QDate &today);
// The period's first and last day (the file's val and maxVal as serials);
// nullopt for the periods that are not one run of days (Q1 … Q4, M1 … M12).
[[nodiscard]] std::optional<std::pair<QDate, QDate>> datePeriodDays(const QString &type, const QDate &today);

// The date and time a serial number stands for.
[[nodiscard]] QDateTime dateTimeFromSerial(double serial);
// Whether the serial falls in the group the item names.
[[nodiscard]] bool dateItemMatches(const FilterDateItem &item, double serial);
// The group item of the day, month or year a serial is in.
[[nodiscard]] FilterDateItem dateItemOf(double serial, FilterDateItem::Grouping grouping);

} // namespace QindaOffice::Calc
