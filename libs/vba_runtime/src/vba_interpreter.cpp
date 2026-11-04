// SPDX-License-Identifier: GPL-3.0-or-later
// The VBA interpreter: loading, module state, procedure calls, runs and the
// budget (vba_interpreter.h).

#include "vba_interp_p.h"

#include "vba_builtins.h"

namespace QindaOffice::Vba {

constexpr int kMaxDepth = 256;
constexpr int kCheckpointSteps = 2048;

const Procedure *ModuleRuntime::anyProcedure(const QString &key) const
{
    if (const auto it = procs.constFind(key); it != procs.constEnd()) return it.value().get();
    if (const auto it = getters.constFind(key); it != getters.constEnd()) return it.value().get();
    if (const auto it = letters.constFind(key); it != letters.constEnd()) return it.value().get();
    if (const auto it = setters.constFind(key); it != setters.constEnd()) return it.value().get();
    return nullptr;
}

Interpreter::Interpreter(Host *host)
    : m_host(host)
    , m_err(std::make_shared<ErrObject>())
    , m_impl(std::make_unique<Impl>())
{
    m_impl->vm = this;
}

Interpreter::~Interpreter() = default;

bool Interpreter::load(const QList<Source> &sources, QList<CompileError> *errors)
{
    m_impl->modules.clear();
    m_impl->order.clear();
    m_impl->instances.clear();
    m_impl->hoisted.clear();
    bool ok = true;
    for (const Source &source : sources) {
        auto runtime = std::make_shared<ModuleRuntime>();
        CompileError error;
        if (!parseModule(source.name, source.kind, source.code, &runtime->ast, &error)) {
            if (errors) errors->append(error);
            ok = false;
            continue;
        }
        for (const auto &proc : std::as_const(runtime->ast.procedures)) {
            switch (proc->kind) {
            case Procedure::Kind::PropertyGet: runtime->getters.insert(proc->key, proc); break;
            case Procedure::Kind::PropertyLet: runtime->letters.insert(proc->key, proc); break;
            case Procedure::Kind::PropertySet: runtime->setters.insert(proc->key, proc); break;
            default: runtime->procs.insert(proc->key, proc); break;
            }
        }
        m_impl->order.append(runtime->ast.key);
        m_impl->modules.insert(runtime->ast.key, runtime);
    }
    return ok;
}

void Interpreter::reset()
{
    m_impl->instances.clear();
}

bool Interpreter::textCompare() const
{
    const Frame *f = m_impl->current();
    return f && m_impl->textCompare(*f);
}

qint64 Interpreter::erl() const
{
    return m_impl->erl;
}

int Interpreter::depth() const
{
    return int(m_impl->frames.size());
}

Value Interpreter::scalar(const Value &value)
{
    return m_impl->scalarOf(value);
}

std::shared_ptr<Object> Interpreter::newInstance(const QString &classKey)
{
    return m_impl->newObject(classKey);
}

QList<MacroInfo> Interpreter::macros() const
{
    QList<MacroInfo> out;
    for (const QString &key : std::as_const(m_impl->order)) {
        const ModuleRuntime *m = m_impl->modules.value(key).get();
        if (m->ast.kind == ModuleAst::Kind::Class) continue;
        for (const auto &proc : m->ast.procedures) {
            if (proc->kind != Procedure::Kind::Sub || !proc->isPublic) continue;
            bool required = false;
            for (const Param &p : proc->params) required = required || (!p.optional && !p.paramArray);
            if (required) continue;
            MacroInfo info;
            info.module = m->ast.name;
            info.procedure = proc->name;
            info.name = m->ast.kind == ModuleAst::Kind::Document ? m->ast.name + QLatin1Char('.') + proc->name : proc->name;
            out.append(info);
        }
    }
    return out;
}

QHash<QString, bool> Interpreter::userFunctions() const
{
    QHash<QString, bool> out;
    // Application.Volatile anywhere in the function's body.
    const std::function<bool(const StmtList &)> callsVolatile = [&](const StmtList &list) {
        for (const StmtPtr &s : list) {
            if (s->kind == Stmt::Kind::Call && s->target && s->target->kind == Expr::Kind::Member
                && s->target->key == QLatin1String("VOLATILE")) {
                return s->args.isEmpty() || !s->args.first().expr || s->args.first().expr->kind != Expr::Kind::Literal
                    || s->args.first().expr->literal.toBool();
            }
            if (callsVolatile(s->body)) return true;
            for (const StmtList &block : s->blocks) {
                if (callsVolatile(block)) return true;
            }
        }
        return false;
    };
    for (const QString &key : std::as_const(m_impl->order)) {
        const ModuleRuntime *m = m_impl->modules.value(key).get();
        if (m->ast.kind != ModuleAst::Kind::Standard || m->ast.optionPrivate) continue;
        for (const auto &proc : m->ast.procedures) {
            if (proc->kind == Procedure::Kind::Function && proc->isPublic) out.insert(proc->key, callsVolatile(proc->body));
        }
    }
    return out;
}

bool Interpreter::hasProcedure(const QString &module, const QString &procedure) const
{
    const ModuleRuntime *m = m_impl->module(module.toUpper());
    return m && m->procs.contains(procedure.toUpper());
}

QString Interpreter::moduleOf(const QString &procedure) const
{
    for (const QString &key : std::as_const(m_impl->order)) {
        const ModuleRuntime *m = m_impl->modules.value(key).get();
        if (m->ast.kind == ModuleAst::Kind::Standard && m->procs.contains(procedure.toUpper())) return m->ast.name;
    }
    return {};
}

void Interpreter::setBudget(qint64 maxStatements, qint64 maxMilliseconds)
{
    m_impl->maxSteps = maxStatements;
    m_impl->maxMs = maxMilliseconds;
}

RunResult Interpreter::run(const QString &name, const QList<Value> &values)
{
    Args args;
    for (const Value &v : values) args.append(CallArg{{}, v, false, nullptr});
    const qsizetype dot = name.indexOf(QLatin1Char('.'));
    if (dot > 0) return call(name.left(dot), name.mid(dot + 1), args);
    // An unqualified name: the first standard or document module with it.
    for (const QString &key : std::as_const(m_impl->order)) {
        const ModuleRuntime *m = m_impl->modules.value(key).get();
        if (m->ast.kind != ModuleAst::Kind::Class && m->procs.contains(name.toUpper())) return call(m->ast.name, name, args);
    }
    RunResult result;
    result.ok = false;
    result.errorNumber = 35;
    result.errorText = QStringLiteral("Cannot run the macro '%1'. The macro may not be available in this workbook.").arg(name);
    return result;
}

RunResult Interpreter::call(const QString &module, const QString &procedure, const Args &args)
{
    RunResult result;
    ModuleRuntime *m = m_impl->module(module.toUpper());
    const Procedure *proc = m ? m->anyProcedure(procedure.toUpper()) : nullptr;
    if (!proc) {
        result.ok = false;
        result.errorNumber = 35;
        result.errorText = QStringLiteral("Cannot run the macro '%1'. The macro may not be available in this workbook.").arg(procedure);
        return result;
    }
    const bool outermost = m_impl->frames.isEmpty();
    if (outermost) {
        m_stopRequested.store(false);
        m_impl->budgetStart = m_steps;
        m_impl->budgetTimer.start();
        m_impl->checkpointTimer.start();
        m_impl->printLine.clear();
    }
    try {
        result.value = m_impl->invoke(proc, m_impl->instance(m->ast.key), args);
    } catch (VbaError &e) {
        result.ok = false;
        result.errorNumber = e.number;
        result.errorText = e.description;
        result.module = m_impl->errorModule;
        result.line = m_impl->errorLine;
        m_err->set(e);
    } catch (const Interrupt &stop) {
        if (!outermost) throw; // the outermost call reports it
        result.ok = false;
        result.stopped = true;
        result.stopReason = stop.reason;
        result.module = m_impl->errorModule;
        result.line = m_impl->errorLine;
    } catch (const EndRun &) {
        if (!outermost) throw;
        reset();
    }
    if (outermost && !m_impl->printLine.isEmpty()) {
        m_host->debugPrint(m_impl->printLine);
        m_impl->printLine.clear();
    }
    return result;
}

Value Interpreter::runProcedure(const QString &name, const Args &args)
{
    const qsizetype dot = name.lastIndexOf(QLatin1Char('.'));
    const QString moduleName = dot > 0 ? name.left(dot).section(QLatin1Char('!'), -1) : QString();
    const QString procName = (dot > 0 ? name.mid(dot + 1) : name).section(QLatin1Char('!'), -1).toUpper();
    for (const QString &key : std::as_const(m_impl->order)) {
        ModuleRuntime *m = m_impl->modules.value(key).get();
        if (!moduleName.isEmpty() && key != moduleName.toUpper()) continue;
        if (const Procedure *proc = m->anyProcedure(procName); proc && m->ast.kind != ModuleAst::Kind::Class) {
            return m_impl->invoke(proc, m_impl->instance(key), args);
        }
    }
    raise(1004, QStringLiteral("Cannot run the macro '%1'. The macro may not be available in this workbook.").arg(name));
}

// ---- Impl: modules and their variables ----

ModuleRuntime *Interpreter::Impl::module(const QString &key) const
{
    return modules.value(key).get();
}

Instance *Interpreter::Impl::instance(const QString &moduleKey)
{
    auto it = instances.find(moduleKey);
    if (it == instances.end()) {
        auto inst = std::make_shared<Instance>();
        inst->module = module(moduleKey);
        if (inst->module && inst->module->ast.kind == ModuleAst::Kind::Document) {
            inst->document = vm->m_host->documentObject(moduleKey);
        }
        it = instances.insert(moduleKey, inst);
        initialize(inst.get());
    }
    return it.value().get();
}

void Interpreter::Impl::initialize(Instance *inst)
{
    if (inst->initialized || !inst->module) return;
    inst->initialized = true;
    // Constants first (variables' bounds may use them), in order.
    Frame frame;
    frame.instance = inst;
    for (const VarDecl &c : inst->module->ast.constants) {
        auto var = std::make_shared<Variable>();
        var->type = c.type;
        var->isConst = true;
        inst->vars.insert(c.key, var);
        var->value = coerce(scalar(frame, *c.value), c.type);
    }
    for (const VarDecl &v : inst->module->ast.variables) {
        auto var = std::make_shared<Variable>();
        var->type = resolveType(v.type);
        var->value = initialValue(&frame, v);
        inst->vars.insert(v.key, var);
    }
}

const TypeDecl *Interpreter::Impl::typeDecl(const QString &key) const
{
    for (const QString &m : order) {
        const auto &types = modules.value(m)->ast.types;
        if (const auto it = types.constFind(key); it != types.constEnd()) return &it.value();
    }
    return nullptr;
}

TypeSpec Interpreter::Impl::resolveType(TypeSpec type) const
{
    if (type.base == VType::Object && !type.className.isEmpty() && typeDecl(type.className)) type.base = VType::Udt;
    return type;
}

Value Interpreter::Impl::makeUdt(const QString &typeKey)
{
    const TypeDecl *decl = typeDecl(typeKey);
    if (!decl) raise(13, QStringLiteral("User-defined type not defined: %1").arg(typeKey));
    auto udt = std::make_shared<Udt>();
    udt->typeName = decl->name;
    for (const VarDecl &field : decl->fields) {
        udt->fields.append(field.name);
        udt->values.append(initialValue(nullptr, field));
    }
    return Value::udt(udt);
}

Value Interpreter::Impl::initialValue(Frame *f, const VarDecl &decl)
{
    const TypeSpec type = resolveType(decl.type);
    const UdtFactory factory = [this](const QString &key) { return makeUdt(key); };
    Value value = defaultValue(type, factory);
    if (type.isArray && !decl.bounds.isEmpty()) {
        Frame scratch;
        Frame &frame = f ? *f : scratch;
        auto array = value.arrayRef();
        const int base = frame.instance && frame.instance->module ? frame.instance->module->ast.optionBase : 0;
        for (const auto &[lower, upper] : decl.bounds) {
            const qint64 lo = lower ? scalar(frame, *lower).toLong() : base;
            const qint64 hi = scalar(frame, *upper).toLong();
            if (hi < lo) raise(9);
            array->bounds.append({lo, hi});
        }
        array->fixedSize = true;
        const qint64 count = array->count();
        if (count > 50'000'000) raise(7);
        TypeSpec element = type;
        element.isArray = false;
        const Value initial = defaultValue(element, factory);
        array->items.reserve(count);
        for (qint64 i = 0; i < count; ++i) array->items.append(initial.deepCopy());
    }
    return value;
}

const QList<const Stmt *> &Interpreter::Impl::hoistedOf(const Procedure *proc)
{
    auto it = hoisted.find(proc);
    if (it != hoisted.end()) return it.value();
    QList<const Stmt *> found;
    const std::function<void(const StmtList &)> walk = [&](const StmtList &list) {
        for (const StmtPtr &s : list) {
            if (s->kind == Stmt::Kind::Dim || s->kind == Stmt::Kind::Const) found.append(s.get());
            walk(s->body);
            for (const StmtList &block : s->blocks) walk(block);
        }
    };
    walk(proc->body);
    return hoisted.insert(proc, found).value();
}

void Interpreter::Impl::step(Frame &f, int line)
{
    f.line = line;
    const qint64 steps = ++vm->m_steps;
    if (vm->m_stopRequested.load()) throw Interrupt{QStringLiteral("Code execution has been interrupted")};
    if (maxSteps > 0 && steps - budgetStart > maxSteps) throw Interrupt{QStringLiteral("The macro ran too many statements")};
    if (steps % kCheckpointSteps != 0) return;
    if (maxMs > 0 && budgetTimer.elapsed() > maxMs) throw Interrupt{QStringLiteral("The macro ran out of time")};
    if (checkpointTimer.elapsed() >= 40) {
        checkpointTimer.restart();
        if (vm->m_host->checkpoint()) throw Interrupt{QStringLiteral("Code execution has been interrupted")};
    }
}

void Interpreter::Impl::bindParameters(Frame &f, const Procedure *proc, const Args &args, const Value *assigned)
{
    // Property Let/Set: the last parameter is the value assigned.
    const qsizetype params = proc->params.size() - (assigned ? 1 : 0);
    QList<const CallArg *> given(qMax<qsizetype>(params, 0), nullptr);
    QList<const CallArg *> rest; // ParamArray
    qsizetype position = 0;
    for (const CallArg &arg : args) {
        if (!arg.name.isEmpty()) {
            qsizetype found = -1;
            for (qsizetype i = 0; i < params; ++i) {
                if (proc->params.at(i).key == arg.name) found = i;
            }
            if (found < 0) raise(448, QStringLiteral("Named argument not found: %1").arg(arg.name));
            given[found] = &arg;
            continue;
        }
        if (position < params && proc->params.at(position).paramArray) {
            rest.append(&arg);
            continue;
        }
        if (position >= params) raise(450);
        given[position++] = &arg;
    }
    for (qsizetype i = 0; i < params; ++i) {
        const Param &p = proc->params.at(i);
        if (p.paramArray) {
            auto array = std::make_shared<Array>();
            array->bounds.append({0, qint64(rest.size()) - 1});
            for (const CallArg *a : rest) array->items.append(a->value);
            if (rest.isEmpty()) array->bounds = {{0, -1}};
            auto var = std::make_shared<Variable>();
            var->value = Value::array(array);
            f.locals.insert(p.key, var);
            continue;
        }
        const CallArg *arg = given.at(i);
        const TypeSpec type = resolveType(p.type);
        if (!arg || arg->missing) {
            if (!p.optional) raise(449);
            auto var = std::make_shared<Variable>();
            var->type = type;
            if (p.defaultValue) {
                var->value = coerce(scalar(f, *p.defaultValue), type);
            } else if (type.base == VType::Variant && !type.isArray) {
                var->value = Value::error(448); // IsMissing
            } else {
                var->value = defaultValue(type, [this](const QString &k) { return makeUdt(k); });
            }
            f.locals.insert(p.key, var);
            continue;
        }
        // ByRef to a variable of a fitting type shares its storage.
        if (p.byRef && arg->ref
            && (type.base == VType::Variant || type.isArray || (arg->ref->type.base == type.base && !type.isArray))) {
            f.locals.insert(p.key, arg->ref);
            continue;
        }
        auto var = std::make_shared<Variable>();
        var->type = type;
        var->value = type.base == VType::Object || type.base == VType::Variant ? arg->value.deepCopy() : coerce(scalarOf(arg->value), type);
        f.locals.insert(p.key, var);
    }
    if (assigned) {
        const Param &p = proc->params.last();
        auto var = std::make_shared<Variable>();
        var->type = resolveType(p.type);
        var->value = proc->kind == Procedure::Kind::PropertySet || var->type.base == VType::Object || var->type.base == VType::Variant
            ? *assigned : coerce(*assigned, var->type);
        f.locals.insert(p.key, var);
    }
}

Value Interpreter::Impl::invoke(const Procedure *proc, Instance *inst, const Args &args, const Value *assigned)
{
    if (proc->kind == Procedure::Kind::Declare) {
        refuse(QStringLiteral("Declare (calling %1 in a Windows DLL)").arg(proc->name));
    }
    if (frames.size() >= kMaxDepth) raise(28);
    Frame f;
    f.proc = proc;
    f.instance = inst;
    f.line = proc->line;
    frames.append(&f);
    struct Pop {
        QList<Frame *> &frames;
        ~Pop() { frames.removeLast(); }
    } pop{frames};
    bindParameters(f, proc, args, assigned);
    if (proc->kind == Procedure::Kind::Function || proc->kind == Procedure::Kind::PropertyGet) {
        f.result = std::make_shared<Variable>();
        f.result->type = resolveType(proc->returnType);
        f.result->value = defaultValue(f.result->type, [this](const QString &k) { return makeUdt(k); });
    }
    // Every Dim, Static and Const of the procedure exists from its start.
    for (const Stmt *s : hoistedOf(proc)) {
        execDim(f, *s, true);
    }
    const Flow flow = execBlock(f, proc->body);
    if (flow == Flow::End) throw EndRun{};
    if (flow == Flow::GoTo) raise(5, QStringLiteral("Label not defined: %1").arg(f.jumpLabel));
    if (f.inHandler) vm->m_err->clear();
    return f.result ? f.result->value : Value();
}

} // namespace QindaOffice::Vba
