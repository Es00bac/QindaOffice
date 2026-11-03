// SPDX-License-Identifier: GPL-3.0-or-later
// CONVERT(number, from_unit, to_unit) (M100, D-116).
//
// Unit names are case-sensitive (convert_units.h lists them). A name that is
// not a unit of its own is a metric prefix plus a unit that takes prefixes
// (km, mg, kPa, ms, ...), or - for bit and byte only - a binary prefix (kibyte,
// Mibit, ...). Units of different groups, and names no table knows, are #N/A;
// text for the number is #VALUE!. Temperature is not a ratio: each unit goes
// through degrees Celsius, and only kelvin takes a prefix (mK).
//
// AGENT-NOTE: the prefix of a squared or cubed length unit counts squared or
// cubed (km2 is 1e6 m2, mm3 is 1e-9 m3); a prefix on any other unit is
// linear. "da" and "e" both mean deka (1e1) - "e" is also the erg, so "e"
// alone is the unit and "em" is dekametres.

#include "functions.h"

#include "convert_units.h"
#include "m100_args.h"

#include <QHash>

#include <cmath>

namespace QindaOffice::Calc {

namespace {

using namespace Convert;
using M100::ArgReader;

struct Prefix {
    const char *text;
    double factor;
};

// Longest first: "da" before "d".
constexpr Prefix kMetric[] = {
    {"da", 1e1}, {"Y", 1e24}, {"Z", 1e21}, {"E", 1e18}, {"P", 1e15}, {"T", 1e12}, {"G", 1e9},
    {"M", 1e6},  {"k", 1e3},  {"h", 1e2},  {"e", 1e1},  {"d", 1e-1}, {"c", 1e-2}, {"m", 1e-3},
    {"u", 1e-6}, {"n", 1e-9}, {"p", 1e-12}, {"f", 1e-15}, {"a", 1e-18}, {"z", 1e-21}, {"y", 1e-24},
};

constexpr Prefix kBinary[] = {
    {"Yi", 1208925819614629174706176.0}, {"Zi", 1180591620717411303424.0}, {"Ei", 1152921504606846976.0},
    {"Pi", 1125899906842624.0},          {"Ti", 1099511627776.0},          {"Gi", 1073741824.0},
    {"Mi", 1048576.0},                   {"ki", 1024.0},
};

struct Resolved {
    const Unit *unit = nullptr;
    double factor = 1.0; // the prefix, as a multiplier of the unit
};

const QHash<QString, const Unit *> &unitsByName()
{
    static const QHash<QString, const Unit *> table = [] {
        QHash<QString, const Unit *> t;
        for (std::size_t i = 0; i < unitCount(); ++i) {
            t.insert(QString::fromLatin1(unitTable()[i].name), &unitTable()[i]);
        }
        return t;
    }();
    return table;
}

Resolved resolve(const QString &name)
{
    const auto &table = unitsByName();
    if (const auto exact = table.constFind(name); exact != table.constEnd()) {
        return {exact.value(), 1.0};
    }
    for (const Prefix &prefix : kBinary) {
        if (name.startsWith(QLatin1String(prefix.text))) {
            const Unit *unit = table.value(name.mid(2));
            if (unit != nullptr && unit->group == Group::Information) {
                return {unit, prefix.factor};
            }
        }
    }
    for (const Prefix &prefix : kMetric) {
        const QLatin1String text(prefix.text);
        if (!name.startsWith(text)) continue;
        const Unit *unit = table.value(name.mid(text.size()));
        if (unit != nullptr && unit->prefix != 0) {
            return {unit, std::pow(prefix.factor, unit->prefix)};
        }
    }
    return {};
}

// Temperature goes through degrees Celsius, so the common pairs stay exact
// (68 F is 20 C, not 20.000000000000057).
double toCelsius(double value, const Resolved &from)
{
    const QLatin1String name(from.unit->name);
    if (name == QLatin1String("C") || name == QLatin1String("cel")) return value;
    if (name == QLatin1String("F") || name == QLatin1String("fah")) return (value - 32.0) * 5.0 / 9.0;
    if (name == QLatin1String("Rank")) return (value - 491.67) * 5.0 / 9.0;
    if (name == QLatin1String("Reau")) return value * 1.25;
    return value * from.factor - 273.15; // K, kel
}

double fromCelsius(double celsius, const Resolved &to)
{
    const QLatin1String name(to.unit->name);
    if (name == QLatin1String("C") || name == QLatin1String("cel")) return celsius;
    if (name == QLatin1String("F") || name == QLatin1String("fah")) return celsius * 9.0 / 5.0 + 32.0;
    if (name == QLatin1String("Rank")) return celsius * 9.0 / 5.0 + 491.67;
    if (name == QLatin1String("Reau")) return celsius * 0.8;
    return (celsius + 273.15) / to.factor;
}

} // namespace

void registerConvertFunctions(QHash<QString, FunctionSpec> &r)
{
    r.insert(QStringLiteral("CONVERT"), FunctionSpec{3, 3, false, [](EvalContext &, const QVector<Arg> &args) -> Value {
        ArgReader in(args);
        const double number = in.number(0);
        const QString fromName = in.text(1);
        const QString toName = in.text(2);
        if (!in.ok()) return in.error();
        const Resolved from = resolve(fromName);
        const Resolved to = resolve(toName);
        if (from.unit == nullptr || to.unit == nullptr || from.unit->group != to.unit->group) return Err::NA;
        const double result = from.unit->group == Group::Temperature
            ? fromCelsius(toCelsius(number, from), to)
            : number * (from.unit->size * from.factor) / (to.unit->size * to.factor);
        return std::isfinite(result) ? Value(result) : Value(Err::Num);
    }});
}

} // namespace QindaOffice::Calc
