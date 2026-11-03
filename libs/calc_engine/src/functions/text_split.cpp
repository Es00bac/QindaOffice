// SPDX-License-Identifier: GPL-3.0-or-later
// TEXTSPLIT, ARRAYTOTEXT, VALUETOTEXT and ENCODEURL (M102, D-118). Expected
// values are worked from Microsoft's documentation of each function.
//
// TEXTSPLIT(text, col_delimiter, [row_delimiter], [ignore_empty],
//           [match_mode], [pad_with])
//  * the text is cut into rows at every row_delimiter, each row into
//    columns at every col_delimiter; a delimiter is text or an array of
//    alternatives ({",",";"}), and where several match at one place the
//    longest wins (as TEXTBEFORE does);
//  * only a row delimiter: one column; only a column delimiter: one row;
//    neither (or an empty delimiter): #VALUE!;
//  * ignore_empty TRUE drops the empty pieces consecutive delimiters make,
//    and a row left with nothing; match_mode 1 ignores case;
//  * a row with fewer columns than the widest is padded with pad_with (#N/A
//    unless given); a result with nothing in it is #CALC!.
//
// ARRAYTOTEXT(array, [format]): format 0 (concise) lists the values as
// they read, ", " between them, rows run on; format 1 (strict) writes the
// array constant — text quoted with "" for a quote, ',' between columns, ';'
// between rows — and is what a formula would take back. VALUETOTEXT(value,
// [format]) is the same for one value: strict quotes text. Numbers are
// written as General (the engine has no cell format to follow here).
//
// ENCODEURL(text): the UTF-8 bytes of every character except A-Z a-z 0-9
// - . _ ~ as %XX (RFC 3986's unreserved set), so a space is %20.

#include "functions.h"

#include "../eval_array.h"

#include <algorithm>
#include <cmath>

namespace QindaOffice::Calc {

namespace {

constexpr qint64 kMaxPieces = qint64(1) << 20;

// The delimiters an argument holds: a text, or the texts of an array or
// range. nullopt (with the error) when one is an error value. Empty
// strings are kept: the caller rejects them.
std::optional<QStringList> delimitersOf(const EvalContext &ctx, const Arg &arg, Value *error)
{
    QVector<Value> raw;
    if (const Value err = flatArgValues(ctx, arg, &raw); isErr(err)) {
        *error = err;
        return std::nullopt;
    }
    QStringList out;
    for (const Value &value : std::as_const(raw)) {
        if (!isBlank(value)) {
            out.append(toText(value));
        } else {
            out.append(QString());
        }
    }
    return out;
}

// The length of the longest delimiter that starts at `at` (-1: none).
qsizetype delimiterAt(const QString &text, qsizetype at, const QStringList &delimiters, Qt::CaseSensitivity cs)
{
    qsizetype best = -1;
    for (const QString &delimiter : delimiters) {
        if (!delimiter.isEmpty() && QStringView(text).mid(at).startsWith(delimiter, cs)) {
            best = qMax(best, delimiter.size());
        }
    }
    return best;
}

QStringList splitOn(const QString &text, const QStringList &delimiters, Qt::CaseSensitivity cs, bool ignoreEmpty)
{
    QStringList pieces;
    qsizetype start = 0;
    for (qsizetype at = 0; at < text.size();) {
        const qsizetype length = delimiterAt(text, at, delimiters, cs);
        if (length < 0) {
            ++at;
            continue;
        }
        pieces.append(text.mid(start, at - start));
        at += length;
        start = at;
    }
    pieces.append(text.mid(start));
    if (ignoreEmpty) {
        pieces.removeAll(QString());
    }
    return pieces;
}

std::optional<bool> flagArg(const QVector<Arg> &args, int index, Value *error)
{
    if (index >= args.size()) {
        return false;
    }
    const Value v = scalarOrValue(args.at(index));
    if (isErr(v)) {
        *error = v;
        return std::nullopt;
    }
    if (isBlank(v)) {
        return false;
    }
    const auto flag = toBool(v);
    if (!flag.has_value()) {
        *error = Err::Value;
    }
    return flag;
}

Arg textSplit(EvalContext &ctx, const QVector<Arg> &args)
{
    const Value textValue = scalarOrValue(args.at(0));
    if (isErr(textValue)) {
        return textValue;
    }
    Value error;
    QStringList colDelims;
    QStringList rowDelims;
    const bool hasCol = !(std::holds_alternative<Value>(args.at(1)) && isBlank(std::get<Value>(args.at(1))));
    if (hasCol) {
        const auto found = delimitersOf(ctx, args.at(1), &error);
        if (!found) {
            return error;
        }
        colDelims = *found;
    }
    if (args.size() > 2 && !(std::holds_alternative<Value>(args.at(2)) && isBlank(std::get<Value>(args.at(2))))) {
        const auto found = delimitersOf(ctx, args.at(2), &error);
        if (!found) {
            return error;
        }
        rowDelims = *found;
    }
    const auto invalid = [](const QStringList &delimiters) {
        return std::any_of(delimiters.begin(), delimiters.end(), [](const QString &d) { return d.isEmpty(); });
    };
    if ((colDelims.isEmpty() && rowDelims.isEmpty()) || invalid(colDelims) || invalid(rowDelims)) {
        return Value(Err::Value);
    }
    const std::optional<bool> ignoreEmpty = flagArg(args, 3, &error);
    if (!ignoreEmpty) {
        return error;
    }
    bool insensitive = false;
    if (args.size() > 4) {
        const Value mode = scalarOrValue(args.at(4));
        if (isErr(mode)) {
            return mode;
        }
        const auto number = isBlank(mode) ? std::optional<double>(0) : toNumber(mode);
        if (!number || (*number != 0 && *number != 1)) {
            return Value(Err::Value);
        }
        insensitive = *number == 1;
    }
    Value pad = Err::NA;
    if (args.size() > 5) {
        pad = scalarOrValue(args.at(5));
        if (isBlank(pad)) {
            pad = QString();
        }
    }
    const QString text = toText(textValue);
    const Qt::CaseSensitivity cs = insensitive ? Qt::CaseInsensitive : Qt::CaseSensitive;
    const QStringList rowTexts = rowDelims.isEmpty() ? QStringList{text} : splitOn(text, rowDelims, cs, *ignoreEmpty);
    QList<QStringList> rows;
    qsizetype width = 0;
    for (const QString &rowText : rowTexts) {
        QStringList cells = colDelims.isEmpty() ? QStringList{rowText} : splitOn(rowText, colDelims, cs, *ignoreEmpty);
        if (*ignoreEmpty && cells.isEmpty()) {
            continue;
        }
        width = qMax(width, cells.size());
        rows.append(cells);
    }
    if (rows.isEmpty() || width == 0) {
        return Value(Err::Calc);
    }
    if (qint64(rows.size()) * width > kMaxPieces) {
        return Value(Err::Value);
    }
    ArrayValue out{qint32(rows.size()), qint32(width), {}};
    for (const QStringList &row : std::as_const(rows)) {
        for (qsizetype c = 0; c < width; ++c) {
            out.cells.append(c < row.size() ? Value(row.at(c)) : pad);
        }
    }
    return out.isSingleCell() ? Arg(out.cells.first()) : Arg(out);
}

// One element as text. Strict: text quoted, a quote doubled.
QString elementText(const Value &value, bool strict)
{
    if (isText(value) && strict) {
        QString quoted = std::get<QString>(value);
        quoted.replace(QLatin1Char('"'), QStringLiteral("\"\""));
        return QLatin1Char('"') + quoted + QLatin1Char('"');
    }
    return toText(value);
}

std::optional<bool> formatArg(const QVector<Arg> &args, int index, Value *error)
{
    if (index >= args.size()) {
        return false;
    }
    const Value v = scalarOrValue(args.at(index));
    if (isErr(v)) {
        *error = v;
        return std::nullopt;
    }
    const auto n = isBlank(v) ? std::optional<double>(0) : toNumber(v);
    if (!n || (*n != 0 && *n != 1)) {
        *error = Err::Value;
        return std::nullopt;
    }
    return *n == 1;
}

Arg arrayToText(EvalContext &ctx, const QVector<Arg> &args)
{
    Value error;
    const std::optional<bool> strict = formatArg(args, 1, &error);
    if (!strict) {
        return error;
    }
    ArrayValue grid;
    if (const Value failed = arrayFromArg(ctx, args.at(0), &grid); isErr(failed)) {
        return failed;
    }
    QStringList parts;
    for (qint32 r = 0; r < grid.rows; ++r) {
        QStringList row;
        for (qint32 c = 0; c < grid.cols; ++c) {
            row.append(elementText(grid.cells.at(r * grid.cols + c), *strict));
        }
        parts.append(row.join(*strict ? QStringLiteral(",") : QStringLiteral(", ")));
    }
    return *strict ? QLatin1Char('{') + parts.join(QLatin1Char(';')) + QLatin1Char('}')
                   : parts.join(QStringLiteral(", "));
}

Arg valueToText(EvalContext &, const QVector<Arg> &args)
{
    Value error;
    const std::optional<bool> strict = formatArg(args, 1, &error);
    if (!strict) {
        return error;
    }
    return elementText(scalarOrValue(args.at(0)), *strict);
}

Arg encodeUrl(EvalContext &, const QVector<Arg> &args)
{
    const Value v = scalarOrValue(args.at(0));
    if (isErr(v)) {
        return v;
    }
    QString out;
    for (const char byte : toText(v).toUtf8()) {
        const auto c = static_cast<unsigned char>(byte);
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '.'
            || c == '_' || c == '~') {
            out.append(QLatin1Char(char(c)));
        } else {
            out += QStringLiteral("%") + QStringLiteral("%1").arg(int(c), 2, 16, QLatin1Char('0')).toUpper();
        }
    }
    return out;
}

} // namespace

void registerTextSplitFunctions(QHash<QString, FunctionSpec> &r)
{
    // The delimiter arguments are lists, not single values: no lifting.
    FunctionSpec split{2, 6, false, textSplit};
    split.arrayParams = (1u << 1) | (1u << 2);
    r.insert(QStringLiteral("TEXTSPLIT"), split);
    FunctionSpec array{1, 2, false, arrayToText};
    array.arrayParams = 1;
    r.insert(QStringLiteral("ARRAYTOTEXT"), array);
    r.insert(QStringLiteral("VALUETOTEXT"), FunctionSpec{1, 2, false, valueToText});
    r.insert(QStringLiteral("ENCODEURL"), FunctionSpec{1, 1, false, encodeUrl});
}

} // namespace QindaOffice::Calc
