// SPDX-License-Identifier: GPL-3.0-or-later
// VBA's Information and Interaction functions and arrays (vba_builtins.h):
// IsNumeric, IsEmpty, IsNull, IsObject, IsMissing, IsError, IsArray,
// TypeName, VarType, Array, UBound, LBound, MsgBox, InputBox, DoEvents,
// Beep, CallByName, Error, CreateObject (Scripting.Dictionary only); and
// the functions QindaCalc refuses — Shell, Environ, GetObject, the file
// and registry functions — each with the reason.

#include "vba_builtins.h"

#include "vba_interpreter.h"

namespace QindaOffice::Vba {
namespace {

bool has(const Args &a, int i)
{
    return i < a.size() && !a.at(i).missing;
}

Value raw(const Args &a, int i)
{
    return has(a, i) ? a.at(i).value : Value();
}

Value bound(Interpreter &vm, const Args &a, bool upper)
{
    const Value v = raw(a, 0);
    if (!v.isArray()) raise(13);
    const std::shared_ptr<Array> &array = v.arrayRef();
    const qint64 dim = has(a, 1) ? vm.scalar(a.at(1).value).toLong() : 1;
    if (!array->allocated() || dim < 1 || dim > array->bounds.size()) raise(9);
    const auto &[lo, hi] = array->bounds.at(dim - 1);
    return Value::longValue(upper ? hi : lo);
}

Builtin refused(const QString &what)
{
    return {[what](Interpreter &, const Args &) -> Value { refuse(what); }, 0, 255};
}

} // namespace

void registerInfoBuiltins(QHash<QString, Builtin> &t)
{
    t.insert(QStringLiteral("ISNUMERIC"), {[](Interpreter &vm, const Args &a) {
        const Value v = raw(a, 0).isObject() ? vm.scalar(raw(a, 0)) : raw(a, 0);
        if (v.type() == VType::String) return Value::boolean(parseNumber(v.rawString()).has_value());
        return Value::boolean(v.isEmpty() || (v.isNumeric() && v.type() != VType::Date));
    }, 1, 1});
    t.insert(QStringLiteral("ISEMPTY"), {[](Interpreter &vm, const Args &a) {
        const Value v = raw(a, 0);
        if (v.isObject() && v.objectRef()) return Value::boolean(vm.scalar(v).isEmpty());
        return Value::boolean(v.isEmpty());
    }, 1, 1});
    t.insert(QStringLiteral("ISNULL"), {[](Interpreter &, const Args &a) { return Value::boolean(raw(a, 0).isNull()); }, 1, 1});
    t.insert(QStringLiteral("ISOBJECT"), {[](Interpreter &, const Args &a) { return Value::boolean(raw(a, 0).isObject()); }, 1, 1});
    t.insert(QStringLiteral("ISMISSING"), {[](Interpreter &, const Args &a) {
        const Value v = raw(a, 0);
        return Value::boolean(v.isError() && v.rawInt() == 448);
    }, 1, 1});
    t.insert(QStringLiteral("ISERROR"), {[](Interpreter &, const Args &a) { return Value::boolean(raw(a, 0).isError()); }, 1, 1});
    t.insert(QStringLiteral("ISARRAY"), {[](Interpreter &, const Args &a) { return Value::boolean(raw(a, 0).isArray()); }, 1, 1});
    t.insert(QStringLiteral("TYPENAME"), {[](Interpreter &, const Args &a) { return Value::string(typeName(raw(a, 0))); }, 1, 1});
    t.insert(QStringLiteral("VARTYPE"), {[](Interpreter &, const Args &a) { return Value::integer(varType(raw(a, 0))); }, 1, 1});
    t.insert(QStringLiteral("ARRAY"), {[](Interpreter &, const Args &a) {
        auto array = std::make_shared<Array>();
        array->bounds.append({0, qint64(a.size()) - 1});
        for (const CallArg &arg : a) array->items.append(arg.value);
        return Value::array(array);
    }, 0, 255});
    t.insert(QStringLiteral("UBOUND"), {[](Interpreter &vm, const Args &a) { return bound(vm, a, true); }, 1, 2});
    t.insert(QStringLiteral("LBOUND"), {[](Interpreter &vm, const Args &a) { return bound(vm, a, false); }, 1, 2});
    t.insert(QStringLiteral("MSGBOX"), {[](Interpreter &vm, const Args &a) {
        const ArgList p(a, {QStringLiteral("PROMPT"), QStringLiteral("BUTTONS"), QStringLiteral("TITLE"),
                            QStringLiteral("HELPFILE"), QStringLiteral("CONTEXT")});
        const Value prompt = vm.scalar(p.at(0));
        const QString text = prompt.isNull() ? QStringLiteral("Null") : prompt.toString();
        const int buttons = p.has(1) ? int(vm.scalar(p.at(1)).toLong()) : 0;
        // An empty title is the application's name (the host fills it in).
        const QString title = p.has(2) ? vm.scalar(p.at(2)).toString() : QString();
        return Value::integer(vm.host()->msgBox(text, buttons, title));
    }, 1, 5});
    t.insert(QStringLiteral("INPUTBOX"), {[](Interpreter &vm, const Args &a) {
        const ArgList p(a, {QStringLiteral("PROMPT"), QStringLiteral("TITLE"), QStringLiteral("DEFAULT"), QStringLiteral("XPOS"),
                            QStringLiteral("YPOS"), QStringLiteral("HELPFILE"), QStringLiteral("CONTEXT")});
        const QString prompt = vm.scalar(p.at(0)).toString();
        const QString title = p.has(1) ? vm.scalar(p.at(1)).toString() : QString();
        const QString initial = p.has(2) ? vm.scalar(p.at(2)).toString() : QString();
        const std::optional<QString> answer = vm.host()->inputBox(prompt, title, initial);
        return Value::string(answer.value_or(QString()));
    }, 1, 7});
    t.insert(QStringLiteral("DOEVENTS"), {[](Interpreter &vm, const Args &) {
        vm.host()->doEvents();
        return Value::integer(0);
    }, 0, 0});
    t.insert(QStringLiteral("BEEP"), {[](Interpreter &, const Args &) { return Value(); }, 0, 0});
    t.insert(QStringLiteral("ERROR"), {[](Interpreter &vm, const Args &a) {
        const int n = has(a, 0) ? int(vm.scalar(a.at(0).value).toLong()) : vm.errObject()->number();
        return Value::string(n == 0 ? QString() : n == vm.errObject()->number() && !has(a, 0) ? vm.errObject()->description() : errorText(n));
    }, 0, 1});
    t.insert(QStringLiteral("ERL"), {[](Interpreter &vm, const Args &) { return Value::longValue(vm.erl()); }, 0, 0});
    t.insert(QStringLiteral("CALLBYNAME"), {[](Interpreter &vm, const Args &a) {
        const std::shared_ptr<Object> obj = raw(a, 0).toObject();
        if (!obj) raise(91);
        const QString name = vm.scalar(a.at(1).value).toString().toUpper();
        const qint64 kind = vm.scalar(a.at(2).value).toLong();
        Args rest = a.mid(3);
        if (kind == 4 || kind == 8) { // VbLet / VbSet
            if (rest.isEmpty()) raise(450);
            const Value value = rest.takeLast().value;
            obj->assign(vm, name, rest, value, kind == 8);
            return Value();
        }
        return obj->invoke(vm, name, rest);
    }, 3, 255});
    t.insert(QStringLiteral("CREATEOBJECT"), {[](Interpreter &vm, const Args &a) {
        const QString progId = vm.scalar(a.at(0).value).toString();
        if (progId.compare(QLatin1String("Scripting.Dictionary"), Qt::CaseInsensitive) == 0)
            return Value::object(std::make_shared<Dictionary>());
        refuse(QStringLiteral("CreateObject(\"%1\") (a Windows COM component)").arg(progId));
    }, 1, 2});
    t.insert(QStringLiteral("GETOBJECT"), refused(QStringLiteral("GetObject (a Windows COM component)")));
    t.insert(QStringLiteral("SHELL"), refused(QStringLiteral("Shell (running another program)")));
    t.insert(QStringLiteral("ENVIRON"), refused(QStringLiteral("Environ (the system's environment)")));
    t.insert(QStringLiteral("COMMAND"), refused(QStringLiteral("Command (the program's command line)")));
    t.insert(QStringLiteral("GETSETTING"), refused(QStringLiteral("The registry (GetSetting)")));
    t.insert(QStringLiteral("GETALLSETTINGS"), refused(QStringLiteral("The registry (GetAllSettings)")));
    for (const char *name : {"DIR", "FILELEN", "FILEDATETIME", "GETATTR", "FREEFILE", "EOF", "LOF", "LOC", "CURDIR",
                             "FILEATTR", "INPUTB", "SEEK"}) {
        t.insert(QString::fromLatin1(name), refused(QStringLiteral("File access (%1)").arg(QString::fromLatin1(name))));
    }
}

} // namespace QindaOffice::Vba
