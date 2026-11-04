// SPDX-License-Identifier: GPL-3.0-or-later
// Objects made of VBA code (vba_interp_p.h): a class module's instances
// (public variables, Property Get/Let/Set, Subs and Functions as members)
// and a standard module named as a qualifier (Module1.Macro).

#include "vba_interp_p.h"

namespace QindaOffice::Vba {

ClassObject::ClassObject(Interpreter::Impl *impl, std::shared_ptr<Instance> instance)
    : m_impl(impl)
    , m_instance(std::move(instance))
{
}

QString ClassObject::typeName() const
{
    return m_instance->module ? m_instance->module->ast.name : QStringLiteral("Object");
}

bool ClassObject::hasMember(const QString &name) const
{
    const ModuleRuntime *m = m_instance->module;
    if (!m) return false;
    if (const Procedure *p = m->anyProcedure(name)) return p->isPublic;
    return m->ast.publicVars.value(name, false);
}

Value ClassObject::invoke(Interpreter &vm, const QString &name, const Args &args)
{
    Q_UNUSED(vm);
    const ModuleRuntime *m = m_instance->module;
    if (const auto getter = m->getters.value(name); getter && getter->isPublic) {
        return m_impl->invoke(getter.get(), m_instance.get(), args);
    }
    if (const auto proc = m->procs.value(name); proc && proc->isPublic) {
        return m_impl->invoke(proc.get(), m_instance.get(), args);
    }
    if (m->ast.publicVars.value(name, false)) {
        const Value v = m_instance->vars.value(name)->value;
        return args.isEmpty() ? v : m_impl->index(v, args);
    }
    noMember(name);
}

void ClassObject::assign(Interpreter &vm, const QString &name, const Args &args, const Value &value, bool isSet)
{
    const ModuleRuntime *m = m_instance->module;
    const auto setter = (isSet ? m->setters : m->letters).value(name);
    if (setter && setter->isPublic) {
        m_impl->invoke(setter.get(), m_instance.get(), args, &value);
        return;
    }
    if (m->ast.publicVars.value(name, false) && args.isEmpty()) {
        m_impl->assignVariable(m_instance->vars.value(name), value, isSet);
        return;
    }
    Object::assign(vm, name, args, value, isSet);
}

Value ClassObject::defaultGet(Interpreter &vm, const Args &args)
{
    Q_UNUSED(vm);
    Q_UNUSED(args);
    // VB_UserMemId = 0 (a class's default member) is an attribute this
    // runtime does not read; a class object has no default value.
    raise(438);
}

ModuleObject::ModuleObject(Interpreter::Impl *impl, QString moduleKey)
    : m_impl(impl)
    , m_key(std::move(moduleKey))
{
}

bool ModuleObject::hasMember(const QString &name) const
{
    const ModuleRuntime *m = m_impl->module(m_key);
    return m && (m->anyProcedure(name) || m->ast.publicVars.contains(name) || m->ast.publicConsts.contains(name));
}

Value ModuleObject::invoke(Interpreter &vm, const QString &name, const Args &args)
{
    Q_UNUSED(vm);
    const ModuleRuntime *m = m_impl->module(m_key);
    Instance *inst = m_impl->instance(m_key);
    if (const Procedure *p = m ? m->anyProcedure(name) : nullptr) {
        if (p->kind == Procedure::Kind::PropertyLet || p->kind == Procedure::Kind::PropertySet) {
            const auto getter = m->getters.value(name);
            if (!getter) raise(451);
            p = getter.get();
        }
        return m_impl->invoke(p, inst, args);
    }
    if (const VarPtr var = inst->vars.value(name)) return args.isEmpty() ? var->value : m_impl->index(var->value, args);
    noMember(name);
}

void ModuleObject::assign(Interpreter &vm, const QString &name, const Args &args, const Value &value, bool isSet)
{
    const ModuleRuntime *m = m_impl->module(m_key);
    Instance *inst = m_impl->instance(m_key);
    if (const auto setter = (isSet ? m->setters : m->letters).value(name)) {
        m_impl->invoke(setter.get(), inst, args, &value);
        return;
    }
    if (const VarPtr var = inst->vars.value(name); var && args.isEmpty()) {
        m_impl->assignVariable(var, value, isSet);
        return;
    }
    Object::assign(vm, name, args, value, isSet);
}

} // namespace QindaOffice::Vba
