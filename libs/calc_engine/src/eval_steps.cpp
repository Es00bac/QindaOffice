// SPDX-License-Identifier: GPL-3.0-or-later
// Evaluate Formula's engine (eval_steps.h, M104, D-121).

#include "eval_steps.h"
#include "eval_steps_internal.h"

#include "eval.h"
#include "eval_lambda.h"
#include "eval_refs.h"
#include "sheet.h"

#include <QHash>

#include <vector>

namespace QindaOffice::Calc {


using namespace Steps;

// ---- the frames ----------------------------------------------------------

struct EvalSteps::Frame {
    NodePtr root;
    qint32 sheet = 0;
    CellAddr at;
    bool dynamic = false;                // the cell spills / is an array formula
    QHash<const Node *, Arg> done;       // parts worked out, by node
    const Node *caller = nullptr;        // nested frame: the part of the frame below this one stands for
    int steps = 0;
};

EvalSteps::EvalSteps(const Workbook &book)
    : m_book(book)
    , m_frames(std::make_unique<std::vector<Frame>>())
{
}

EvalSteps::~EvalSteps() = default;

EvalSteps::Frame EvalSteps::makeFrame(qint32 sheet, const CellAddr &at, const NodePtr &ast, bool dynamic) const
{
    Frame frame;
    frame.root = ast;
    frame.sheet = sheet;
    frame.at = at;
    frame.dynamic = dynamic;
    return frame;
}

std::unique_ptr<EvalSteps> EvalSteps::forCell(const Workbook &book, qint32 sheet, const CellAddr &at)
{
    if (sheet < 0 || sheet >= book.sheetCount()) {
        return nullptr;
    }
    const Cell *cell = book.sheetAt(sheet).cellAt(at);
    if (cell == nullptr || !cell->ast) {
        return nullptr;
    }
    std::unique_ptr<EvalSteps> steps(new EvalSteps(book));
    steps->m_frames->push_back(steps->makeFrame(sheet, at, cell->ast, cell->dynamicArray || cell->arrayRange.isValid()));
    return steps;
}

// ---- stepping -------------------------------------------------------------------

// Excel's "Reference:" box always names the sheet: Sheet1!$B$3.
static QString whereText(const Workbook &book, qint32 sheet, const CellAddr &at)
{
    return quotedSheetName(book.sheetName(sheet)) + QLatin1Char('!') + addrText(at, true, true);
}

EvalSteps::View EvalSteps::view() const
{
    View out;
    const Frame &frame = m_frames->back();
    Next next;
    const bool pending = nextStep(m_book, frame.root, frame.sheet, frame.at, frame.dynamic, frame.done, &next);
    PrintObserver observer;
    observer.replace = [this, &frame](const Node *node, QString *text) {
        const auto found = frame.done.constFind(node);
        if (found == frame.done.constEnd()) {
            return false;
        }
        *text = argText(found.value(), m_book);
        return true;
    };
    observer.mark = pending ? next.node.get() : nullptr;
    QString body;
    {
        const PrintObserverScope scope(&observer);
        body = nodeText(frame.root);
    }
    const int open = int(body.indexOf(QChar(kPrintMarkOpen)));
    const int close = int(body.indexOf(QChar(kPrintMarkClose)));
    if (open >= 0 && close > open) {
        out.underlineStart = open + 1; // after the "="
        out.underlineLength = close - open - 1;
        body.remove(close, 1);
        body.remove(open, 1);
    }
    out.text = QLatin1Char('=') + body;
    out.finished = !pending;
    out.depth = int(m_frames->size()) - 1;
    out.canStepOut = m_frames->size() > 1;
    out.where = whereText(m_book, frame.sheet, frame.at);
    if (pending && next.node->kind == Node::Kind::Ref && next.node->ref.isSingleCell() && m_frames->size() < kMaxDepth) {
        const EvalContext ctx{&m_book, frame.sheet, frame.at};
        const RangeView target = EvalRefs::viewFromRef(next.node->ref, ctx);
        if (target.isValid()) {
            const Cell *cell = m_book.sheetAt(target.sheet).cellAt(target.range.topLeft);
            bool onStack = false;
            for (const Frame &open : *m_frames) {
                onStack = onStack || (open.sheet == target.sheet && open.at == target.range.topLeft);
            }
            out.canStepIn = cell != nullptr && cell->ast && !onStack;
        }
    }
    if (out.finished) {
        if (const auto found = frame.done.constFind(frame.root.get()); found != frame.done.constEnd()) {
            out.result = argText(found.value(), m_book);
        } else {
            EvalContext ctx{&m_book, frame.sheet, frame.at};
            ctx.mode = frame.dynamic ? ArrayMode::Dynamic : ArrayMode::Legacy;
            out.result = argText(evalArg(frame.root, ctx), m_book);
        }
    }
    return out;
}

bool EvalSteps::evaluate()
{
    Frame &frame = m_frames->back();
    Next next;
    if (!nextStep(m_book, frame.root, frame.sheet, frame.at, frame.dynamic, frame.done, &next)) {
        return false;
    }
    EvalContext ctx{&m_book, frame.sheet, frame.at};
    ctx.mode = frame.dynamic ? ArrayMode::Dynamic : ArrayMode::Legacy;
    ctx.locals = next.locals;
    // A part where the real evaluator wants one value (a Legacy formula's
    // operands) gives one; anywhere else an argument, which may be a range.
    const bool oneValue = next.scalar && !frame.dynamic;
    Arg value = oneValue ? Arg(evalNode(next.node, ctx)) : evalArg(next.node, ctx);
    frame.done.insert(next.node.get(), value);
    ++frame.steps;
    return true;
}

bool EvalSteps::stepIn()
{
    const View now = view();
    if (!now.canStepIn) {
        return false;
    }
    const Frame &frame = m_frames->back();
    Next next;
    if (!nextStep(m_book, frame.root, frame.sheet, frame.at, frame.dynamic, frame.done, &next)) {
        return false;
    }
    const EvalContext ctx{&m_book, frame.sheet, frame.at};
    const RangeView target = EvalRefs::viewFromRef(next.node->ref, ctx);
    const Cell *cell = m_book.sheetAt(target.sheet).cellAt(target.range.topLeft);
    Frame nested = makeFrame(target.sheet, target.range.topLeft, cell->ast, cell->dynamicArray || cell->arrayRange.isValid());
    nested.caller = next.node.get();
    m_frames->push_back(std::move(nested));
    return true;
}

bool EvalSteps::stepOut()
{
    if (m_frames->size() < 2) {
        return false;
    }
    while (evaluate()) {
    }
    Frame &nested = m_frames->back();
    const Node *caller = nested.caller;
    EvalContext ctx{&m_book, nested.sheet, nested.at};
    ctx.mode = nested.dynamic ? ArrayMode::Dynamic : ArrayMode::Legacy;
    const Arg value = nested.done.contains(nested.root.get()) ? nested.done.value(nested.root.get()) : evalArg(nested.root, ctx);
    m_frames->pop_back();
    // The cell it came from now reads as the value that formula gave.
    m_frames->back().done.insert(caller, value);
    return true;
}

void EvalSteps::restart()
{
    while (m_frames->size() > 1) {
        m_frames->pop_back();
    }
    m_frames->back().done.clear();
    m_frames->back().steps = 0;
}

Value EvalSteps::result() const
{
    const Frame &frame = m_frames->back();
    if (const auto found = frame.done.constFind(frame.root.get()); found != frame.done.constEnd()) {
        return firstValue(found.value(), m_book);
    }
    EvalContext ctx{&m_book, frame.sheet, frame.at};
    ctx.mode = frame.dynamic ? ArrayMode::Dynamic : ArrayMode::Legacy;
    return frame.dynamic ? firstValue(evalArg(frame.root, ctx), m_book) : evalNode(frame.root, ctx);
}

Value EvalSteps::runToEnd()
{
    while (evaluate()) {
    }
    return result();
}

int EvalSteps::stepsTaken() const
{
    return m_frames->back().steps;
}

} // namespace QindaOffice::Calc