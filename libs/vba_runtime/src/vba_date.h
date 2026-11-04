// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// VBA dates (M114, D-131): OLE Automation serials (days since 1899-12-30,
// the time of day as the fraction; negative serials count back with a
// positive time fraction), their text the way VBA writes it on an en-US
// system (M/D/YYYY, h:mm:ss AM/PM, the date alone at midnight, the time
// alone on day zero), and the date text CDate and DateValue accept.

#include <QDateTime>
#include <QString>

#include <optional>

namespace QindaOffice::Vba {

[[nodiscard]] double serialOf(const QDate &date, const QTime &time = QTime(0, 0));
[[nodiscard]] QDate dateOf(double serial);
[[nodiscard]] QTime timeOf(double serial); // to the second, rounded as VBA does
[[nodiscard]] QString dateText(double serial);
// "1/15/2024", "2024-01-15", "15-Jan-2024", "January 15, 2024", "Jan 15
// 2024", each with an optional time; or a time alone ("10:30", "3:15:20
// PM"). nullopt when it is not a date.
[[nodiscard]] std::optional<double> parseDate(const QString &text);
// DateSerial's arithmetic: months and days outside their range roll over.
[[nodiscard]] std::optional<double> dateSerial(qint64 year, qint64 month, qint64 day);

} // namespace QindaOffice::Vba
