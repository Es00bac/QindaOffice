// SPDX-License-Identifier: GPL-3.0-or-later
// The CONVERT unit table; see convert_units.h.

#include "convert_units.h"

namespace QindaOffice::Calc::Convert {

namespace {

constexpr Unit kUnits[] = {
    // Mass
    {"g", Group::Mass, 1e0, 1},
    {"sg", Group::Mass, 1.45938424189287e4, 0},
    {"lbm", Group::Mass, 4.53592309748811e2, 0},
    {"u", Group::Mass, 1.66054010395313e-24, 1},
    {"ozm", Group::Mass, 2.83495152079732e1, 0},
    {"grain", Group::Mass, 6.47989030841686e-2, 0},
    {"cwt", Group::Mass, 4.5359237e4, 0},
    {"shweight", Group::Mass, 4.53592292196897e4, 0},
    {"uk_cwt", Group::Mass, 5.080234544e4, 0},
    {"lcwt", Group::Mass, 5.080234544e4, 0},
    {"stone", Group::Mass, 6.35029497120141e3, 0},
    {"ton", Group::Mass, 9.07184995885916e5, 0},
    {"uk_ton", Group::Mass, 1.0160469088e6, 0},
    {"LTON", Group::Mass, 1.0160469088e6, 0},
    // Distance
    {"m", Group::Distance, 1e0, 1},
    {"mi", Group::Distance, 1.609344e3, 0},
    {"Nmi", Group::Distance, 1.852e3, 0},
    {"in", Group::Distance, 2.54e-2, 0},
    {"ft", Group::Distance, 3.048e-1, 0},
    {"yd", Group::Distance, 9.144e-1, 0},
    {"ang", Group::Distance, 1e-10, 1},
    {"ell", Group::Distance, 1.1430000505206e0, 0},
    {"ly", Group::Distance, 9.460528e15, 0},
    {"parsec", Group::Distance, 3.08567785708313e16, 0},
    {"pc", Group::Distance, 3.08567785708313e16, 0},
    {"Pica", Group::Distance, 3.52777777777778e-4, 0},
    {"pica", Group::Distance, 4.23333333333235e-3, 0},
    {"survey_mi", Group::Distance, 1.60934721869444e3, 0},
    // Time
    {"yr", Group::Time, 3.15576e7, 0},
    {"day", Group::Time, 8.64e4, 0},
    {"d", Group::Time, 8.64e4, 0},
    {"hr", Group::Time, 3.6e3, 0},
    {"mn", Group::Time, 6e1, 0},
    {"min", Group::Time, 6e1, 0},
    {"sec", Group::Time, 1e0, 1},
    {"s", Group::Time, 1e0, 1},
    // Pressure
    {"Pa", Group::Pressure, 1e0, 1},
    {"p", Group::Pressure, 1e0, 1},
    {"atm", Group::Pressure, 1.01324996583e5, 1},
    {"at", Group::Pressure, 1.01324996583e5, 1},
    {"mmHg", Group::Pressure, 1.33322363925e2, 1},
    {"psi", Group::Pressure, 6.89475908677537e3, 0},
    {"Torr", Group::Pressure, 1.33321992075874e2, 0},
    // Force
    {"N", Group::Force, 1e0, 1},
    {"dyn", Group::Force, 1e-5, 1},
    {"dy", Group::Force, 1e-5, 1},
    {"lbf", Group::Force, 4.448222e0, 0},
    {"pond", Group::Force, 9.80665204821735e-3, 0},
    // Energy
    {"J", Group::Energy, 1e0, 1},
    {"e", Group::Energy, 1e-7, 1},
    {"c", Group::Energy, 4.18399101363671e0, 1},
    {"cal", Group::Energy, 4.18679484613929e0, 1},
    {"eV", Group::Energy, 1.60219000146921e-19, 1},
    {"ev", Group::Energy, 1.60219000146921e-19, 1},
    {"HPh", Group::Energy, 2.68451971705162e6, 0},
    {"hh", Group::Energy, 2.68451971705162e6, 0},
    {"Wh", Group::Energy, 3.6e3, 1},
    {"wh", Group::Energy, 3.6e3, 1},
    {"flb", Group::Energy, 4.21400003236423e-2, 0},
    {"BTU", Group::Energy, 1.05505813786749e3, 0},
    {"btu", Group::Energy, 1.05505813786749e3, 0},
    // Power
    {"HP", Group::Power, 7.45699921403228e2, 0},
    {"h", Group::Power, 7.45699921403228e2, 0},
    {"W", Group::Power, 1e0, 1},
    {"w", Group::Power, 1e0, 1},
    {"PS", Group::Power, 7.35498542977386e2, 0},
    // Magnetism
    {"T", Group::Magnetism, 1e0, 1},
    {"ga", Group::Magnetism, 1e-4, 1},
    // Temperature (converted through kelvin; only kelvin takes prefixes)
    {"C", Group::Temperature, 0.0, 0},
    {"cel", Group::Temperature, 0.0, 0},
    {"F", Group::Temperature, 0.0, 0},
    {"fah", Group::Temperature, 0.0, 0},
    {"K", Group::Temperature, 0.0, 1},
    {"kel", Group::Temperature, 0.0, 1},
    {"Rank", Group::Temperature, 0.0, 0},
    {"Reau", Group::Temperature, 0.0, 0},
    // Volume
    {"tsp", Group::Volume, 4.92892159375e-3, 0},
    {"tspm", Group::Volume, 5e-3, 0},
    {"tbs", Group::Volume, 1.478676478125e-2, 0},
    {"oz", Group::Volume, 2.95735295625e-2, 0},
    {"cup", Group::Volume, 2.365882365e-1, 0},
    {"pt", Group::Volume, 4.73176473e-1, 0},
    {"us_pt", Group::Volume, 4.73176473e-1, 0},
    {"uk_pt", Group::Volume, 5.6826125e-1, 0},
    {"qt", Group::Volume, 9.46352946e-1, 0},
    {"uk_qt", Group::Volume, 1.1365225e0, 0},
    {"gal", Group::Volume, 3.785411784e0, 0},
    {"uk_gal", Group::Volume, 4.54609e0, 0},
    {"l", Group::Volume, 1e0, 1},
    {"L", Group::Volume, 1e0, 1},
    {"lt", Group::Volume, 1e0, 1},
    {"ang3", Group::Volume, 1e-27, 3},
    {"ang^3", Group::Volume, 1e-27, 3},
    {"barrel", Group::Volume, 1.58987294928e2, 0},
    {"bushel", Group::Volume, 3.52390742131379e1, 0},
    {"regton", Group::Volume, 2.83168439631462e3, 0},
    {"Schooner", Group::Volume, 4.25e-1, 0},
    {"Middy", Group::Volume, 2.85e-1, 0},
    {"Glass", Group::Volume, 2e-1, 0},
    {"Sixpack", Group::Volume, 2e0, 0},
    {"Humpen", Group::Volume, 5e-1, 0},
    {"ly3", Group::Volume, 8.46732298606437e50, 0},
    {"ly^3", Group::Volume, 8.46732298606437e50, 0},
    {"MTON", Group::Volume, 7.079211648e-1, 0},
    {"GRT", Group::Volume, 2.83168439631462e3, 0},
    {"m3", Group::Volume, 1e3, 3},
    {"m^3", Group::Volume, 1e3, 3},
    {"mi3", Group::Volume, 4.16818182544058e12, 0},
    {"mi^3", Group::Volume, 4.16818182544058e12, 0},
    {"Nmi3", Group::Volume, 6.352182208e12, 0},
    {"Nmi^3", Group::Volume, 6.352182208e12, 0},
    {"in3", Group::Volume, 1.6387064e-2, 0},
    {"in^3", Group::Volume, 1.6387064e-2, 0},
    {"ft3", Group::Volume, 2.8316846592e1, 0},
    {"ft^3", Group::Volume, 2.8316846592e1, 0},
    {"yd3", Group::Volume, 7.64554857984e2, 0},
    {"yd^3", Group::Volume, 7.64554857984e2, 0},
    {"Pica3", Group::Volume, 4.39039566186557e-8, 0},
    {"Pica^3", Group::Volume, 4.39039566186557e-8, 0},
    // Area
    {"uk_acre", Group::Area, 4.0468564224e3, 0},
    {"us_acre", Group::Area, 4.04687260987425e3, 0},
    {"ang2", Group::Area, 1e-20, 2},
    {"ang^2", Group::Area, 1e-20, 2},
    {"ar", Group::Area, 1e2, 1},
    {"ft2", Group::Area, 9.290304e-2, 0},
    {"ft^2", Group::Area, 9.290304e-2, 0},
    {"ha", Group::Area, 1e4, 0},
    {"in2", Group::Area, 6.4516e-4, 0},
    {"in^2", Group::Area, 6.4516e-4, 0},
    {"ly2", Group::Area, 8.9501590038784e31, 0},
    {"ly^2", Group::Area, 8.9501590038784e31, 0},
    {"m2", Group::Area, 1e0, 2},
    {"m^2", Group::Area, 1e0, 2},
    {"Morgen", Group::Area, 2.5e3, 0},
    {"mi2", Group::Area, 2.589988110336e6, 0},
    {"mi^2", Group::Area, 2.589988110336e6, 0},
    {"Nmi2", Group::Area, 3.429904e6, 0},
    {"Nmi^2", Group::Area, 3.429904e6, 0},
    {"Pica2", Group::Area, 1.24452160493827e-7, 0},
    {"Pica^2", Group::Area, 1.24452160493827e-7, 0},
    {"yd2", Group::Area, 8.3612736e-1, 0},
    {"yd^2", Group::Area, 8.3612736e-1, 0},
    // Information
    {"bit", Group::Information, 1e0, 1},
    {"byte", Group::Information, 8e0, 1},
    // Speed
    {"m/s", Group::Speed, 1e0, 1},
    {"m/sec", Group::Speed, 1e0, 1},
    {"m/h", Group::Speed, 2.77777777777778e-4, 1},
    {"m/hr", Group::Speed, 2.77777777777778e-4, 1},
    {"mph", Group::Speed, 4.4704e-1, 0},
    {"admkn", Group::Speed, 5.144444e-1, 0},
    {"kn", Group::Speed, 5.14444444444444e-1, 0},
};

} // namespace

const Unit *unitTable()
{
    return kUnits;
}

std::size_t unitCount()
{
    return sizeof(kUnits) / sizeof(kUnits[0]);
}

} // namespace QindaOffice::Calc::Convert
