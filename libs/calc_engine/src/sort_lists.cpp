// SPDX-License-Identifier: GPL-3.0-or-later
// The ordered lists of Sort ▸ Order ▸ Custom List… (sort_range.h, M108, D-125).

#include "sort_range.h"

namespace QindaOffice::Calc {

QList<QStringList> sortOrderLists()
{
    // Excel's four built-in lists, in English (its list names follow the
    // interface language; the weekday and month names of the others are the
    // owner's own lists).
    return {
        {QStringLiteral("Sun"), QStringLiteral("Mon"), QStringLiteral("Tue"), QStringLiteral("Wed"), QStringLiteral("Thu"),
         QStringLiteral("Fri"), QStringLiteral("Sat")},
        {QStringLiteral("Sunday"), QStringLiteral("Monday"), QStringLiteral("Tuesday"), QStringLiteral("Wednesday"),
         QStringLiteral("Thursday"), QStringLiteral("Friday"), QStringLiteral("Saturday")},
        {QStringLiteral("Jan"), QStringLiteral("Feb"), QStringLiteral("Mar"), QStringLiteral("Apr"), QStringLiteral("May"),
         QStringLiteral("Jun"), QStringLiteral("Jul"), QStringLiteral("Aug"), QStringLiteral("Sep"), QStringLiteral("Oct"),
         QStringLiteral("Nov"), QStringLiteral("Dec")},
        {QStringLiteral("January"), QStringLiteral("February"), QStringLiteral("March"), QStringLiteral("April"),
         QStringLiteral("May"), QStringLiteral("June"), QStringLiteral("July"), QStringLiteral("August"),
         QStringLiteral("September"), QStringLiteral("October"), QStringLiteral("November"), QStringLiteral("December")},
    };
}

} // namespace QindaOffice::Calc
