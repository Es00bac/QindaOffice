// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Internal to xlsx_formula.cpp (M69, D-078): the token-level rewrites
// between the formula bar's spelling and Excel's file spelling for what
// M69 added — structured references and the '@' operator. Like the rest of
// xlsx_formula they splice tokens and copy everything else verbatim, so a
// formula keeps its author's spelling around them.

#include "lexer.h"

#include <QString>
#include <QVector>

namespace QindaOffice::Calc::IO {

// Table1[[#This Row],[Sales]] → Table1[@Sales]; the table's name dropped
// where it is `containingTable`.
[[nodiscard]] QString structRefsForDisplay(const QString &text, const QString &containingTable);

// [@Sales] → Table1[[#This Row],[Sales]] (qualified with
// `containingTable`; #REF! where there is none to name).
[[nodiscard]] QString structRefsForFile(const QString &text, const QString &containingTable);

// SINGLE(A1:A3) → @A1:A3, SINGLE(A1+B1) → @(A1+B1).
[[nodiscard]] QString singleAsAt(const QString &text);

// @A1:A3 → SINGLE(A1:A3): the operand is the range operand after '@' (a
// reference, a name, a call, a bracketed expression, joined by ':').
[[nodiscard]] QString atAsSingle(const QString &text);

// M102 (D-118): the reference-trim operators. The formula bar spells them
// with dots beside the colon (A1:.E10, A1.:E10, A1.:.E10); a file holds the
// call Excel's own reader has for them, _xlfn._TRO_TRAILING(A1:E10),
// _xlfn._TRO_LEADING and _xlfn._TRO_ALL. trimOperatorsForFile writes the
// calls (without the _xlfn. prefix, which withPrefixes adds); and
// trimCallsForDisplay turns a call of a single reference back into dots
// (any other argument stays the call, which the engine evaluates too).
[[nodiscard]] QString trimOperatorsForFile(const QString &text);
[[nodiscard]] QString trimCallsForDisplay(const QString &text);

// True when tokens[i] is the optional LAMBDA parameter [name] (or
// [_xlpm.name]): a structured-reference-shaped token standing alone as an
// argument of LAMBDA( … ) before its last. The lexer cannot tell it from a
// column reference, and the structured-reference rewrites must leave it be.
[[nodiscard]] bool isOptionalLambdaParameter(const QVector<Token> &tokens, qsizetype i);

} // namespace QindaOffice::Calc::IO
