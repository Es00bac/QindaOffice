// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Objects the VBA runtime calls into (M114, D-131): the interface every
// object — a class module's instance, a Collection, Scripting.Dictionary,
// Err, and the host's objects (calc_vba's Application, Range, …) —
// implements, and the arguments a call carries.
//
// AGENT-CONTRACT (host objects): `name` arrives upper-cased. An object
// raises error 438 for a member it does not have (`noMember`), 450 for the
// wrong number of arguments, and 1004 for what Excel calls an
// application-defined error. invoke() is both "get a property" and "call a
// method" (VBA cannot tell them apart at a call site); assign() is Let
// (isSet false) or Set.

#include "vba_value.h"

#include <QHash>

namespace QindaOffice::Vba {

class Interpreter;
struct Variable;

struct CallArg {
    QString name;        // a named argument (Prompt:=…), upper-case; empty when positional
    Value value;
    bool missing = false; // an omitted optional argument: Foo(1, , 3)
    // A ByRef argument's storage (a variable passed to a VBA procedure).
    std::shared_ptr<Variable> ref;
};
using Args = QList<CallArg>;

// Positional-or-named argument access in a builtin's or object's parameter
// order: ArgList(args, {"PROMPT", "BUTTONS", "TITLE"}).
class ArgList {
public:
    ArgList(const Args &args, const QStringList &names);
    [[nodiscard]] bool has(int index) const;
    [[nodiscard]] const Value &at(int index) const; // error 449 when absent
    [[nodiscard]] Value value(int index, const Value &fallback) const;
    [[nodiscard]] int count() const { return int(m_values.size()); }

private:
    QList<const CallArg *> m_values;
};

class Object : public std::enable_shared_from_this<Object> {
public:
    virtual ~Object() = default;
    [[nodiscard]] virtual QString typeName() const = 0;
    virtual Value invoke(Interpreter &vm, const QString &name, const Args &args);
    virtual void assign(Interpreter &vm, const QString &name, const Args &args, const Value &value, bool isSet);
    // The default member: obj(args) and obj used where a value is wanted.
    virtual Value defaultGet(Interpreter &vm, const Args &args);
    virtual void defaultAssign(Interpreter &vm, const Args &args, const Value &value);
    // For Each: the items, or error 438.
    virtual QList<Value> enumerate(Interpreter &vm);
    // Whether `name` (upper-case) is a member: a document module's
    // unqualified names resolve against its object first (Range in a sheet
    // module is that sheet's Range).
    [[nodiscard]] virtual bool hasMember(const QString &name) const;

    [[noreturn]] void noMember(const QString &name) const;
};

// VBA's Collection: items with optional unique string keys (keys compare
// without case), 1-based, Add with Before/After.
class Collection final : public Object {
public:
    [[nodiscard]] QString typeName() const override { return QStringLiteral("Collection"); }
    Value invoke(Interpreter &vm, const QString &name, const Args &args) override;
    Value defaultGet(Interpreter &vm, const Args &args) override;
    QList<Value> enumerate(Interpreter &vm) override;
    [[nodiscard]] bool hasMember(const QString &name) const override;

private:
    qsizetype indexOf(const Value &key) const;
    QList<Value> m_items;
    QList<QString> m_keys; // upper-case; empty for an item without one
};

// Scripting.Dictionary (CreateObject("Scripting.Dictionary")): the one COM
// object Excel macros lean on that needs no Windows — keys of any value
// type, insertion order kept, CompareMode binary (default) or text.
class Dictionary final : public Object {
public:
    [[nodiscard]] QString typeName() const override { return QStringLiteral("Dictionary"); }
    Value invoke(Interpreter &vm, const QString &name, const Args &args) override;
    void assign(Interpreter &vm, const QString &name, const Args &args, const Value &value, bool isSet) override;
    Value defaultGet(Interpreter &vm, const Args &args) override;
    void defaultAssign(Interpreter &vm, const Args &args, const Value &value) override;
    QList<Value> enumerate(Interpreter &vm) override;
    [[nodiscard]] bool hasMember(const QString &name) const override;

private:
    [[nodiscard]] QString keyOf(const Value &key) const;
    QList<Value> m_keys;
    QList<Value> m_items;
    QHash<QString, qsizetype> m_index;
    bool m_textCompare = false;
};

// The Err object.
class ErrObject final : public Object {
public:
    [[nodiscard]] QString typeName() const override { return QStringLiteral("ErrObject"); }
    Value invoke(Interpreter &vm, const QString &name, const Args &args) override;
    void assign(Interpreter &vm, const QString &name, const Args &args, const Value &value, bool isSet) override;
    Value defaultGet(Interpreter &vm, const Args &args) override;
    [[nodiscard]] bool hasMember(const QString &name) const override;
    void set(const VbaError &error);
    void clear();
    [[nodiscard]] int number() const { return m_number; }
    [[nodiscard]] QString description() const { return m_description; }

private:
    int m_number = 0;
    QString m_description;
    QString m_source;
};

} // namespace QindaOffice::Vba
