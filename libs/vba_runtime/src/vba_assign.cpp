// SPDX-License-Identifier: GPL-3.0-or-later
// The VBA interpreter: Let and Set (vba_interpreter.h). A Let gives the
// target the value's plain value (an object's default member); a Let to a
// variable holding an object goes to that object's default member —
// `For Each c In Range("A1:A3"): c = c * 2` changes the cells. Arrays and
// Type blocks are assigned by value (a copy); objects by reference.

#include "vba_interp_p.h"

namespace QindaOffice::Vba {

void Interpreter::Impl::assignVariable(const VarPtr &var, const Value &value, bool isSet)
{
    if (var->isConst) raise(1004, QStringLiteral("Assignment to constant not permitted"));
    if (isSet) {
        if (var->type.base != VType::Variant && var->type.base != VType::Object) raise(13);
        if (var->type.isArray) raise(13);
        var->value = value;
        return;
    }
    if (var->value.isObject() && !var->type.isArray && (var->type.base == VType::Object || var->type.base == VType::Variant)) {
        if (!var->value.objectRef()) raise(91);
        var->value.objectRef()->defaultAssign(*vm, {}, scalarOf(value));
        return;
    }
    if (var->type.base == VType::Object && !var->type.isArray) raise(91);
    var->value = coerce(value.isObject() ? scalarOf(value) : value, var->type);
}

void Interpreter::Impl::storeSlot(Value *target, const TypeSpec &type, const Value &value, bool isSet)
{
    if (isSet) {
        *target = value;
        return;
    }
    if (target->isObject() && (type.base == VType::Object || type.base == VType::Variant)) {
        if (!target->objectRef()) raise(91);
        target->objectRef()->defaultAssign(*vm, {}, scalarOf(value));
        return;
    }
    *target = coerce(value.isObject() ? scalarOf(value) : value, type);
}

Value *Interpreter::Impl::slot(Frame &f, const Expr &target, TypeSpec *type)
{
    switch (target.kind) {
    case Expr::Kind::Name: {
        Binding b = resolve(f, target.key, false);
        if (b.kind == Binding::Kind::None) b.var = implicitVariable(f, target.key, target.name);
        else if (b.kind != Binding::Kind::Variable) return nullptr;
        *type = b.var->type;
        return &b.var->value;
    }
    case Expr::Kind::Call: {
        TypeSpec containerType;
        Value *container = slot(f, *target.base, &containerType);
        if (!container || !container->isArray()) return nullptr;
        const std::shared_ptr<Array> &array = container->arrayRef();
        if (!array->allocated()) raise(9);
        QList<qint64> indexes;
        for (const CallArg &a : evalArgs(f, target.args, false)) {
            if (a.missing) raise(9);
            indexes.append(scalarOf(a.value).toLong());
        }
        *type = array->element;
        return &array->items[array->offset(indexes)];
    }
    case Expr::Kind::Member: {
        if (target.base->kind == Expr::Kind::WithDot) return nullptr;
        TypeSpec baseType;
        Value *base = slot(f, *target.base, &baseType);
        if (!base || !base->isUdt()) return nullptr;
        const std::shared_ptr<Udt> &udt = base->udtRef();
        const qsizetype field = udt->field(target.name);
        if (field < 0) raise(438, QStringLiteral("Method or data member not found: %1").arg(target.name));
        *type = TypeSpec();
        if (const TypeDecl *decl = typeDecl(udt->typeName.toUpper()); decl && field < decl->fields.size())
            *type = resolveType(decl->fields.at(field).type);
        return &udt->values[field];
    }
    default:
        return nullptr;
    }
}

void Interpreter::Impl::assign(Frame &f, const Expr &target, const Value &value, bool isSet)
{
    // Variables, array elements and Type fields first.
    if (target.kind != Expr::Kind::Name || !target.key.startsWith(QLatin1Char('['))) {
        if (target.kind == Expr::Kind::Name) {
            const Binding b = resolve(f, target.key, false);
            if (b.kind == Binding::Kind::Variable) {
                assignVariable(b.var, value, isSet);
                return;
            }
            if (b.kind == Binding::Kind::None) {
                assignVariable(implicitVariable(f, target.key, target.name), value, isSet);
                return;
            }
            if (b.kind == Binding::Kind::Procedure) { // a Property Let / Set of this project
                const auto setter = (isSet ? b.instance->module->setters : b.instance->module->letters).value(target.key);
                if (!setter) raise(451);
                const Value v = isSet ? value : scalarOf(value);
                invoke(setter.get(), b.instance, {}, &v);
                return;
            }
            if (b.kind == Binding::Kind::Member || b.kind == Binding::Kind::Global) {
                b.object->assign(*vm, target.key, {}, isSet ? value : scalarOf(value), isSet);
                return;
            }
            raise(1004, QStringLiteral("Function call on left-hand side of assignment must return Variant or Object"));
        }
        TypeSpec type;
        if (Value *s = slot(f, target, &type)) {
            storeSlot(s, type, value, isSet);
            return;
        }
    }
    const Value v = isSet ? value : scalarOf(value);
    switch (target.kind) {
    case Expr::Kind::Name: { // [A1] = 5
        const Value object = evalName(f, target);
        object.toObject()->defaultAssign(*vm, {}, v);
        return;
    }
    case Expr::Kind::Member:
    case Expr::Kind::Bang: {
        const Value base = target.base->kind == Expr::Kind::WithDot ? withObject(f, target) : eval(f, *target.base);
        const std::shared_ptr<Object> obj = base.toObject();
        if (!obj) raise(91);
        if (target.kind == Expr::Kind::Bang) {
            obj->defaultAssign(*vm, {CallArg{{}, Value::string(target.name), false, nullptr}}, v);
        } else {
            obj->assign(*vm, target.key, {}, v, isSet);
        }
        return;
    }
    case Expr::Kind::Call: {
        const Expr &base = *target.base;
        if (base.kind == Expr::Kind::Name) {
            const Binding b = resolve(f, base.key, true);
            const Args args = evalArgs(f, target.args, false);
            switch (b.kind) {
            case Binding::Kind::Variable:
                if (!b.var->value.isObject() || !b.var->value.objectRef()) raise(b.var->value.isObject() ? 91 : 13);
                b.var->value.objectRef()->defaultAssign(*vm, args, v);
                return;
            case Binding::Kind::Procedure: {
                const auto setter = (isSet ? b.instance->module->setters : b.instance->module->letters).value(base.key);
                if (!setter) raise(451);
                invoke(setter.get(), b.instance, args, &v);
                return;
            }
            case Binding::Kind::Member:
            case Binding::Kind::Global:
                b.object->assign(*vm, base.key, args, v, isSet);
                return;
            case Binding::Kind::Document:
            case Binding::Kind::Module:
                b.object->defaultAssign(*vm, args, v);
                return;
            default:
                raise(35, QStringLiteral("Sub or Function not defined: %1").arg(base.name));
            }
        }
        const Args args = evalArgs(f, target.args, false);
        if (base.kind == Expr::Kind::Member) {
            const Value owner = base.base->kind == Expr::Kind::WithDot ? withObject(f, base) : eval(f, *base.base);
            const std::shared_ptr<Object> obj = owner.toObject();
            if (!obj) raise(91);
            obj->assign(*vm, base.key, args, v, isSet);
            return;
        }
        const std::shared_ptr<Object> obj = eval(f, base).toObject();
        if (!obj) raise(91);
        obj->defaultAssign(*vm, args, v);
        return;
    }
    default:
        raise(424);
    }
}

} // namespace QindaOffice::Vba
