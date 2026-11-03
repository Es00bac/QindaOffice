// SPDX-License-Identifier: GPL-3.0-or-later
// Name Manager's engine (defined_names.h, M104, D-121).

#include "defined_names.h"
#include "defined_names_internal.h"

#include "eval.h"
#include "eval_lambda.h"
#include "eval_steps.h"
#include "sheet.h"

#include <QCollator>
#include <QObject>
#include <QRegularExpression>

#include <algorithm>
#include <functional>

namespace QindaOffice::Calc {

using namespace Names;

namespace {

// The DefinedName entry for (name, scope), or -1.
qsizetype definedIndex(const Workbook &book, const QString &name, qint32 scope)
{
    const QList<DefinedName> &list = book.definedNames();
    for (qsizetype i = 0; i < list.size(); ++i) {
        if (sameName(list.at(i).name, name) && list.at(i).sheet == scope) {
            return i;
        }
    }
    return -1;
}

bool isPlainName(const Workbook &book, const QString &name, qint32 scope)
{
    return scope < 0 && book.namedRange(name.toUpper()).has_value();
}

// A body as the dialog shows it: from the active cell, with its "=".
QString shownBody(const NodePtr &stored, const CellAddr &at)
{
    return QLatin1Char('=') + nameBodyText(shiftNodeWrapped(stored, at.row, at.col));
}

QString stripEquals(QString text)
{
    text = text.trimmed();
    return text.startsWith(QLatin1Char('=')) ? text.mid(1).trimmed() : text;
}

NodePtr rebuild(const NodePtr &node, const std::function<NodePtr(const NodePtr &)> &visit)
{
    if (!node) {
        return node;
    }
    if (const NodePtr replaced = visit(node)) {
        return replaced;
    }
    switch (node->kind) {
    case Node::Kind::Unary: {
        const NodePtr left = rebuild(node->left, visit);
        return left == node->left ? node : Node::makeUnary(node->op, left);
    }
    case Node::Kind::Binary: {
        const NodePtr left = rebuild(node->left, visit);
        const NodePtr right = rebuild(node->right, visit);
        return left == node->left && right == node->right ? node : Node::makeBinary(node->op, left, right);
    }
    case Node::Kind::Call: {
        QVector<NodePtr> args;
        bool changed = false;
        for (const NodePtr &arg : node->args) {
            args.append(rebuild(arg, visit));
            changed = changed || args.last() != arg;
        }
        return changed ? Node::makeCall(node->text, std::move(args)) : node;
    }
    default:
        return node;
    }
}

// The value of a body as Name Manager shows it, where the active cell sits.
void fillValue(const Workbook &book, NameEntry *entry, const NodePtr &body, qint32 context, const CellAddr &at)
{
    entry->hasError = false;
    if (!body) {
        entry->value = errText(Err::Name);
        entry->hasError = true;
        return;
    }
    EvalContext ctx{&book, context, at};
    ctx.mode = ArrayMode::Dynamic;
    const Arg value = evalArg(shiftNodeWrapped(body, at.row, at.col), ctx);
    entry->value = evaluationText(value, book);
    if (const auto *single = std::get_if<Value>(&value); single != nullptr && isErr(*single)) {
        entry->hasError = true;
    }
    if (const auto *view = std::get_if<RangeView>(&value); view != nullptr && !view->isValid()) {
        entry->hasError = true;
    }
    if (isLambdaCall(body)) {
        entry->value = QString(); // a LAMBDA has no value to show
        entry->hasError = false;
    }
    if (entry->refersTo.contains(QLatin1String("#REF!"))) {
        entry->hasError = true;
    }
}

// Where each formula that may use `name` of `scope` lives: whether a formula
// on `sheet` (-1: none) reads that very entry — a sheet-scoped name hides a
// workbook one of the same name from its own sheet.
bool usesEntry(const Workbook &book, const QString &name, qint32 scope, qint32 sheet)
{
    if (scope >= 0) {
        return sheet == scope;
    }
    return sheet < 0 || definedIndex(book, name, sheet) < 0;
}

void renameUses(Workbook &book, const QString &oldName, qint32 scope, const QString &newName)
{
    const QString oldUpper = oldName.toUpper();
    bool changedAny = false;
    const auto visit = [&](const NodePtr &node) -> NodePtr {
        if (node->kind == Node::Kind::Name && node->text.toUpper() == oldUpper) {
            auto copy = std::make_shared<Node>(*node);
            copy->text = newName;
            return copy;
        }
        if (node->kind == Node::Kind::Call && node->text.toUpper() == oldUpper && !functionRegistry().contains(oldUpper)) {
            QVector<NodePtr> args = node->args;
            for (NodePtr &arg : args) {
                arg = rebuild(arg, [&](const NodePtr &inner) -> NodePtr {
                    if (inner->kind == Node::Kind::Name && inner->text.toUpper() == oldUpper) {
                        auto copy = std::make_shared<Node>(*inner);
                        copy->text = newName;
                        return copy;
                    }
                    return nullptr;
                });
            }
            return Node::makeCall(newName, std::move(args));
        }
        return nullptr;
    };
    for (qint32 s = 0; s < book.sheetCount(); ++s) {
        if (!usesEntry(book, oldName, scope, s)) {
            continue;
        }
        Sheet &sheet = book.sheetAt(s);
        QList<quint64> keys = sheet.cells().keys();
        for (const quint64 packed : std::as_const(keys)) {
            Cell *cell = sheet.cellAt({qint32(packed & 0xffffffffu), qint32(packed >> 32)});
            if (cell == nullptr || !cell->ast) {
                continue;
            }
            const NodePtr moved = rebuild(cell->ast, visit);
            if (moved != cell->ast) {
                cell->ast = moved;
                cell->formula = nodeText(moved);
                changedAny = true;
            }
        }
        // Conditional formats and validations whose formulas name it.
        QList<CondFormatRule> rules = sheet.condFormats();
        bool rulesChanged = false;
        for (CondFormatRule &rule : rules) {
            for (QString *text : {&rule.formula, &rule.formula2}) {
                const ParseResult parsed = text->isEmpty() ? ParseResult{} : parseFormula(*text);
                const NodePtr moved = parsed.root ? rebuild(parsed.root, visit) : parsed.root;
                if (moved != parsed.root) {
                    *text = nodeText(moved);
                    rulesChanged = true;
                }
            }
            if (rulesChanged) {
                static_cast<void>(prepareCondRule(rule));
            }
        }
        if (rulesChanged) {
            sheet.setCondFormats(rules);
            changedAny = true;
        }
        QList<ValidationRule> validations = sheet.validations();
        bool validationsChanged = false;
        for (ValidationRule &rule : validations) {
            bool touched = false;
            for (QString *text : {&rule.formula1, &rule.formula2}) {
                const ParseResult parsed = text->isEmpty() ? ParseResult{} : parseFormula(*text);
                const NodePtr moved = parsed.root ? rebuild(parsed.root, visit) : parsed.root;
                if (moved != parsed.root) {
                    *text = nodeText(moved);
                    touched = true;
                }
            }
            if (touched) {
                static_cast<void>(prepareValidationRule(rule));
                validationsChanged = true;
            }
        }
        if (validationsChanged) {
            sheet.setValidations(validations);
            changedAny = true;
        }
    }
    QList<DefinedName> list = book.definedNames();
    bool namesChanged = false;
    for (DefinedName &entry : list) {
        if (!entry.ast || !usesEntry(book, oldName, scope, entry.sheet)) {
            continue;
        }
        const NodePtr moved = rebuild(entry.ast, visit);
        if (moved != entry.ast) {
            entry.ast = moved;
            entry.formula = nameBodyText(moved);
            namesChanged = true;
        }
    }
    if (namesChanged) {
        book.setDefinedNames(list);
    }
    Q_UNUSED(changedAny);
}

bool storeBody(const QString &refersTo, const CellAddr &at, NodePtr *stored, QString *text, QString *error)
{
    if (const QString problem = refersToProblem(refersTo); !problem.isEmpty()) {
        *error = problem;
        return false;
    }
    const ParseResult parsed = parseFormula(stripEquals(refersTo));
    *stored = shiftNodeWrapped(parsed.root, -at.row, -at.col);
    *text = nameBodyText(*stored);
    return true;
}

} // namespace

QList<NameEntry> listNames(const Workbook &book, qint32 activeSheet, const CellAddr &at)
{
    QList<NameEntry> out;
    const auto scopeName = [&book](qint32 scope) { return scope < 0 ? QObject::tr("Workbook") : book.sheetName(scope); };
    for (auto it = book.namedRanges().constBegin(); it != book.namedRanges().constEnd(); ++it) {
        NameEntry entry;
        entry.name = it.key();
        entry.scope = -1;
        entry.scopeName = scopeName(-1);
        entry.refersTo = QLatin1Char('=') + rangeRefText(it.value());
        fillValue(book, &entry, Node::makeRef(it.value()), activeSheet, at);
        out.append(entry);
    }
    for (const DefinedName &name : book.definedNames()) {
        if (name.hidden || name.name.startsWith(QLatin1String("_xlnm."), Qt::CaseInsensitive) || name.sheet >= book.sheetCount()) {
            continue;
        }
        NameEntry entry;
        entry.name = name.name;
        entry.scope = name.sheet;
        entry.scopeName = scopeName(name.sheet);
        entry.comment = name.comment;
        entry.refersTo = name.ast ? shownBody(name.ast, at) : QLatin1Char('=') + name.formula;
        fillValue(book, &entry, name.ast, name.sheet >= 0 ? name.sheet : activeSheet, at);
        out.append(entry);
    }
    for (qint32 s = 0; s < book.sheetCount(); ++s) {
        for (const TableSpec &table : book.sheetAt(s).tables()) {
            NameEntry entry;
            entry.name = table.name;
            entry.scope = -1;
            entry.scopeName = scopeName(-1);
            entry.isTable = true;
            RangeRef ref;
            ref.sheet = quotedSheetName(book.sheetName(s));
            ref.range = table.range;
            ref.absRow0 = ref.absCol0 = ref.absRow1 = ref.absCol1 = true;
            entry.refersTo = QLatin1Char('=') + rangeRefText(ref);
            out.append(entry);
        }
    }
    QCollator collator;
    collator.setCaseSensitivity(Qt::CaseInsensitive);
    std::stable_sort(out.begin(), out.end(), [&collator](const NameEntry &a, const NameEntry &b) {
        const int byName = collator.compare(a.name, b.name);
        return byName != 0 ? byName < 0 : a.scope < b.scope;
    });
    return out;
}

QString nameProblem(const Workbook &book, const QString &name, qint32 scope, const QString &ownName, qint32 ownScope)
{
    if (name.isEmpty()) {
        return QObject::tr("Enter a name.");
    }
    const QString invalid = QObject::tr("The name that you entered is not valid. A name starts with a letter, an underscore or a "
                                        "backslash, and holds only letters, numbers, periods and underscores; it has no spaces, "
                                        "is not a cell reference and is not the name of a table.");
    if (name.size() > kMaxNameLength) {
        return QObject::tr("A name can have at most %1 characters.").arg(kMaxNameLength);
    }
    const QChar first = name.at(0);
    if (!(first.isLetter() || first == QLatin1Char('_') || first == QLatin1Char('\\'))) {
        return invalid;
    }
    for (const QChar c : name) {
        if (!(c.isLetterOrNumber() || c == QLatin1Char('_') || c == QLatin1Char('.') || c == QLatin1Char('\\'))) {
            return invalid;
        }
    }
    if (isCellReferenceName(name) || sameName(name, QStringLiteral("TRUE")) || sameName(name, QStringLiteral("FALSE"))) {
        return invalid;
    }
    qint32 tableSheet = -1;
    if (book.tableNamed(name, &tableSheet) != nullptr) {
        return invalid;
    }
    if (scope >= book.sheetCount()) {
        return QObject::tr("The scope is not a sheet of this workbook.");
    }
    const bool own = !ownName.isEmpty() && sameName(name, ownName) && scope == ownScope;
    const bool taken = scope < 0 ? (isPlainName(book, name, -1) || definedIndex(book, name, -1) >= 0)
                                 : definedIndex(book, name, scope) >= 0;
    if (taken && !own) {
        return QObject::tr("The name “%1” already exists in this scope. Enter a different name.").arg(name);
    }
    return {};
}

QString refersToProblem(const QString &refersTo)
{
    const QString body = stripEquals(refersTo);
    if (body.isEmpty()) {
        return QObject::tr("Enter a reference, a value or a formula for the name to refer to.");
    }
    const ParseResult parsed = parseFormula(body);
    if (!parsed.error.isEmpty() || !parsed.root) {
        return QObject::tr("There's a problem with this formula.");
    }
    return {};
}

bool addName(Workbook &book, const NameEntry &entry, const CellAddr &at, QString *error)
{
    QString problem = nameProblem(book, entry.name, entry.scope);
    NodePtr stored;
    QString text;
    if (problem.isEmpty()) {
        storeBody(entry.refersTo, at, &stored, &text, &problem);
    }
    if (!problem.isEmpty()) {
        if (error != nullptr) {
            *error = problem;
        }
        return false;
    }
    QList<DefinedName> list = book.definedNames();
    list.append({entry.name, entry.scope, text, stored, entry.hidden, entry.comment});
    book.setDefinedNames(list);
    book.reindexAll();
    return true;
}

bool editName(Workbook &book, const QString &oldName, qint32 scope, const NameEntry &entry, const CellAddr &at, QString *error)
{
    const auto refuse = [error](const QString &message) {
        if (error != nullptr) {
            *error = message;
        }
        return false;
    };
    const bool plain = isPlainName(book, oldName, scope);
    const qsizetype index = plain ? -1 : definedIndex(book, oldName, scope);
    if (!plain && index < 0) {
        return refuse(QObject::tr("The name “%1” no longer exists.").arg(oldName));
    }
    QString problem = nameProblem(book, entry.name, scope, oldName, scope);
    NodePtr stored;
    QString text;
    if (problem.isEmpty()) {
        storeBody(entry.refersTo, at, &stored, &text, &problem);
    }
    if (!problem.isEmpty()) {
        return refuse(problem);
    }
    QList<DefinedName> list = book.definedNames();
    const bool hidden = plain ? false : list.at(index).hidden;
    const DefinedName edited{entry.name, scope, text, stored, hidden, entry.comment};
    if (plain) {
        book.removeName(oldName);
        list.append(edited);
    } else {
        list[index] = edited;
    }
    book.setDefinedNames(list);
    if (oldName != entry.name) {
        renameUses(book, oldName, scope, entry.name);
    }
    book.reindexAll();
    return true;
}

bool deleteName(Workbook &book, const QString &name, qint32 scope)
{
    if (isPlainName(book, name, scope)) {
        book.removeName(name);
        book.reindexAll();
        return true;
    }
    const qsizetype index = definedIndex(book, name, scope);
    if (index < 0) {
        return false;
    }
    QList<DefinedName> list = book.definedNames();
    list.removeAt(index);
    book.setDefinedNames(list);
    book.reindexAll();
    return true;
}

std::optional<RangeRef> nameRangeTarget(const Workbook &book, const QString &name, qint32 sheet, const CellAddr &at)
{
    const auto fromBody = [&](const NodePtr &body, qint32 owner) -> std::optional<RangeRef> {
        if (!body) {
            return std::nullopt;
        }
        const NodePtr shifted = shiftNodeWrapped(body, at.row, at.col);
        if (shifted->kind != Node::Kind::Ref) {
            return std::nullopt;
        }
        RangeRef ref = shifted->ref;
        if (ref.sheet.isEmpty() && owner >= 0) {
            ref.sheet = quotedSheetName(book.sheetName(owner));
        } else if (ref.sheet.isEmpty() && sheet >= 0) {
            ref.sheet = quotedSheetName(book.sheetName(sheet));
        }
        return ref;
    };
    if (const qsizetype scoped = sheet >= 0 ? definedIndex(book, name, sheet) : -1; scoped >= 0) {
        return fromBody(book.definedNames().at(scoped).ast, sheet);
    }
    if (const auto plain = book.namedRange(name.toUpper())) {
        return plain;
    }
    if (const qsizetype wide = definedIndex(book, name, -1); wide >= 0) {
        return fromBody(book.definedNames().at(wide).ast, -1);
    }
    return std::nullopt;
}

QList<QPair<QString, QString>> pasteListRows(const Workbook &book, qint32 sheet, const CellAddr &at)
{
    QList<QPair<QString, QString>> rows;
    for (const NameEntry &entry : listNames(book, sheet, at)) {
        if (!entry.isTable && (entry.scope < 0 || entry.scope == sheet)) {
            rows.append({entry.name, entry.refersTo});
        }
    }
    return rows;
}

} // namespace QindaOffice::Calc
