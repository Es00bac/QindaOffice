// SPDX-License-Identifier: GPL-3.0-or-later
#include "pivot_item_formula.h"

#include "eval.h"
#include "workbook.h"

#include <QObject>
#include <algorithm>
#include <limits>

namespace QindaOffice::Calc {
namespace {
QString alias(qsizetype index) { return QStringLiteral("_QQOITEM_%1").arg(index); }

bool wordChar(QChar ch)
{
    return ch.isLetterOrNumber() || ch == QLatin1Char('_') || ch == QLatin1Char('.')
        || ch == QLatin1Char('\\');
}

bool readQuoted(const QString &source, qsizetype &at, QString &name)
{
    const QChar quote = source.at(at++);
    while (at < source.size()) {
        const QChar ch = source.at(at++);
        if (ch != quote) { name += ch; continue; }
        if (at < source.size() && source.at(at) == quote) { name += quote; ++at; continue; }
        return true;
    }
    return false;
}

struct Names {
    QHash<QString, QList<PivotItemReference>> members;
    QHash<QString, qint32> fields;

    explicit Names(const PivotCache &cache)
    {
        for (qsizetype f = 0; f < cache.fields.size(); ++f) {
            fields.insert(cache.fields.at(f).name.toCaseFolded(), qint32(f));
            const auto items = pivotDisplayItems(cache, qint32(f));
            for (qsizetype i = 0; i < items.size(); ++i) {
                const PivotItemReference ref{qint32(f), qint32(i), PivotItemReference::Kind::Named};
                for (const auto &name : {toText(items.at(i)), pivotItemCaption(cache, qint32(f), qint32(i))}) {
                    if (name.isEmpty()) continue;
                    auto &entries = members[name.toCaseFolded()];
                    if (!entries.contains(ref)) entries.append(ref);
                }
            }
        }
    }

    QList<PivotItemReference> named(const QString &name, qint32 field = -1) const
    {
        const auto all = members.value(name.toCaseFolded());
        if (field < 0) return all;
        QList<PivotItemReference> result;
        for (const auto &ref : all) if (ref.field == field) result.append(ref);
        return result;
    }

    bool tuple(const QString &name, PivotItemTuple &out) const
    {
        const auto direct = named(name);
        if (direct.size() == 1) { out.append(direct.first()); return true; }
        if (!direct.isEmpty()) return false;
        // Quoting an intersection permits spaces within each member too.
        // Explore only real item names; ambiguous decompositions fail as names,
        // rather than silently choosing a different data coordinate.
        QList<PivotItemTuple> candidates;
        qsizetype attempts = 0;
        std::function<void(qsizetype, PivotItemTuple)> walk = [&](qsizetype at, PivotItemTuple current) {
            if (candidates.size() > 1 || current.size() >= 64 || ++attempts > 16384) return;
            while (at < name.size() && name.at(at).isSpace()) ++at;
            if (at == name.size()) { candidates.append(current); return; }
            for (qsizetype end = at + 1; end <= name.size(); ++end) {
                if (end < name.size() && !name.at(end).isSpace()) continue;
                for (const auto &ref : named(name.mid(at, end - at))) {
                    bool used = false;
                    for (const auto &one : current) used = used || one.field == ref.field;
                    if (used) continue;
                    auto next = current;
                    next.append(ref);
                    walk(end, next);
                }
            }
        };
        walk(0, {});
        if (attempts > 16384 || candidates.size() != 1 || candidates.first().isEmpty()) return false;
        out += candidates.first();
        return true;
    }
};

bool allowed(const NodePtr &node, qsizetype references)
{
    if (!node) return false;
    if (node->kind == Node::Kind::Name) {
        for (qsizetype i = 0; i < references; ++i) if (node->text == alias(i)) return true;
        return false;
    }
    if (node->kind == Node::Kind::Ref || node->kind == Node::Kind::StructRef || node->kind == Node::Kind::Array) return false;
    if (node->kind == Node::Kind::Binary && (node->op == Op::Range || node->op == Op::Union || node->op == Op::Intersect)) return false;
    if (node->kind == Node::Kind::Call) {
        const auto function = functionRegistry().constFind(node->text);
        if (function == functionRegistry().constEnd() || function->isVolatile || function->preserveRefArgs) return false;
        // The pivot formula grammar excludes reference/database, array and
        // lambda productions even when a particular invocation would be scalar.
        static const QSet<QString> prohibited{
            QStringLiteral("DCOUNT"), QStringLiteral("DCOUNTA"), QStringLiteral("DSUM"), QStringLiteral("DAVERAGE"),
            QStringLiteral("DMIN"), QStringLiteral("DMAX"), QStringLiteral("DPRODUCT"), QStringLiteral("DSTDEV"),
            QStringLiteral("DSTDEVP"), QStringLiteral("DVAR"), QStringLiteral("DVARP"), QStringLiteral("DGET"),
            QStringLiteral("GETPIVOTDATA"), QStringLiteral("INDEX"), QStringLiteral("ROWS"), QStringLiteral("COLUMNS"),
            QStringLiteral("INFO"), QStringLiteral("LAMBDA"), QStringLiteral("LET"), QStringLiteral("PY"),
            QStringLiteral("FILTER"), QStringLiteral("UNIQUE"), QStringLiteral("SORT"), QStringLiteral("SORTBY"),
            QStringLiteral("SEQUENCE"), QStringLiteral("TRANSPOSE"), QStringLiteral("MMULT"), QStringLiteral("MINVERSE"),
            QStringLiteral("MDETERM"), QStringLiteral("MUNIT"), QStringLiteral("SUMPRODUCT"), QStringLiteral("FREQUENCY"),
            QStringLiteral("LINEST"), QStringLiteral("LOGEST"), QStringLiteral("TREND"), QStringLiteral("GROWTH"),
            QStringLiteral("CHOOSECOLS"), QStringLiteral("CHOOSEROWS"), QStringLiteral("TAKE"), QStringLiteral("DROP"),
            QStringLiteral("EXPAND"), QStringLiteral("HSTACK"), QStringLiteral("VSTACK"), QStringLiteral("TOCOL"),
            QStringLiteral("TOROW"), QStringLiteral("WRAPCOLS"), QStringLiteral("WRAPROWS"), QStringLiteral("TEXTSPLIT"),
            QStringLiteral("MAP"), QStringLiteral("REDUCE"), QStringLiteral("SCAN"), QStringLiteral("BYROW"),
            QStringLiteral("BYCOL"), QStringLiteral("MAKEARRAY"), QStringLiteral("GROUPBY"), QStringLiteral("PIVOTBY")};
        if (prohibited.contains(node->text)) return false;
    }
    if (node->left && !allowed(node->left, references)) return false;
    if (node->right && !allowed(node->right, references)) return false;
    for (const auto &arg : node->args) if (!allowed(arg, references)) return false;
    return true;
}
}

PivotItemFormula compilePivotItemFormula(const PivotCache &cache, const QString &input)
{
    PivotItemFormula result;
    const auto fail = [&]() {
        result.expression.reset();
        result.problem = QObject::tr("Use item names, Field[Item] or item positions and ordinary formulas; ambiguous names, cell references and array formulas are not allowed.");
        return result;
    };
    QString source = input.trimmed();
    if (source.startsWith(QLatin1Char('='))) source.remove(0, 1);
    if (source.isEmpty() || source.size() > 8192) return fail();
    const Names names(cache);
    QString converted;
    bool precedingReference = false;
    bool spaced = false;
    for (qsizetype at = 0; at < source.size();) {
        const QChar ch = source.at(at);
        if (ch.isSpace()) { converted += ch; spaced = true; ++at; continue; }
        PivotItemTuple tuple;
        if (ch == QLatin1Char('"')) {
            const qsizetype start = at;
            QString ignored;
            if (!readQuoted(source, at, ignored)) return fail();
            converted += source.mid(start, at - start);
        } else if (ch == QLatin1Char('\'') || ch.isLetter() || ch == QLatin1Char('_') || ch == QLatin1Char('\\')) {
            QString name;
            const bool quoted = ch == QLatin1Char('\'');
            if (quoted) {
                if (!readQuoted(source, at, name)) return fail();
            } else {
                const qsizetype start = at++;
                while (at < source.size() && wordChar(source.at(at))) ++at;
                name = source.mid(start, at - start);
            }
            // MS-OI29500's excluded names apply to unquoted identifiers;
            // the apostrophe-quoted field/item string alternative remains valid.
            const auto reserved = [](const QString &text) {
                return text.compare(QLatin1String("All"), Qt::CaseInsensitive) == 0
                    || text.compare(QLatin1String("Blank"), Qt::CaseInsensitive) == 0;
            };
            if (!quoted && reserved(name)) return fail();
            qsizetype next = at;
            while (next < source.size() && source.at(next).isSpace()) ++next;
            if (next < source.size() && source.at(next) == QLatin1Char('[')) {
                const qint32 field = names.fields.value(name.toCaseFolded(), -1);
                if (field < 0) return fail();
                at = next + 1;
                while (at < source.size() && source.at(at).isSpace()) ++at;
                QString member;
                const bool quotedMember = at < source.size() && source.at(at) == QLatin1Char('\'');
                if (quotedMember) {
                    if (!readQuoted(source, at, member)) return fail();
                    while (at < source.size() && source.at(at).isSpace()) ++at;
                } else {
                    const qsizetype start = at;
                    while (at < source.size() && source.at(at) != QLatin1Char(']')) ++at;
                    member = source.mid(start, at - start).trimmed();
                }
                if (at >= source.size() || source.at(at++) != QLatin1Char(']')) return fail();
                const bool relative = member.startsWith(QLatin1Char('+')) || member.startsWith(QLatin1Char('-'));
                const qsizetype firstDigit = relative ? 1 : 0;
                const bool integer = member.size() > firstDigit && std::all_of(member.cbegin() + firstDigit, member.cend(), [](QChar c) {
                    return c >= QLatin1Char('0') && c <= QLatin1Char('9');
                });
                if (!quotedMember && integer) {
                    bool number = false;
                    qint32 position = member.toInt(&number);
                    if (!number) position = member.startsWith(QLatin1Char('-')) ? std::numeric_limits<qint32>::min() : std::numeric_limits<qint32>::max();
                    tuple.append({field, position, relative ? PivotItemReference::Kind::Relative : PivotItemReference::Kind::Position});
                } else {
                    if (!quotedMember && (member.isEmpty() || !(member.at(0).isLetter() || member.at(0) == QLatin1Char('_') || member.at(0) == QLatin1Char('\\'))
                        || !std::all_of(member.cbegin(), member.cend(), wordChar))) return fail();
                    if (!quotedMember && reserved(member)) return fail();
                    const auto found = names.named(member, field);
                    if (found.size() != 1) return fail();
                    tuple.append(found.first());
                }
            } else if (!quoted && next < source.size() && source.at(next) == QLatin1Char('(')) {
                converted += name; // function name, checked against the registry below
            } else if (!quoted && (name.compare(QLatin1String("TRUE"), Qt::CaseInsensitive) == 0
                                    || name.compare(QLatin1String("FALSE"), Qt::CaseInsensitive) == 0)) {
                converted += name;
            } else if (!names.tuple(name, tuple)) return fail();
        } else if (ch.isDigit() || ch == QLatin1Char('.')) {
            // Keep an exponent's E inside its numeric token, rather than
            // mistaking it for a member named E.
            const qsizetype start = at++;
            while (at < source.size() && (source.at(at).isDigit() || source.at(at) == QLatin1Char('.'))) ++at;
            if (at < source.size() && (source.at(at) == QLatin1Char('E') || source.at(at) == QLatin1Char('e'))) {
                ++at;
                if (at < source.size() && (source.at(at) == QLatin1Char('+') || source.at(at) == QLatin1Char('-'))) ++at;
                while (at < source.size() && source.at(at).isDigit()) ++at;
            }
            converted += source.mid(start, at - start);
        } else if (ch == QLatin1Char('#')) {
            const qsizetype start = at++;
            while (at < source.size() && (source.at(at).isLetterOrNumber() || QStringLiteral("/?!_").contains(source.at(at)))) ++at;
            converted += source.mid(start, at - start);
        } else { converted += ch; ++at; }
        if (!tuple.isEmpty()) {
            if (precedingReference && spaced) {
                auto &previous = result.references.last();
                for (const auto &ref : tuple) {
                    for (const auto &one : previous) if (one.field == ref.field) return fail();
                    previous.append(ref);
                }
                converted = converted.trimmed();
            } else {
                converted += alias(result.references.size());
                result.references.append(tuple);
            }
        }
        precedingReference = !tuple.isEmpty();
        spaced = false;
    }
    result.expression = parseFormula(converted).root;
    if (!allowed(result.expression, result.references.size())) return fail();
    return result;
}

Value evaluatePivotItemFormula(const PivotItemFormula &formula,
                                const std::function<Value(const PivotItemTuple &)> &resolve)
{
    if (!formula.isValid()) return Err::Name;
    Workbook emptyHost;
    EvalContext context;
    context.host = &emptyHost;
    for (qsizetype i = 0; i < formula.references.size(); ++i) context.locals.insert(alias(i), resolve(formula.references.at(i)));
    const Arg evaluated = evalArg(formula.expression, context);
    const auto *scalar = std::get_if<Value>(&evaluated);
    return scalar != nullptr ? *scalar : Value(Err::Value);
}

QString rewritePivotItemFormula(const PivotCache &cache, const QString &formula, qint32 field, qint32 item,
                                 const std::optional<QString> &name)
{
    const auto parsed = compilePivotItemFormula(cache, formula);
    if (!parsed.isValid()) return formula;
    const auto quote = [](QString text) { text.replace(QLatin1Char('\''), QStringLiteral("''")); return QLatin1Char('\'') + text + QLatin1Char('\''); };
    QHash<QString, QString> replacements;
    bool changed = false;
    for (qsizetype i = 0; i < parsed.references.size(); ++i) {
        QStringList tuple;
        bool missing = false;
        for (const auto &ref : parsed.references.at(i)) {
            const bool affected = ref.kind == PivotItemReference::Kind::Named && ref.field == field && ref.item == item;
            changed = changed || affected;
            if (affected && !name) { missing = true; break; }
            QString member;
            if (ref.kind == PivotItemReference::Kind::Named)
                member = quote(affected ? *name : pivotItemCaption(cache, ref.field, ref.item));
            else member = (ref.kind == PivotItemReference::Kind::Relative && ref.item >= 0 ? QStringLiteral("+") : QString()) + QString::number(ref.item);
            tuple.append(quote(cache.fields.at(ref.field).name) + QLatin1Char('[') + member + QLatin1Char(']'));
        }
        replacements.insert(alias(i), missing ? QStringLiteral("#NAME?") : tuple.join(QLatin1Char(' ')));
    }
    if (!changed) return formula;
    PrintObserver observer;
    observer.replace = [&](const Node *node, QString *text) {
        if (node->kind != Node::Kind::Name || !replacements.contains(node->text)) return false;
        *text = replacements.value(node->text);
        return true;
    };
    const PrintObserverScope printing(&observer);
    return nodeText(parsed.expression);
}
} // namespace QindaOffice::Calc
