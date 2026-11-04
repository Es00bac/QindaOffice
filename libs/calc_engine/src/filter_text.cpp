// SPDX-License-Identifier: GPL-3.0-or-later
// Text matching and the menu words of AutoFilter (filter_text.h, M108, D-125).

#include "filter_text.h"

#include <QObject>

namespace QindaOffice::Calc {

namespace {

// One element of a compiled pattern: a literal character, ? or *.
struct Piece {
    enum Kind : quint8 { Literal, AnyOne, AnyRun } kind = Literal;
    QChar ch;
};

QList<Piece> compile(const QString &pattern)
{
    QList<Piece> pieces;
    for (qsizetype i = 0; i < pattern.size(); ++i) {
        const QChar ch = pattern.at(i);
        if (ch == QLatin1Char('~') && i + 1 < pattern.size()
            && (pattern.at(i + 1) == QLatin1Char('?') || pattern.at(i + 1) == QLatin1Char('*')
                || pattern.at(i + 1) == QLatin1Char('~'))) {
            pieces.append(Piece{Piece::Literal, pattern.at(++i)});
        } else if (ch == QLatin1Char('?')) {
            pieces.append(Piece{Piece::AnyOne, QChar()});
        } else if (ch == QLatin1Char('*')) {
            pieces.append(Piece{Piece::AnyRun, QChar()});
        } else {
            pieces.append(Piece{Piece::Literal, ch});
        }
    }
    return pieces;
}

} // namespace

bool wildcardMatch(const QString &pattern, const QString &text)
{
    const QList<Piece> pieces = compile(pattern);
    // The classic two-pointer match with backtracking to the last '*'.
    qsizetype p = 0;
    qsizetype t = 0;
    qsizetype star = -1;
    qsizetype resume = 0;
    while (t < text.size()) {
        if (p < pieces.size()
            && (pieces.at(p).kind == Piece::AnyOne
                || (pieces.at(p).kind == Piece::Literal
                    && pieces.at(p).ch.toCaseFolded() == text.at(t).toCaseFolded()))) {
            ++p;
            ++t;
        } else if (p < pieces.size() && pieces.at(p).kind == Piece::AnyRun) {
            star = p++;
            resume = t;
        } else if (star >= 0) {
            p = star + 1;
            t = ++resume;
        } else {
            return false;
        }
    }
    while (p < pieces.size() && pieces.at(p).kind == Piece::AnyRun) {
        ++p;
    }
    return p == pieces.size();
}

bool hasWildcards(const QString &pattern)
{
    for (const Piece &piece : compile(pattern)) {
        if (piece.kind != Piece::Literal) {
            return true;
        }
    }
    return false;
}

QString escapeWildcards(const QString &text)
{
    QString out;
    for (const QChar ch : text) {
        if (ch == QLatin1Char('?') || ch == QLatin1Char('*') || ch == QLatin1Char('~')) {
            out += QLatin1Char('~');
        }
        out += ch;
    }
    return out;
}

namespace {

// A comparison's operand: a number the user typed is stored as its digits.
QString operandValue(const QString &typed)
{
    bool ok = false;
    const double number = typed.trimmed().toDouble(&ok);
    return ok ? QString::number(number, 'g', 15) : typed;
}

} // namespace

FilterCustom customFromChoice(CustomChoice choice, const QString &operand)
{
    using Op = FilterCustom::Op;
    switch (choice) {
    case CustomChoice::Equals:
        return {Op::Equal, operandValue(operand)};
    case CustomChoice::DoesNotEqual:
        return {Op::NotEqual, operandValue(operand)};
    case CustomChoice::GreaterThan:
        return {Op::GreaterThan, operandValue(operand)};
    case CustomChoice::GreaterThanOrEqual:
        return {Op::GreaterThanOrEqual, operandValue(operand)};
    case CustomChoice::LessThan:
        return {Op::LessThan, operandValue(operand)};
    case CustomChoice::LessThanOrEqual:
        return {Op::LessThanOrEqual, operandValue(operand)};
    case CustomChoice::BeginsWith:
        return {Op::Equal, operand + QLatin1Char('*')};
    case CustomChoice::DoesNotBeginWith:
        return {Op::NotEqual, operand + QLatin1Char('*')};
    case CustomChoice::EndsWith:
        return {Op::Equal, QLatin1Char('*') + operand};
    case CustomChoice::DoesNotEndWith:
        return {Op::NotEqual, QLatin1Char('*') + operand};
    case CustomChoice::Contains:
        return {Op::Equal, QLatin1Char('*') + operand + QLatin1Char('*')};
    case CustomChoice::DoesNotContain:
        return {Op::NotEqual, QLatin1Char('*') + operand + QLatin1Char('*')};
    }
    return {};
}

CustomRow customRowOf(const FilterCustom &custom)
{
    using Op = FilterCustom::Op;
    const QString &v = custom.value;
    // "x*", "*x" and "*x*" with no other wildcard inside x are the three
    // text choices; anything else with a wildcard stays a plain equals.
    const bool equal = custom.op == Op::Equal;
    const bool notEqual = custom.op == Op::NotEqual;
    if ((equal || notEqual) && v.size() >= 2) {
        const bool lead = v.startsWith(QLatin1Char('*'));
        const bool tail = v.endsWith(QLatin1Char('*')) && !v.endsWith(QLatin1String("~*"));
        const QString core = v.mid(lead ? 1 : 0, v.size() - (lead ? 1 : 0) - (tail ? 1 : 0));
        if ((lead || tail) && !core.isEmpty() && !hasWildcards(core)) {
            if (lead && tail) {
                return {notEqual ? CustomChoice::DoesNotContain : CustomChoice::Contains, core};
            }
            if (tail) {
                return {notEqual ? CustomChoice::DoesNotBeginWith : CustomChoice::BeginsWith, core};
            }
            return {notEqual ? CustomChoice::DoesNotEndWith : CustomChoice::EndsWith, core};
        }
    }
    switch (custom.op) {
    case Op::Equal:
        return {CustomChoice::Equals, v};
    case Op::NotEqual:
        return {CustomChoice::DoesNotEqual, v};
    case Op::GreaterThan:
        return {CustomChoice::GreaterThan, v};
    case Op::GreaterThanOrEqual:
        return {CustomChoice::GreaterThanOrEqual, v};
    case Op::LessThan:
        return {CustomChoice::LessThan, v};
    case Op::LessThanOrEqual:
        return {CustomChoice::LessThanOrEqual, v};
    }
    return {};
}

QString customChoiceText(CustomChoice choice)
{
    switch (choice) {
    case CustomChoice::Equals: return QObject::tr("equals");
    case CustomChoice::DoesNotEqual: return QObject::tr("does not equal");
    case CustomChoice::GreaterThan: return QObject::tr("is greater than");
    case CustomChoice::GreaterThanOrEqual: return QObject::tr("is greater than or equal to");
    case CustomChoice::LessThan: return QObject::tr("is less than");
    case CustomChoice::LessThanOrEqual: return QObject::tr("is less than or equal to");
    case CustomChoice::BeginsWith: return QObject::tr("begins with");
    case CustomChoice::DoesNotBeginWith: return QObject::tr("does not begin with");
    case CustomChoice::EndsWith: return QObject::tr("ends with");
    case CustomChoice::DoesNotEndWith: return QObject::tr("does not end with");
    case CustomChoice::Contains: return QObject::tr("contains");
    case CustomChoice::DoesNotContain: return QObject::tr("does not contain");
    }
    return {};
}

} // namespace QindaOffice::Calc
