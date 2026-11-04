// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// The user-defined functions a session gives its workbook (M114, D-131;
// calc_engine's user_functions.h): the public Functions of standard
// modules, called with the cell as Application.Caller and the workbook
// read-only; outside a macro run each call is bounded by a time budget, so
// a runaway function is #VALUE! with a note instead of a hung window.
// Internal to calc_vba.

#include "excel_state.h"

#include "user_functions.h"

namespace QindaOffice::CalcVba {

class UdfProvider final : public Calc::UserFunctionProvider {
public:
    // `functions`: upper-case name → whether it calls Application.Volatile.
    UdfProvider(std::weak_ptr<SessionState> state, QHash<QString, bool> functions, qint64 budgetMs);
    [[nodiscard]] bool hasFunction(const QString &name) const override;
    [[nodiscard]] bool isVolatile(const QString &name) const override;
    [[nodiscard]] Calc::Arg call(const QString &name, const QVector<Calc::Arg> &args, const Calc::EvalContext &ctx) override;

private:
    std::weak_ptr<SessionState> m_state;
    QHash<QString, bool> m_functions;
    qint64 m_budgetMs;
};

} // namespace QindaOffice::CalcVba
