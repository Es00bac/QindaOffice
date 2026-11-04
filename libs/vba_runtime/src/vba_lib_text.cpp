// SPDX-License-Identifier: GPL-3.0-or-later
// VBA's string functions (vba_builtins.h): Len, Left, Right, Mid, InStr,
// InStrRev, Replace, Trim, UCase, StrComp, StrReverse, Space, String,
// Asc, Chr, Split, Join, Filter, StrConv — 1-based positions, Null in
// gives Null out where VBA's do, error 5 for a negative length.

#include "vba_builtins.h"

#include "vba_interpreter.h"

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

qint64 nonNegative(const Value &v)
{
    const qint64 n = v.toLong();
    if (n < 0) raise(5);
    return n;
}

Qt::CaseSensitivity sensitivity(Interpreter &vm, const Args &a, int i)
{
    if (has(a, i)) {
        const qint64 mode = arg(vm, a, i).toLong();
        if (mode == 1 || mode == 2) return Qt::CaseInsensitive;
        if (mode == 0) return Qt::CaseSensitive;
        if (mode != -1) raise(5);
    }
    return vm.textCompare() ? Qt::CaseInsensitive : Qt::CaseSensitive;
}

Value stringArray(const QStringList &parts)
{
    auto array = std::make_shared<Array>();
    array->element.base = VType::String;
    array->bounds.append({0, qint64(parts.size()) - 1});
    for (const QString &p : parts) array->items.append(Value::string(p));
    return Value::array(array);
}

QString properCase(const QString &s)
{
    QString out = s.toLower();
    bool start = true;
    for (QChar &c : out) {
        if (c.isLetter() && start) c = c.toUpper();
        start = !c.isLetterOrNumber() && c != QLatin1Char('\'');
    }
    return out;
}

} // namespace

void registerTextBuiltins(QHash<QString, Builtin> &t)
{
    t.insert(QStringLiteral("LEN"), {[](Interpreter &vm, const Args &a) {
        const Value v = arg(vm, a, 0);
        if (v.isNull()) return Value::null();
        return Value::longValue(v.toString().size());
    }, 1, 1});
    t.insert(QStringLiteral("LEFT"), {[](Interpreter &vm, const Args &a) {
        const Value v = arg(vm, a, 0);
        if (v.isNull()) return Value::null();
        return Value::string(v.toString().left(nonNegative(arg(vm, a, 1))));
    }, 2, 2});
    t.insert(QStringLiteral("RIGHT"), {[](Interpreter &vm, const Args &a) {
        const Value v = arg(vm, a, 0);
        if (v.isNull()) return Value::null();
        return Value::string(v.toString().right(nonNegative(arg(vm, a, 1))));
    }, 2, 2});
    t.insert(QStringLiteral("MID"), {[](Interpreter &vm, const Args &a) {
        const Value v = arg(vm, a, 0);
        if (v.isNull()) return Value::null();
        const qint64 start = arg(vm, a, 1).toLong();
        if (start < 1) raise(5);
        const QString s = v.toString();
        if (!has(a, 2)) return Value::string(s.mid(start - 1));
        return Value::string(s.mid(start - 1, nonNegative(arg(vm, a, 2))));
    }, 2, 3});
    t.insert(QStringLiteral("INSTR"), {[](Interpreter &vm, const Args &a) {
        // InStr([start,] string1, string2[, compare])
        int i = 0;
        qint64 start = 1;
        if (a.size() >= 3) {
            start = arg(vm, a, 0).toLong();
            if (start < 1) raise(5);
            i = 1;
        }
        const Value s1 = arg(vm, a, i);
        const Value s2 = arg(vm, a, i + 1);
        if (s1.isNull() || s2.isNull()) return Value::null();
        const QString hay = s1.toString();
        const QString needle = s2.toString();
        if (start > hay.size()) return Value::longValue(needle.isEmpty() && start == hay.size() + 1 ? start : 0);
        if (needle.isEmpty()) return Value::longValue(start);
        return Value::longValue(hay.indexOf(needle, start - 1, sensitivity(vm, a, i + 2)) + 1);
    }, 2, 4});
    t.insert(QStringLiteral("INSTRREV"), {[](Interpreter &vm, const Args &a) {
        const Value s1 = arg(vm, a, 0);
        const Value s2 = arg(vm, a, 1);
        if (s1.isNull() || s2.isNull()) return Value::null();
        const QString hay = s1.toString();
        const QString needle = s2.toString();
        qint64 start = has(a, 2) ? arg(vm, a, 2).toLong() : -1;
        if (start == 0 || start < -1) raise(5);
        if (start == -1) start = hay.size();
        if (start > hay.size()) return Value::longValue(0);
        if (needle.isEmpty()) return Value::longValue(start);
        const qsizetype from = start - needle.size();
        if (from < 0) return Value::longValue(0);
        return Value::longValue(hay.lastIndexOf(needle, from, sensitivity(vm, a, 3)) + 1);
    }, 2, 4});
    t.insert(QStringLiteral("REPLACE"), {[](Interpreter &vm, const Args &a) {
        const ArgList p(a, {QStringLiteral("EXPRESSION"), QStringLiteral("FIND"), QStringLiteral("REPLACE"),
                            QStringLiteral("START"), QStringLiteral("COUNT"), QStringLiteral("COMPARE")});
        const QString s = vm.scalar(p.at(0)).toString();
        const QString find = vm.scalar(p.at(1)).toString();
        const QString with = vm.scalar(p.at(2)).toString();
        const qint64 start = p.has(3) ? vm.scalar(p.at(3)).toLong() : 1;
        qint64 count = p.has(4) ? vm.scalar(p.at(4)).toLong() : -1;
        if (start < 1 || count < -1) raise(5);
        Qt::CaseSensitivity cs = vm.textCompare() ? Qt::CaseInsensitive : Qt::CaseSensitive;
        if (p.has(5)) cs = vm.scalar(p.at(5)).toLong() == 1 ? Qt::CaseInsensitive : Qt::CaseSensitive;
        // Replace returns the string from `start` on, as VBA's does.
        QString rest = s.mid(start - 1);
        if (find.isEmpty() || count == 0) return Value::string(rest);
        QString out;
        qsizetype at = 0;
        while (count != 0) {
            const qsizetype hit = rest.indexOf(find, at, cs);
            if (hit < 0) break;
            out += rest.mid(at, hit - at) + with;
            at = hit + find.size();
            if (count > 0) --count;
        }
        return Value::string(out + rest.mid(at));
    }, 3, 6});
    const auto trimmer = [](int mode) {
        return [mode](Interpreter &vm, const Args &a) {
            const Value v = arg(vm, a, 0);
            if (v.isNull()) return Value::null();
            QString s = v.toString();
            if (mode != 2) while (s.startsWith(QLatin1Char(' '))) s.remove(0, 1);
            if (mode != 1) while (s.endsWith(QLatin1Char(' '))) s.chop(1);
            return Value::string(s);
        };
    };
    t.insert(QStringLiteral("TRIM"), {trimmer(0), 1, 1});
    t.insert(QStringLiteral("LTRIM"), {trimmer(1), 1, 1});
    t.insert(QStringLiteral("RTRIM"), {trimmer(2), 1, 1});
    t.insert(QStringLiteral("UCASE"), {[](Interpreter &vm, const Args &a) {
        const Value v = arg(vm, a, 0);
        return v.isNull() ? Value::null() : Value::string(v.toString().toUpper());
    }, 1, 1});
    t.insert(QStringLiteral("LCASE"), {[](Interpreter &vm, const Args &a) {
        const Value v = arg(vm, a, 0);
        return v.isNull() ? Value::null() : Value::string(v.toString().toLower());
    }, 1, 1});
    t.insert(QStringLiteral("STRCOMP"), {[](Interpreter &vm, const Args &a) {
        const Value x = arg(vm, a, 0);
        const Value y = arg(vm, a, 1);
        if (x.isNull() || y.isNull()) return Value::null();
        const int c = QString::compare(x.toString(), y.toString(), sensitivity(vm, a, 2));
        return Value::integer(c < 0 ? -1 : c > 0 ? 1 : 0);
    }, 2, 3});
    t.insert(QStringLiteral("STRREVERSE"), {[](Interpreter &vm, const Args &a) {
        QString s = arg(vm, a, 0).toString();
        std::reverse(s.begin(), s.end());
        return Value::string(s);
    }, 1, 1});
    t.insert(QStringLiteral("SPACE"), {[](Interpreter &vm, const Args &a) {
        return Value::string(QString(nonNegative(arg(vm, a, 0)), QLatin1Char(' ')));
    }, 1, 1});
    t.insert(QStringLiteral("STRING"), {[](Interpreter &vm, const Args &a) {
        const qint64 n = nonNegative(arg(vm, a, 0));
        const Value c = arg(vm, a, 1);
        if (c.isNull()) return Value::null();
        QChar ch;
        if (c.type() == VType::String) {
            if (c.rawString().isEmpty()) raise(5);
            ch = c.rawString().at(0);
        } else {
            ch = QChar(char16_t(c.toLong() & 0xFF));
        }
        return Value::string(QString(n, ch));
    }, 2, 2});
    const auto asc = [](Interpreter &vm, const Args &a) {
        const QString s = arg(vm, a, 0).toString();
        if (s.isEmpty()) raise(5);
        return Value::integer(qint16(s.at(0).unicode()));
    };
    t.insert(QStringLiteral("ASC"), {asc, 1, 1});
    t.insert(QStringLiteral("ASCW"), {asc, 1, 1});
    const auto chr = [](Interpreter &vm, const Args &a) {
        const qint64 code = arg(vm, a, 0).toLong();
        if (code < -32768 || code > 65535) raise(5);
        return Value::string(QString(QChar(char16_t(code & 0xFFFF))));
    };
    t.insert(QStringLiteral("CHR"), {chr, 1, 1});
    t.insert(QStringLiteral("CHRW"), {chr, 1, 1});
    t.insert(QStringLiteral("SPLIT"), {[](Interpreter &vm, const Args &a) {
        const QString s = arg(vm, a, 0).toString();
        const QString delimiter = has(a, 1) ? arg(vm, a, 1).toString() : QStringLiteral(" ");
        const qint64 limit = has(a, 2) ? arg(vm, a, 2).toLong() : -1;
        if (s.isEmpty()) {
            auto empty = std::make_shared<Array>();
            empty->element.base = VType::String;
            empty->bounds.append({0, -1});
            return Value::array(empty);
        }
        if (delimiter.isEmpty()) return stringArray({s});
        QStringList parts = s.split(delimiter, Qt::KeepEmptyParts, sensitivity(vm, a, 3));
        if (limit > 0 && parts.size() > limit) {
            const QString tail = parts.mid(limit - 1).join(delimiter);
            parts = parts.mid(0, limit - 1);
            parts.append(tail);
        }
        return stringArray(parts);
    }, 1, 4});
    t.insert(QStringLiteral("JOIN"), {[](Interpreter &vm, const Args &a) {
        const Value v = a.isEmpty() ? Value() : a.at(0).value;
        if (!v.isArray()) raise(13);
        const QString delimiter = has(a, 1) ? arg(vm, a, 1).toString() : QStringLiteral(" ");
        QStringList parts;
        for (const Value &item : v.arrayRef()->items) parts.append(vm.scalar(item).toString());
        return Value::string(parts.join(delimiter));
    }, 1, 2});
    t.insert(QStringLiteral("FILTER"), {[](Interpreter &vm, const Args &a) {
        const Value v = a.isEmpty() ? Value() : a.at(0).value;
        if (!v.isArray()) raise(13);
        const QString match = arg(vm, a, 1).toString();
        const bool include = has(a, 2) ? arg(vm, a, 2).toBool() : true;
        QStringList kept;
        for (const Value &item : v.arrayRef()->items) {
            const QString text = vm.scalar(item).toString();
            if (text.contains(match, sensitivity(vm, a, 3)) == include) kept.append(text);
        }
        return stringArray(kept);
    }, 2, 4});
    t.insert(QStringLiteral("STRCONV"), {[](Interpreter &vm, const Args &a) {
        const QString s = arg(vm, a, 0).toString();
        const qint64 mode = arg(vm, a, 1).toLong();
        if ((mode & 3) == 3) return Value::string(properCase(s));
        if (mode & 1) return Value::string(s.toUpper());
        if (mode & 2) return Value::string(s.toLower());
        if (mode == 64 || mode == 128) return Value::string(s); // strings are already Unicode here
        raise(5);
    }, 2, 3});
}

} // namespace QindaOffice::Vba
