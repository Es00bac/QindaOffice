// SPDX-License-Identifier: GPL-3.0-or-later
// The VBA interpreter: expressions, names and calls (vba_interpreter.h).
//
// AGENT-NOTE (what a name means, first match wins): the procedure's locals
// and parameters (and, inside a Function, its own name for the result);
// the module's variables, constants and procedures; in a document module
// the members of its object (Range in a sheet's module is that sheet's);
// the public variables, constants and procedures of standard modules;
// Enum members; module names (Module1.X, Sheet1.Range); VBA's library and
// constants; Err; the host's globals (Application's members) and constants
// (xlUp). Without Option Explicit an unknown name is a new Variant.

#include "vba_interp_p.h"

#include "vba_builtins.h"
#include "vba_ops.h"

namespace QindaOffice::Vba {

bool Interpreter::Impl::textCompare(const Frame &f) const
{
    return f.instance && f.instance->module && f.instance->module->ast.optionCompareText;
}

VarPtr Interpreter::Impl::implicitVariable(Frame &f, const QString &key, const QString &name)
{
    if (f.instance && f.instance->module && f.instance->module->ast.optionExplicit)
        raise(1004, QStringLiteral("Variable not defined: %1").arg(name));
    auto var = std::make_shared<Variable>();
    f.locals.insert(key, var);
    return var;
}

Binding Interpreter::Impl::resolve(Frame &f, const QString &key, bool forCall)
{
    Binding b;
    if (const auto it = f.locals.constFind(key); it != f.locals.constEnd()) {
        b.kind = Binding::Kind::Variable;
        b.var = it.value();
        return b;
    }
    if (f.result && f.proc && f.proc->key == key && !forCall) {
        b.kind = Binding::Kind::Variable;
        b.var = f.result;
        return b;
    }
    if (Instance *inst = f.instance; inst && inst->module) {
        if (const auto it = inst->vars.constFind(key); it != inst->vars.constEnd()) {
            b.kind = Binding::Kind::Variable;
            b.var = it.value();
            return b;
        }
        if (const Procedure *p = inst->module->anyProcedure(key)) {
            b.kind = Binding::Kind::Procedure;
            b.proc = p;
            b.instance = inst;
            return b;
        }
        if (inst->document && inst->document->hasMember(key)) {
            b.kind = Binding::Kind::Member;
            b.object = inst->document;
            return b;
        }
    }
    for (const QString &m : std::as_const(order)) {
        ModuleRuntime *mod = modules.value(m).get();
        if (mod->ast.kind != ModuleAst::Kind::Standard) continue;
        if (mod->ast.publicVars.value(key, false) || mod->ast.publicConsts.value(key, false)) {
            b.kind = Binding::Kind::Variable;
            b.var = instance(m)->vars.value(key);
            return b;
        }
        if (const Procedure *p = mod->anyProcedure(key); p && p->isPublic) {
            b.kind = Binding::Kind::Procedure;
            b.proc = p;
            b.instance = instance(m);
            return b;
        }
    }
    for (const QString &m : std::as_const(order)) {
        const auto &values = modules.value(m)->ast.enumValues;
        if (const auto it = values.constFind(key); it != values.constEnd()) {
            b.kind = Binding::Kind::Constant;
            b.constant = it.value();
            return b;
        }
    }
    if (ModuleRuntime *mod = module(key); mod && mod->ast.kind != ModuleAst::Kind::Class) {
        b.kind = mod->ast.kind == ModuleAst::Kind::Document ? Binding::Kind::Document : Binding::Kind::Module;
        b.object = mod->ast.kind == ModuleAst::Kind::Document ? instance(key)->document
                                                               : std::make_shared<ModuleObject>(this, key);
        if (b.object) return b;
    }
    if (builtins().contains(key)) {
        b.kind = Binding::Kind::Builtin;
        return b;
    }
    if (builtinConstant(key, &b.constant)) {
        b.kind = Binding::Kind::Constant;
        return b;
    }
    if (key == QLatin1String("ERR")) {
        b.kind = Binding::Kind::Constant;
        b.constant = Value::object(vm->m_err);
        return b;
    }
    if (const std::shared_ptr<Object> globals = vm->m_host->globals(); globals && globals->hasMember(key)) {
        b.kind = Binding::Kind::Global;
        b.object = globals;
        return b;
    }
    if (vm->m_host->constant(key, &b.constant)) {
        b.kind = Binding::Kind::Constant;
        return b;
    }
    return b;
}

Value Interpreter::Impl::callBinding(Frame &f, const Binding &b, const QString &key, const Args &args, bool hasArgs)
{
    Q_UNUSED(f);
    switch (b.kind) {
    case Binding::Kind::Procedure: {
        const Procedure *p = b.proc;
        if (p->kind == Procedure::Kind::PropertyLet || p->kind == Procedure::Kind::PropertySet) {
            const auto getter = b.instance->module->getters.value(key);
            if (!getter) raise(451);
            p = getter.get();
        }
        return invoke(p, b.instance, args);
    }
    case Binding::Kind::Variable:
        if (b.var->type.autoNew && b.var->value.isNothing()) b.var->value = Value::object(newObject(b.var->type.className));
        if (!hasArgs) return b.var->value;
        return index(b.var->value, args);
    case Binding::Kind::Member:
    case Binding::Kind::Global:
        return b.object->invoke(*vm, key, args);
    case Binding::Kind::Builtin: {
        const Builtin &spec = builtins().value(key);
        if (args.size() < spec.minArgs || args.size() > spec.maxArgs) raise(450);
        return spec.fn(*vm, args);
    }
    case Binding::Kind::Constant:
        return hasArgs ? index(b.constant, args) : b.constant;
    case Binding::Kind::Module:
    case Binding::Kind::Document:
        return hasArgs ? b.object->defaultGet(*vm, args) : Value::object(b.object);
    case Binding::Kind::None:
        break;
    }
    raise(35, QStringLiteral("Sub or Function not defined: %1").arg(key));
}

Value Interpreter::Impl::index(const Value &container, const Args &args)
{
    if (container.isArray()) {
        const std::shared_ptr<Array> &array = container.arrayRef();
        if (!array->allocated()) raise(9);
        QList<qint64> indexes;
        for (const CallArg &a : args) {
            if (a.missing) raise(9);
            indexes.append(scalarOf(a.value).toLong());
        }
        return array->items.at(array->offset(indexes));
    }
    if (container.isObject()) {
        if (!container.objectRef()) raise(91);
        return container.objectRef()->defaultGet(*vm, args);
    }
    raise(13);
}

Args Interpreter::Impl::evalArgs(Frame &f, const QList<ArgExpr> &args, bool refs)
{
    Args out;
    out.reserve(args.size());
    for (const ArgExpr &a : args) {
        CallArg c;
        c.name = a.name;
        if (!a.expr) {
            c.missing = true;
            out.append(c);
            continue;
        }
        if (refs && a.expr->kind == Expr::Kind::Name && !a.expr->key.startsWith(QLatin1Char('['))) {
            const Binding b = resolve(f, a.expr->key, false);
            if (b.kind == Binding::Kind::Variable && !b.var->isConst) {
                c.ref = b.var;
                c.value = b.var->value;
                out.append(c);
                continue;
            }
            if (b.kind == Binding::Kind::None) {
                c.ref = implicitVariable(f, a.expr->key, a.expr->name);
                out.append(c);
                continue;
            }
        }
        c.value = eval(f, *a.expr);
        out.append(c);
    }
    return out;
}

Value Interpreter::Impl::withObject(Frame &f, const Expr &e)
{
    Q_UNUSED(e);
    if (f.withStack.isEmpty()) raise(91, QStringLiteral("Invalid or unqualified reference"));
    return f.withStack.last();
}

Value Interpreter::Impl::evalName(Frame &f, const Expr &e)
{
    if (e.key.startsWith(QLatin1Char('['))) {
        // [A1] is Evaluate("A1").
        const std::shared_ptr<Object> globals = vm->m_host->globals();
        if (!globals) raise(424);
        return globals->invoke(*vm, QStringLiteral("EVALUATE"), {CallArg{{}, Value::string(e.name.mid(1, e.name.size() - 2)), false, nullptr}});
    }
    const Binding b = resolve(f, e.key, false);
    if (b.kind == Binding::Kind::None) return implicitVariable(f, e.key, e.name)->value;
    return callBinding(f, b, e.key, {}, false);
}

Value Interpreter::Impl::evalCall(Frame &f, const Expr &e)
{
    const Expr &base = *e.base;
    if (base.kind == Expr::Kind::Name && !base.key.startsWith(QLatin1Char('['))) {
        const Binding b = resolve(f, base.key, true);
        if (b.kind == Binding::Kind::None) raise(35, QStringLiteral("Sub or Function not defined: %1").arg(base.name));
        return callBinding(f, b, base.key, evalArgs(f, e.args, b.kind == Binding::Kind::Procedure), true);
    }
    if (base.kind == Expr::Kind::Member || base.kind == Expr::Kind::Bang) return evalMember(f, base, evalArgs(f, e.args, true));
    return index(eval(f, base), evalArgs(f, e.args, false));
}

Value Interpreter::Impl::evalMember(Frame &f, const Expr &e, const Args &args)
{
    const Value base = e.base->kind == Expr::Kind::WithDot ? withObject(f, e) : eval(f, *e.base);
    if (e.kind == Expr::Kind::Bang) {
        const std::shared_ptr<Object> obj = base.toObject();
        if (!obj) raise(91);
        const Value v = obj->defaultGet(*vm, {CallArg{{}, Value::string(e.name), false, nullptr}});
        return args.isEmpty() ? v : index(v, args);
    }
    if (base.isUdt()) {
        const qsizetype field = base.udtRef()->field(e.name);
        if (field < 0) raise(438, QStringLiteral("Method or data member not found: %1").arg(e.name));
        const Value v = base.udtRef()->values.at(field);
        return args.isEmpty() ? v : index(v, args);
    }
    if (!base.isObject()) raise(424);
    if (!base.objectRef()) raise(91);
    return base.objectRef()->invoke(*vm, e.key, args);
}

std::shared_ptr<Object> Interpreter::Impl::newObject(const QString &key)
{
    if (ModuleRuntime *mod = module(key); mod && mod->ast.kind == ModuleAst::Kind::Class) {
        auto inst = std::make_shared<Instance>();
        inst->module = mod;
        initialize(inst.get());
        auto object = std::make_shared<ClassObject>(this, inst);
        inst->self = object;
        if (const auto init = mod->procs.value(QStringLiteral("CLASS_INITIALIZE"))) invoke(init.get(), inst.get(), {});
        return object;
    }
    if (key == QLatin1String("COLLECTION")) return std::make_shared<Collection>();
    if (key == QLatin1String("DICTIONARY")) return std::make_shared<Dictionary>();
    raise(429, QStringLiteral("Cannot create an object of class %1 here").arg(key));
}

Value Interpreter::Impl::scalarOf(const Value &v)
{
    Value current = v;
    for (int depth = 0; current.isObject() && depth < 4; ++depth) {
        if (!current.objectRef()) raise(91);
        current = current.objectRef()->defaultGet(*vm, {});
    }
    if (current.isObject()) raise(13);
    return current;
}

Value Interpreter::Impl::scalar(Frame &f, const Expr &e)
{
    return scalarOf(eval(f, e));
}

Value Interpreter::Impl::eval(Frame &f, const Expr &e)
{
    switch (e.kind) {
    case Expr::Kind::Literal:
        return e.literal;
    case Expr::Kind::Name:
        return evalName(f, e);
    case Expr::Kind::Member:
    case Expr::Kind::Bang:
        return evalMember(f, e, {});
    case Expr::Kind::Call:
        return evalCall(f, e);
    case Expr::Kind::Unary:
        return unaryOp(e.op, scalar(f, *e.base));
    case Expr::Kind::Binary:
        if (e.op == Expr::Op::Is) return binaryOp(Expr::Op::Is, eval(f, *e.base), eval(f, *e.right), false);
        return binaryOp(e.op, scalar(f, *e.base), scalar(f, *e.right), textCompare(f));
    case Expr::Kind::New:
        return Value::object(newObject(e.key));
    case Expr::Kind::TypeOfIs: {
        const Value v = eval(f, *e.base);
        if (!v.isObject()) raise(424);
        if (!v.objectRef()) return Value::boolean(false);
        const QString type = v.objectRef()->typeName().toUpper();
        return Value::boolean(e.key == QLatin1String("OBJECT") || type == e.key);
    }
    case Expr::Kind::Paren: {
        const Value v = eval(f, *e.base);
        return v.isObject() ? v : v.deepCopy();
    }
    case Expr::Kind::Me:
        if (f.instance && f.instance->document) return Value::object(f.instance->document);
        if (f.instance) {
            if (const std::shared_ptr<Object> self = f.instance->self.lock()) return Value::object(self);
        }
        raise(424, QStringLiteral("Invalid use of Me keyword"));
    case Expr::Kind::WithDot:
        return withObject(f, e);
    }
    raise(5);
}

} // namespace QindaOffice::Vba
