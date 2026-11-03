// SPDX-License-Identifier: GPL-3.0-or-later
// REGEXTEST, REGEXEXTRACT and REGEXREPLACE (M102, D-118). The pattern is
// PCRE2 — QRegularExpression's engine — as Excel's is. Expected values are
// worked from Microsoft's documentation of each function.
//
//  * case_sensitivity: 0 (the default) matches case, 1 ignores it. An
//    invalid pattern is #VALUE!. The text may be a number (its text is used).
//  * REGEXTEST(text, pattern, [case_sensitivity]): TRUE when any part of
//    the text matches.
//  * REGEXEXTRACT(text, pattern, [return_mode], [case_sensitivity]): mode 0
//    the first match (the default), 1 every match, 2 the capturing groups of
//    the first match — the last two come back as a ROW of text; no match is
//    #N/A, a group that did not take part is "". Mode 2 on a pattern
//    without groups is #VALUE!.
//  * REGEXREPLACE(text, pattern, replacement, [occurrence],
//    [case_sensitivity]): occurrence 0 (the default) replaces every match,
//    n the n-th from the start, -n the n-th from the end. The replacement
//    takes $1 … $99 or ${1} (the group), $0 (the whole match), ${name}, and
//    $$ for a dollar sign; any other $ stays as written. No match, or an
//    occurrence beyond the matches, returns the text unchanged.
//  * "." does not match a line break, ^ and $ match at the ends of the
//    text — PCRE2's defaults. \w, \d and \b are ASCII (no UCP), as PCRE2
//    is without the Unicode-properties flag.

#include "functions.h"

#include <QRegularExpression>

#include <cmath>

namespace QindaOffice::Calc {

namespace {

// The pattern compiled, or an error value.
std::optional<QRegularExpression> compile(const QVector<Arg> &args, int patternIndex, int caseIndex, Value *error)
{
    const Value pattern = scalarOrValue(args.at(patternIndex));
    if (isErr(pattern)) {
        *error = pattern;
        return std::nullopt;
    }
    bool insensitive = false;
    if (caseIndex < args.size()) {
        const Value mode = scalarOrValue(args.at(caseIndex));
        if (isErr(mode)) {
            *error = mode;
            return std::nullopt;
        }
        const auto number = isBlank(mode) ? std::optional<double>(0) : toNumber(mode);
        if (!number || (*number != 0 && *number != 1)) {
            *error = Err::Value;
            return std::nullopt;
        }
        insensitive = *number == 1;
    }
    QRegularExpression re(toText(pattern),
                          insensitive ? QRegularExpression::CaseInsensitiveOption : QRegularExpression::NoPatternOption);
    if (!re.isValid()) {
        *error = Err::Value;
        return std::nullopt;
    }
    return re;
}

std::optional<QString> textArg(const QVector<Arg> &args, Value *error)
{
    const Value v = scalarOrValue(args.at(0));
    if (isErr(v)) {
        *error = v;
        return std::nullopt;
    }
    return toText(v);
}

Arg row(const QStringList &parts)
{
    if (parts.size() == 1) {
        return Value(parts.first());
    }
    ArrayValue out{1, qint32(parts.size()), {}};
    for (const QString &part : parts) {
        out.cells.append(part);
    }
    return out;
}

Arg regexTest(EvalContext &, const QVector<Arg> &args)
{
    Value error;
    const auto text = textArg(args, &error);
    const auto re = text ? compile(args, 1, 2, &error) : std::nullopt;
    if (!text || !re) {
        return error;
    }
    return re->match(*text).hasMatch();
}

Arg regexExtract(EvalContext &, const QVector<Arg> &args)
{
    Value error;
    const auto text = textArg(args, &error);
    const auto re = text ? compile(args, 1, 3, &error) : std::nullopt;
    if (!text || !re) {
        return error;
    }
    double mode = 0;
    if (args.size() > 2) {
        const Value v = scalarOrValue(args.at(2));
        if (isErr(v)) {
            return v;
        }
        const auto number = isBlank(v) ? std::optional<double>(0) : toNumber(v);
        if (!number || *number < 0 || *number > 2 || *number != std::floor(*number)) {
            return Value(Err::Value);
        }
        mode = *number;
    }
    if (mode == 0) {
        const QRegularExpressionMatch match = re->match(*text);
        return match.hasMatch() ? Arg(Value(match.captured(0))) : Arg(Value(Err::NA));
    }
    if (mode == 2) {
        if (re->captureCount() == 0) {
            return Value(Err::Value);
        }
        const QRegularExpressionMatch match = re->match(*text);
        if (!match.hasMatch()) {
            return Value(Err::NA);
        }
        QStringList groups;
        for (int i = 1; i <= re->captureCount(); ++i) {
            groups.append(match.captured(i));
        }
        return row(groups);
    }
    QStringList all;
    for (auto it = re->globalMatch(*text); it.hasNext();) {
        all.append(it.next().captured(0));
    }
    return all.isEmpty() ? Arg(Value(Err::NA)) : row(all);
}

// The replacement template with $-groups filled from one match.
QString expand(const QString &templ, const QRegularExpressionMatch &match, const QRegularExpression &re)
{
    QString out;
    for (qsizetype i = 0; i < templ.size(); ++i) {
        if (templ.at(i) != QLatin1Char('$') || i + 1 >= templ.size()) {
            out.append(templ.at(i));
            continue;
        }
        const QChar next = templ.at(i + 1);
        if (next == QLatin1Char('$')) {
            out.append(QLatin1Char('$'));
            ++i;
        } else if (next.isDigit()) {
            qsizetype end = i + 1;
            while (end < templ.size() && end < i + 3 && templ.at(end).isDigit()) {
                ++end;
            }
            // Two digits only while that many groups exist ($12 with one group is $1 then "2").
            int group = templ.mid(i + 1, end - i - 1).toInt();
            if (end - i - 1 == 2 && group > re.captureCount()) {
                --end;
                group = templ.mid(i + 1, end - i - 1).toInt();
            }
            if (group <= re.captureCount()) {
                out += match.captured(group);
                i = end - 1;
            } else {
                out.append(templ.at(i));
            }
        } else if (next == QLatin1Char('{')) {
            const qsizetype close = templ.indexOf(QLatin1Char('}'), i + 2);
            const QString name = close < 0 ? QString() : templ.mid(i + 2, close - i - 2);
            bool numeric = false;
            const int number = name.toInt(&numeric);
            if (close < 0 || name.isEmpty()) {
                out.append(templ.at(i));
            } else if (numeric && number <= re.captureCount()) {
                out += match.captured(number);
                i = close;
            } else if (!numeric && re.namedCaptureGroups().contains(name)) {
                out += match.captured(name);
                i = close;
            } else {
                out.append(templ.at(i));
            }
        } else {
            out.append(templ.at(i));
        }
    }
    return out;
}

Arg regexReplace(EvalContext &, const QVector<Arg> &args)
{
    Value error;
    const auto text = textArg(args, &error);
    const auto re = text ? compile(args, 1, 4, &error) : std::nullopt;
    if (!text || !re) {
        return error;
    }
    const Value replacement = scalarOrValue(args.at(2));
    if (isErr(replacement)) {
        return replacement;
    }
    double occurrence = 0;
    if (args.size() > 3) {
        const Value v = scalarOrValue(args.at(3));
        if (isErr(v)) {
            return v;
        }
        const auto number = isBlank(v) ? std::optional<double>(0) : toNumber(v);
        if (!number || *number != std::floor(*number)) {
            return Value(Err::Value);
        }
        occurrence = *number;
    }
    QList<QRegularExpressionMatch> matches;
    for (auto it = re->globalMatch(*text); it.hasNext();) {
        matches.append(it.next());
    }
    if (matches.isEmpty()) {
        return *text;
    }
    qsizetype only = -1; // the one match to replace; -1 every match
    if (occurrence > 0) {
        only = qsizetype(occurrence) - 1;
    } else if (occurrence < 0) {
        only = matches.size() + qsizetype(occurrence);
    }
    if (occurrence != 0 && (only < 0 || only >= matches.size())) {
        return *text;
    }
    const QString templ = toText(replacement);
    QString out;
    qsizetype copied = 0;
    for (qsizetype k = 0; k < matches.size(); ++k) {
        if (only >= 0 && k != only) {
            continue;
        }
        const QRegularExpressionMatch &match = matches.at(k);
        out += QStringView(*text).mid(copied, match.capturedStart(0) - copied);
        out += expand(templ, match, *re);
        copied = match.capturedEnd(0);
    }
    out += QStringView(*text).mid(copied);
    return out;
}

} // namespace

void registerRegexFunctions(QHash<QString, FunctionSpec> &r)
{
    r.insert(QStringLiteral("REGEXTEST"), FunctionSpec{2, 3, false, regexTest});
    r.insert(QStringLiteral("REGEXEXTRACT"), FunctionSpec{2, 4, false, regexExtract});
    r.insert(QStringLiteral("REGEXREPLACE"), FunctionSpec{3, 5, false, regexReplace});
}

} // namespace QindaOffice::Calc
