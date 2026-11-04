// SPDX-License-Identifier: GPL-3.0-or-later
// The VBA interpreter: statements, loops, and error handling with On Error
// and Resume (vba_interpreter.h).
//
// AGENT-NOTE (how a handler runs): an error thrown inside a statement is
// caught by the innermost execBlock running it. With On Error GoTo, the
// handler (from its label in the procedure's body) runs right there, inside
// that execBlock — so Resume Next returns to the statement after the one
// that failed with every enclosing loop still running, Resume retries it,
// and falling off the end of the handler ends the procedure. An error the
// frame passes on is marked (VbaError::passedBy) so the enclosing blocks of
// the same procedure do not handle it again.

#include "vba_interp_p.h"

#include "vba_builtins.h"
#include "vba_ops.h"

namespace QindaOffice::Vba {

namespace {

int findLabel(const StmtList &list, const QString &label)
{
    for (qsizetype i = 0; i < list.size(); ++i) {
        if (list.at(i)->kind == Stmt::Kind::Label && list.at(i)->label == label) return int(i);
    }
    return -1;
}

} // namespace

Flow Interpreter::Impl::execBlock(Frame &f, const StmtList &list, int from)
{
    for (int i = from; i < list.size(); ++i) {
        const Stmt &s = *list.at(i);
        Flow flow;
        bool handled = false; // the flow comes from an error handler
        try {
            flow = execStmt(f, s);
        } catch (VbaError &e) {
            if (e.passedBy == &f) throw;
            if (errorLine == 0 || e.passedBy == nullptr) {
                errorLine = s.line;
                errorModule = f.proc ? f.proc->moduleKey : QString();
            }
            flow = onError(f, e);
            handled = true;
        }
        switch (flow) {
        case Flow::Normal:
            continue;
        case Flow::Retry:
            // A Resume statement's Retry travels up to the handler's caller;
            // the handler's Retry runs the failed statement again.
            if (!handled) return Flow::Retry;
            --i;
            continue;
        case Flow::GoTo: {
            const int target = findLabel(list, f.jumpLabel);
            if (target < 0) return Flow::GoTo;
            i = target;
            continue;
        }
        default:
            return flow;
        }
    }
    return Flow::Normal;
}

Flow Interpreter::Impl::onError(Frame &f, VbaError &e)
{
    vm->m_err->set(e);
    erl = f.lineNumber;
    if (f.inHandler || f.errorMode == 0) {
        e.passedBy = &f;
        throw;
    }
    errorLine = 0;
    if (f.errorMode == 1) return Flow::Normal; // Resume Next
    const int at = findLabel(f.proc->body, f.errorLabel);
    if (at < 0) {
        e.passedBy = &f;
        throw;
    }
    f.inHandler = true;
    const Flow flow = execBlock(f, f.proc->body, at);
    switch (flow) {
    case Flow::ResumeNext:
        f.inHandler = false;
        vm->m_err->clear();
        return Flow::Normal;
    case Flow::Retry:
        f.inHandler = false;
        vm->m_err->clear();
        return Flow::Retry;
    case Flow::Normal:
        return Flow::ExitProc; // the handler ran to End Sub
    default:
        return flow;
    }
}

Flow Interpreter::Impl::execStmt(Frame &f, const Stmt &s)
{
    step(f, s.line);
    switch (s.kind) {
    case Stmt::Kind::Nop:
        return Flow::Normal;
    case Stmt::Kind::Label:
        if (!s.label.isEmpty() && s.label.at(0).isDigit()) f.lineNumber = s.label.toLongLong();
        return Flow::Normal;
    case Stmt::Kind::Let:
        assign(f, *s.target, eval(f, *s.value), false);
        return Flow::Normal;
    case Stmt::Kind::Set: {
        const Value v = eval(f, *s.value);
        if (!v.isObject()) raise(424);
        assign(f, *s.target, v, true);
        return Flow::Normal;
    }
    case Stmt::Kind::Call: {
        const Expr &t = *s.target;
        if (s.args.isEmpty() && t.kind == Expr::Kind::Call) {
            static_cast<void>(evalCall(f, t));
        } else if (t.kind == Expr::Kind::Member || t.kind == Expr::Kind::Bang) {
            static_cast<void>(evalMember(f, t, evalArgs(f, s.args, false)));
        } else if (t.kind == Expr::Kind::Name) {
            const Binding b = resolve(f, t.key, true);
            if (b.kind == Binding::Kind::None) raise(35, QStringLiteral("Sub or Function not defined: %1").arg(t.name));
            static_cast<void>(callBinding(f, b, t.key, evalArgs(f, s.args, b.kind == Binding::Kind::Procedure), true));
        } else {
            // obj(1) 2 — a call through a value: its default member.
            const Value target = eval(f, t);
            if (!target.isObject()) raise(13);
            static_cast<void>(target.toObject()->defaultGet(*vm, evalArgs(f, s.args, false)));
        }
        return Flow::Normal;
    }
    case Stmt::Kind::Dim:
    case Stmt::Kind::Const:
        return Flow::Normal; // made when the procedure started (hoisted)
    case Stmt::Kind::ReDim:
        execReDim(f, s);
        return Flow::Normal;
    case Stmt::Kind::If:
        for (qsizetype i = 0; i < s.conditions.size(); ++i) {
            const Value c = scalar(f, *s.conditions.at(i));
            if (!c.isNull() && c.toBool()) return execBlock(f, s.blocks.at(i));
        }
        if (s.blocks.size() > s.conditions.size()) return execBlock(f, s.blocks.last());
        return Flow::Normal;
    case Stmt::Kind::Select:
        return execSelect(f, s);
    case Stmt::Kind::For:
        return execFor(f, s);
    case Stmt::Kind::ForEach:
        return execForEach(f, s);
    case Stmt::Kind::Do:
    case Stmt::Kind::While:
        return execDo(f, s);
    case Stmt::Kind::Exit:
        if (s.label == QLatin1String("FOR")) return Flow::ExitFor;
        if (s.label == QLatin1String("DO")) return Flow::ExitDo;
        return Flow::ExitProc;
    case Stmt::Kind::GoTo:
        f.jumpLabel = s.label;
        return Flow::GoTo;
    case Stmt::Kind::OnError:
        vm->m_err->clear();
        if (s.mode == 3) { // GoTo -1: the error is handled; a new one may be
            f.inHandler = false;
            return Flow::Normal;
        }
        f.errorMode = s.mode == 0 ? 0 : s.mode == 1 ? 1 : 2;
        f.errorLabel = s.label;
        if (f.errorMode == 2 && findLabel(f.proc->body, s.label) < 0)
            raise(5, QStringLiteral("Label not defined: %1").arg(s.label));
        return Flow::Normal;
    case Stmt::Kind::Resume:
        if (!f.inHandler) raise(20);
        if (s.mode == 1) return Flow::ResumeNext;
        if (s.mode == 0) return Flow::Retry;
        f.inHandler = false;
        vm->m_err->clear();
        f.jumpLabel = s.label;
        return Flow::GoTo;
    case Stmt::Kind::With: {
        f.withStack.append(eval(f, *s.target));
        struct Pop {
            QList<Value> &stack;
            ~Pop() { stack.removeLast(); }
        } pop{f.withStack};
        return execBlock(f, s.body);
    }
    case Stmt::Kind::Erase:
        for (const VarDecl &d : s.decls) {
            Binding b = resolve(f, d.key, false);
            if (b.kind != Binding::Kind::Variable || !b.var->value.isArray()) raise(13);
            auto array = b.var->value.arrayRef();
            if (array->fixedSize) {
                for (Value &item : array->items) item = defaultValue(array->element, [this](const QString &k) { return makeUdt(k); });
            } else {
                auto empty = std::make_shared<Array>();
                empty->element = array->element;
                b.var->value = Value::array(empty);
            }
        }
        return Flow::Normal;
    case Stmt::Kind::End:
        return Flow::End;
    case Stmt::Kind::Stop:
        throw Interrupt{QStringLiteral("The macro reached a Stop statement")};
    case Stmt::Kind::DebugPrint:
        execPrint(f, s);
        return Flow::Normal;
    case Stmt::Kind::Refused:
        refuse(s.refusal);
    }
    return Flow::Normal;
}

void Interpreter::Impl::execDim(Frame &f, const Stmt &s, bool atEntry)
{
    Q_UNUSED(atEntry);
    const bool isStatic = s.isStatic || (f.proc && f.proc->isStatic);
    for (const VarDecl &d : s.decls) {
        if (f.locals.contains(d.key)) continue;
        if (s.kind == Stmt::Kind::Const) {
            auto var = std::make_shared<Variable>();
            var->type = d.type;
            var->isConst = true;
            var->value = coerce(scalar(f, *d.value), d.type);
            f.locals.insert(d.key, var);
            continue;
        }
        if (isStatic && f.instance && f.proc) {
            QHash<QString, VarPtr> &statics = f.instance->statics[f.proc->key];
            if (!statics.contains(d.key)) {
                auto var = std::make_shared<Variable>();
                var->type = resolveType(d.type);
                var->value = initialValue(&f, d);
                statics.insert(d.key, var);
            }
            f.locals.insert(d.key, statics.value(d.key));
            continue;
        }
        auto var = std::make_shared<Variable>();
        var->type = resolveType(d.type);
        var->value = initialValue(&f, d);
        f.locals.insert(d.key, var);
    }
}

void Interpreter::Impl::execReDim(Frame &f, const Stmt &s)
{
    for (const VarDecl &d : s.decls) {
        Binding b = resolve(f, d.key, false);
        VarPtr var = b.kind == Binding::Kind::Variable ? b.var : implicitVariable(f, d.key, d.name);
        if (var->value.isArray() && var->value.arrayRef()->fixedSize) raise(10);
        auto array = std::make_shared<Array>();
        const std::shared_ptr<Array> old = var->value.isArray() ? var->value.arrayRef() : nullptr;
        array->element = d.type.base != VType::Variant || !old ? resolveType(d.type) : old->element;
        array->element.isArray = false;
        const int base = f.instance && f.instance->module ? f.instance->module->ast.optionBase : 0;
        for (const auto &[lower, upper] : d.bounds) {
            const qint64 lo = lower ? scalar(f, *lower).toLong() : base;
            const qint64 hi = scalar(f, *upper).toLong();
            if (hi < lo - 1) raise(9);
            array->bounds.append({lo, hi});
        }
        const qint64 count = array->count();
        if (count > 50'000'000) raise(7);
        const Value initial = defaultValue(array->element, [this](const QString &k) { return makeUdt(k); });
        array->items.reserve(count);
        for (qint64 i = 0; i < count; ++i) array->items.append(initial.deepCopy());
        if (s.preserve && old && old->allocated()) {
            // Preserve: only the last dimension may change.
            if (old->bounds.size() != array->bounds.size()) raise(9);
            for (qsizetype dim = 0; dim + 1 < array->bounds.size(); ++dim) {
                if (old->bounds.at(dim) != array->bounds.at(dim)) raise(9);
            }
            QList<qint64> index(old->bounds.size(), 0);
            for (qint64 k = 0; k < old->count(); ++k) {
                qint64 rest = k;
                for (qsizetype dim = 0; dim < old->bounds.size(); ++dim) {
                    const qint64 extent = old->bounds.at(dim).second - old->bounds.at(dim).first + 1;
                    index[dim] = old->bounds.at(dim).first + rest % extent;
                    rest /= extent;
                }
                const auto &[lo, hi] = array->bounds.last();
                if (index.last() < lo || index.last() > hi) continue;
                array->items[array->offset(index)] = old->items.at(k);
            }
        }
        var->value = Value::array(array);
    }
}

Flow Interpreter::Impl::execFor(Frame &f, const Stmt &s)
{
    const Value start = scalar(f, *s.value);
    const Value end = scalar(f, *s.limit);
    const Value stepValue = s.step ? scalar(f, *s.step) : Value::integer(1);
    const double last = end.toDouble();
    const double stepBy = stepValue.toDouble();
    assign(f, *s.target, start, false);
    while (true) {
        const double counter = scalar(f, *s.target).toDouble();
        if (stepBy >= 0 ? counter > last : counter < last) return Flow::Normal;
        step(f, s.line);
        const Flow flow = execBlock(f, s.body);
        if (flow == Flow::ExitFor) return Flow::Normal;
        if (flow != Flow::Normal) return flow;
        const Value next = binaryOp(Expr::Op::Add, scalar(f, *s.target), stepValue, false);
        assign(f, *s.target, next, false);
    }
}

Flow Interpreter::Impl::execForEach(Frame &f, const Stmt &s)
{
    const Value group = eval(f, *s.value);
    QList<Value> items;
    if (group.isArray()) {
        items = group.arrayRef()->items;
    } else if (group.isObject()) {
        if (!group.objectRef()) raise(91);
        items = group.objectRef()->enumerate(*vm);
    } else {
        raise(92, QStringLiteral("For Each may only iterate over a collection object or an array"));
    }
    for (const Value &item : std::as_const(items)) {
        assign(f, *s.target, item, item.isObject());
        const Flow flow = execBlock(f, s.body);
        if (flow == Flow::ExitFor) return Flow::Normal;
        if (flow != Flow::Normal) return flow;
    }
    return Flow::Normal;
}

Flow Interpreter::Impl::execDo(Frame &f, const Stmt &s)
{
    const auto holds = [&] {
        if (!s.value) return true;
        const Value c = scalar(f, *s.value);
        const bool truth = !c.isNull() && c.toBool();
        return s.until ? !truth : truth;
    };
    if (s.kind == Stmt::Kind::While || s.testFirst) {
        while (holds()) {
            step(f, s.line); // an empty loop still reaches the checkpoint and the budget
            const Flow flow = execBlock(f, s.body);
            if (flow == Flow::ExitDo && s.kind == Stmt::Kind::Do) return Flow::Normal;
            if (flow != Flow::Normal) return flow;
        }
        return Flow::Normal;
    }
    do {
        step(f, s.line);
        const Flow flow = execBlock(f, s.body);
        if (flow == Flow::ExitDo) return Flow::Normal;
        if (flow != Flow::Normal) return flow;
    } while (holds());
    return Flow::Normal;
}

Flow Interpreter::Impl::execSelect(Frame &f, const Stmt &s)
{
    const Value test = scalar(f, *s.value);
    const bool text = textCompare(f);
    for (qsizetype i = 0; i < s.cases.size(); ++i) {
        const QList<CaseClause> &clauses = s.cases.at(i);
        bool hit = clauses.isEmpty(); // Case Else
        for (const CaseClause &c : clauses) {
            const Value first = scalar(f, *c.first);
            if (c.kind == CaseClause::Kind::Range) {
                const Value second = scalar(f, *c.second);
                const auto lo = compareValues(test, first, text);
                const auto hi = compareValues(test, second, text);
                hit = lo && hi && *lo >= 0 && *hi <= 0;
            } else {
                const Value r = binaryOp(c.kind == CaseClause::Kind::Is ? c.op : Expr::Op::Eq, test, first, text);
                hit = !r.isNull() && r.toBool();
            }
            if (hit) break;
        }
        if (hit) return execBlock(f, s.blocks.at(i));
    }
    return Flow::Normal;
}

void Interpreter::Impl::execPrint(Frame &f, const Stmt &s)
{
    // Numbers print with a space for the sign and one after; ',' moves to
    // the next 14-column zone; a trailing ';' or ',' keeps the line open.
    QString sep;
    for (const auto &[expr, separator] : s.printItems) {
        if (expr) {
            const Value v = scalar(f, *expr);
            QString text;
            if (v.isNull()) text = QStringLiteral("Null");
            else if (v.isNumeric() && v.type() != VType::Date && v.type() != VType::Boolean)
                text = (v.toDouble() >= 0 ? QStringLiteral(" ") : QString()) + v.toString() + QLatin1Char(' ');
            else if (v.isError()) text = v.toString();
            else text = v.toString();
            printLine += text;
        }
        sep = separator;
        if (sep == QLatin1String(",")) {
            const qsizetype pad = 14 - printLine.size() % 14;
            printLine += QString(pad, QLatin1Char(' '));
        }
    }
    if (sep.isEmpty()) {
        vm->m_host->debugPrint(printLine);
        printLine.clear();
    }
}

} // namespace QindaOffice::Vba
