// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// VBA's operators on values (M114, D-131): arithmetic with VBA's result
// types (the wider operand type; Single with Long gives Double; a Date plus
// a number is a Date; Null propagates), integer results that outgrow their
// type are promoted the way a Variant is (Integer → Long → Double) — a
// typed variable still raises Overflow when it is assigned (coerce) —
// string concatenation, comparisons (binary or Option Compare Text), Like,
// Is, and the logical/bitwise operators with VBA's Null rules.

#include "vba_ast.h"

namespace QindaOffice::Vba {

// `a op b`; `textCompare` for comparisons and Like (Option Compare Text).
[[nodiscard]] Value binaryOp(Expr::Op op, const Value &a, const Value &b, bool textCompare);
[[nodiscard]] Value unaryOp(Expr::Op op, const Value &a);
// -1, 0 or 1 for a < b, a == b, a > b (VBA's comparison of two values);
// nullopt when either is Null.
[[nodiscard]] std::optional<int> compareValues(const Value &a, const Value &b, bool textCompare);
// VBA's Like: ? * # [list] [!list] [a-z].
[[nodiscard]] bool likeMatch(const QString &text, const QString &pattern, bool textCompare);

} // namespace QindaOffice::Vba
