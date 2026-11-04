// SPDX-License-Identifier: GPL-3.0-or-later
// VBA values and their coercions (vba_value.h).

#include "vba_value.h"

#include "vba_date.h"
#include "vba_object.h"

#include <QRegularExpression>

#include <cmath>
#include <limits>

namespace QindaOffice::Vba {
namespace {

constexpr qint64 kIntMin = -32768;
constexpr qint64 kIntMax = 32767;
constexpr qint64 kLongMin = -2147483648LL;
constexpr qint64 kLongMax = 2147483647LL;

qint64 checked(double v, double lo, double hi)
{
    if (std::isnan(v)) raise(6);
    const double r = bankersRound(v);
    if (r < lo || r > hi) raise(6);
    return qint64(r);
}

// Up to `digits` significant digits, VBA's way: no trailing zeros, E
// notation for very large or small magnitudes ("1.5E-07", "1E+20").
QString numberText(double v, int digits)
{
    if (v == 0) return QStringLiteral("0");
    if (std::isinf(v) || std::isnan(v)) raise(6);
    const int exponent = int(std::floor(std::log10(std::fabs(v))));
    if (exponent >= digits || exponent < -digits) {
        QString mantissa = QString::number(v / std::pow(10.0, exponent), 'f', digits - 1);
        if (std::fabs(mantissa.toDouble()) >= 10.0) { // rounding carried over
            mantissa = QString::number(v / std::pow(10.0, exponent + 1), 'f', digits - 1);
            return numberText(mantissa.toDouble() * std::pow(10.0, exponent + 1), digits);
        }
        while (mantissa.contains(QLatin1Char('.')) && (mantissa.endsWith(QLatin1Char('0')) || mantissa.endsWith(QLatin1Char('.'))))
            mantissa.chop(1);
        return QStringLiteral("%1E%2%3").arg(mantissa, exponent < 0 ? QStringLiteral("-") : QStringLiteral("+"))
            .arg(std::abs(exponent), 2, 10, QLatin1Char('0'));
    }
    QString text = QString::number(v, 'f', qMax(0, digits - 1 - exponent));
    if (text.contains(QLatin1Char('.'))) {
        while (text.endsWith(QLatin1Char('0'))) text.chop(1);
        if (text.endsWith(QLatin1Char('.'))) text.chop(1);
    }
    if (text.startsWith(QLatin1String("0."))) return text;
    if (text.startsWith(QLatin1String("-0."))) return text;
    return text == QLatin1String("-0") ? QStringLiteral("0") : text;
}

} // namespace

QString errorText(int number)
{
    switch (number) {
    case 3: return QStringLiteral("Return without GoSub");
    case 5: return QStringLiteral("Invalid procedure call or argument");
    case 6: return QStringLiteral("Overflow");
    case 7: return QStringLiteral("Out of memory");
    case 9: return QStringLiteral("Subscript out of range");
    case 10: return QStringLiteral("This array is fixed or temporarily locked");
    case 11: return QStringLiteral("Division by zero");
    case 13: return QStringLiteral("Type mismatch");
    case 14: return QStringLiteral("Out of string space");
    case 16: return QStringLiteral("Expression too complex");
    case 17: return QStringLiteral("Can't perform requested operation");
    case 18: return QStringLiteral("User interrupt occurred");
    case 20: return QStringLiteral("Resume without error");
    case 28: return QStringLiteral("Out of stack space");
    case 35: return QStringLiteral("Sub or Function not defined");
    case 48: return QStringLiteral("Error in loading DLL");
    case 51: return QStringLiteral("Internal error");
    case 52: return QStringLiteral("Bad file name or number");
    case 70: return QStringLiteral("Permission denied");
    case 91: return QStringLiteral("Object variable or With block variable not set");
    case 92: return QStringLiteral("For loop not initialized");
    case 93: return QStringLiteral("Invalid pattern string");
    case 94: return QStringLiteral("Invalid use of Null");
    case 424: return QStringLiteral("Object required");
    case 429: return QStringLiteral("ActiveX component can't create object");
    case 438: return QStringLiteral("Object doesn't support this property or method");
    case 440: return QStringLiteral("Automation error");
    case 449: return QStringLiteral("Argument not optional");
    case 450: return QStringLiteral("Wrong number of arguments or invalid property assignment");
    case 451: return QStringLiteral("Property let procedure not defined and property get procedure did not return an object");
    case 457: return QStringLiteral("This key is already associated with an element of this collection");
    case 1004: return QStringLiteral("Application-defined or object-defined error");
    default: return QStringLiteral("Application-defined or object-defined error");
    }
}

void raise(int number, const QString &text)
{
    throw VbaError{number, text.isEmpty() ? errorText(number) : text, {}, nullptr};
}

double bankersRound(double v)
{
    return std::nearbyint(v); // the default rounding mode is to nearest, ties to even
}

double decimalRound(double v, int decimals, bool halfEven)
{
    if (v == 0 || std::isnan(v) || std::isinf(v)) return v;
    // "d.dddddddddddddde±x": 15 significant digits.
    const QString text = QString::number(std::fabs(v), 'e', 14);
    const qsizetype e = text.indexOf(QLatin1Char('e'));
    const int exponent = text.mid(e + 1).toInt();
    QString digits = text.left(e);
    digits.remove(QLatin1Char('.'));
    const int keep = exponent + 1 + decimals; // significant digits kept
    if (keep >= digits.size()) return v;
    if (keep < 0) return 0;
    const QString rest = digits.mid(keep);
    QString kept = digits.left(keep);
    bool up = rest.at(0) > QLatin1Char('5');
    if (rest.at(0) == QLatin1Char('5')) {
        const bool exactHalf = rest.mid(1).count(QLatin1Char('0')) == rest.size() - 1;
        up = !exactHalf || !halfEven || (!kept.isEmpty() && (kept.back().digitValue() % 2) == 1);
    }
    double magnitude = kept.isEmpty() ? 0 : kept.toDouble();
    if (up) magnitude += 1;
    const double result = magnitude * std::pow(10.0, double(exponent + 1 - keep));
    // Back through text, so 0.1 * 3 style noise does not reappear.
    const double clean = QString::number(result, 'g', 15).toDouble();
    return v < 0 ? -clean : clean;
}

std::optional<double> parseNumber(const QString &text)
{
    QString t = text.trimmed();
    if (t.isEmpty()) return std::nullopt;
    if (t.startsWith(QLatin1String("&H"), Qt::CaseInsensitive) || t.startsWith(QLatin1String("&O"), Qt::CaseInsensitive)) {
        bool ok = false;
        const qint64 v = t.mid(2).toLongLong(&ok, t.at(1).toUpper() == QLatin1Char('H') ? 16 : 8);
        if (!ok) return std::nullopt;
        // &HFFFF is -1: four hex digits are an Integer, eight a Long.
        if (t.size() - 2 <= 4 && v > kIntMax && v <= 0xFFFF) return double(v - 0x10000);
        if (v > kLongMax && v <= 0xFFFFFFFFLL) return double(v - 0x100000000LL);
        return double(v);
    }
    static const QRegularExpression shape(QStringLiteral("^[+-]?\\s*(\\d[\\d,]*\\.?\\d*|\\.\\d+)([eEdD][+-]?\\d+)?%?$"));
    if (!shape.match(t).hasMatch()) return std::nullopt;
    const bool percent = t.endsWith(QLatin1Char('%'));
    if (percent) t.chop(1);
    t.remove(QLatin1Char(',')).remove(QLatin1Char(' '));
    t.replace(QLatin1Char('d'), QLatin1Char('e')).replace(QLatin1Char('D'), QLatin1Char('e'));
    bool ok = false;
    const double v = t.toDouble(&ok);
    if (!ok) return std::nullopt;
    return percent ? v / 100.0 : v;
}

Value Value::integer(qint64 v)
{
    if (v < kIntMin || v > kIntMax) raise(6);
    Value out;
    out.m_type = VType::Integer;
    out.m_i = v;
    return out;
}

Value Value::longValue(qint64 v)
{
    if (v < kLongMin || v > kLongMax) raise(6);
    Value out;
    out.m_type = VType::Long;
    out.m_i = v;
    return out;
}

Value Value::longLong(qint64 v)
{
    Value out;
    out.m_type = VType::LongLong;
    out.m_i = v;
    return out;
}

Value Value::byte(qint64 v)
{
    if (v < 0 || v > 255) raise(6);
    Value out;
    out.m_type = VType::Byte;
    out.m_i = v;
    return out;
}

Value Value::single(double v)
{
    if (std::isinf(v) || std::fabs(v) > 3.402823466e38) raise(6);
    Value out;
    out.m_type = VType::Single;
    out.m_d = double(float(v));
    return out;
}

Value Value::number(double v)
{
    if (std::isinf(v) || std::isnan(v)) raise(6);
    Value out;
    out.m_type = VType::Double;
    out.m_d = v;
    return out;
}

Value Value::currency(double v)
{
    if (std::fabs(v) > 922337203685477.5807) raise(6);
    Value out;
    out.m_type = VType::Currency;
    out.m_i = qint64(bankersRound(v * 10000.0));
    return out;
}

Value Value::date(double serial)
{
    if (serial < -657434.0 || serial >= 2958466.0) raise(6);
    Value out;
    out.m_type = VType::Date;
    out.m_d = serial;
    return out;
}

Value Value::boolean(bool v)
{
    Value out;
    out.m_type = VType::Boolean;
    out.m_i = v ? -1 : 0;
    return out;
}

Value Value::string(const QString &s)
{
    Value out;
    out.m_type = VType::String;
    out.m_s = s;
    return out;
}

Value Value::null()
{
    Value out;
    out.m_type = VType::Null;
    return out;
}

Value Value::error(qint64 code)
{
    Value out;
    out.m_type = VType::Error;
    out.m_i = code;
    return out;
}

Value Value::object(std::shared_ptr<Object> o)
{
    Value out;
    out.m_type = VType::Object;
    out.m_obj = std::move(o);
    return out;
}

Value Value::array(std::shared_ptr<Array> a)
{
    Value out;
    out.m_type = VType::Array;
    out.m_arr = std::move(a);
    return out;
}

Value Value::udt(std::shared_ptr<Udt> u)
{
    Value out;
    out.m_type = VType::Udt;
    out.m_udt = std::move(u);
    return out;
}

bool Value::isNumeric() const
{
    switch (m_type) {
    case VType::Integer: case VType::Long: case VType::LongLong: case VType::Byte: case VType::Single:
    case VType::Double: case VType::Currency: case VType::Date: case VType::Boolean:
        return true;
    default:
        return false;
    }
}

bool Value::isIntegral() const
{
    return m_type == VType::Integer || m_type == VType::Long || m_type == VType::LongLong || m_type == VType::Byte
        || m_type == VType::Boolean;
}

double Value::toDouble() const
{
    switch (m_type) {
    case VType::Empty: return 0;
    case VType::Null: raise(94);
    case VType::Integer: case VType::Long: case VType::LongLong: case VType::Byte: case VType::Boolean:
        return double(m_i);
    case VType::Currency: return double(m_i) / 10000.0;
    case VType::Single: case VType::Double: case VType::Date: return m_d;
    case VType::String: {
        if (const auto v = parseNumber(m_s)) return *v;
        if (m_s.compare(QLatin1String("True"), Qt::CaseInsensitive) == 0) return -1;
        if (m_s.compare(QLatin1String("False"), Qt::CaseInsensitive) == 0) return 0;
        raise(13);
    }
    default: raise(13);
    }
}

qint64 Value::toLong() const
{
    if (m_type == VType::Long || m_type == VType::Integer || m_type == VType::Byte || m_type == VType::Boolean) return m_i;
    return checked(toDouble(), double(kLongMin), double(kLongMax));
}

qint64 Value::toInteger() const
{
    return checked(toDouble(), double(kIntMin), double(kIntMax));
}

qint64 Value::toLongLong() const
{
    if (isIntegral()) return m_i;
    return checked(toDouble(), -9.2233720368547758e18, 9.2233720368547748e18);
}

bool Value::toBool() const
{
    switch (m_type) {
    case VType::Boolean: return m_i != 0;
    case VType::String:
        if (m_s.compare(QLatin1String("True"), Qt::CaseInsensitive) == 0) return true;
        if (m_s.compare(QLatin1String("False"), Qt::CaseInsensitive) == 0) return false;
        return toDouble() != 0;
    default: return toDouble() != 0;
    }
}

QString Value::toString() const
{
    switch (m_type) {
    case VType::Empty: return {};
    case VType::Null: raise(94);
    case VType::String: return m_s;
    case VType::Boolean: return m_i != 0 ? QStringLiteral("True") : QStringLiteral("False");
    case VType::Integer: case VType::Long: case VType::LongLong: case VType::Byte: return QString::number(m_i);
    case VType::Currency: {
        QString text = QString::number(double(m_i) / 10000.0, 'f', 4);
        while (text.endsWith(QLatin1Char('0'))) text.chop(1);
        if (text.endsWith(QLatin1Char('.'))) text.chop(1);
        return text == QLatin1String("-0") ? QStringLiteral("0") : text;
    }
    case VType::Single: return numberText(m_d, 7);
    case VType::Double: return numberText(m_d, 15);
    case VType::Date: return dateText(m_d);
    case VType::Error: return QStringLiteral("Error %1").arg(m_i);
    default: raise(13);
    }
}

double Value::toDate() const
{
    switch (m_type) {
    case VType::Date: return m_d;
    case VType::String:
        if (const auto d = parseDate(m_s)) return *d;
        if (const auto n = parseNumber(m_s)) return *n;
        raise(13);
    default: return toDouble();
    }
}

std::shared_ptr<Object> Value::toObject() const
{
    if (m_type != VType::Object) raise(424);
    return m_obj;
}

Value Value::deepCopy() const
{
    if (m_type == VType::Array && m_arr) {
        auto copy = std::make_shared<Array>(*m_arr);
        for (Value &item : copy->items) item = item.deepCopy();
        return Value::array(copy);
    }
    if (m_type == VType::Udt && m_udt) {
        auto copy = std::make_shared<Udt>(*m_udt);
        for (Value &item : copy->values) item = item.deepCopy();
        return Value::udt(copy);
    }
    return *this;
}

qint64 Array::count() const
{
    qint64 n = bounds.isEmpty() ? 0 : 1;
    for (const auto &[lo, hi] : bounds) n *= qMax<qint64>(0, hi - lo + 1);
    return n;
}

qint64 Array::offset(const QList<qint64> &indexes) const
{
    if (indexes.size() != bounds.size()) raise(9);
    qint64 offset = 0;
    qint64 stride = 1;
    for (qsizetype d = 0; d < bounds.size(); ++d) {
        const auto &[lo, hi] = bounds.at(d);
        const qint64 i = indexes.at(d);
        if (i < lo || i > hi) raise(9);
        offset += (i - lo) * stride;
        stride *= hi - lo + 1;
    }
    return offset;
}

qsizetype Udt::field(const QString &name) const
{
    for (qsizetype i = 0; i < fields.size(); ++i) {
        if (fields.at(i).compare(name, Qt::CaseInsensitive) == 0) return i;
    }
    return -1;
}

Value defaultValue(const TypeSpec &type, const UdtFactory &makeUdt)
{
    if (type.isArray) {
        auto array = std::make_shared<Array>();
        array->element = type;
        array->element.isArray = false;
        return Value::array(array);
    }
    switch (type.base) {
    case VType::Integer: return Value::integer(0);
    case VType::Long: return Value::longValue(0);
    case VType::LongLong: return Value::longLong(0);
    case VType::Byte: return Value::byte(0);
    case VType::Single: return Value::single(0);
    case VType::Double: return Value::number(0);
    case VType::Currency: return Value::currency(0);
    case VType::Date: return Value::date(0);
    case VType::String: return Value::string({});
    case VType::Boolean: return Value::boolean(false);
    case VType::Object: return Value::object(nullptr);
    case VType::Udt: return makeUdt ? makeUdt(type.className) : Value();
    default: return Value();
    }
}

Value coerce(const Value &value, const TypeSpec &type)
{
    if (type.isArray) {
        if (!value.isArray() && !value.isEmpty()) raise(13);
        return value.deepCopy();
    }
    switch (type.base) {
    case VType::Variant: return value.deepCopy();
    case VType::Integer: return Value::integer(value.toInteger());
    case VType::Long: return Value::longValue(value.toLong());
    case VType::LongLong: return Value::longLong(value.toLongLong());
    case VType::Byte: return Value::byte(checked(value.toDouble(), 0, 255));
    case VType::Single: return Value::single(value.toDouble());
    case VType::Double: return Value::number(value.toDouble());
    case VType::Currency: return Value::currency(value.toDouble());
    case VType::Date: return Value::date(value.toDate());
    case VType::String: return Value::string(value.toString());
    case VType::Boolean: return Value::boolean(value.toBool());
    case VType::Object:
        if (!value.isObject()) raise(13);
        return value;
    case VType::Udt:
        if (!value.isUdt()) raise(13);
        return value.deepCopy();
    default: return value;
    }
}

QString typeName(const Value &value)
{
    switch (value.type()) {
    case VType::Empty: return QStringLiteral("Empty");
    case VType::Null: return QStringLiteral("Null");
    case VType::Integer: return QStringLiteral("Integer");
    case VType::Long: return QStringLiteral("Long");
    case VType::LongLong: return QStringLiteral("LongLong");
    case VType::Byte: return QStringLiteral("Byte");
    case VType::Single: return QStringLiteral("Single");
    case VType::Double: return QStringLiteral("Double");
    case VType::Currency: return QStringLiteral("Currency");
    case VType::Date: return QStringLiteral("Date");
    case VType::String: return QStringLiteral("String");
    case VType::Boolean: return QStringLiteral("Boolean");
    case VType::Error: return QStringLiteral("Error");
    case VType::Object: return value.objectRef() ? value.objectRef()->typeName() : QStringLiteral("Nothing");
    case VType::Udt: return value.udtRef() ? value.udtRef()->typeName : QStringLiteral("Variant");
    case VType::Array: {
        if (!value.arrayRef()) return QStringLiteral("Variant()");
        const TypeSpec &e = value.arrayRef()->element;
        if (e.base == VType::Variant) return QStringLiteral("Variant()");
        TypeSpec scalar = e;
        if (e.base == VType::Object || e.base == VType::Udt) return (e.className.isEmpty() ? QStringLiteral("Object") : e.className) + QStringLiteral("()");
        return typeName(defaultValue(scalar, {})) + QStringLiteral("()");
    }
    default: return QStringLiteral("Variant");
    }
}

int varType(const Value &value)
{
    if (value.type() == VType::Array) {
        const TypeSpec &e = value.arrayRef() ? value.arrayRef()->element : TypeSpec{};
        const int base = e.base == VType::Variant ? 12 : e.base == VType::Udt ? 36 : int(e.base);
        return 8192 + base;
    }
    return int(value.type());
}

} // namespace QindaOffice::Vba
