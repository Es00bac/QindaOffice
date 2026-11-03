// SPDX-License-Identifier: GPL-3.0-or-later
// The Function Library (calc_formulas.h, M104, D-121): Insert Function's
// categories, list and search; Function Arguments — one field per argument
// of the call, each argument's value, the call's result and the formula OK
// enters, and a call already in the formula found again by its caret — the
// category drop-downs, the recently used list and AutoSum.

#include "calc_formulas.h"

#include "calc_host.h"
#include "spreadsheet_item.h"

#include "action_model.h"
#include "eval.h"
#include "formula_completion.h"
#include "function_catalogue.h"
#include "json_settings.h"
#include "lexer.h"
#include "paths.h"
#include "standard_actions.h"

#include <algorithm>

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;

namespace {

constexpr int kMaxRecent = 10;
constexpr int kMaxListed = 400;

// The recently used functions live in the app's own settings dir (plan 2.9: per app, never
// shared, atomic JSON), at most kMaxRecent names. Empty when the app has no desktop-file leaf
// (a bare test process): the list then lives in memory only.
QString recentFunctionsPath()
{
    const QString leaf = Core::appLeaf();
    return leaf.isEmpty() ? QString() : Core::configDirFor(leaf) + QStringLiteral("/functions.json");
}

QString functionActionId(const QString &name)
{
    QString safe = name;
    safe.replace(QLatin1Char('.'), QLatin1Char('_'));
    return QStringLiteral("calcFunction_") + safe;
}

QVariantMap rowOf(const QString &name)
{
    const auto info = CalcEng::functionInfo(name);
    return {{QStringLiteral("name"), name},
            {QStringLiteral("signature"), functionSignature(name)},
            {QStringLiteral("description"), info ? info->description : QString()},
            {QStringLiteral("category"), info ? info->category : QString()}};
}

// A call found in a formula's text: where it is and what its arguments say.
struct FoundCall {
    QString name;
    int start = -1; // the first character of the name
    int end = -1;   // one past the closing bracket (the text's end when it is not closed yet)
    QStringList args;
};

// The innermost catalogued function call the caret is in. The caret may sit
// anywhere from the first character of the name to just past the closing
// bracket.
std::optional<FoundCall> callAt(const QString &formula, int caret)
{
    if (!formula.startsWith(QLatin1Char('='))) {
        return std::nullopt;
    }
    struct Open {
        bool call = false;
        QString name;
        int start = 0;
        int argStart = 0;
        QStringList args;
    };
    const QVector<Token> tokens = lexFormula(formula.mid(1));
    QList<Open> stack;
    QList<FoundCall> done;
    int braces = 0;
    const auto closeCall = [&](Open open, int argEnd, int end) {
        const QString last = formula.mid(open.argStart, argEnd - open.argStart).trimmed();
        if (!last.isEmpty() || !open.args.isEmpty()) {
            open.args.append(last);
        }
        done.append({open.name, open.start, end, open.args});
    };
    for (qsizetype i = 0; i < tokens.size(); ++i) {
        const Token &token = tokens.at(i);
        const int pos = token.pos + 1;
        if (token.type == Token::Type::Op) {
            if (token.text == QLatin1String("{")) {
                ++braces;
            } else if (token.text == QLatin1String("}")) {
                braces = qMax(0, braces - 1);
            } else if (braces == 0 && token.text == QLatin1String("(")) {
                Open open;
                const bool call = i > 0 && tokens.at(i - 1).type == Token::Type::Identifier
                    && tokens.at(i - 1).pos + 1 + tokens.at(i - 1).text.size() == pos;
                open.call = call;
                open.name = call ? tokens.at(i - 1).text.toUpper() : QString();
                open.start = call ? tokens.at(i - 1).pos + 1 : pos;
                open.argStart = pos + 1;
                stack.append(open);
            } else if (braces == 0 && token.text == QLatin1String(")") && !stack.isEmpty()) {
                const Open open = stack.takeLast();
                if (open.call) {
                    closeCall(open, pos, pos + 1);
                }
            } else if (braces == 0 && token.text == QLatin1String(",") && !stack.isEmpty() && stack.last().call) {
                Open &open = stack.last();
                open.args.append(formula.mid(open.argStart, pos - open.argStart).trimmed());
                open.argStart = pos + 1;
            }
        }
    }
    // Calls still open (the formula is being typed): they end with the text.
    while (!stack.isEmpty()) {
        const Open open = stack.takeLast();
        if (open.call) {
            closeCall(open, int(formula.size()), int(formula.size()));
        }
    }
    std::optional<FoundCall> best;
    for (const FoundCall &call : std::as_const(done)) {
        if (caret >= call.start && caret <= call.end && CalcEng::functionInfo(call.name).has_value()
            && (!best.has_value() || call.start >= best->start)) {
            best = call;
        }
    }
    return best;
}

QVariantList argumentsOf(const FunctionInfo &info)
{
    QVariantList out;
    for (const FunctionArgument &argument : info.arguments) {
        out.append(QVariantMap{{QStringLiteral("name"), argument.name}, {QStringLiteral("optional"), argument.optional}});
    }
    return out;
}

} // namespace

QStringList CalcFormulas::functionCategories() const
{
    QStringList out{tr("Most Recently Used"), tr("All")};
    out.append(CalcEng::functionCategories());
    return out;
}

QStringList CalcFormulas::recentFunctions() const
{
    QStringList recent = m_recent;
    if (const QString path = recentFunctionsPath(); !path.isEmpty()) {
        Core::JsonSettings settings(path);
        static_cast<void>(settings.load()); // a file that cannot be read is an empty list (it is moved aside, never overwritten)
        recent = settings.value(QStringLiteral("recent")).toStringList();
    }
    recent.erase(std::remove_if(recent.begin(), recent.end(), [](const QString &name) { return !CalcEng::functionInfo(name).has_value(); }),
                 recent.end());
    return recent;
}

void CalcFormulas::noteFunctionUsed(const QString &name)
{
    QStringList recent = recentFunctions();
    recent.removeAll(name);
    recent.prepend(name);
    while (recent.size() > kMaxRecent) {
        recent.removeLast();
    }
    m_recent = recent;
    if (const QString path = recentFunctionsPath(); !path.isEmpty()) {
        Core::JsonSettings settings(path);
        static_cast<void>(settings.load());
        settings.setValue(QStringLiteral("recent"), recent);
        if (QString error; !settings.save(&error)) {
            qWarning("QindaCalc: the recently used functions were not saved: %s", qPrintable(error));
        }
    }
    emit recentChanged();
}

QVariantList CalcFormulas::functionList(const QString &category, const QString &search) const
{
    QStringList names;
    if (!search.trimmed().isEmpty()) {
        names = searchFunctions(search, kMaxListed);
    } else if (category == tr("Most Recently Used")) {
        names = recentFunctions();
    } else if (category == tr("All")) {
        names = catalogueNames();
    } else {
        names = functionsInCategory(category);
    }
    QVariantList out;
    for (const QString &name : std::as_const(names)) {
        if (out.size() >= kMaxListed) {
            break;
        }
        out.append(rowOf(name));
    }
    return out;
}

QVariantMap CalcFormulas::functionInfo(const QString &name) const
{
    const auto info = CalcEng::functionInfo(name);
    if (!info) {
        return {{QStringLiteral("found"), false}};
    }
    QVariantMap out = rowOf(info->name);
    out.insert(QStringLiteral("found"), true);
    out.insert(QStringLiteral("args"), argumentsOf(*info));
    out.insert(QStringLiteral("minArgs"), info->minArgs);
    out.insert(QStringLiteral("maxArgs"), info->maxArgs);
    out.insert(QStringLiteral("repeatSize"), info->repeatFrom >= 0 ? info->repeatSize : 0);
    return out;
}

QString CalcFormulas::functionArgumentName(const QString &name, int index) const
{
    const auto info = CalcEng::functionInfo(name);
    return info ? info->argumentName(index) : QStringLiteral("arg%1").arg(index + 1);
}

QVariantMap CalcFormulas::functionDialogState(const QString &name, const QString &formula, int caret) const
{
    QString use = name.toUpper();
    int start = -1;
    int end = -1;
    QStringList values;
    if (use.isEmpty()) {
        const auto call = callAt(formula, caret);
        if (!call) {
            return {{QStringLiteral("found"), false}};
        }
        use = call->name;
        start = call->start;
        end = call->end;
        values = call->args;
    }
    QVariantMap out = functionInfo(use);
    if (!out.value(QStringLiteral("found")).toBool()) {
        return out;
    }
    out.insert(QStringLiteral("values"), values);
    out.insert(QStringLiteral("start"), start);
    out.insert(QStringLiteral("end"), end);
    return out;
}

QString CalcFormulas::callText(const QString &name, const QStringList &args) const
{
    QStringList trimmed = args;
    while (!trimmed.isEmpty() && trimmed.last().trimmed().isEmpty()) {
        trimmed.removeLast();
    }
    for (QString &arg : trimmed) {
        arg = arg.trimmed();
    }
    return name.toUpper() + QLatin1Char('(') + trimmed.join(QLatin1Char(',')) + QLatin1Char(')');
}

QVariantMap CalcFormulas::previewFunction(const QString &name, const QStringList &args, const QString &formula, int start, int end) const
{
    const Workbook *book = m_host->spreadsheetDocument()->workbook();
    const CellKey key = cursorKey();
    EvalContext ctx{book, key.sheet(), {key.row(), key.col()}};
    ctx.mode = ArrayMode::Dynamic;
    const auto textOf = [&](const QString &source) {
        const ParseResult parsed = parseFormula(source);
        return parsed.error.isEmpty() && parsed.root ? evaluationText(evalArg(parsed.root, ctx), *book) : QString();
    };
    QStringList values;
    for (const QString &arg : args) {
        values.append(arg.trimmed().isEmpty() ? QString() : textOf(arg.trimmed()));
    }
    const QString call = callText(name, args);
    QString whole;
    if (start >= 0 && end >= start && end <= formula.size()) {
        whole = formula.left(start) + call + formula.mid(end);
    } else {
        whole = QLatin1Char('=') + call;
    }
    QVariantMap out{{QStringLiteral("values"), values}, {QStringLiteral("formula"), whole}};
    const ParseResult parsed = parseFormula(call);
    QString result;
    QString error;
    if (!parsed.error.isEmpty() || !parsed.root) {
        error = tr("There's a problem with this formula.");
    } else {
        result = textOf(call);
        const ParseResult entire = parseFormula(whole.mid(1));
        if (!entire.error.isEmpty() || !entire.root) {
            error = tr("There's a problem with this formula.");
        }
    }
    out.insert(QStringLiteral("result"), result);
    out.insert(QStringLiteral("error"), error);
    return out;
}

bool CalcFormulas::insertFunction(const QString &name, const QStringList &args, const QString &formula, int start, int end)
{
    const QVariantMap preview = previewFunction(name, args, formula, start, end);
    if (!preview.value(QStringLiteral("error")).toString().isEmpty()) {
        m_host->showStatusMessage(preview.value(QStringLiteral("error")).toString(), 6000);
        return false;
    }
    noteFunctionUsed(name.toUpper());
    m_host->commitFormulaBar(preview.value(QStringLiteral("formula")).toString());
    return true;
}

void CalcFormulas::openFunction(const QString &name)
{
    emit functionArgumentsRequested(name);
}

QStringList CalcFormulas::categoryActionIds(const QString &category) const
{
    QStringList ids;
    for (const QString &name : functionsInCategory(category)) {
        ids.append(functionActionId(name));
    }
    return ids;
}

void CalcFormulas::autoSumWith(const QString &function)
{
    const CellRange current = m_grid != nullptr ? m_grid->selectionRange() : CellRange{{0, 0}, {0, 0}};
    const CellAddr at = m_grid != nullptr ? m_grid->cursorCell() : CellAddr{0, 0};
    const Workbook *book = m_host->spreadsheetDocument()->workbook();
    const qint32 sheet = m_host->spreadsheetDocument()->activeSheet();
    const auto numeric = [&](qint32 row, qint32 col) { return row >= 0 && col >= 0 && isNumber(book->cellValue(sheet, row, col)); };
    QList<QPair<CellAddr, QString>> edits;
    const auto call = [&function](const QString &range) { return QStringLiteral("=%1(%2)").arg(function, range); };
    if (current.cellCount() > 1) {
        for (qint32 col = current.topLeft.col; col <= current.bottomRight.col; ++col) {
            const QString range = QStringLiteral("%1:%2").arg(addrText({current.topLeft.row, col}), addrText({current.bottomRight.row, col}));
            edits.append({CellAddr{current.bottomRight.row + 1, col}, call(range)});
        }
    } else {
        qint32 top = at.row;
        while (top > 0 && numeric(top - 1, at.col)) {
            --top;
        }
        if (top < at.row) {
            edits.append({at, call(QStringLiteral("%1:%2").arg(addrText({top, at.col}), addrText({at.row - 1, at.col})))});
        } else {
            qint32 left = at.col;
            while (left > 0 && numeric(at.row, left - 1)) {
                --left;
            }
            edits.append({at, call(left < at.col ? QStringLiteral("%1:%2").arg(addrText({at.row, left}), addrText({at.row, at.col - 1}))
                                                  : QString())});
        }
    }
    m_host->spreadsheetDocument()->applyInputs(edits, tr("AutoSum"));
    m_host->refreshGrid();
}

} // namespace QindaOffice::Apps::QindaCalc
