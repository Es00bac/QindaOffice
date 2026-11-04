// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// AutoFill and Edit ▸ Fill ▸ Series (M106, D-123): what continues a run of
// cells. The functions here are pure: they read what the source cells hold
// (and the look of their number formats, which says a number is a date) and
// answer the values of the cells that follow; the document applies them.
//
// Excel's rules, as implemented (a drag of the fill handle, no key held):
//  * formulas are copied with their relative references moved — the
//    document does that, this module never sees a formula's text;
//  * one number is copied; two or more continue their linear trend (the
//    least-squares line through them, which is the plain step when they are
//    evenly spaced); Ctrl turns a copy into a series and a series into a copy;
//  * a date goes on by day, or by month / year when its format shows no day
//    (Jan-20) or when two or more dates are a whole number of months apart;
//  * a time goes on by the hour (one cell) or by its step;
//  * a text in a list (days, months, the owner's lists) goes on through the
//    list, wrapping, keeping capitals ("MON" → "TUE");
//  * a text ending in (or holding) a number goes on counting: "Item 1" →
//    "Item 2", "Q1" → "Q2" (no wrap), "1st" → "2nd", leading zeros kept;
//  * anything else is copied, over and over.
// Filling backward (up, left) runs the same rules from the far end.

#include "custom_lists.h"
#include "value.h"

#include <QList>
#include <optional>

namespace QindaOffice::Calc {

// What a number format says its number is.
enum class NumberKind { Number, Date, Time, DateTime };
[[nodiscard]] NumberKind numberKindOf(const QString &formatCode);
// The calendar parts a date format shows.
struct DateShown {
    bool day = false;
    bool month = false;
    bool year = false;
};
[[nodiscard]] DateShown dateShownBy(const QString &formatCode);

// What AutoFill Options offers; Auto is the plain drag.
enum class FillKind { Auto, Copy, Series, Days, Weekdays, Months, Years, LinearTrend, GrowthTrend };

// One source cell as the series logic reads it.
struct FillSource {
    Value value;
    NumberKind kind = NumberKind::Number;
    QString formatCode;
};

// What can be done with a source line: which AutoFill Options entries make
// sense. `autoIsSeries` says whether the plain drag continues the source
// (false: it copies — Ctrl then asks for the series).
struct FillCapabilities {
    bool series = false;
    bool autoIsSeries = false;
    bool dates = false;   // Fill Days / Weekdays / Months / Years
    bool trends = false;  // Linear Trend / Growth Trend (two or more numbers)
};
[[nodiscard]] FillCapabilities fillCapabilities(const QList<FillSource> &source, const CustomLists &lists);

// The `count` values that continue `source` — one row or column, in sheet
// order — after its last cell (`forward`) or before its first, the first
// answer being the cell next to the source. Numbers are rounded to 15
// significant digits so 0.1 + 0.2 reads 0.3.
[[nodiscard]] QList<Value> fillLine(const QList<FillSource> &source, qint32 count, bool forward, FillKind kind,
                                    const CustomLists &lists);

// ---- Edit ▸ Fill ▸ Series ----
struct SeriesSpec {
    enum class Type { Linear, Growth, Date, AutoFill };
    Type type = Type::Linear;
    FillKind dateUnit = FillKind::Days; // Date: Days, Weekdays, Months or Years
    bool trend = false;                 // best-fit line / curve through the starting values; step and stop ignored
    double step = 1;
    std::optional<double> stop;
};

// One row or column of `slots` cells whose first cells hold `start` (the
// selection's first cell, or with Trend every numeric cell it starts with):
// the values of the slots after the starting ones, ending early at the Stop
// value (inclusive). Linear adds the step, Growth multiplies by it, Date
// adds the step in the unit, AutoFill continues as a drag would. Without a
// usable start the answer is empty.
[[nodiscard]] QList<Value> seriesLine(const QList<FillSource> &start, qint32 slots, const SeriesSpec &spec,
                                      const CustomLists &lists);

} // namespace QindaOffice::Calc
