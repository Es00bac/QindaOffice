// SPDX-License-Identifier: GPL-3.0-or-later
// The object interface's defaults, argument access, and the built-in
// objects: Collection, Scripting.Dictionary and Err (vba_object.h).

#include "vba_object.h"

#include "vba_interpreter.h"
#include "vba_ops.h"

namespace QindaOffice::Vba {

ArgList::ArgList(const Args &args, const QStringList &names)
{
    m_values = QList<const CallArg *>(names.size(), nullptr);
    int position = 0;
    for (const CallArg &arg : args) {
        int at = position;
        if (!arg.name.isEmpty()) {
            at = int(names.indexOf(arg.name));
            if (at < 0) raise(448, QStringLiteral("Named argument not found: %1").arg(arg.name));
        } else {
            ++position;
        }
        if (at >= m_values.size()) raise(450);
        if (!arg.missing) m_values[at] = &arg;
    }
}

bool ArgList::has(int index) const
{
    return index < m_values.size() && m_values.at(index) != nullptr;
}

const Value &ArgList::at(int index) const
{
    if (!has(index)) raise(449);
    return m_values.at(index)->value;
}

Value ArgList::value(int index, const Value &fallback) const
{
    return has(index) ? m_values.at(index)->value : fallback;
}

Value Object::invoke(Interpreter &vm, const QString &name, const Args &args)
{
    Q_UNUSED(vm);
    Q_UNUSED(args);
    noMember(name);
}

void Object::assign(Interpreter &vm, const QString &name, const Args &args, const Value &value, bool isSet)
{
    // obj.Offset(1, 0) = 5: the member's result takes the value through
    // its own default member.
    const Value target = invoke(vm, name, args);
    if (!target.isObject() || !target.objectRef()) noMember(name);
    if (isSet) noMember(name);
    target.objectRef()->defaultAssign(vm, {}, value);
}

Value Object::defaultGet(Interpreter &vm, const Args &args)
{
    Q_UNUSED(vm);
    Q_UNUSED(args);
    raise(438);
}

void Object::defaultAssign(Interpreter &vm, const Args &args, const Value &value)
{
    Q_UNUSED(vm);
    Q_UNUSED(args);
    Q_UNUSED(value);
    raise(438);
}

QList<Value> Object::enumerate(Interpreter &vm)
{
    Q_UNUSED(vm);
    raise(438);
}

bool Object::hasMember(const QString &name) const
{
    Q_UNUSED(name);
    return false;
}

void Object::noMember(const QString &name) const
{
    raise(438, QStringLiteral("Object doesn't support this property or method: %1.%2").arg(typeName(), name));
}

// ---- Collection ----

bool Collection::hasMember(const QString &name) const
{
    static const QStringList members = {QStringLiteral("ADD"), QStringLiteral("COUNT"), QStringLiteral("ITEM"), QStringLiteral("REMOVE")};
    return members.contains(name);
}

qsizetype Collection::indexOf(const Value &key) const
{
    if (key.type() == VType::String) {
        const qsizetype at = m_keys.indexOf(key.rawString().toUpper());
        if (at < 0) raise(5);
        return at;
    }
    const qint64 n = key.toLong();
    if (n < 1 || n > m_items.size()) raise(9);
    return qsizetype(n - 1);
}

Value Collection::invoke(Interpreter &vm, const QString &name, const Args &args)
{
    if (name == QLatin1String("COUNT")) return Value::longValue(m_items.size());
    if (name == QLatin1String("ITEM")) return defaultGet(vm, args);
    if (name == QLatin1String("ADD")) {
        const ArgList a(args, {QStringLiteral("ITEM"), QStringLiteral("KEY"), QStringLiteral("BEFORE"), QStringLiteral("AFTER")});
        QString key;
        if (a.has(1)) {
            key = vm.scalar(a.at(1)).toString().toUpper();
            if (m_keys.contains(key)) raise(457);
        }
        qsizetype at = m_items.size();
        if (a.has(2)) at = indexOf(vm.scalar(a.at(2)));
        else if (a.has(3)) at = indexOf(vm.scalar(a.at(3))) + 1;
        m_items.insert(at, a.at(0));
        m_keys.insert(at, key);
        return {};
    }
    if (name == QLatin1String("REMOVE")) {
        const ArgList a(args, {QStringLiteral("INDEX")});
        const qsizetype at = indexOf(vm.scalar(a.at(0)));
        m_items.removeAt(at);
        m_keys.removeAt(at);
        return {};
    }
    noMember(name);
}

Value Collection::defaultGet(Interpreter &vm, const Args &args)
{
    const ArgList a(args, {QStringLiteral("INDEX")});
    return m_items.at(indexOf(vm.scalar(a.at(0))));
}

QList<Value> Collection::enumerate(Interpreter &vm)
{
    Q_UNUSED(vm);
    return m_items;
}

// ---- Scripting.Dictionary ----

bool Dictionary::hasMember(const QString &name) const
{
    static const QStringList members = {QStringLiteral("ADD"), QStringLiteral("EXISTS"), QStringLiteral("ITEM"),
                                        QStringLiteral("ITEMS"), QStringLiteral("KEYS"), QStringLiteral("KEY"),
                                        QStringLiteral("COUNT"), QStringLiteral("REMOVE"), QStringLiteral("REMOVEALL"),
                                        QStringLiteral("COMPAREMODE")};
    return members.contains(name);
}

QString Dictionary::keyOf(const Value &key) const
{
    if (key.isObject()) return QStringLiteral("o:%1").arg(quintptr(key.objectRef().get()));
    if (key.type() == VType::String) return QStringLiteral("s:") + (m_textCompare ? key.rawString().toUpper() : key.rawString());
    if (key.isEmpty()) return QStringLiteral("e:");
    if (key.isNumeric()) return QStringLiteral("n:") + QString::number(key.toDouble(), 'g', 17);
    return QStringLiteral("v:") + key.toString();
}

static Value arrayOf(const QList<Value> &values)
{
    auto array = std::make_shared<Array>();
    array->bounds.append({0, qint64(values.size()) - 1});
    array->items = values;
    return Value::array(array);
}

Value Dictionary::invoke(Interpreter &vm, const QString &name, const Args &args)
{
    if (name == QLatin1String("COUNT")) return Value::longValue(m_items.size());
    if (name == QLatin1String("ITEMS")) return arrayOf(m_items);
    if (name == QLatin1String("KEYS")) return arrayOf(m_keys);
    if (name == QLatin1String("COMPAREMODE")) return Value::longValue(m_textCompare ? 1 : 0);
    if (name == QLatin1String("ITEM")) return defaultGet(vm, args);
    if (name == QLatin1String("REMOVEALL")) {
        m_keys.clear();
        m_items.clear();
        m_index.clear();
        return {};
    }
    const ArgList a(args, {QStringLiteral("KEY"), QStringLiteral("ITEM")});
    const Value key = a.at(0).isObject() ? a.at(0) : vm.scalar(a.at(0));
    const QString k = keyOf(key);
    if (name == QLatin1String("EXISTS")) return Value::boolean(m_index.contains(k));
    if (name == QLatin1String("ADD")) {
        if (m_index.contains(k)) raise(457);
        m_index.insert(k, m_keys.size());
        m_keys.append(key);
        m_items.append(a.value(1, Value()));
        return {};
    }
    if (name == QLatin1String("REMOVE")) {
        const qsizetype at = m_index.value(k, -1);
        if (at < 0) raise(32811, QStringLiteral("Method 'Remove' of object 'IDictionary' failed"));
        m_keys.removeAt(at);
        m_items.removeAt(at);
        m_index.clear();
        for (qsizetype i = 0; i < m_keys.size(); ++i) m_index.insert(keyOf(m_keys.at(i)), i);
        return {};
    }
    noMember(name);
}

void Dictionary::assign(Interpreter &vm, const QString &name, const Args &args, const Value &value, bool isSet)
{
    if (name == QLatin1String("COMPAREMODE")) {
        if (!m_items.isEmpty()) raise(5);
        m_textCompare = vm.scalar(value).toLong() == 1;
        return;
    }
    if (name == QLatin1String("ITEM")) {
        defaultAssign(vm, args, value);
        return;
    }
    if (name == QLatin1String("KEY")) { // d.Key(old) = new
        const ArgList a(args, {QStringLiteral("KEY")});
        const qsizetype at = m_index.value(keyOf(vm.scalar(a.at(0))), -1);
        if (at < 0) raise(32811, QStringLiteral("Method 'Key' of object 'IDictionary' failed"));
        if (m_index.contains(keyOf(value))) raise(457);
        m_keys[at] = value;
        m_index.clear();
        for (qsizetype i = 0; i < m_keys.size(); ++i) m_index.insert(keyOf(m_keys.at(i)), i);
        return;
    }
    Object::assign(vm, name, args, value, isSet);
}

Value Dictionary::defaultGet(Interpreter &vm, const Args &args)
{
    const ArgList a(args, {QStringLiteral("KEY")});
    const Value key = a.at(0).isObject() ? a.at(0) : vm.scalar(a.at(0));
    const QString k = keyOf(key);
    // Reading a missing key adds it, as the Scripting runtime does.
    if (!m_index.contains(k)) {
        m_index.insert(k, m_keys.size());
        m_keys.append(key);
        m_items.append(Value());
    }
    return m_items.at(m_index.value(k));
}

void Dictionary::defaultAssign(Interpreter &vm, const Args &args, const Value &value)
{
    const ArgList a(args, {QStringLiteral("KEY")});
    const Value key = a.at(0).isObject() ? a.at(0) : vm.scalar(a.at(0));
    const QString k = keyOf(key);
    if (const auto it = m_index.constFind(k); it != m_index.constEnd()) {
        m_items[it.value()] = value;
        return;
    }
    m_index.insert(k, m_keys.size());
    m_keys.append(key);
    m_items.append(value);
}

QList<Value> Dictionary::enumerate(Interpreter &vm)
{
    Q_UNUSED(vm);
    return m_keys;
}

// ---- Err ----

bool ErrObject::hasMember(const QString &name) const
{
    static const QStringList members = {QStringLiteral("NUMBER"), QStringLiteral("DESCRIPTION"), QStringLiteral("SOURCE"),
                                        QStringLiteral("RAISE"), QStringLiteral("CLEAR"), QStringLiteral("HELPFILE"),
                                        QStringLiteral("HELPCONTEXT"), QStringLiteral("LASTDLLERROR")};
    return members.contains(name);
}

void ErrObject::set(const VbaError &error)
{
    m_number = error.number;
    m_description = error.description;
    m_source = error.source.isEmpty() ? QStringLiteral("VBAProject") : error.source;
}

void ErrObject::clear()
{
    m_number = 0;
    m_description.clear();
    m_source.clear();
}

Value ErrObject::invoke(Interpreter &vm, const QString &name, const Args &args)
{
    if (name == QLatin1String("NUMBER")) return Value::longValue(m_number);
    if (name == QLatin1String("DESCRIPTION")) return Value::string(m_description);
    if (name == QLatin1String("SOURCE")) return Value::string(m_source);
    if (name == QLatin1String("HELPFILE")) return Value::string({});
    if (name == QLatin1String("HELPCONTEXT") || name == QLatin1String("LASTDLLERROR")) return Value::longValue(0);
    if (name == QLatin1String("CLEAR")) {
        clear();
        return {};
    }
    if (name == QLatin1String("RAISE")) {
        const ArgList a(args, {QStringLiteral("NUMBER"), QStringLiteral("SOURCE"), QStringLiteral("DESCRIPTION"),
                               QStringLiteral("HELPFILE"), QStringLiteral("HELPCONTEXT")});
        const int number = int(vm.scalar(a.at(0)).toLong());
        VbaError e;
        e.number = number;
        e.description = a.has(2) ? vm.scalar(a.at(2)).toString() : errorText(number);
        e.source = a.has(1) ? vm.scalar(a.at(1)).toString() : QString();
        throw e;
    }
    noMember(name);
}

void ErrObject::assign(Interpreter &vm, const QString &name, const Args &args, const Value &value, bool isSet)
{
    if (name == QLatin1String("NUMBER")) {
        m_number = int(vm.scalar(value).toLong());
        if (m_description.isEmpty()) m_description = errorText(m_number);
        return;
    }
    if (name == QLatin1String("DESCRIPTION")) {
        m_description = vm.scalar(value).toString();
        return;
    }
    if (name == QLatin1String("SOURCE")) {
        m_source = vm.scalar(value).toString();
        return;
    }
    Object::assign(vm, name, args, value, isSet);
}

Value ErrObject::defaultGet(Interpreter &vm, const Args &args)
{
    Q_UNUSED(vm);
    Q_UNUSED(args);
    return Value::longValue(m_number);
}

} // namespace QindaOffice::Vba
