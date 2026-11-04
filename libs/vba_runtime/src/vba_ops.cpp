// SPDX-License-Identifier: GPL-3.0-or-later
// VBA's operators (vba_ops.h).

#include "vba_ops.h"

#include "vba_object.h"

#include <cmath>

namespace QindaOffice::Vba {
namespace {

// Integer subtypes by width; -1 for the non-integer ones.
int integerRank(VType t)
{
    switch (t) {
    case VType::Byte: return 0;
    case VType::Boolean: return 1;
    case VType::Empty: return 1;
    case VType::Integer: return 1;
    case VType::Long: return 2;
    case VType::LongLong: return 3;
    default: return -1;
    }
}

// The smallest integer type of at least `rank` that holds v, else a Double.
Value fitInteger(qint64 v, int rank)
{
    if (rank <= 0 && v >= 0 && v <= 255) return Value::byte(v);
    if (rank <= 1 && v >= -32768 && v <= 32767) return Value::integer(v);
    if (rank <= 2 && v >= -2147483648LL && v <= 2147483647LL) return Value::longValue(v);
    if (rank <= 3) return Value::longLong(v);
    return Value::number(double(v));
}

bool isText(const Value &v)
{
    return v.type() == VType::String;
}

// A numeric operand: Empty is 0, a numeric string its number.
Value numericOperand(const Value &v)
{
    if (v.isEmpty()) return Value::integer(0);
    if (v.type() == VType::String) return Value::number(v.toDouble());
    if (v.type() == VType::Error || v.isArray() || v.isObject() || v.isUdt()) raise(13);
    return v;
}

Value arithmetic(Expr::Op op, const Value &a0, const Value &b0)
{
    const Value a = numericOperand(a0);
    const Value b = numericOperand(b0);
    const VType ta = a.type();
    const VType tb = b.type();
    // Dates: date ± number is a date, date - date a number of days.
    if ((ta == VType::Date || tb == VType::Date) && (op == Expr::Op::Add || op == Expr::Op::Sub)) {
        const double r = op == Expr::Op::Add ? a.toDouble() + b.toDouble() : a.toDouble() - b.toDouble();
        if (ta == VType::Date && tb == VType::Date && op == Expr::Op::Sub) return Value::number(r);
        return Value::date(r);
    }
    const int ra = integerRank(ta);
    const int rb = integerRank(tb);
    if (ra >= 0 && rb >= 0) {
        const qint64 x = a.rawInt();
        const qint64 y = b.rawInt();
        qint64 r = 0;
        bool overflow = false;
        switch (op) {
        case Expr::Op::Add: overflow = __builtin_add_overflow(x, y, &r); break;
        case Expr::Op::Sub: overflow = __builtin_sub_overflow(x, y, &r); break;
        default: overflow = __builtin_mul_overflow(x, y, &r); break;
        }
        if (overflow) {
            const double d = op == Expr::Op::Add ? double(x) + double(y) : op == Expr::Op::Sub ? double(x) - double(y) : double(x) * double(y);
            return Value::number(d);
        }
        // Boolean operands count as Integer.
        return fitInteger(r, qMax(qMax(ra, rb), (ta == VType::Byte && tb == VType::Byte) ? 0 : 1));
    }
    const double x = a.toDouble();
    const double y = b.toDouble();
    const double r = op == Expr::Op::Add ? x + y : op == Expr::Op::Sub ? x - y : x * y;
    const bool currency = ta == VType::Currency || tb == VType::Currency;
    const bool anyDouble = ta == VType::Double || tb == VType::Double;
    if (currency && !anyDouble && ta != VType::Single && tb != VType::Single) return Value::currency(r);
    if (anyDouble || currency) return Value::number(r);
    // Single with Long or LongLong is a Double (VBA's rule), else Single.
    if ((ta == VType::Single && rb >= 2) || (tb == VType::Single && ra >= 2)) return Value::number(r);
    return Value::single(r);
}

qint64 roundedInteger(const Value &v)
{
    const Value n = numericOperand(v);
    if (n.isIntegral()) return n.rawInt();
    const double d = bankersRound(n.toDouble());
    if (d < -9.2233720368547758e18 || d > 9.2233720368547748e18) raise(6);
    return qint64(d);
}

int resultRank(const Value &a, const Value &b)
{
    const int ra = integerRank(numericOperand(a).type());
    const int rb = integerRank(numericOperand(b).type());
    return qMax(qMax(ra < 0 ? 2 : ra, rb < 0 ? 2 : rb), 1);
}

Value logical(Expr::Op op, const Value &a, const Value &b)
{
    if (a.isNull() || b.isNull()) {
        // Null And False is False, Null Or True is True; otherwise Null.
        const Value &other = a.isNull() ? b : a;
        if (!other.isNull()) {
            if (op == Expr::Op::And && !other.toBool()) return Value::boolean(false);
            if (op == Expr::Op::Or && other.toBool()) return Value::boolean(true);
            if (op == Expr::Op::Imp && a.isNull() && other.toBool()) return Value::boolean(true);
        }
        return Value::null();
    }
    const bool booleans = (a.type() == VType::Boolean || a.isEmpty()) && (b.type() == VType::Boolean || b.isEmpty());
    const qint64 x = a.type() == VType::Boolean ? a.rawInt() : roundedInteger(a);
    const qint64 y = b.type() == VType::Boolean ? b.rawInt() : roundedInteger(b);
    qint64 r = 0;
    switch (op) {
    case Expr::Op::And: r = x & y; break;
    case Expr::Op::Or: r = x | y; break;
    case Expr::Op::Xor: r = x ^ y; break;
    case Expr::Op::Eqv: r = ~(x ^ y); break;
    default: r = (~x) | y; break; // Imp
    }
    if (booleans) return Value::boolean(r != 0);
    return fitInteger(r, resultRank(a, b));
}

QChar fold(QChar c, bool text)
{
    return text ? c.toCaseFolded() : c;
}

bool likeAt(const QString &s, qsizetype si, const QString &p, qsizetype pi, bool text)
{
    while (pi < p.size()) {
        const QChar pc = p.at(pi);
        if (pc == QLatin1Char('*')) {
            for (qsizetype k = si; k <= s.size(); ++k) {
                if (likeAt(s, k, p, pi + 1, text)) return true;
            }
            return false;
        }
        if (si >= s.size()) return false;
        const QChar sc = s.at(si);
        if (pc == QLatin1Char('?')) {
            ++si;
            ++pi;
        } else if (pc == QLatin1Char('#')) {
            if (!sc.isDigit()) return false;
            ++si;
            ++pi;
        } else if (pc == QLatin1Char('[')) {
            const qsizetype close = p.indexOf(QLatin1Char(']'), pi + 1);
            if (close < 0) raise(93);
            QString list = p.mid(pi + 1, close - pi - 1);
            const bool negate = list.startsWith(QLatin1Char('!'));
            if (negate) list = list.mid(1);
            bool found = false;
            for (qsizetype k = 0; k < list.size(); ++k) {
                if (k + 2 < list.size() && list.at(k + 1) == QLatin1Char('-')) {
                    const QChar lo = fold(list.at(k), text);
                    const QChar hi = fold(list.at(k + 2), text);
                    if (fold(sc, text) >= lo && fold(sc, text) <= hi) found = true;
                    k += 2;
                } else if (fold(list.at(k), text) == fold(sc, text)) {
                    found = true;
                }
            }
            if (found == negate) return false;
            ++si;
            pi = close + 1;
        } else {
            if (fold(pc, text) != fold(sc, text)) return false;
            ++si;
            ++pi;
        }
    }
    return si == s.size();
}

} // namespace

bool likeMatch(const QString &text, const QString &pattern, bool textCompare)
{
    return likeAt(text, 0, pattern, 0, textCompare);
}

std::optional<int> compareValues(const Value &a0, const Value &b0, bool textCompare)
{
    if (a0.isNull() || b0.isNull()) return std::nullopt;
    if (a0.isObject() || b0.isObject() || a0.isArray() || b0.isArray()) raise(13);
    Value a = a0;
    Value b = b0;
    // Empty is "" against a string, 0 against anything else.
    if (a.isEmpty()) a = isText(b) ? Value::string({}) : Value::integer(0);
    if (b.isEmpty()) b = isText(a) ? Value::string({}) : Value::integer(0);
    if (isText(a) && isText(b)) {
        const int c = QString::compare(a.rawString(), b.rawString(), textCompare ? Qt::CaseInsensitive : Qt::CaseSensitive);
        return c < 0 ? -1 : c > 0 ? 1 : 0;
    }
    if (isText(a) != isText(b)) {
        // A string that reads as a number compares as one; otherwise every
        // number is less than every string (VBA's Variant rule).
        const Value &text = isText(a) ? a : b;
        const std::optional<double> n = parseNumber(text.rawString());
        if (!n) return isText(a) ? 1 : -1;
        const double x = isText(a) ? *n : a.toDouble();
        const double y = isText(b) ? *n : b.toDouble();
        return x < y ? -1 : x > y ? 1 : 0;
    }
    if (a.isError() || b.isError()) {
        if (a.isError() && b.isError()) return a.rawInt() < b.rawInt() ? -1 : a.rawInt() > b.rawInt() ? 1 : 0;
        raise(13);
    }
    const double x = a.toDouble();
    const double y = b.toDouble();
    return x < y ? -1 : x > y ? 1 : 0;
}

Value binaryOp(Expr::Op op, const Value &a, const Value &b, bool textCompare)
{
    switch (op) {
    case Expr::Op::Concat:
        if (a.isNull() && b.isNull()) return Value::null();
        return Value::string((a.isNull() ? QString() : a.toString()) + (b.isNull() ? QString() : b.toString()));
    case Expr::Op::Add:
        if (a.isNull() || b.isNull()) return Value::null();
        if ((isText(a) || a.isEmpty()) && (isText(b) || b.isEmpty()) && (isText(a) || isText(b)))
            return Value::string(a.toString() + b.toString());
        return arithmetic(op, a, b);
    case Expr::Op::Sub:
    case Expr::Op::Mul:
        if (a.isNull() || b.isNull()) return Value::null();
        return arithmetic(op, a, b);
    case Expr::Op::Div: {
        if (a.isNull() || b.isNull()) return Value::null();
        const double y = numericOperand(b).toDouble();
        const double x = numericOperand(a).toDouble();
        if (y == 0) raise(x == 0 ? 6 : 11);
        if (a.type() == VType::Single && b.type() == VType::Single) return Value::single(x / y);
        return Value::number(x / y);
    }
    case Expr::Op::IntDiv:
    case Expr::Op::Mod: {
        if (a.isNull() || b.isNull()) return Value::null();
        const qint64 x = roundedInteger(a);
        const qint64 y = roundedInteger(b);
        if (y == 0) raise(11);
        return fitInteger(op == Expr::Op::IntDiv ? x / y : x % y, resultRank(a, b));
    }
    case Expr::Op::Pow: {
        if (a.isNull() || b.isNull()) return Value::null();
        const double x = numericOperand(a).toDouble();
        const double y = numericOperand(b).toDouble();
        if (x == 0 && y < 0) raise(5);
        if (x < 0 && y != std::floor(y)) raise(5);
        return Value::number(std::pow(x, y));
    }
    case Expr::Op::Eq: case Expr::Op::Ne: case Expr::Op::Lt: case Expr::Op::Gt: case Expr::Op::Le: case Expr::Op::Ge: {
        const std::optional<int> c = compareValues(a, b, textCompare);
        if (!c) return Value::null();
        switch (op) {
        case Expr::Op::Eq: return Value::boolean(*c == 0);
        case Expr::Op::Ne: return Value::boolean(*c != 0);
        case Expr::Op::Lt: return Value::boolean(*c < 0);
        case Expr::Op::Gt: return Value::boolean(*c > 0);
        case Expr::Op::Le: return Value::boolean(*c <= 0);
        default: return Value::boolean(*c >= 0);
        }
    }
    case Expr::Op::Like:
        if (a.isNull() || b.isNull()) return Value::null();
        return Value::boolean(likeMatch(a.toString(), b.toString(), textCompare));
    case Expr::Op::Is:
        if (!a.isObject() || !b.isObject()) raise(424);
        return Value::boolean(a.objectRef() == b.objectRef());
    case Expr::Op::And: case Expr::Op::Or: case Expr::Op::Xor: case Expr::Op::Eqv: case Expr::Op::Imp:
        return logical(op, a, b);
    default:
        raise(5);
    }
}

Value unaryOp(Expr::Op op, const Value &a)
{
    if (a.isNull()) return Value::null();
    if (op == Expr::Op::Not) {
        if (a.type() == VType::Boolean) return Value::boolean(a.rawInt() == 0);
        return fitInteger(~roundedInteger(a), qMax(1, integerRank(numericOperand(a).type()) < 0 ? 2 : integerRank(numericOperand(a).type())));
    }
    const Value n = numericOperand(a);
    switch (n.type()) {
    case VType::Byte: case VType::Integer: case VType::Long: case VType::LongLong: case VType::Boolean:
        return fitInteger(-n.rawInt(), qMax(1, integerRank(n.type())));
    case VType::Single: return Value::single(-n.rawDouble());
    case VType::Currency: return Value::currency(-n.toDouble());
    case VType::Date: return Value::date(-n.rawDouble());
    default: return Value::number(-n.toDouble());
    }
}

} // namespace QindaOffice::Vba
