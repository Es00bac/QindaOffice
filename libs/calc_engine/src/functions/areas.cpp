// SPDX-License-Identifier: GPL-3.0-or-later
// AREAS and the functions that take a union reference (M102, D-118).
//
// (A1:B2,C3) is one reference of two areas — the union operator inside
// brackets (RangeView::more). Excel gives #VALUE! for it to nearly every
// function; the ones below take it. AREAS counts the areas; INDEX picks one
// with its area_num argument (array_more.cpp); the aggregations read every
// area in the order written, because they read their arguments as a list of
// values (sparseArgValues). The list is explicit: a function that reads
// `view.range` alone would silently use the first area, so it must not be
// here unless it was made area-aware and tested.

#include "functions.h"

namespace QindaOffice::Calc {

void registerAreaFunctions(QHash<QString, FunctionSpec> &r)
{
    // AREAS(reference): how many areas the reference has; a single cell or
    // range is one. Not a reference: #VALUE!.
    FunctionSpec areas{1, 1, false, [](EvalContext &, const QVector<Arg> &args) -> Arg {
                           if (const auto *view = std::get_if<RangeView>(&args.at(0))) {
                               return view->isValid() ? Value(double(view->areaCount())) : Value(Err::Ref);
                           }
                           const Value *value = std::get_if<Value>(&args.at(0));
                           return value != nullptr && isErr(*value) ? *value : Value(Err::Value);
                       },
                       true};
    areas.acceptsAreas = true;
    r.insert(QStringLiteral("AREAS"), areas);

    for (const char *name : {"SUM", "COUNT", "COUNTA", "AVERAGE", "AVERAGEA", "MAX", "MAXA", "MIN", "MINA", "PRODUCT",
                             "MEDIAN", "SUMSQ", "STDEV", "STDEV.S", "STDEV.P", "STDEVP", "STDEVA", "STDEVPA", "VAR",
                             "VAR.S", "VAR.P", "VARP", "VARA", "VARPA", "GEOMEAN", "HARMEAN", "AVEDEV", "INDEX"}) {
        const auto it = r.find(QString::fromLatin1(name));
        if (it != r.end()) {
            it->acceptsAreas = true;
        }
    }
}

} // namespace QindaOffice::Calc
