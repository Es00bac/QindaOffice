// SPDX-License-Identifier: GPL-3.0-or-later
// VBA's math and conversion functions (vba_builtins.h): Abs, Sgn, Int,
// Fix, Round (to even, as VBA's), Sqr, Exp, Log, the trigonometry, Rnd and
// Randomize; CBool … CVar, CVErr, Val, Str, Hex, Oct; IIf, Choose,
// Switch, RGB, QBColor.

#include "vba_builtins.h"

#include "vba_date.h"
#include "vba_interpreter.h"

#include <QRandomGenerator>

#include <cmath>

namespace QindaOffice::Vba {
namespace {

Value arg(Interpreter &vm, const Args &a, int i)
{
    return i < a.size() && !a.at(i).missing ? vm.scalar(a.at(i).value) : Value();
}

bool has(const Args &a, int i)
{
    return i < a.size() && !a.at(i).missing;
}

// A numeric function that keeps an integer's type and passes Null on.
Builtin numeric(double (*fn)(double), bool domainPositive = false)
{
    return {[fn, domainPositive](Interpreter &vm, const Args &a) {
        const Value v = arg(vm, a, 0);
        if (v.isNull()) return Value::null();
        const double x = v.toDouble();
        if (domainPositive && x < 0) raise(5);
        return Value::number(fn(x));
    }, 1, 1};
}

// Rnd's generator: seeded by Randomize, repeatable after Randomize n.
QRandomGenerator &generator()
{
    static QRandomGenerator g(0x5EED);
    return g;
}

double lastRandom = 0;

Value valOf(const QString &text)
{
    // Val reads digits until the first character that cannot belong to a
    // number; spaces are skipped; &H / &O prefixes are hex and octal.
    QString compact;
    for (const QChar c : text) {
        if (c != QLatin1Char(' ') && c != QLatin1Char('\t') && c != QLatin1Char('\n')) compact += c;
    }
    if (compact.startsWith(QLatin1String("&H"), Qt::CaseInsensitive) || compact.startsWith(QLatin1String("&O"), Qt::CaseInsensitive)) {
        qsizetype end = 2;
        const bool hex = compact.at(1).toUpper() == QLatin1Char('H');
        while (end < compact.size() && (hex ? QStringLiteral("0123456789ABCDEFabcdef").contains(compact.at(end)) : compact.at(end).isDigit())) ++end;
        if (const auto v = parseNumber(compact.left(end))) return Value::number(*v);
        return Value::number(0);
    }
    qsizetype end = 0;
    if (end < compact.size() && (compact.at(end) == QLatin1Char('+') || compact.at(end) == QLatin1Char('-'))) ++end;
    bool dot = false;
    while (end < compact.size() && (compact.at(end).isDigit() || (!dot && compact.at(end) == QLatin1Char('.')))) {
        dot = dot || compact.at(end) == QLatin1Char('.');
        ++end;
    }
    if (end < compact.size() && (compact.at(end).toUpper() == QLatin1Char('E') || compact.at(end).toUpper() == QLatin1Char('D'))) {
        qsizetype e = end + 1;
        if (e < compact.size() && (compact.at(e) == QLatin1Char('+') || compact.at(e) == QLatin1Char('-'))) ++e;
        if (e < compact.size() && compact.at(e).isDigit()) {
            while (e < compact.size() && compact.at(e).isDigit()) ++e;
            end = e;
        }
    }
    QString number = compact.left(end);
    number.replace(QLatin1Char('d'), QLatin1Char('e')).replace(QLatin1Char('D'), QLatin1Char('e'));
    bool ok = false;
    const double v = number.toDouble(&ok);
    return Value::number(ok ? v : 0);
}

} // namespace

void registerMathBuiltins(QHash<QString, Builtin> &t)
{
    t.insert(QStringLiteral("ABS"), {[](Interpreter &vm, const Args &a) {
        const Value v = arg(vm, a, 0);
        if (v.isNull()) return Value::null();
        if (v.isEmpty()) return Value::integer(0);
        switch (v.type()) {
        case VType::Integer: return Value::integer(std::llabs(v.rawInt()));
        case VType::Long: return Value::longValue(std::llabs(v.rawInt()));
        case VType::LongLong: return Value::longLong(std::llabs(v.rawInt()));
        case VType::Currency: return Value::currency(std::fabs(v.toDouble()));
        case VType::Single: return Value::single(std::fabs(v.rawDouble()));
        default: return Value::number(std::fabs(v.toDouble()));
        }
    }, 1, 1});
    t.insert(QStringLiteral("SGN"), {[](Interpreter &vm, const Args &a) {
        const Value v = arg(vm, a, 0);
        if (v.isNull()) return Value::null();
        const double x = v.toDouble();
        return Value::integer(x > 0 ? 1 : x < 0 ? -1 : 0);
    }, 1, 1});
    const auto intFix = [](bool floor) {
        return [floor](Interpreter &vm, const Args &a) {
            const Value v = arg(vm, a, 0);
            if (v.isNull()) return Value::null();
            if (v.isIntegral()) return v;
            const double x = v.toDouble();
            const double r = floor ? std::floor(x) : std::trunc(x);
            if (v.type() == VType::Single) return Value::single(r);
            if (v.type() == VType::Currency) return Value::currency(r);
            if (v.type() == VType::Date) return Value::date(r);
            return Value::number(r);
        };
    };
    t.insert(QStringLiteral("INT"), {intFix(true), 1, 1});
    t.insert(QStringLiteral("FIX"), {intFix(false), 1, 1});
    t.insert(QStringLiteral("ROUND"), {[](Interpreter &vm, const Args &a) {
        const Value v = arg(vm, a, 0);
        if (v.isNull()) return Value::null();
        const qint64 digits = has(a, 1) ? arg(vm, a, 1).toLong() : 0;
        if (digits < 0) raise(5);
        if (v.isIntegral() && digits >= 0) return v;
        // Half to even on the decimal value, as VBA's Round.
        const double r = decimalRound(v.toDouble(), int(qMin<qint64>(digits, 22)), true);
        if (v.type() == VType::Single) return Value::single(r);
        if (v.type() == VType::Currency) return Value::currency(r);
        return Value::number(r);
    }, 1, 2});
    t.insert(QStringLiteral("SQR"), numeric([](double x) { return std::sqrt(x); }, true));
    t.insert(QStringLiteral("EXP"), numeric([](double x) {
        const double r = std::exp(x);
        if (std::isinf(r)) raise(6);
        return r;
    }));
    t.insert(QStringLiteral("LOG"), {[](Interpreter &vm, const Args &a) {
        const Value v = arg(vm, a, 0);
        if (v.isNull()) return Value::null();
        const double x = v.toDouble();
        if (x <= 0) raise(5);
        return Value::number(std::log(x));
    }, 1, 1});
    t.insert(QStringLiteral("SIN"), numeric([](double x) { return std::sin(x); }));
    t.insert(QStringLiteral("COS"), numeric([](double x) { return std::cos(x); }));
    t.insert(QStringLiteral("TAN"), numeric([](double x) { return std::tan(x); }));
    t.insert(QStringLiteral("ATN"), numeric([](double x) { return std::atan(x); }));
    t.insert(QStringLiteral("RND"), {[](Interpreter &vm, const Args &a) {
        const double n = has(a, 0) ? arg(vm, a, 0).toDouble() : 1;
        if (n == 0) return Value::single(lastRandom);
        if (n < 0) generator().seed(quint32(std::fabs(n) * 1000003));
        lastRandom = generator().generateDouble();
        return Value::single(lastRandom);
    }, 0, 1});
    t.insert(QStringLiteral("RANDOMIZE"), {[](Interpreter &vm, const Args &a) {
        generator().seed(has(a, 0) ? quint32(arg(vm, a, 0).toDouble() * 7919) : quint32(QRandomGenerator::global()->generate()));
        return Value();
    }, 0, 1});
    // Conversions.
    t.insert(QStringLiteral("CBOOL"), {[](Interpreter &vm, const Args &a) { return Value::boolean(arg(vm, a, 0).toBool()); }, 1, 1});
    t.insert(QStringLiteral("CBYTE"), {[](Interpreter &vm, const Args &a) { return coerce(arg(vm, a, 0), TypeSpec{VType::Byte, {}, false, false}); }, 1, 1});
    t.insert(QStringLiteral("CCUR"), {[](Interpreter &vm, const Args &a) { return Value::currency(arg(vm, a, 0).toDouble()); }, 1, 1});
    t.insert(QStringLiteral("CDATE"), {[](Interpreter &vm, const Args &a) { return Value::date(arg(vm, a, 0).toDate()); }, 1, 1});
    t.insert(QStringLiteral("CVDATE"), {[](Interpreter &vm, const Args &a) { return Value::date(arg(vm, a, 0).toDate()); }, 1, 1});
    t.insert(QStringLiteral("CDBL"), {[](Interpreter &vm, const Args &a) { return Value::number(arg(vm, a, 0).toDouble()); }, 1, 1});
    t.insert(QStringLiteral("CINT"), {[](Interpreter &vm, const Args &a) { return Value::integer(arg(vm, a, 0).toInteger()); }, 1, 1});
    t.insert(QStringLiteral("CLNG"), {[](Interpreter &vm, const Args &a) { return Value::longValue(arg(vm, a, 0).toLong()); }, 1, 1});
    t.insert(QStringLiteral("CLNGLNG"), {[](Interpreter &vm, const Args &a) { return Value::longLong(arg(vm, a, 0).toLongLong()); }, 1, 1});
    t.insert(QStringLiteral("CLNGPTR"), {[](Interpreter &vm, const Args &a) { return Value::longLong(arg(vm, a, 0).toLongLong()); }, 1, 1});
    t.insert(QStringLiteral("CSNG"), {[](Interpreter &vm, const Args &a) { return Value::single(arg(vm, a, 0).toDouble()); }, 1, 1});
    t.insert(QStringLiteral("CSTR"), {[](Interpreter &vm, const Args &a) { return Value::string(arg(vm, a, 0).toString()); }, 1, 1});
    t.insert(QStringLiteral("CVAR"), {[](Interpreter &vm, const Args &a) { return arg(vm, a, 0); }, 1, 1});
    t.insert(QStringLiteral("CVERR"), {[](Interpreter &vm, const Args &a) { return Value::error(arg(vm, a, 0).toLong()); }, 1, 1});
    t.insert(QStringLiteral("VAL"), {[](Interpreter &vm, const Args &a) { return valOf(arg(vm, a, 0).toString()); }, 1, 1});
    t.insert(QStringLiteral("STR"), {[](Interpreter &vm, const Args &a) {
        const Value v = arg(vm, a, 0);
        if (v.isNull()) return Value::null();
        const QString s = v.toString();
        return Value::string(v.isNumeric() && v.type() != VType::Date && v.toDouble() >= 0 ? QLatin1Char(' ') + s : s);
    }, 1, 1});
    const auto radix = [](int base) {
        return [base](Interpreter &vm, const Args &a) {
            const Value v = arg(vm, a, 0);
            if (v.isNull()) return Value::null();
            qint64 n = v.toLongLong();
            const bool small = v.type() == VType::Integer || v.type() == VType::Byte || v.type() == VType::Boolean;
            if (n < 0) n &= small ? 0xFFFF : 0xFFFFFFFFLL;
            return Value::string(QString::number(n, base).toUpper());
        };
    };
    t.insert(QStringLiteral("HEX"), {radix(16), 1, 1});
    t.insert(QStringLiteral("OCT"), {radix(8), 1, 1});
    // Choices.
    t.insert(QStringLiteral("IIF"), {[](Interpreter &vm, const Args &a) {
        const Value c = arg(vm, a, 0);
        return (!c.isNull() && c.toBool()) ? a.at(1).value : a.at(2).value;
    }, 3, 3});
    t.insert(QStringLiteral("CHOOSE"), {[](Interpreter &vm, const Args &a) {
        const qint64 i = qint64(std::trunc(arg(vm, a, 0).toDouble()));
        if (i < 1 || i >= a.size()) return Value::null();
        return a.at(i).value;
    }, 2, 255});
    t.insert(QStringLiteral("SWITCH"), {[](Interpreter &vm, const Args &a) {
        if (a.size() % 2 != 0) raise(5);
        for (qsizetype i = 0; i + 1 < a.size(); i += 2) {
            const Value c = arg(vm, a, int(i));
            if (!c.isNull() && c.toBool()) return a.at(i + 1).value;
        }
        return Value::null();
    }, 2, 254});
    t.insert(QStringLiteral("RGB"), {[](Interpreter &vm, const Args &a) {
        const auto clamp = [](qint64 v) { return qBound(qint64(0), v, qint64(255)); };
        return Value::longValue(clamp(arg(vm, a, 0).toLong()) + clamp(arg(vm, a, 1).toLong()) * 256 + clamp(arg(vm, a, 2).toLong()) * 65536);
    }, 3, 3});
    t.insert(QStringLiteral("QBCOLOR"), {[](Interpreter &vm, const Args &a) {
        static const qint64 colors[16] = {0x000000, 0x800000, 0x008000, 0x808000, 0x000080, 0x800080, 0x008080, 0xC0C0C0,
                                          0x808080, 0xFF0000, 0x00FF00, 0xFFFF00, 0x0000FF, 0xFF00FF, 0x00FFFF, 0xFFFFFF};
        const qint64 i = arg(vm, a, 0).toLong();
        if (i < 0 || i > 15) raise(5);
        return Value::longValue(colors[i]);
    }, 1, 1});
}

} // namespace QindaOffice::Vba
