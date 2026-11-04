// SPDX-License-Identifier: GPL-3.0-or-later
// WorksheetFunction (calc_engine's function registry called from VBA),
// Application.Evaluate, and the user-defined functions calc_engine calls
// (user_functions.h): arguments and results converted both ways, the cell
// as Application.Caller, the workbook read-only while one runs, and a time
// budget outside macro runs.

#include "excel_functions.h"

#include "excel_objects.h"

#include "eval.h"
#include "parser.h"

namespace QindaOffice::CalcVba {
namespace {

Calc::Arg toArg(SessionState &st, Vba::Interpreter &vm, const Value &v)
{
    if (v.isObject()) {
        if (const auto *range = dynamic_cast<const RangeObject *>(v.objectRef().get())) {
            Calc::RangeView view{st.indexOf(range->sheetPtr()), range->areas().first()};
            if (range->areas().size() > 1) view.more = std::make_shared<const QVector<Calc::CellRange>>(range->areas().mid(1));
            return view;
        }
        return toCalc(vm.scalar(v));
    }
    if (v.isArray()) {
        const std::shared_ptr<Vba::Array> &a = v.arrayRef();
        Calc::ArrayValue out;
        if (!a->allocated()) return out;
        const bool twoD = a->bounds.size() == 2;
        out.rows = twoD ? qint32(a->bounds[0].second - a->bounds[0].first + 1) : 1;
        out.cols = twoD ? qint32(a->bounds[1].second - a->bounds[1].first + 1) : qint32(a->bounds[0].second - a->bounds[0].first + 1);
        for (qint32 r = 0; r < out.rows; ++r) {
            for (qint32 c = 0; c < out.cols; ++c) {
                const Value item = twoD ? a->items.at(a->offset({a->bounds[0].first + r, a->bounds[1].first + c}))
                                        : a->items.at(a->offset({a->bounds[0].first + c}));
                out.cells.append(toCalc(item.isObject() ? vm.scalar(item) : item));
            }
        }
        return out;
    }
    return toCalc(v);
}

Value fromArg(SessionState &st, const Calc::Arg &arg)
{
    if (const auto *view = std::get_if<Calc::RangeView>(&arg)) {
        if (view->sheet < 0 || view->sheet >= st.wb->sheetCount()) return Value::error(2023);
        QList<Calc::CellRange> areas{view->range};
        if (view->more) areas += *view->more;
        return Value::object(st.multiRange(&st.wb->sheetAt(view->sheet), areas));
    }
    if (const auto *array = std::get_if<Calc::ArrayValue>(&arg)) {
        if (array->isSingleCell()) return toVba(array->cells.first());
        auto out = std::make_shared<Vba::Array>();
        out->bounds = {{1, array->rows}, {1, array->cols}};
        out->items = QList<Value>(qsizetype(array->rows) * array->cols);
        for (qint32 r = 0; r < array->rows; ++r) {
            for (qint32 c = 0; c < array->cols; ++c) out->items[r + qsizetype(c) * array->rows] = toVba(array->cells.at(r * array->cols + c));
        }
        return Value::array(out);
    }
    return toVba(std::get<Calc::Value>(arg));
}

} // namespace

FunctionsObject::FunctionsObject(std::shared_ptr<SessionState> st)
    : m_st(std::move(st))
{
}

bool FunctionsObject::hasMember(const QString &name) const
{
    return Calc::functionRegistry().contains(name);
}

Value FunctionsObject::invoke(Vba::Interpreter &vm, const QString &name, const Args &args)
{
    return callWorksheetFunction(*m_st, name, args, vm);
}

Value callWorksheetFunction(SessionState &st, const QString &name, const Args &args, Vba::Interpreter &vm)
{
    const auto it = Calc::functionRegistry().constFind(name);
    if (it == Calc::functionRegistry().constEnd()) raise(438, QStringLiteral("WorksheetFunction has no function %1").arg(name));
    const Calc::FunctionSpec &spec = it.value();
    if (args.size() < spec.minArgs || args.size() > spec.maxArgs) raise(450);
    QVector<Calc::Arg> converted;
    for (const Vba::CallArg &a : args) {
        auto arg = a.missing ? Calc::Arg(Calc::Value()) : toArg(st, vm, a.value);
        if (const auto *view = std::get_if<Calc::RangeView>(&arg); view && view->more && !spec.acceptsAreas)
            raise(1004, QStringLiteral("This worksheet function does not accept multiple areas"));
        converted.append(arg);
    }
    Calc::EvalContext ctx;
    ctx.host = st.wb;
    ctx.sheet = st.activeSheet;
    ctx.here = st.activeCell;
    ctx.mode = Calc::ArrayMode::Dynamic;
    const Calc::Arg result = spec.fn(ctx, converted);
    if (const auto *value = std::get_if<Calc::Value>(&result); value && std::holds_alternative<Calc::Err>(*value)) {
        raise(1004, QStringLiteral("Unable to get the %1 property of the WorksheetFunction class").arg(name));
    }
    return fromArg(st, result);
}

Value evaluateFormula(SessionState &st, const QString &text)
{
    QString formula = text.trimmed();
    if (formula.startsWith(QLatin1Char('='))) formula = formula.mid(1);
    const Calc::ParseResult parsed = Calc::parseFormula(formula);
    if (!parsed.error.isEmpty() || !parsed.root) return Value::error(2029);
    if (parsed.root->kind == Calc::Node::Kind::Ref) {
        const auto [sheet, range] = st.parseAddress(formula, st.activeSheetPtr());
        return Value::object(st.range(sheet, range));
    }
    Calc::EvalContext ctx;
    ctx.host = st.wb;
    ctx.sheet = st.activeSheet;
    ctx.here = st.activeCell;
    ctx.mode = Calc::ArrayMode::Dynamic;
    return fromArg(st, Calc::evalArg(parsed.root, ctx));
}

// ---- user-defined functions ----

UdfProvider::UdfProvider(std::weak_ptr<SessionState> state, QHash<QString, bool> functions, qint64 budgetMs)
    : m_state(std::move(state))
    , m_functions(std::move(functions))
    , m_budgetMs(budgetMs)
{
}

bool UdfProvider::hasFunction(const QString &name) const
{
    return m_functions.contains(name.toUpper());
}

bool UdfProvider::isVolatile(const QString &name) const
{
    return m_functions.value(name.toUpper(), false);
}

Calc::Arg UdfProvider::call(const QString &name, const QVector<Calc::Arg> &args, const Calc::EvalContext &ctx)
{
    const std::shared_ptr<SessionState> st = m_state.lock();
    if (!st || !st->vm) return Calc::Value(Calc::Err::Name);
    Args vargs;
    for (const Calc::Arg &arg : args) vargs.append(Vba::CallArg{{}, fromArg(*st, arg), false, nullptr});
    // The workbook is read-only to the function, and the cell is its Caller.
    const bool wasReadOnly = st->readOnly;
    const qint32 wasSheet = st->callerSheet;
    const Calc::CellAddr wasCell = st->callerCell;
    st->readOnly = true;
    st->callerSheet = ctx.sheet;
    st->callerCell = ctx.here;
    const bool outermost = st->vm->depth() == 0;
    if (outermost) st->vm->setBudget(0, m_budgetMs);
    const Vba::RunResult r = st->vm->call(st->vm->moduleOf(name), name, vargs);
    if (outermost) st->vm->setBudget(0, 0);
    st->readOnly = wasReadOnly;
    st->callerSheet = wasSheet;
    st->callerCell = wasCell;
    if (!r.ok) {
        st->lastProblem = r.stopped ? QStringLiteral("%1 in %2 took too long and was stopped (#VALUE!)").arg(name, Calc::addrText(ctx.here))
                                    : QStringLiteral("%1 in %2: %3 (#VALUE!)").arg(name, Calc::addrText(ctx.here), r.errorText);
        return Calc::Value(Calc::Err::Value);
    }
    const Value &v = r.value;
    if (v.isEmpty()) return Calc::Value(0.0); // Excel shows an Empty result as 0
    if (v.isObject() || v.isArray()) {
        try {
            return toArg(*st, *st->vm, v);
        } catch (const Vba::VbaError &) {
            return Calc::Value(Calc::Err::Value);
        }
    }
    try {
        return toCalc(v);
    } catch (const Vba::VbaError &) {
        return Calc::Value(Calc::Err::Value);
    }
}

} // namespace QindaOffice::CalcVba
