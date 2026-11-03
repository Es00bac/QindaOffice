// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// The unit table behind CONVERT (M100, D-116). Units are case-sensitive and
// each belongs to one group; two units convert only inside a group. `size` is
// how many of the group's base unit one of this unit makes - gram, metre,
// second, pascal, newton, joule, watt, tesla, litre, square metre, bit, metre
// per second. Temperature units carry no size: they convert through degrees
// Celsius (engineering_convert.cpp).
//
// AGENT-NOTE: Microsoft does not publish CONVERT's constants. The sizes are
// the ones the reference spreadsheet engine (LibreOffice) answers
// CONVERT(1, unit, base) with, to 15 digits; they keep the quirks of that
// table (lbm = 453.592309748811 g, atm = 101324.996583 Pa, ly = the tropical
// year's 9.460528e15 m, and the two names for one unit - cwt and shweight -
// keep the two slightly different sizes it gives them). Where a unit is
// defined exactly (in, ft, yd, mi, Nmi, gal, ...) the table agrees with the
// definition. Microsoft's examples and a conversion per group are asserted in
// tst_calc_functions_m100_eng.cpp; the rest ride on functions_m100.tsv.

#include <cstddef>

namespace QindaOffice::Calc::Convert {

enum class Group {
    Mass, Distance, Time, Pressure, Force, Energy, Power, Magnetism, Temperature, Volume, Area, Information, Speed
};

struct Unit {
    const char *name;
    Group group;
    double size;
    // 0: no prefix; 1: a metric prefix scales the unit; 2 and 3: the prefix
    // scales a length, so it counts squared (km2) or cubed (cm3).
    int prefix;
};

[[nodiscard]] const Unit *unitTable();
[[nodiscard]] std::size_t unitCount();

} // namespace QindaOffice::Calc::Convert
