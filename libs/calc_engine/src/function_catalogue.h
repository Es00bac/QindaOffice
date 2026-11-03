// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// The catalogue Excel's Insert Function and the Formulas tab's Function
// Library draw on (M104, D-121): every function the engine knows with the
// category Excel files it under, its one-line description (both from
// data/function_catalogue.txt), its syntax and its arguments (from
// data/function_signatures.txt, the same line the formula bar completes
// from). Read once; the lists are Excel's categories in Excel's order.
//
// AGENT-CONTRACT (with tst_calc_catalogue): the catalogue is exactly the
// registry's functions plus LAMBDA, LET and ISOMITTED (the forms the
// evaluator handles itself), less the registry's internal names (SINGLE,
// ANCHORARRAY, the _TRO_ trim operators, which are operators, not
// functions). A function added to the registry needs a line in the data
// file; the test says so when it has none.

#include <QList>
#include <QString>
#include <QStringList>

#include <optional>

namespace QindaOffice::Calc {

// One argument of a function as its signature names it.
struct FunctionArgument {
    QString name;
    bool optional = false;
    bool repeating = false; // belongs to the group a trailing "…" repeats
};

struct FunctionInfo {
    QString name;        // upper case, "SUM"
    QString category;    // "Math & Trig"
    QString description; // one line
    QString signature;   // "SUM(number1, [number2], …)"
    // The arguments the signature lists, in order.
    QList<FunctionArgument> arguments;
    // The group a "…" repeats: [repeatFrom, repeatFrom + repeatSize) of
    // `arguments`; -1 when no group repeats.
    int repeatFrom = -1;
    int repeatSize = 0;
    // How many arguments a call takes (the registry's bounds; LET, LAMBDA
    // and ISOMITTED are the evaluator's).
    int minArgs = 0;
    int maxArgs = 0;

    // The name of argument `index` (0-based) of a call that has more than
    // the signature lists: the repeating group again with its numbers
    // counted up (number3, number4, …, or criteria_range3, criteria3, …).
    [[nodiscard]] QString argumentName(int index) const;
    // Whether argument `index` may be left out.
    [[nodiscard]] bool isOptional(int index) const;
};

// Excel's categories, in the order Insert Function lists them (Cube is not
// there: QindaCalc has no CUBE functions).
[[nodiscard]] const QStringList &functionCategories();
// Every catalogued name, sorted.
[[nodiscard]] QStringList catalogueNames();
// The names of one category, sorted.
[[nodiscard]] QStringList functionsInCategory(const QString &category);
[[nodiscard]] std::optional<FunctionInfo> functionInfo(const QString &name);
// Names matching every word of `query` in the name or the description,
// best first: a name that starts with the first word, then one that
// contains it, then a description that does.
[[nodiscard]] QStringList searchFunctions(const QString &query, int limit = 200);
// The arguments in a signature line, and the group its "…" repeats.
[[nodiscard]] QList<FunctionArgument> parseSignatureArguments(const QString &signature, int *repeatFrom = nullptr,
                                                              int *repeatSize = nullptr);

} // namespace QindaOffice::Calc
