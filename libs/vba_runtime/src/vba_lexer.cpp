// SPDX-License-Identifier: GPL-3.0-or-later
// The VBA lexer (vba_lexer.h).

#include "vba_lexer.h"

#include "vba_date.h"

#include <QHash>
#include <QSet>

namespace QindaOffice::Vba {
namespace {

const QSet<QString> &keywords()
{
    static const QSet<QString> words = {
        QStringLiteral("AND"), QStringLiteral("AS"), QStringLiteral("BYREF"), QStringLiteral("BYVAL"), QStringLiteral("CALL"),
        QStringLiteral("CASE"), QStringLiteral("CONST"), QStringLiteral("DECLARE"), QStringLiteral("DIM"), QStringLiteral("DO"),
        QStringLiteral("EACH"), QStringLiteral("ELSE"), QStringLiteral("ELSEIF"), QStringLiteral("END"), QStringLiteral("ENUM"),
        QStringLiteral("EQV"), QStringLiteral("ERASE"), QStringLiteral("EXIT"), QStringLiteral("FALSE"), QStringLiteral("FOR"),
        QStringLiteral("FUNCTION"), QStringLiteral("GET"), QStringLiteral("GLOBAL"), QStringLiteral("GOSUB"), QStringLiteral("GOTO"),
        QStringLiteral("IF"), QStringLiteral("IMP"), QStringLiteral("IN"), QStringLiteral("IS"), QStringLiteral("LET"),
        QStringLiteral("LIKE"), QStringLiteral("LOOP"), QStringLiteral("ME"), QStringLiteral("MOD"), QStringLiteral("NEW"),
        QStringLiteral("NEXT"), QStringLiteral("NOT"), QStringLiteral("NOTHING"), QStringLiteral("NULL"), QStringLiteral("ON"),
        QStringLiteral("OPTION"), QStringLiteral("OPTIONAL"), QStringLiteral("OR"), QStringLiteral("PARAMARRAY"),
        QStringLiteral("PRESERVE"), QStringLiteral("PRIVATE"), QStringLiteral("PROPERTY"), QStringLiteral("PUBLIC"),
        QStringLiteral("REDIM"), QStringLiteral("REM"), QStringLiteral("RESUME"), QStringLiteral("SELECT"), QStringLiteral("SET"),
        QStringLiteral("STATIC"), QStringLiteral("STEP"), QStringLiteral("STOP"), QStringLiteral("SUB"), QStringLiteral("THEN"),
        QStringLiteral("TO"), QStringLiteral("TRUE"), QStringLiteral("TYPE"), QStringLiteral("TYPEOF"), QStringLiteral("UNTIL"),
        QStringLiteral("WEND"), QStringLiteral("WHILE"), QStringLiteral("WITH"), QStringLiteral("XOR"), QStringLiteral("EMPTY"),
        QStringLiteral("FRIEND"), QStringLiteral("NEW"), QStringLiteral("OPEN"), QStringLiteral("CLOSE"), QStringLiteral("DEBUG"),
    };
    return words;
}

bool identStart(QChar c)
{
    return c.isLetter() || c == QLatin1Char('_');
}

bool identPart(QChar c)
{
    return c.isLetterOrNumber() || c == QLatin1Char('_');
}

bool isSuffix(QChar c)
{
    return c == QLatin1Char('%') || c == QLatin1Char('&') || c == QLatin1Char('!') || c == QLatin1Char('#')
        || c == QLatin1Char('@') || c == QLatin1Char('$') || c == QLatin1Char('^');
}

Value typedNumber(double v, QChar suffix, bool integral)
{
    switch (suffix.unicode()) {
    case '%': return Value::integer(qint64(v));
    case '&': return Value::longValue(qint64(v));
    case '^': return Value::longLong(qint64(v));
    case '!': return Value::single(v);
    case '#': return Value::number(v);
    case '@': return Value::currency(v);
    default: break;
    }
    if (integral && v >= -32768 && v <= 32767) return Value::integer(qint64(v));
    if (integral && v >= -2147483648.0 && v <= 2147483647.0) return Value::longValue(qint64(v));
    return Value::number(v);
}

// Tokenizes one logical line (comments already removed by the caller).
bool tokenize(const QString &text, QList<Token> *tokens, QString *error)
{
    const qsizetype n = text.size();
    qsizetype i = 0;
    while (i < n) {
        const QChar c = text.at(i);
        const bool space = i > 0 && text.at(i - 1).isSpace();
        if (c.isSpace()) { ++i; continue; }
        Token t;
        t.spaceBefore = space;
        if (c == QLatin1Char('"')) {
            QString s;
            ++i;
            bool closed = false;
            while (i < n) {
                if (text.at(i) == QLatin1Char('"')) {
                    if (i + 1 < n && text.at(i + 1) == QLatin1Char('"')) { s += QLatin1Char('"'); i += 2; continue; }
                    closed = true;
                    ++i;
                    break;
                }
                s += text.at(i++);
            }
            if (!closed) { *error = QStringLiteral("Expected: end of string"); return false; }
            t.type = Token::Type::String;
            t.value = Value::string(s);
            t.text = s;
        } else if (c.isDigit() || (c == QLatin1Char('.') && i + 1 < n && text.at(i + 1).isDigit())) {
            const qsizetype start = i;
            bool integral = true;
            while (i < n && text.at(i).isDigit()) ++i;
            if (i < n && text.at(i) == QLatin1Char('.')) { integral = false; ++i; while (i < n && text.at(i).isDigit()) ++i; }
            if (i < n && (text.at(i).toUpper() == QLatin1Char('E') || text.at(i).toUpper() == QLatin1Char('D'))
                && i + 1 < n && (text.at(i + 1).isDigit() || text.at(i + 1) == QLatin1Char('+') || text.at(i + 1) == QLatin1Char('-'))) {
                integral = false;
                i += 2;
                while (i < n && text.at(i).isDigit()) ++i;
            }
            QString digits = text.mid(start, i - start);
            digits.replace(QLatin1Char('D'), QLatin1Char('E')).replace(QLatin1Char('d'), QLatin1Char('e'));
            QChar suffix;
            if (i < n && isSuffix(text.at(i)) && text.at(i) != QLatin1Char('$')) suffix = text.at(i++);
            t.type = Token::Type::Number;
            t.value = typedNumber(digits.toDouble(), suffix, integral);
            t.text = text.mid(start, i - start);
        } else if (c == QLatin1Char('&') && i + 1 < n && (text.at(i + 1).toUpper() == QLatin1Char('H') || text.at(i + 1).toUpper() == QLatin1Char('O'))
                   && i + 2 < n && text.at(i + 2).isLetterOrNumber()) {
            const bool hex = text.at(i + 1).toUpper() == QLatin1Char('H');
            const qsizetype start = i;
            i += 2;
            const qsizetype digitsStart = i;
            while (i < n && (hex ? text.at(i).isLetterOrNumber() && QStringLiteral("0123456789ABCDEFabcdef").contains(text.at(i))
                                 : text.at(i).isDigit())) ++i;
            bool ok = false;
            const qint64 v = text.mid(digitsStart, i - digitsStart).toLongLong(&ok, hex ? 16 : 8);
            if (!ok) { *error = QStringLiteral("Syntax error in a number"); return false; }
            QChar suffix;
            if (i < n && (text.at(i) == QLatin1Char('&') || text.at(i) == QLatin1Char('%') || text.at(i) == QLatin1Char('^'))) suffix = text.at(i++);
            t.type = Token::Type::Number;
            if (suffix == QLatin1Char('&') || (suffix.isNull() && v > 0xFFFF)) {
                t.value = Value::longValue(v > 0x7FFFFFFF && v <= 0xFFFFFFFFLL ? v - 0x100000000LL : v);
            } else if (suffix == QLatin1Char('^')) {
                t.value = Value::longLong(v);
            } else {
                t.value = Value::integer(v > 0x7FFF && v <= 0xFFFF ? v - 0x10000 : v);
            }
            t.text = text.mid(start, i - start);
        } else if (c == QLatin1Char('#') && !tokens->isEmpty() && tokens->last().type == Token::Type::Op
                   && text.indexOf(QLatin1Char('#'), i + 1) > i + 1) {
            const qsizetype close = text.indexOf(QLatin1Char('#'), i + 1);
            const auto serial = parseDate(text.mid(i + 1, close - i - 1));
            if (!serial) {
                // "#1" in a file statement, kept as an operator.
                t.type = Token::Type::Op;
                t.text = QStringLiteral("#");
                ++i;
            } else {
                t.type = Token::Type::Date;
                t.value = Value::date(*serial);
                t.text = text.mid(i, close - i + 1);
                i = close + 1;
            }
        } else if (identStart(c) || c == QLatin1Char('[')) {
            const qsizetype start = i;
            if (c == QLatin1Char('[')) { // [Sheet1!A1] or a bracketed name
                const qsizetype close = text.indexOf(QLatin1Char(']'), i);
                if (close < 0) { *error = QStringLiteral("Expected: ]"); return false; }
                t.text = text.mid(i, close - i + 1);
                t.key = t.text.toUpper();
                i = close + 1;
            } else {
                while (i < n && identPart(text.at(i))) ++i;
                t.text = text.mid(start, i - start);
                t.key = t.text.toUpper();
                if (i < n && isSuffix(text.at(i)) && (i + 1 >= n || !identStart(text.at(i + 1)))
                    && !(text.at(i) == QLatin1Char('!') && i + 1 < n && text.at(i + 1) == QLatin1Char('['))) {
                    t.suffix = text.at(i++);
                }
            }
            t.type = Token::Type::Ident;
        } else {
            static const QStringList two = {QStringLiteral(":="), QStringLiteral("<>"), QStringLiteral("<="),
                                            QStringLiteral(">="), QStringLiteral("=<"), QStringLiteral("=>")};
            const QString pair = text.mid(i, 2);
            t.type = Token::Type::Op;
            if (two.contains(pair)) {
                t.text = pair == QLatin1String("=<") ? QStringLiteral("<=") : pair == QLatin1String("=>") ? QStringLiteral(">=") : pair;
                i += 2;
            } else if (QStringLiteral("()=<>+-*/\\^&,.!:;#").contains(c)) {
                t.text = c;
                ++i;
            } else {
                *error = QStringLiteral("Invalid character '%1'").arg(c);
                return false;
            }
        }
        tokens->append(t);
    }
    return true;
}

// The text of a physical line without its comment (' outside a string).
QString stripComment(const QString &line)
{
    bool inString = false;
    for (qsizetype i = 0; i < line.size(); ++i) {
        const QChar c = line.at(i);
        if (c == QLatin1Char('"')) inString = !inString;
        if (!inString && c == QLatin1Char('\'')) return line.left(i);
    }
    return line;
}

bool directiveValue(const QList<Token> &tokens, int *pos, const QHash<QString, Value> &consts, Value *out);

bool directivePrimary(const QList<Token> &tokens, int *pos, const QHash<QString, Value> &consts, Value *out)
{
    if (*pos >= tokens.size()) return false;
    const Token &t = tokens.at(*pos);
    if (t.type == Token::Type::Op && t.text == QLatin1String("(")) {
        ++*pos;
        if (!directiveValue(tokens, pos, consts, out)) return false;
        if (*pos < tokens.size() && tokens.at(*pos).text == QLatin1String(")")) ++*pos;
        return true;
    }
    ++*pos;
    if (t.type == Token::Type::Number || t.type == Token::Type::String) { *out = t.value; return true; }
    if (t.type == Token::Type::Ident) {
        if (t.key == QLatin1String("NOT")) {
            Value v;
            if (!directivePrimary(tokens, pos, consts, &v)) return false;
            *out = Value::boolean(!v.toBool());
            return true;
        }
        if (t.key == QLatin1String("TRUE")) { *out = Value::boolean(true); return true; }
        if (t.key == QLatin1String("FALSE")) { *out = Value::boolean(false); return true; }
        *out = consts.value(t.key, Value::boolean(false));
        return true;
    }
    return false;
}

// #If conditions: constants, Not, comparisons, And, Or, Xor.
bool directiveValue(const QList<Token> &tokens, int *pos, const QHash<QString, Value> &consts, Value *out)
{
    if (!directivePrimary(tokens, pos, consts, out)) return false;
    while (*pos < tokens.size()) {
        const Token &op = tokens.at(*pos);
        const QString o = op.type == Token::Type::Ident ? op.key : op.text;
        if (o == QLatin1String("THEN")) return true;
        ++*pos;
        Value rhs;
        if (!directivePrimary(tokens, pos, consts, &rhs)) return false;
        if (o == QLatin1String("AND")) *out = Value::boolean(out->toBool() && rhs.toBool());
        else if (o == QLatin1String("OR")) *out = Value::boolean(out->toBool() || rhs.toBool());
        else if (o == QLatin1String("XOR")) *out = Value::boolean(out->toBool() != rhs.toBool());
        else if (o == QLatin1String("=")) *out = Value::boolean(out->toDouble() == rhs.toDouble());
        else if (o == QLatin1String("<>")) *out = Value::boolean(out->toDouble() != rhs.toDouble());
        else if (o == QLatin1String("<")) *out = Value::boolean(out->toDouble() < rhs.toDouble());
        else if (o == QLatin1String(">")) *out = Value::boolean(out->toDouble() > rhs.toDouble());
        else return false;
    }
    return true;
}

} // namespace

bool isKeyword(const QString &key)
{
    return keywords().contains(key);
}

bool lexModule(const QString &text, QList<SourceLine> *out, LexError *error)
{
    out->clear();
    QStringList physical = text.split(QLatin1Char('\n'));
    for (QString &line : physical) {
        if (line.endsWith(QLatin1Char('\r'))) line.chop(1);
    }
    // The header Office keeps above a class or form module.
    int first = 0;
    while (first < physical.size() && physical.at(first).trimmed().isEmpty()) ++first;
    if (first < physical.size() && physical.at(first).trimmed().startsWith(QLatin1String("VERSION "), Qt::CaseInsensitive)) {
        int k = first;
        while (k < physical.size() && !physical.at(k).trimmed().startsWith(QLatin1String("Attribute "), Qt::CaseInsensitive)) ++k;
        for (int j = first; j < k; ++j) physical[j].clear();
    }
    QHash<QString, Value> consts = {{QStringLiteral("VBA7"), Value::boolean(true)}, {QStringLiteral("VBA6"), Value::boolean(true)},
                                    {QStringLiteral("WIN64"), Value::boolean(true)}, {QStringLiteral("WIN32"), Value::boolean(true)},
                                    {QStringLiteral("WIN16"), Value::boolean(false)}, {QStringLiteral("MAC"), Value::boolean(false)}};
    // #If stack: whether this branch is live, whether a branch was taken.
    struct Branch { bool live; bool taken; bool parentLive; };
    QList<Branch> branches;
    const auto live = [&branches] { return branches.isEmpty() || branches.last().live; };
    for (int i = 0; i < physical.size(); ++i) {
        const int number = i + 1;
        QString line = stripComment(physical.at(i));
        // " _" at the end continues the line.
        while (line.endsWith(QLatin1String(" _")) || line == QLatin1String("_")) {
            line.chop(1);
            if (++i >= physical.size()) break;
            line += stripComment(physical.at(i));
        }
        const QString trimmed = line.trimmed();
        if (trimmed.startsWith(QLatin1Char('#'))) {
            QList<Token> tokens;
            QString why;
            if (!tokenize(trimmed.mid(1), &tokens, &why) || tokens.isEmpty()) {
                *error = {number, QStringLiteral("Invalid conditional compilation directive")};
                return false;
            }
            const QString word = tokens.first().key;
            int pos = 1;
            Value cond;
            if (word == QLatin1String("IF")) {
                const bool parent = live();
                const bool ok = directiveValue(tokens, &pos, consts, &cond);
                const bool taken = parent && ok && cond.toBool();
                branches.append({taken, taken, parent});
            } else if (word == QLatin1String("ELSEIF") && !branches.isEmpty()) {
                Branch &b = branches.last();
                const bool ok = directiveValue(tokens, &pos, consts, &cond);
                b.live = b.parentLive && !b.taken && ok && cond.toBool();
                b.taken = b.taken || b.live;
            } else if (word == QLatin1String("ELSE") && !branches.isEmpty()) {
                Branch &b = branches.last();
                b.live = b.parentLive && !b.taken;
                b.taken = true;
            } else if (word == QLatin1String("END") && !branches.isEmpty()) {
                branches.removeLast();
            } else if (word == QLatin1String("CONST") && tokens.size() >= 4 && live()) {
                pos = 3;
                if (directiveValue(tokens, &pos, consts, &cond)) consts.insert(tokens.at(1).key, cond);
            } else {
                *error = {number, QStringLiteral("Invalid conditional compilation directive")};
                return false;
            }
            continue;
        }
        if (!live() || trimmed.isEmpty()) continue;
        if (trimmed.startsWith(QLatin1String("Attribute "), Qt::CaseInsensitive)) continue;
        if (trimmed.compare(QLatin1String("Rem"), Qt::CaseInsensitive) == 0
            || trimmed.startsWith(QLatin1String("Rem "), Qt::CaseInsensitive)) continue;
        SourceLine source;
        source.number = number;
        QString why;
        if (!tokenize(line, &source.tokens, &why)) {
            *error = {number, why};
            return false;
        }
        if (!source.tokens.isEmpty()) out->append(source);
    }
    if (!branches.isEmpty()) {
        *error = {int(physical.size()), QStringLiteral("#If block without #End If")};
        return false;
    }
    return true;
}

} // namespace QindaOffice::Vba
