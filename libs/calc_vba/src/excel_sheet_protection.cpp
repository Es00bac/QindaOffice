// SPDX-License-Identifier: GPL-3.0-or-later
#include "excel_protection.h"
namespace QindaOffice::CalcVba {
bool isSheetProtectionMember(const QString &name)
{
    static const QSet<QString> members{QStringLiteral("PROTECT"), QStringLiteral("UNPROTECT"), QStringLiteral("PROTECTCONTENTS"),
        QStringLiteral("PROTECTDRAWINGOBJECTS"), QStringLiteral("PROTECTSCENARIOS"), QStringLiteral("PROTECTIONMODE"), QStringLiteral("PROTECTION")};
    return members.contains(name);
}
std::optional<Value> invokeSheetProtection(SessionState &st, const Calc::Sheet *target, Vba::Interpreter &vm, const QString &name, const Args &args)
{
    if (!isSheetProtectionMember(name)) return std::nullopt;
    auto &sheet = st.sheet(target);
    const auto old = sheet.protection();
    if (name == QLatin1String("PROTECTCONTENTS")) { ArgList a(args, {}); return Value::boolean(old.enabled); }
    if (name == QLatin1String("PROTECTDRAWINGOBJECTS")) { ArgList a(args, {}); return Value::boolean(old.objects); }
    if (name == QLatin1String("PROTECTSCENARIOS")) { ArgList a(args, {}); return Value::boolean(old.scenarios); }
    if (name == QLatin1String("PROTECTIONMODE")) { ArgList a(args, {}); return Value::boolean(st.userInterfaceOnly(target)); }
    if (name == QLatin1String("PROTECTION")) { ArgList a(args, {}); return Value::object(protectionObject(st.shared_from_this(), target)); }
    const bool protect = name == QLatin1String("PROTECT");
    const ArgList a(args, protect ? QStringList{QStringLiteral("PASSWORD"), QStringLiteral("DRAWINGOBJECTS"), QStringLiteral("CONTENTS"),
        QStringLiteral("SCENARIOS"), QStringLiteral("USERINTERFACEONLY"), QStringLiteral("ALLOWFORMATTINGCELLS"),
        QStringLiteral("ALLOWFORMATTINGCOLUMNS"), QStringLiteral("ALLOWFORMATTINGROWS"), QStringLiteral("ALLOWINSERTINGCOLUMNS"),
        QStringLiteral("ALLOWINSERTINGROWS"), QStringLiteral("ALLOWINSERTINGHYPERLINKS"), QStringLiteral("ALLOWDELETINGCOLUMNS"),
        QStringLiteral("ALLOWDELETINGROWS"), QStringLiteral("ALLOWSORTING"), QStringLiteral("ALLOWFILTERING"), QStringLiteral("ALLOWUSINGPIVOTTABLES")}
        : QStringList{QStringLiteral("PASSWORD")});
    if (st.readOnly) raise(1004, QStringLiteral("A worksheet function cannot change protection"));
    QString password = a.has(0) ? vm.scalar(a.at(0)).toString() : QString();
    if (!protect && !old.isProtected()) { st.interfaceOnly.remove(sheet.identity()); return Value(); }
    if (!protect && old.hasPassword() && !a.has(0)) {
        if (!st.ui.passwordBox && !st.ui.inputBox) raise(1004, QStringLiteral("The worksheet requires a password"));
        const auto prompt = QStringLiteral("Password for %1").arg(sheet.name());
        const auto title = QStringLiteral("Unprotect Worksheet");
        const auto answer = st.ui.passwordBox ? st.ui.passwordBox(prompt, title) : st.ui.inputBox(prompt, title, {});
        if (!answer) raise(1004, QStringLiteral("Unprotecting the worksheet was cancelled"));
        password = *answer;
        if (st.sheet(target).protection() != old) raise(1004, QStringLiteral("The worksheet protection changed during the password prompt"));
    }
    // Reapplying Protect may change options, never replace an existing password
    // without verifying it. Workbook persistence keeps the original verifier.
    if (old.isProtected() && old.hasPassword() && !Calc::passwordMatches(old, password))
        raise(1004, QStringLiteral("The password you supplied is not correct"));
    Calc::SheetProtection updated;
    bool interfaceOnly = false;
    if (protect) {
        const auto flag = [&](int i, bool fallback) { return a.has(i) ? vm.scalar(a.at(i)).toBool() : fallback; };
        updated.enabled = flag(2, true); updated.objects = flag(1, true); updated.scenarios = flag(3, true);
        updated.selectLockedCells = old.selectLockedCells; updated.selectUnlockedCells = old.selectUnlockedCells;
        interfaceOnly = flag(4, false);
        const QList<bool Calc::SheetProtection::*> lockedFlags{&Calc::SheetProtection::formatCells, &Calc::SheetProtection::formatColumns,
            &Calc::SheetProtection::formatRows, &Calc::SheetProtection::insertColumns, &Calc::SheetProtection::insertRows,
            &Calc::SheetProtection::insertHyperlinks, &Calc::SheetProtection::deleteColumns, &Calc::SheetProtection::deleteRows,
            &Calc::SheetProtection::sort, &Calc::SheetProtection::autoFilter, &Calc::SheetProtection::pivotTables};
        for (int i = 0; i < lockedFlags.size(); ++i) updated.*lockedFlags.at(i) = !flag(i + 5, false);
        if (old.isProtected()) {
            updated.algorithmName = old.algorithmName; updated.hashValue = old.hashValue; updated.saltValue = old.saltValue;
            updated.spinCount = old.spinCount; updated.legacyHash = old.legacyHash;
            if (!old.hasPassword() && !password.isEmpty()) Calc::setPassword(&updated, password);
        } else Calc::setPassword(&updated, password);
    }
    if (updated != old && !st.changed) { st.changed = true; if (st.ui.aboutToChange) st.ui.aboutToChange(); }
    st.invalidateEditRangeGrants(target); st.interfaceOnly.remove(sheet.identity()); sheet.setProtection(updated);
    if (interfaceOnly) st.interfaceOnly.insert(sheet.identity(), updated);
    return Value();
}
} // namespace QindaOffice::CalcVba
