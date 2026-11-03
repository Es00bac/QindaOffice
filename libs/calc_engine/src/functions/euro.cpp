// SPDX-License-Identifier: GPL-3.0-or-later
// EUROCONVERT (M102, D-118): the euro and the national currencies it
// replaced, at the official fixed conversion rates, as Excel's Euro Currency
// Tools define the function.
//
// EUROCONVERT(number, source, target, [full_precision],
//             [triangulation_precision])
//  * source and target are ISO codes (case does not matter): ATS BEF DEM
//    ESP EUR FIM FRF GRD IEP ITL LUF NLG PTE; any other is #VALUE!;
//  * between two national currencies the amount goes through the euro
//    ("triangulation"); triangulation_precision (3 or more, else #NUM!)
//    rounds that intermediate euro amount to that many significant digits,
//    left alone when omitted (Microsoft's text says "significant digits";
//    LibreOffice reads it as decimal places — the engine follows the text);
//  * the result is rounded to the target currency's decimals (2 for EUR,
//    ATS, DEM, FIM, FRF, GRD, IEP, NLG and PTE; 0 for BEF, ESP, ITL and LUF)
//    unless full_precision is TRUE (GRD and PTE follow LibreOffice's table,
//    which keeps their subdivisions);
//  * the same currency twice returns the number as it is (nothing converts).
// Rates are the Council Regulations' (1998-2000): units of currency per euro.

#include "functions.h"

#include <cmath>

namespace QindaOffice::Calc {

namespace {

struct Currency {
    const char *code;
    double perEuro;
    int decimals;
};

constexpr Currency kCurrencies[] = {
    {"ATS", 13.7603, 2},  {"BEF", 40.3399, 0},   {"DEM", 1.95583, 2}, {"ESP", 166.386, 0}, {"EUR", 1.0, 2},
    {"FIM", 5.94573, 2},  {"FRF", 6.55957, 2},   {"GRD", 340.750, 2}, {"IEP", 0.787564, 2}, {"ITL", 1936.27, 0},
    {"LUF", 40.3399, 0},  {"NLG", 2.20371, 2},   {"PTE", 200.482, 2},
};

const Currency *find(const Value &code)
{
    const QString upper = toText(code).trimmed().toUpper();
    for (const Currency &currency : kCurrencies) {
        if (upper == QLatin1String(currency.code)) {
            return &currency;
        }
    }
    return nullptr;
}

// Rounds half away from zero to `decimals` places.
double roundTo(double value, int decimals)
{
    const double factor = std::pow(10.0, decimals);
    return std::copysign(std::floor(std::abs(value) * factor + 0.5) / factor, value);
}

// Rounds to `digits` significant digits.
double roundSignificant(double value, int digits)
{
    if (value == 0.0) {
        return 0.0;
    }
    const int magnitude = int(std::floor(std::log10(std::abs(value))));
    return roundTo(value, digits - 1 - magnitude);
}

Arg euroConvert(EvalContext &, const QVector<Arg> &args)
{
    const Value numberValue = scalarOrValue(args.at(0));
    const Value sourceValue = scalarOrValue(args.at(1));
    const Value targetValue = scalarOrValue(args.at(2));
    for (const Value &v : {numberValue, sourceValue, targetValue}) {
        if (isErr(v)) {
            return v;
        }
    }
    const auto number = toNumber(numberValue);
    const Currency *source = find(sourceValue);
    const Currency *target = find(targetValue);
    if (!number || source == nullptr || target == nullptr) {
        return Value(Err::Value);
    }
    bool full = false;
    if (args.size() > 3) {
        const Value v = scalarOrValue(args.at(3));
        if (isErr(v)) {
            return v;
        }
        const auto flag = isBlank(v) ? std::optional<bool>(false) : toBool(v);
        if (!flag) {
            return Value(Err::Value);
        }
        full = *flag;
    }
    int triangulation = 0;
    if (args.size() > 4) {
        const Value v = scalarOrValue(args.at(4));
        if (isErr(v)) {
            return v;
        }
        if (!isBlank(v)) {
            const auto digits = toNumber(v);
            if (!digits) {
                return Value(Err::Value);
            }
            if (*digits < 3) {
                return Value(Err::Num);
            }
            triangulation = int(std::floor(*digits));
        }
    }
    if (source == target) {
        return *number;
    }
    double euros = *number / source->perEuro;
    if (source != &kCurrencies[4] && target != &kCurrencies[4] && triangulation > 0) {
        euros = roundSignificant(euros, triangulation);
    }
    const double result = euros * target->perEuro;
    return full ? result : roundTo(result, target->decimals);
}

} // namespace

void registerEuroFunctions(QHash<QString, FunctionSpec> &r)
{
    r.insert(QStringLiteral("EUROCONVERT"), FunctionSpec{3, 5, false, euroConvert});
}

} // namespace QindaOffice::Calc
