// SPDX-License-Identifier: GPL-3.0-or-later
// The function catalogue (function_catalogue.h, M104, D-121).

#include "function_catalogue.h"

#include "formula_completion.h"
#include "functions/functions.h"

#include <QFile>
#include <QHash>
#include <QRegularExpression>

#include <algorithm>

namespace QindaOffice::Calc {

namespace {

struct Entry {
    QString category;
    QString description;
};

const QHash<QString, Entry> &entries()
{
    static const QHash<QString, Entry> table = [] {
        QHash<QString, Entry> out;
        QFile file(QStringLiteral(":/qindaoffice/calc/function_catalogue.txt"));
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            return out;
        }
        for (const QString &raw : QString::fromUtf8(file.readAll()).split(QLatin1Char('\n'))) {
            const QString line = raw.trimmed();
            if (line.isEmpty() || line.startsWith(QLatin1Char('#'))) {
                continue;
            }
            const qsizetype first = line.indexOf(QLatin1Char('|'));
            const qsizetype second = line.indexOf(QLatin1Char('|'), first + 1);
            if (first > 0 && second > first) {
                out.insert(line.left(first), {line.mid(first + 1, second - first - 1), line.mid(second + 1)});
            }
        }
        return out;
    }();
    return table;
}

// The evaluator's own forms: not in the registry, but typed like functions.
struct Form {
    const char *name;
    int minArgs;
    int maxArgs;
};
constexpr Form kForms[] = {{"LAMBDA", 1, 254}, {"LET", 3, 253}, {"ISOMITTED", 1, 1}};

} // namespace

const QStringList &functionCategories()
{
    static const QStringList list{
        QStringLiteral("Financial"), QStringLiteral("Date & Time"), QStringLiteral("Math & Trig"),
        QStringLiteral("Statistical"), QStringLiteral("Lookup & Reference"), QStringLiteral("Database"),
        QStringLiteral("Text"), QStringLiteral("Logical"), QStringLiteral("Information"),
        QStringLiteral("Engineering"), QStringLiteral("Compatibility"), QStringLiteral("Web")};
    return list;
}

QStringList catalogueNames()
{
    QStringList names = entries().keys();
    std::sort(names.begin(), names.end());
    return names;
}

QStringList functionsInCategory(const QString &category)
{
    QStringList names;
    for (auto it = entries().cbegin(); it != entries().cend(); ++it) {
        if (it->category == category) {
            names.append(it.key());
        }
    }
    std::sort(names.begin(), names.end());
    return names;
}

QList<FunctionArgument> parseSignatureArguments(const QString &signature, int *repeatFrom, int *repeatSize)
{
    QList<FunctionArgument> out;
    if (repeatFrom != nullptr) {
        *repeatFrom = -1;
    }
    if (repeatSize != nullptr) {
        *repeatSize = 0;
    }
    const qsizetype open = signature.indexOf(QLatin1Char('('));
    const qsizetype close = signature.lastIndexOf(QLatin1Char(')'));
    if (open < 0 || close <= open) {
        return out;
    }
    const QString inner = signature.mid(open + 1, close - open - 1);
    int depth = 0;
    int groupStart = -1;
    int groupEnd = -1; // the last closed bracket group: [groupStart, groupEnd)
    QString token;
    const auto flush = [&] {
        QString name = token.trimmed();
        token.clear();
        if (name.isEmpty()) {
            return;
        }
        if (name == QStringLiteral("…") || name == QStringLiteral("...")) {
            if (!out.isEmpty() && repeatFrom != nullptr && repeatSize != nullptr) {
                if (groupEnd == out.size() && groupStart >= 0) {
                    *repeatFrom = groupStart;
                    *repeatSize = groupEnd - groupStart;
                } else if (depth > 0 && groupStart >= 0) {
                    *repeatFrom = groupStart; // inside the bracket: the group so far
                    *repeatSize = out.size() - groupStart;
                } else {
                    *repeatFrom = int(out.size()) - 1;
                    *repeatSize = 1;
                }
                for (int i = *repeatFrom; i < out.size(); ++i) {
                    out[i].repeating = true;
                }
            }
            return;
        }
        out.append({name, depth > 0, false});
    };
    for (const QChar c : inner) {
        if (c == QLatin1Char('[')) {
            flush();
            if (depth++ == 0) {
                groupStart = int(out.size());
            }
        } else if (c == QLatin1Char(']')) {
            flush();
            if (depth > 0 && --depth == 0) {
                groupEnd = int(out.size());
            }
        } else if (c == QLatin1Char(',')) {
            flush();
        } else {
            token += c;
        }
    }
    flush();
    return out;
}

std::optional<FunctionInfo> functionInfo(const QString &rawName)
{
    const QString name = rawName.toUpper();
    const auto found = entries().constFind(name);
    if (found == entries().constEnd()) {
        return std::nullopt;
    }
    FunctionInfo info;
    info.name = name;
    info.category = found->category;
    info.description = found->description;
    info.signature = functionSignature(name);
    info.arguments = parseSignatureArguments(info.signature, &info.repeatFrom, &info.repeatSize);
    const auto spec = functionRegistry().constFind(name);
    if (spec != functionRegistry().constEnd()) {
        info.minArgs = spec->minArgs;
        info.maxArgs = spec->maxArgs;
    } else {
        for (const Form &form : kForms) {
            if (name == QLatin1String(form.name)) {
                info.minArgs = form.minArgs;
                info.maxArgs = form.maxArgs;
            }
        }
    }
    return info;
}

QString FunctionInfo::argumentName(int index) const
{
    if (index < arguments.size()) {
        return arguments.at(index).name;
    }
    if (repeatFrom < 0 || repeatSize <= 0) {
        return QStringLiteral("arg%1").arg(index + 1);
    }
    // The group again: its k-th repetition counts every number up by k.
    const int beyond = index - int(arguments.size());
    const int round = beyond / repeatSize + 1;
    const QString &base = arguments.at(repeatFrom + beyond % repeatSize).name;
    static const QRegularExpression trailing(QStringLiteral("^(.*?)(\\d+)$"));
    const QRegularExpressionMatch match = trailing.match(base);
    return match.hasMatch() ? match.captured(1) + QString::number(match.captured(2).toInt() + round)
                            : base + QString::number(round + 1);
}

bool FunctionInfo::isOptional(int index) const
{
    if (index < arguments.size()) {
        return arguments.at(index).optional;
    }
    return true;
}

QStringList searchFunctions(const QString &query, int limit)
{
    const QStringList words = query.toLower().split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
    if (words.isEmpty()) {
        return {};
    }
    QList<QPair<int, QString>> scored;
    for (auto it = entries().cbegin(); it != entries().cend(); ++it) {
        const QString name = it.key().toLower();
        const QString description = it->description.toLower();
        int score = 0;
        bool all = true;
        for (qsizetype i = 0; i < words.size(); ++i) {
            const QString &word = words.at(i);
            int own = 0;
            if (name == word) {
                own = 5;
            } else if (name.startsWith(word)) {
                own = 4;
            } else if (name.contains(word)) {
                own = 3;
            } else if (description.contains(word)) {
                own = 1;
            }
            if (own == 0) {
                all = false;
                break;
            }
            score += i == 0 ? own * 2 : own;
        }
        if (all) {
            scored.append({score, it.key()});
        }
    }
    std::sort(scored.begin(), scored.end(), [](const QPair<int, QString> &a, const QPair<int, QString> &b) {
        return a.first != b.first ? a.first > b.first : a.second < b.second;
    });
    QStringList out;
    for (const auto &[score, name] : std::as_const(scored)) {
        Q_UNUSED(score);
        if (out.size() >= limit) {
            break;
        }
        out.append(name);
    }
    return out;
}

} // namespace QindaOffice::Calc
