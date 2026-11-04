// SPDX-License-Identifier: GPL-3.0-or-later
#include "excel_protection.h"
namespace QindaOffice::CalcVba {
Value changeWorkbookProtection(SessionState &st, Vba::Interpreter &vm, const QString &name, const Args &args)
{
    const bool protect = name == QLatin1String("PROTECT");
    const ArgList a(args, protect ? QStringList{QStringLiteral("PASSWORD"), QStringLiteral("STRUCTURE"), QStringLiteral("WINDOWS")} : QStringList{QStringLiteral("PASSWORD")});
    if (st.readOnly) raise(1004, QStringLiteral("A worksheet function cannot change workbook protection"));
    const auto old = st.wb->protection;
    const bool protectedTargets = old.lockStructure || old.lockWindows;
    if (!protect && !protectedTargets) return {};
    QString password = a.has(0) ? vm.scalar(a.at(0)).toString() : QString();
    if (!protect && old.hasPassword() && !a.has(0)) {
        const auto prompt = QStringLiteral("Password for the workbook"), title = QStringLiteral("Unprotect Workbook");
        if (!st.ui.passwordBox && !st.ui.inputBox) raise(1004, QStringLiteral("The workbook requires a password"));
        const auto answer = st.ui.passwordBox ? st.ui.passwordBox(prompt, title) : st.ui.inputBox(prompt, title, {});
        if (!answer) raise(1004, QStringLiteral("Unprotecting the workbook was cancelled"));
        password = *answer;
        if (st.wb->protection != old) raise(1004, QStringLiteral("The workbook protection changed during the password prompt"));
    }
    if (protectedTargets && old.hasPassword() && !Calc::passwordMatches(old, password)) raise(1004, QStringLiteral("The password you supplied is not correct"));
    auto updated = old; // revision/sharing protection is a separate contract
    if (protect) {
        updated.lockStructure = a.has(1) && vm.scalar(a.at(1)).toBool();
        updated.lockWindows = a.has(2) && vm.scalar(a.at(2)).toBool();
        if (!protectedTargets || (!old.hasPassword() && !password.isEmpty())) Calc::setPassword(&updated, password);
    } else {
        updated.lockStructure = false; updated.lockWindows = false; Calc::setPassword(&updated, {});
    }
    if (updated != old && !st.changed) { st.changed = true; if (st.ui.aboutToChange) st.ui.aboutToChange(); }
    st.wb->protection = updated;
    return {};
}
} // namespace QindaOffice::CalcVba
