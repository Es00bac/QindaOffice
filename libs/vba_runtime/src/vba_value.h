// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// VBA values (M114, D-131): the Variant and its subtypes, arrays and user
// Type blocks, with VBA's coercion rules (vba_value.cpp) and operators
// (vba_ops.cpp). Integer, Long and LongLong overflow raise error 6 as in
// VBA; conversions round half to even ("banker's rounding"); Currency is a
// 64-bit integer of ten-thousandths; a Date is an OLE Automation date (days
// since 1899-12-30, the time as the fraction).
//
// AGENT-NOTE: run-time errors are C++ exceptions (VbaError) inside this
// library only — the interpreter catches them per statement for On Error,
// and no exception crosses the public API (Interpreter returns RunResult).

#include <QList>
#include <QString>
#include <QStringList>

#include <functional>
#include <memory>
#include <optional>

namespace QindaOffice::Vba {

class Object;

// VarType numbers (vbEmpty … vbLongLong); Array is the 8192 flag.
enum class VType : quint8 {
    Empty = 0, Null = 1, Integer = 2, Long = 3, Single = 4, Double = 5, Currency = 6, Date = 7, String = 8,
    Object = 9, Error = 10, Boolean = 11, Variant = 12, Byte = 17, LongLong = 20, Udt = 36, Array = 0x80
};

struct VbaError {
    int number = 5;
    QString description;
    QString source;
    // Set when the interpreter's per-statement handler already passed the
    // error on, so outer blocks of the same procedure do not handle it.
    const void *passedBy = nullptr;
};

// Raises VBA run-time error `number` with its standard text (or `text`).
[[noreturn]] void raise(int number, const QString &text = {});
[[nodiscard]] QString errorText(int number);

struct Array;
struct Udt;

class Value {
public:
    Value() = default;
    static Value integer(qint64 v);   // Integer (range-checked)
    static Value longValue(qint64 v); // Long (range-checked)
    static Value longLong(qint64 v);
    static Value byte(qint64 v);
    static Value single(double v);
    static Value number(double v);    // Double
    static Value currency(double v);  // rounded to 4 decimals
    static Value date(double serial);
    static Value boolean(bool v);
    static Value string(const QString &s);
    static Value null();
    static Value error(qint64 code);  // CVErr
    static Value object(std::shared_ptr<Object> o); // nullptr = Nothing
    static Value array(std::shared_ptr<Array> a);
    static Value udt(std::shared_ptr<Udt> u);

    [[nodiscard]] VType type() const { return m_type; }
    [[nodiscard]] bool isEmpty() const { return m_type == VType::Empty; }
    [[nodiscard]] bool isNull() const { return m_type == VType::Null; }
    [[nodiscard]] bool isString() const { return m_type == VType::String; }
    [[nodiscard]] bool isObject() const { return m_type == VType::Object; }
    [[nodiscard]] bool isNothing() const { return m_type == VType::Object && !m_obj; }
    [[nodiscard]] bool isArray() const { return m_type == VType::Array; }
    [[nodiscard]] bool isUdt() const { return m_type == VType::Udt; }
    [[nodiscard]] bool isError() const { return m_type == VType::Error; }
    [[nodiscard]] bool isNumeric() const; // a numeric subtype, Boolean or Date included
    [[nodiscard]] bool isIntegral() const;

    // Raw access (the subtype must match).
    [[nodiscard]] qint64 rawInt() const { return m_i; }
    [[nodiscard]] double rawDouble() const { return m_d; }
    [[nodiscard]] const QString &rawString() const { return m_s; }
    [[nodiscard]] const std::shared_ptr<Object> &objectRef() const { return m_obj; }
    [[nodiscard]] const std::shared_ptr<Array> &arrayRef() const { return m_arr; }
    [[nodiscard]] const std::shared_ptr<Udt> &udtRef() const { return m_udt; }

    // Coercions (error 13 type mismatch, error 6 overflow, 94 invalid use of Null).
    [[nodiscard]] double toDouble() const;
    [[nodiscard]] qint64 toLong() const;      // CLng
    [[nodiscard]] qint64 toInteger() const;   // CInt
    [[nodiscard]] qint64 toLongLong() const;
    [[nodiscard]] bool toBool() const;
    [[nodiscard]] QString toString() const;   // CStr
    [[nodiscard]] double toDate() const;      // CDate (a serial)
    [[nodiscard]] std::shared_ptr<Object> toObject() const; // error 424 when not an object

    // A copy that owns its array / Type block (VBA assigns those by value).
    [[nodiscard]] Value deepCopy() const;

private:
    VType m_type = VType::Empty;
    qint64 m_i = 0;
    double m_d = 0;
    QString m_s;
    std::shared_ptr<Object> m_obj;
    std::shared_ptr<Array> m_arr;
    std::shared_ptr<Udt> m_udt;
};

// A declared type: a VType (Variant when VType::Variant), the class or Type
// name for objects and Type blocks, whether it is an array, As New, a fixed
// string length.
struct TypeSpec {
    VType base = VType::Variant;
    QString className;  // upper-case; "" for plain Object/Variant
    bool isArray = false;
    bool autoNew = false;
    [[nodiscard]] bool isObjectType() const { return base == VType::Object; }
};

struct Array {
    TypeSpec element;                 // the element type (isArray false)
    QList<QPair<qint64, qint64>> bounds; // per dimension: lower, upper
    QList<Value> items;               // first dimension fastest (VBA's order)
    bool fixedSize = false;           // Dim a(5): ReDim refused
    [[nodiscard]] bool allocated() const { return !bounds.isEmpty(); }
    [[nodiscard]] qint64 count() const;
    // The flat index of `indexes`, error 9 when out of range.
    [[nodiscard]] qint64 offset(const QList<qint64> &indexes) const;
};

struct Udt {
    QString typeName;     // as declared
    QStringList fields;   // as declared
    QList<Value> values;
    [[nodiscard]] qsizetype field(const QString &name) const; // -1 when absent
};

// The value a variable of `type` starts with (0, "", False, Nothing, an
// empty or fixed array, a fresh Type block). Type blocks are made through
// `makeUdt` (the interpreter knows the declarations).
using UdtFactory = std::function<Value(const QString &typeName)>;
[[nodiscard]] Value defaultValue(const TypeSpec &type, const UdtFactory &makeUdt);
// `value` converted for a variable of `type` (Let semantics; error 13/6).
[[nodiscard]] Value coerce(const Value &value, const TypeSpec &type);
// VBA's TypeName and VarType of a value.
[[nodiscard]] QString typeName(const Value &value);
[[nodiscard]] int varType(const Value &value);
// Round half to even, as every VBA conversion does.
[[nodiscard]] double bankersRound(double v);
// `v` rounded to `decimals` places on its decimal value (the 15 digits VBA
// shows), half to even (Round) or half away from zero (Format): 2.345 is
// 2.34 for Round although 2.345 * 100 is 234.50000000000003 in binary.
[[nodiscard]] double decimalRound(double v, int decimals, bool halfEven);
// Numeric text as VBA reads it in a conversion (spaces, sign, &H/&O, a
// decimal point, an exponent); nullopt when it is not a number.
[[nodiscard]] std::optional<double> parseNumber(const QString &text);

} // namespace QindaOffice::Vba
