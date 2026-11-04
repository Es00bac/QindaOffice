// SPDX-License-Identifier: GPL-3.0-or-later
// M114 (D-131): the workbook's user-defined functions (user_functions.h) —
// the provider, the volatility of the cells that call one, and the
// recalculation when the macros are enabled or their code changes.

#include "workbook.h"

namespace QindaOffice::Calc {
namespace {

// True when the formula calls a name the function registry does not know.
bool callsUnknownFunction(const NodePtr &node)
{
    if (!node) return false;
    if (node->kind == Node::Kind::Call && !functionRegistry().contains(node->text.toUpper())
        && node->text.compare(QLatin1String("LET"), Qt::CaseInsensitive) != 0) {
        return true;
    }
    if (callsUnknownFunction(node->left) || callsUnknownFunction(node->right)) return true;
    for (const NodePtr &arg : node->args) {
        if (callsUnknownFunction(arg)) return true;
    }
    return false;
}

bool callsVolatileUserFunction(const NodePtr &node, const UserFunctionProvider &provider)
{
    if (!node) return false;
    if (node->kind == Node::Kind::Call && !functionRegistry().contains(node->text.toUpper())
        && provider.hasFunction(node->text) && provider.isVolatile(node->text)) {
        return true;
    }
    if (callsVolatileUserFunction(node->left, provider) || callsVolatileUserFunction(node->right, provider)) return true;
    for (const NodePtr &arg : node->args) {
        if (callsVolatileUserFunction(arg, provider)) return true;
    }
    return false;
}

} // namespace

bool Workbook::formulaIsVolatile(const NodePtr &ast) const
{
    return containsVolatileCall(ast) || (m_userFunctions && callsVolatileUserFunction(ast, *m_userFunctions));
}

void Workbook::setUserFunctions(std::shared_ptr<UserFunctionProvider> provider)
{
    m_userFunctions = std::move(provider);
    userFunctionsChanged();
}

void Workbook::userFunctionsChanged()
{
    QSet<CellKey> calls;
    for (qint32 s = 0; s < sheetCount(); ++s) {
        Sheet &sheet = sheetAt(s);
        for (auto it = sheet.cells().constBegin(); it != sheet.cells().constEnd(); ++it) {
            if (!it.value().ast || !callsUnknownFunction(it.value().ast)) continue;
            const quint64 packed = it.key();
            calls.insert(CellKey(s, qint32(packed & 0xffffffffu), qint32(packed >> 32)));
        }
    }
    for (const CellKey &key : std::as_const(calls)) {
        Cell *cell = sheetAt(key.sheet()).cellAt({key.row(), key.col()});
        if (cell == nullptr) continue;
        cell->isVolatile = formulaIsVolatile(cell->ast);
        // AGENT-GUARD: addVolatile after updateCell (which clears the mark).
        EvalContext ctx{this, key.sheet(), {key.row(), key.col()}};
        m_dependencies.updateCell(key, collectTargets(cell->ast, ctx));
        if (cell->isVolatile) m_dependencies.addVolatile(key);
    }
    if (!calls.isEmpty() && !m_bulkLoading) recalc(calls);
}

bool Workbook::hasUserFunction(const QString &name) const
{
    return m_userFunctions && m_userFunctions->hasFunction(name);
}

Arg Workbook::callUserFunction(const QString &name, const QVector<Arg> &args, const EvalContext &ctx) const
{
    if (!m_userFunctions) return Value(Err::Name);
    return m_userFunctions->call(name, args, ctx);
}

} // namespace QindaOffice::Calc
