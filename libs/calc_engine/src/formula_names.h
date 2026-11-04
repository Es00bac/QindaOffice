// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "parser.h"
#include <functional>
namespace QindaOffice::Calc {
class Workbook;
struct LocalName { QString sheet, name; };
[[nodiscard]] std::optional<LocalName> splitLocalName(const QString &);
// Transforms references and unbound names, preserving LET/LAMBDA parameters
// and lexical bindings. Used by moves and qualified-name evaluation.
[[nodiscard]] NodePtr transformFormulaReferences(const NodePtr &,
    const std::function<NodePtr(const RangeRef &)> &reference,
    const std::function<QString(const QString &, bool call)> &name);
[[nodiscard]] NodePtr qualifyFormulaContext(const Workbook &, const NodePtr &, qint32 sheet, bool references);
} // namespace QindaOffice::Calc
