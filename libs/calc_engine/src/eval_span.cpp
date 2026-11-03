// SPDX-License-Identifier: GPL-3.0-or-later
// 3-D references in the evaluator (M103, D-119): which sheets a reference
// reaches and what a function call receives for one. See eval_refs.h.
//
// AGENT-NOTE: a 3-D reference is not one range, so the evaluator never
// builds a RangeView for it. At the one place arguments are made
// (buildCallArgs) it becomes one ordinary RangeView per sheet — SUM(Sheet1:
// Sheet3!A1) is SUM(Sheet1!A1, Sheet2!A1, Sheet3!A1) — which is exactly what
// the functions Excel allows it in compute over: they aggregate their
// arguments. Anywhere else a span is #VALUE! (Excel shows =Sheet1:Sheet3!A1
// as #VALUE!, and every function outside the list as the same).

#include "eval_refs.h"

#include <QSet>

#include <algorithm>

namespace QindaOffice::Calc::EvalRefs {

QVector<qint32> sheetsOf(const RangeRef &ref, const EvalContext &ctx)
{
    bool ok = false;
    const qint32 first = resolveSheet(ref, ctx, &ok);
    if (!ok) {
        return {};
    }
    if (!ref.isSpan()) {
        return {first};
    }
    // The ends are names; their POSITIONS now say which sheets lie between
    // (another workbook's sheet numbers are consecutive within the book).
    const QString end = unquotedSheetName(ref.sheetEnd);
    const qint32 last = ref.isExternal() ? (ref.book > 0 ? ctx.host->externalSheetId(ref.book, end) : -1)
                                         : ctx.host->sheetIndex(end);
    if (last < 0) {
        return {};
    }
    QVector<qint32> out;
    for (qint32 sheet = std::min(first, last); sheet <= std::max(first, last); ++sheet) {
        if (ref.isExternal() && ctx.host->sheetName(sheet).isEmpty()) {
            return {}; // a sheet of the span the link has no values for
        }
        out.append(sheet);
    }
    return out;
}

bool spanFunction(const QString &upperName)
{
    // AGENT-GUARD: `upperName` is upper case — Node::makeCall upper-cases a
    // call's name, which is what every caller passes.
    // Microsoft's list of the functions that take 3-D references, with the
    // pre-2010 names of the deviation functions.
    static const QSet<QString> names{
        QStringLiteral("SUM"),     QStringLiteral("AVERAGE"), QStringLiteral("AVERAGEA"), QStringLiteral("COUNT"),
        QStringLiteral("COUNTA"),  QStringLiteral("MAX"),     QStringLiteral("MAXA"),    QStringLiteral("MIN"),
        QStringLiteral("MINA"),    QStringLiteral("PRODUCT"), QStringLiteral("STDEV"),   QStringLiteral("STDEVP"),
        QStringLiteral("STDEV.S"), QStringLiteral("STDEV.P"), QStringLiteral("STDEVA"),  QStringLiteral("STDEVPA"),
        QStringLiteral("VAR"),     QStringLiteral("VARP"),    QStringLiteral("VAR.S"),   QStringLiteral("VAR.P"),
        QStringLiteral("VARA"),    QStringLiteral("VARPA")};
    return names.contains(upperName);
}

namespace {

// The 3-D reference `argNode` stands for: a reference node, or a name whose
// range (or whose formula body, when that is one reference) spans sheets.
std::optional<RangeRef> spanOf(const NodePtr &argNode, const EvalContext &ctx)
{
    if (argNode->kind == Node::Kind::Ref) {
        return argNode->ref.isSpan() ? std::optional<RangeRef>(argNode->ref) : std::nullopt;
    }
    if (argNode->kind != Node::Kind::Name || ctx.host == nullptr || argNode->text.startsWith(QLatin1Char('['))
        || ctx.locals.contains(argNode->text.toUpper())) {
        return std::nullopt;
    }
    if (const NodePtr body = ctx.host->nameFormula(argNode->text, ctx.sheet)) {
        const NodePtr here = shiftNodeWrapped(body, ctx.here.row, ctx.here.col);
        if (here->kind == Node::Kind::Ref && here->ref.isSpan()) {
            return here->ref;
        }
        return std::nullopt;
    }
    const std::optional<RangeRef> target = namedTarget(argNode, ctx);
    return target.has_value() && target->isSpan() ? target : std::nullopt;
}

} // namespace

std::optional<Value> refusedSpanCall(const NodePtr &call, const EvalContext &ctx)
{
    // Every call comes through here: the arguments first (a reference node is
    // one flag read), the allow-list only for the rare call that has a span.
    for (const NodePtr &arg : call->args) {
        if (arg && spanOf(arg, ctx).has_value()) {
            return spanFunction(call->text) ? std::nullopt : std::optional<Value>(Value(Err::Value));
        }
    }
    return std::nullopt;
}

bool appendSpanArgs(const NodePtr &argNode, const QString &functionName, EvalContext &ctx, QVector<Arg> *args)
{
    const std::optional<RangeRef> span = spanOf(argNode, ctx);
    if (!span.has_value()) {
        return false;
    }
    if (!spanFunction(functionName)) {
        args->append(Value(Err::Value));
        return true;
    }
    const QVector<qint32> sheets = sheetsOf(*span, ctx);
    if (sheets.isEmpty()) {
        args->append(Value(Err::Ref));
        return true;
    }
    for (const qint32 sheet : sheets) {
        args->append(RangeView{sheet, span->range});
    }
    return true;
}

} // namespace QindaOffice::Calc::EvalRefs
