// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Evaluate Formula's engine internals (eval_steps.h, M104, D-121), shared by
// eval_steps.cpp (the frames and the stepping), eval_steps_find.cpp (which part
// is next) and eval_steps_text.cpp (how a value is shown). Not a public
// interface: the public one is eval_steps.h.

#include "eval.h"
#include "workbook.h"

#include <QHash>
#include <QString>

namespace QindaOffice::Calc::Steps {

constexpr int kMaxDepth = 32; // formulas stepped into at once

// What the next step is: the part, its LET scope and whether it sits where
// the real evaluator reads one value (evalNode) or an argument (evalArg).
struct Next {
    NodePtr node;
    QHash<QString, Arg> locals;
    bool scalar = false;
};

// The part to evaluate next in `root`, given the parts already worked out
// (`done`, by node); false when none is left.
[[nodiscard]] bool nextStep(const Workbook &book, const NodePtr &root, qint32 sheet, const CellAddr &at, bool dynamic,
                            const QHash<const Node *, Arg> &done, Next *out);
// An argument as Evaluate Formula shows it; a range reads as the array of its values.
[[nodiscard]] QString argText(const Arg &arg, const Workbook &book);
// The one value an argument holds; false when it holds several.
[[nodiscard]] bool oneValue(const Arg &arg, const Workbook &book, Value *out);
// The first element of what a formula's evaluation gave: the cell's value.
[[nodiscard]] Value firstValue(const Arg &arg, const Workbook &book);

} // namespace QindaOffice::Calc::Steps
