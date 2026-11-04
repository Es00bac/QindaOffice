// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// User-defined functions (M114, D-131): the public Functions of a workbook's
// VBA standard modules, callable from cells once the owner enabled the
// workbook's macros. The engine knows them only through this interface —
// calc_vba implements it over its interpreter — so calc_engine stays free
// of VBA. A name the function registry knows always wins (Excel's rule:
// a built-in function hides a UDF of the same name).
//
// AGENT-CONTRACT (Workbook::setUserFunctions): while a provider is set, the
// evaluator asks it about every call to a name the registry does not know
// (eval.cpp); a reference argument reaches it as a RangeView (Excel passes
// a Range). call() runs on the thread that recalculates — the GUI thread in
// QindaCalc — and must answer within its own time budget (a runaway UDF is
// an error value, never a hang). A volatile UDF (Application.Volatile)
// makes the cells calling it volatile.

#include "functions/functions.h"

namespace QindaOffice::Calc {

class UserFunctionProvider {
public:
    virtual ~UserFunctionProvider() = default;
    [[nodiscard]] virtual bool hasFunction(const QString &name) const = 0;
    [[nodiscard]] virtual bool isVolatile(const QString &name) const = 0;
    // The result for the cell `ctx.sheet`/`ctx.here`; an error value when
    // the function fails, takes too long or the arguments do not fit.
    [[nodiscard]] virtual Arg call(const QString &name, const QVector<Arg> &args, const EvalContext &ctx) = 0;
};

} // namespace QindaOffice::Calc
