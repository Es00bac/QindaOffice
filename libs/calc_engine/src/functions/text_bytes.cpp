// SPDX-License-Identifier: GPL-3.0-or-later
// The byte-counting text functions LENB, LEFTB, RIGHTB, MIDB, FINDB,
// SEARCHB and REPLACEB, and ASC, DBCS, JIS and BAHTTEXT (M102, D-118).
//
// AGENT-NOTE (bytes): Excel counts a double-byte character as two bytes
// only when a double-byte (Chinese, Japanese, Korean) editing language is
// enabled; otherwise LENB is LEN, LEFTB is LEFT and so on. The engine does
// the same, keyed on the application's locale (QLocale() — Japanese,
// Chinese or Korean). A "double-byte character" is any character outside
// ASCII and the half-width katakana block U+FF61..U+FF9F, which is how
// Shift-JIS, GBK, Big5 and EUC-KR split their repertoires (an
// approximation: a Latin letter with an accent is two bytes in GBK, one in
// Windows-1252; the CJK locales are what the B functions exist for). A byte
// count that falls in the middle of a double-byte character takes a space
// for that character, as Excel does.
//
// ASC, DBCS and JIS convert in every locale (ASC: full-width to half-width;
// DBCS and JIS, which are one function: half-width to full-width). Excel
// without a double-byte language may leave the text unchanged; converting
// is the useful answer for a file that has the function.

#include "functions.h"

#include "text_m102.h"

#include <QLocale>

#include <cmath>

namespace QindaOffice::Calc {

namespace {

bool doubleByteEdition()
{
    const QLocale::Language language = QLocale().language();
    return language == QLocale::Japanese || language == QLocale::Chinese || language == QLocale::Korean;
}

// Where each character of a text starts and ends, counted in bytes.
struct Bytes {
    QString text;
    QVector<int> end; // end[i]: the byte count through character i

    explicit Bytes(const QString &s)
        : text(s)
    {
        const bool wide = doubleByteEdition();
        int total = 0;
        for (const QChar c : s) {
            const char16_t u = c.unicode();
            const bool single = !wide || u < 0x80 || (u >= 0xFF61 && u <= 0xFF9F);
            total += single ? 1 : 2;
            end.append(total);
        }
    }
    [[nodiscard]] int total() const { return end.isEmpty() ? 0 : end.last(); }
    [[nodiscard]] int start(qsizetype i) const { return i == 0 ? 0 : end.at(i - 1); }
    // The characters of bytes [from, to); one that is cut by either edge is a space.
    [[nodiscard]] QString slice(int from, int to) const
    {
        QString out;
        for (qsizetype i = 0; i < text.size(); ++i) {
            const int a = start(i);
            const int b = end.at(i);
            const int shared = qMax(0, qMin(b, to) - qMax(a, from));
            if (shared == b - a) {
                out.append(text.at(i));
            } else if (shared > 0) {
                out.append(QLatin1Char(' '));
            }
        }
        return out;
    }
    // The character holding the (0-based) byte, or text.size() past the end.
    [[nodiscard]] qsizetype characterAt(int byte) const
    {
        for (qsizetype i = 0; i < text.size(); ++i) {
            if (end.at(i) > byte) {
                return i;
            }
        }
        return text.size();
    }
};

std::optional<int> wholeNumber(const Arg &arg, Value *error)
{
    const Value v = scalarOrValue(arg);
    if (isErr(v)) {
        *error = v;
        return std::nullopt;
    }
    const auto n = toNumber(v);
    if (!n) {
        *error = Err::Value;
        return std::nullopt;
    }
    return int(std::trunc(*n));
}

Arg plain(const char *name, EvalContext &ctx, const QVector<Arg> &args)
{
    const auto it = functionRegistry().constFind(QString::fromLatin1(name));
    return it == functionRegistry().constEnd() ? Arg(Value(Err::Name)) : it->fn(ctx, args);
}

Arg lenb(EvalContext &, const QVector<Arg> &args)
{
    const Value v = scalarOrValue(args.at(0));
    return isErr(v) ? v : Value(double(Bytes(toText(v)).total()));
}

Arg sideB(const QVector<Arg> &args, bool left)
{
    const Value v = scalarOrValue(args.at(0));
    if (isErr(v)) {
        return v;
    }
    Value error;
    int n = 1;
    if (args.size() > 1) {
        const auto count = wholeNumber(args.at(1), &error);
        if (!count) {
            return error;
        }
        n = *count;
    }
    if (n < 0) {
        return Value(Err::Value);
    }
    const Bytes bytes(toText(v));
    return left ? bytes.slice(0, n) : bytes.slice(qMax(0, bytes.total() - n), bytes.total());
}

Arg midb(EvalContext &, const QVector<Arg> &args)
{
    const Value v = scalarOrValue(args.at(0));
    if (isErr(v)) {
        return v;
    }
    Value error;
    const auto start = wholeNumber(args.at(1), &error);
    const auto count = start ? wholeNumber(args.at(2), &error) : std::nullopt;
    if (!start || !count) {
        return error;
    }
    if (*start < 1 || *count < 0) {
        return Value(Err::Value);
    }
    return Bytes(toText(v)).slice(*start - 1, *start - 1 + *count);
}

Arg replaceb(EvalContext &, const QVector<Arg> &args)
{
    const Value v = scalarOrValue(args.at(0));
    const Value replacement = scalarOrValue(args.at(3));
    if (isErr(v)) {
        return v;
    }
    if (isErr(replacement)) {
        return replacement;
    }
    Value error;
    const auto start = wholeNumber(args.at(1), &error);
    const auto count = start ? wholeNumber(args.at(2), &error) : std::nullopt;
    if (!start || !count) {
        return error;
    }
    if (*start < 1 || *count < 0) {
        return Value(Err::Value);
    }
    const Bytes bytes(toText(v));
    return bytes.slice(0, *start - 1) + toText(replacement) + bytes.slice(*start - 1 + *count, bytes.total());
}

// FINDB / SEARCHB: FIND / SEARCH on characters, with the start and the
// answer converted between bytes and characters.
Arg findB(EvalContext &ctx, const QVector<Arg> &args, const char *plainName)
{
    const Value within = scalarOrValue(args.at(1));
    if (isErr(within)) {
        return within;
    }
    const Bytes bytes(toText(within));
    QVector<Arg> converted{args.at(0), args.at(1)};
    if (args.size() > 2) {
        Value error;
        const auto startByte = wholeNumber(args.at(2), &error);
        if (!startByte) {
            return error;
        }
        if (*startByte < 1 || *startByte > bytes.total() + 1) {
            return Value(Err::Value);
        }
        converted.append(Value(double(bytes.characterAt(*startByte - 1) + 1)));
    }
    const Arg found = plain(plainName, ctx, converted);
    const auto *value = std::get_if<Value>(&found);
    if (value == nullptr || !isNumber(*value)) {
        return found;
    }
    return double(bytes.start(qsizetype(std::get<double>(*value)) - 1) + 1);
}

FunctionSpec textMap(const std::function<QString(const QString &)> &convert)
{
    return FunctionSpec{1, 1, false, [convert](EvalContext &, const QVector<Arg> &args) -> Arg {
                            const Value v = scalarOrValue(args.at(0));
                            return isErr(v) ? v : Value(convert(toText(v)));
                        }};
}

} // namespace

void registerByteTextFunctions(QHash<QString, FunctionSpec> &r)
{
    r.insert(QStringLiteral("LENB"), FunctionSpec{1, 1, false, lenb});
    r.insert(QStringLiteral("LEFTB"), FunctionSpec{1, 2, false, [](EvalContext &, const QVector<Arg> &args) -> Arg {
                                                       return sideB(args, true);
                                                   }});
    r.insert(QStringLiteral("RIGHTB"), FunctionSpec{1, 2, false, [](EvalContext &, const QVector<Arg> &args) -> Arg {
                                                        return sideB(args, false);
                                                    }});
    r.insert(QStringLiteral("MIDB"), FunctionSpec{3, 3, false, midb});
    r.insert(QStringLiteral("REPLACEB"), FunctionSpec{4, 4, false, replaceb});
    r.insert(QStringLiteral("FINDB"), FunctionSpec{2, 3, false, [](EvalContext &ctx, const QVector<Arg> &args) -> Arg {
                                                       return findB(ctx, args, "FIND");
                                                   }});
    r.insert(QStringLiteral("SEARCHB"), FunctionSpec{2, 3, false, [](EvalContext &ctx, const QVector<Arg> &args) -> Arg {
                                                         return findB(ctx, args, "SEARCH");
                                                     }});
    r.insert(QStringLiteral("ASC"), textMap(toHalfWidth));
    r.insert(QStringLiteral("DBCS"), textMap(toFullWidth));
    r.insert(QStringLiteral("JIS"), textMap(toFullWidth));
    r.insert(QStringLiteral("BAHTTEXT"), FunctionSpec{1, 1, false, [](EvalContext &, const QVector<Arg> &args) -> Arg {
                                                          const Value v = scalarOrValue(args.at(0));
                                                          if (isErr(v)) {
                                                              return v;
                                                          }
                                                          const auto number = toNumber(v);
                                                          // Excel spells up to 15 digits; beyond that, #VALUE!.
                                                          return number && std::abs(*number) < 1e15 ? Value(thaiBahtText(*number))
                                                                                                    : Value(Err::Value);
                                                      }});
}

} // namespace QindaOffice::Calc
