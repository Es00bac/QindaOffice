// SPDX-License-Identifier: GPL-3.0-or-later
// The VBA library's table and constants (vba_builtins.h).

#include "vba_builtins.h"

namespace QindaOffice::Vba {

const QHash<QString, Builtin> &builtins()
{
    static const QHash<QString, Builtin> table = [] {
        QHash<QString, Builtin> t;
        registerTextBuiltins(t);
        registerMathBuiltins(t);
        registerDateBuiltins(t);
        registerFormatBuiltins(t);
        registerInfoBuiltins(t);
        return t;
    }();
    return table;
}

void refuse(const QString &what)
{
    raise(70, QStringLiteral("%1 is not available in QindaCalc macros. QindaCalc runs workbook code without access to "
                             "files, other programs or Windows components.").arg(what));
}

bool builtinConstant(const QString &key, Value *out)
{
    static const QHash<QString, Value> constants = [] {
        QHash<QString, Value> c;
        const auto num = [&c](const char *name, qint64 v) { c.insert(QString::fromLatin1(name), Value::longValue(v)); };
        const auto str = [&c](const char *name, const QString &v) { c.insert(QString::fromLatin1(name), Value::string(v)); };
        str("VBCRLF", QStringLiteral("\r\n"));
        str("VBNEWLINE", QStringLiteral("\r\n"));
        str("VBCR", QStringLiteral("\r"));
        str("VBLF", QStringLiteral("\n"));
        str("VBTAB", QStringLiteral("\t"));
        str("VBNULLSTRING", QString());
        str("VBNULLCHAR", QString(QChar(0)));
        str("VBBACK", QStringLiteral("\b"));
        str("VBFORMFEED", QStringLiteral("\f"));
        str("VBVERTICALTAB", QStringLiteral("\v"));
        // MsgBox buttons, icons, defaults and answers.
        num("VBOKONLY", 0); num("VBOKCANCEL", 1); num("VBABORTRETRYIGNORE", 2); num("VBYESNOCANCEL", 3);
        num("VBYESNO", 4); num("VBRETRYCANCEL", 5); num("VBCRITICAL", 16); num("VBQUESTION", 32);
        num("VBEXCLAMATION", 48); num("VBINFORMATION", 64); num("VBDEFAULTBUTTON1", 0); num("VBDEFAULTBUTTON2", 256);
        num("VBDEFAULTBUTTON3", 512); num("VBDEFAULTBUTTON4", 768); num("VBAPPLICATIONMODAL", 0);
        num("VBSYSTEMMODAL", 4096); num("VBMSGBOXHELPBUTTON", 16384); num("VBMSGBOXSETFOREGROUND", 65536);
        num("VBMSGBOXRIGHT", 524288); num("VBMSGBOXRTLREADING", 1048576);
        num("VBOK", 1); num("VBCANCEL", 2); num("VBABORT", 3); num("VBRETRY", 4); num("VBIGNORE", 5);
        num("VBYES", 6); num("VBNO", 7);
        // Comparison, dates, VarType, StrConv, colours, tristate.
        num("VBBINARYCOMPARE", 0); num("VBTEXTCOMPARE", 1); num("VBDATABASECOMPARE", 2);
        num("VBUSESYSTEMDAYOFWEEK", 0); num("VBSUNDAY", 1); num("VBMONDAY", 2); num("VBTUESDAY", 3);
        num("VBWEDNESDAY", 4); num("VBTHURSDAY", 5); num("VBFRIDAY", 6); num("VBSATURDAY", 7);
        num("VBUSESYSTEM", 0); num("VBFIRSTJAN1", 1); num("VBFIRSTFOURDAYS", 2); num("VBFIRSTFULLWEEK", 3);
        num("VBGENERALDATE", 0); num("VBLONGDATE", 1); num("VBSHORTDATE", 2); num("VBLONGTIME", 3); num("VBSHORTTIME", 4);
        num("VBEMPTY", 0); num("VBNULL", 1); num("VBINTEGER", 2); num("VBLONG", 3); num("VBSINGLE", 4);
        num("VBDOUBLE", 5); num("VBCURRENCY", 6); num("VBDATE", 7); num("VBSTRING", 8); num("VBOBJECT", 9);
        num("VBERROR", 10); num("VBBOOLEAN", 11); num("VBVARIANT", 12); num("VBDATAOBJECT", 13);
        num("VBDECIMAL", 14); num("VBBYTE", 17); num("VBLONGLONG", 20); num("VBUSERDEFINEDTYPE", 36); num("VBARRAY", 8192);
        num("VBUPPERCASE", 1); num("VBLOWERCASE", 2); num("VBPROPERCASE", 3); num("VBUNICODE", 64); num("VBFROMUNICODE", 128);
        num("VBBLACK", 0); num("VBRED", 255); num("VBGREEN", 65280); num("VBYELLOW", 65535); num("VBBLUE", 16711680);
        num("VBMAGENTA", 16711935); num("VBCYAN", 16776960); num("VBWHITE", 16777215);
        num("VBTRUE", -1); num("VBFALSE", 0); num("VBUSEDEFAULT", -2);
        num("VBOBJECTERROR", -2147221504LL);
        num("VBMETHOD", 1); num("VBGET", 2); num("VBLET", 4); num("VBSET", 8);
        num("VBNORMALFOCUS", 1); num("VBHIDE", 0);
        return c;
    }();
    if (const auto it = constants.constFind(key); it != constants.constEnd()) {
        *out = it.value();
        return true;
    }
    return false;
}

} // namespace QindaOffice::Vba
