// SPDX-License-Identifier: GPL-3.0-or-later
#include "parser.h"

#include "eval_lambda.h"
#include "lexer.h"
#include "sheet_qualifier.h"

namespace QindaOffice::Calc {

// The Node::make* factories live in node.cpp (M102: parser.cpp outgrew its
// line budget).

namespace {

struct Parser {
    QVector<Token> tokens;
    int pos = 0;
    bool failed = false;

    const Token &peek() const { return tokens[pos]; }
    const Token &take()
    {
        Q_ASSERT(pos < tokens.size());
        // AGENT-GUARD: never step past End — an unterminated array constant
        // takes tokens until it finds one, and peek() must stay in range.
        if (tokens[pos].type == Token::Type::End) {
            return tokens[pos];
        }
        return tokens[pos++];
    }
    bool isOp(const QString &op) const
    {
        return peek().type == Token::Type::Op && peek().text == op;
    }
    bool isOp(const char *op, qsizetype ahead) const
    {
        const Token &token = tokens[qMin(pos + ahead, qsizetype(tokens.size()) - 1)];
        return token.type == Token::Type::Op && token.text == QLatin1String(op);
    }

    static int binaryPrecedence(const QString &op)
    {
        if (op == QLatin1String(":")) return 50;
        if (op == QLatin1String("^")) return 35;
        if (op == QLatin1String("*") || op == QLatin1String("/")) return 30;
        if (op == QLatin1String("+") || op == QLatin1String("-")) return 25;
        if (op == QLatin1String("&")) return 20;
        if (op == QLatin1String("=") || op == QLatin1String("<>") || op == QLatin1String("<")
            || op == QLatin1String(">") || op == QLatin1String("<=") || op == QLatin1String(">=")) {
            return 10;
        }
        if (op == QLatin1String(",")) return 5;
        return -1;
    }

    [[nodiscard]] ParseResult fail(const QString &message, int at)
    {
        return {nullptr, message, at};
    }

    // range ':' binds tightest among binaries; handled here so A1:B2:C4 is a
    // left-assoc chain and the rhs of ':' cannot swallow comparisons.
    NodePtr parseRangeOperand()
    {
        NodePtr left = parseUnaryPercent();
        while (isOp(QStringLiteral(":"))) {
            take();
            NodePtr right = parseUnaryPercent();
            left = Node::makeBinary(Op::Range, std::move(left), std::move(right));
        }
        return left;
    }

    // Excel's space operator (M102, D-118): the lexer makes it an Op " "
    // between two references. It binds looser than ':' and tighter than
    // every arithmetic operator — Excel's order of the reference operators.
    NodePtr parseIntersection()
    {
        NodePtr left = parseRangeOperand();
        while (isOp(QStringLiteral(" "))) {
            take();
            NodePtr right = parseRangeOperand();
            left = Node::makeBinary(Op::Intersect, std::move(left), std::move(right));
        }
        return left;
    }

    NodePtr parseBinary(int minPrec)
    {
        NodePtr left = parseIntersection();
        while (true) {
            const int prec = binaryPrecedence(peek().text);
            if (peek().type != Token::Type::Op || prec < minPrec || prec <= 0) {
                return left;
            }
            const QString opText = take().text;
            NodePtr right = parseBinary(prec + 1); // left-associative
            left = Node::makeBinary(toOp(opText), std::move(left), std::move(right));
        }
    }

    static Op toOp(const QString &text)
    {
        if (text == QLatin1String(":")) return Op::Range;
        if (text == QLatin1String(",")) return Op::Union;
        if (text == QLatin1String("+")) return Op::Add;
        if (text == QLatin1String("-")) return Op::Sub;
        if (text == QLatin1String("*")) return Op::Mul;
        if (text == QLatin1String("/")) return Op::Div;
        if (text == QLatin1String("^")) return Op::Pow;
        if (text == QLatin1String("&")) return Op::Concat;
        if (text == QLatin1String("=")) return Op::Eq;
        if (text == QLatin1String("<>")) return Op::Ne;
        if (text == QLatin1String("<")) return Op::Lt;
        if (text == QLatin1String(">")) return Op::Gt;
        if (text == QLatin1String("<=")) return Op::Le;
        if (text == QLatin1String(">=")) return Op::Ge;
        return Op::Add;
    }

    NodePtr parseUnaryPercent()
    {
        if (isOp(QStringLiteral("-"))) {
            take();
            return Node::makeUnary(Op::Neg, parseUnaryPercent());
        }
        if (isOp(QStringLiteral("+"))) {
            take();
            return Node::makeUnary(Op::Pos, parseUnaryPercent());
        }
        NodePtr node = parsePrimary();
        while (isOp(QStringLiteral("%")) || isOp(QStringLiteral("#"))) {
            if (isOp(QStringLiteral("#"))) {
                // A1# — the spill range of the dynamic array anchored at A1
                // (M66, D-075); Excel stores it as _xlfn.ANCHORARRAY(A1).
                take();
                if (node->kind != Node::Kind::Ref || !node->ref.isSingleCell()) {
                    failed = true;
                    return Node::makeError(Err::Ref);
                }
                node = Node::makeCall(QStringLiteral("ANCHORARRAY"), {std::move(node)});
                continue;
            }
            take();
            node = Node::makeUnary(Op::Percent, std::move(node));
        }
        return node;
    }

    // The arguments of a call after its '(' has been taken, up to and
    // including the ')'. False (failed set) when the list is malformed.
    // `lambda`: the call is LAMBDA(…), whose [name] arguments are optional
    // parameters (M102, D-118).
    bool parseArguments(QVector<NodePtr> &args, bool lambda)
    {
        if (!isOp(QStringLiteral(")"))) {
            while (true) {
                // An omitted argument — IF(A1,,1), VLOOKUP(…,2,)
                // — is a blank (M69: these were parse errors).
                if (isOp(QStringLiteral(",")) || isOp(QStringLiteral(";")) || isOp(QStringLiteral(")"))) {
                    args.append(Node::makeMissing());
                } else if (lambda && peek().type == Token::Type::StructRef && optionalParameter(peek().text)
                           && (isOp(",", 1) || isOp(";", 1))) {
                    // [y]: the lexer reads it as an unqualified structured
                    // reference; in a LAMBDA parameter list — before the
                    // last argument, which is the calculation — it is not one.
                    NodePtr param = Node::makeName(peek().text.mid(1, peek().text.size() - 2).trimmed());
                    auto optional = std::make_shared<Node>(*param);
                    optional->boolean = true;
                    take();
                    args.append(optional);
                } else {
                    // AGENT-NOTE: min precedence 6 keeps ',' out of
                    // the arg (it is the separator here, not the
                    // union operator, which lives only in non-call
                    // parens).
                    args.append(parseBinary(6));
                }
                if (isOp(QStringLiteral(",")) || isOp(QStringLiteral(";"))) {
                    take();
                    continue;
                }
                break;
            }
        }
        if (!isOp(QStringLiteral(")"))) {
            failed = true;
            return false;
        }
        take();
        return true;
    }

    // "[name]" with a plain identifier inside.
    static bool optionalParameter(const QString &text)
    {
        if (text.size() < 3 || text.front() != QLatin1Char('[') || text.back() != QLatin1Char(']')) {
            return false;
        }
        const QString name = text.mid(1, text.size() - 2).trimmed();
        if (name.isEmpty() || !(name.front().isLetter() || name.front() == QLatin1Char('_'))) {
            return false;
        }
        return std::all_of(name.begin(), name.end(), [](QChar c) {
            return c.isLetterOrNumber() || c == QLatin1Char('_') || c == QLatin1Char('.');
        });
    }

    // A primary and the applications that follow it, glued on with no space
    // between the ')' and the '(': LAMBDA(x,x+1)(3), (f)(3), f(1)(2) — a
    // call applied to the value of an expression (M102, D-118).
    NodePtr parsePrimary()
    {
        NodePtr node = parseAtom();
        while (!failed && pos > 0 && isOp(QStringLiteral("(")) && tokens[pos - 1].type == Token::Type::Op
               && tokens[pos - 1].text == QLatin1String(")") && tokens[pos].pos == tokens[pos - 1].pos + 1) {
            take();
            QVector<NodePtr> args{node};
            if (!parseArguments(args, false)) {
                return Node::makeError(Err::Value);
            }
            node = Node::makeCall(kInvokeName, std::move(args));
        }
        return node;
    }

    NodePtr parseAtom()
    {
        const Token token = peek();
        switch (token.type) {
        case Token::Type::Number:
            take();
            return Node::makeNumber(token.text.toDouble());
        case Token::Type::String:
            take();
            return Node::makeText(token.text);
        case Token::Type::ErrorLit:
            take();
            return Node::makeError(errFromExport(token.text));
        case Token::Type::Ref:
            take();
            return refNode(token.text, QString(), QString());
        case Token::Type::StructRef: {
            take();
            const std::optional<StructRef> ref = parseStructRef(token.text);
            if (!ref) {
                failed = true;
                return Node::makeError(Err::Ref);
            }
            return Node::makeStructRef(*ref);
        }
        case Token::Type::Identifier: {
            take();
            if (isOp(QStringLiteral("("))) {
                take();
                QVector<NodePtr> args;
                if (!parseArguments(args, token.text.compare(QLatin1String("LAMBDA"), Qt::CaseInsensitive) == 0)) {
                    return Node::makeError(Err::Value);
                }
                return Node::makeCall(token.text, std::move(args));
            }
            if (token.text.compare(QLatin1String("TRUE"), Qt::CaseInsensitive) == 0) {
                return Node::makeBool(true);
            }
            if (token.text.compare(QLatin1String("FALSE"), Qt::CaseInsensitive) == 0) {
                return Node::makeBool(false);
            }
            return Node::makeName(token.text);
        }
        case Token::Type::SheetName:
        case Token::Type::QuotedSheetName: {
            take();
            QString sheet = token.text;
            if (sheet.contains(QLatin1Char(':')) || sheet.contains(QLatin1Char('['))) {
                if (NodePtr qualified = parseQualified(sheet)) {
                    return qualified;
                }
            }
            if (peek().type == Token::Type::Ref) {
                const Token refTok = take();
                return refNode(refTok.text, sheet,
                               token.type == Token::Type::QuotedSheetName
                                   ? QStringLiteral("'") + sheet + QStringLiteral("'")
                                   : sheet);
            }
            if (peek().type == Token::Type::Identifier) {
                const QString name = quotedSheetName(sheet) + QLatin1Char('!') + take().text;
                if (isOp(QStringLiteral("("))) {
                    take();
                    QVector<NodePtr> args;
                    if (!parseArguments(args, false)) return Node::makeError(Err::Value);
                    return Node::makeCall(name, std::move(args));
                }
                return Node::makeName(name);
            }
            return Node::makeError(Err::Ref);
        }
        case Token::Type::Op:
            if (token.text == QLatin1String("(")) {
                take();
                NodePtr inner = parseBinary(0);
                if (!isOp(QStringLiteral(")"))) {
                    return Node::makeError(Err::Value);
                }
                take();
                return inner;
            }
            if (token.text == QLatin1String("{")) {
                take();
                return parseArrayConstant();
            }
            if (token.text == QLatin1String("@")) {
                // Excel's implicit-intersection operator (M69, D-078): it
                // binds to the whole range operand after it (@A1:A10), and
                // is the function SINGLE in the file (_xlfn.SINGLE).
                take();
                return Node::makeCall(QStringLiteral("SINGLE"), {parseRangeOperand()});
            }
            failed = true;
            return Node::makeError(Err::Value);
        case Token::Type::End:
            failed = true;
            return Node::makeError(Err::Value);
        }
        failed = true;
        return Node::makeError(Err::Value);
    }

    // M103 (D-119): what follows a qualifier that names a 3-D span or another
    // workbook — a reference ([1]Sheet1!A1, Sheet1:Sheet3!A1:B5) or an external
    // name ([1]!Total). Null when the text is neither (a sheet whose name
    // merely holds a bracket): the ordinary path then applies.
    NodePtr parseQualified(const QString &text)
    {
        const std::optional<SheetQualifier> q = splitSheetQualifier(text);
        if (!q || (!q->external() && q->last.isEmpty())) {
            return nullptr;
        }
        if (peek().type == Token::Type::Ref) {
            RangeRef ref = parseRefText(take().text, QString(), QString());
            applySheetQualifier(&ref, *q);
            return Node::makeRef(ref);
        }
        if (q->external() && q->last.isEmpty() && peek().type == Token::Type::Identifier) {
            return Node::makeName(externalNameText(*q, take().text));
        }
        return Node::makeError(Err::Ref);
    }

    // {1,2;3,4} after its '{': literal elements only (a sign may precede a
    // number), ',' between columns, ';' between rows, every row as long as
    // the first. Anything else makes the formula unparseable, as in Excel.
    NodePtr parseArrayConstant()
    {
        ArrayConstant array;
        QVector<Value> row;
        while (true) {
            const Token element = take();
            double sign = 1;
            Token value = element;
            if (element.type == Token::Type::Op && (element.text == QLatin1String("-") || element.text == QLatin1String("+"))) {
                sign = element.text == QLatin1String("-") ? -1 : 1;
                value = take();
                if (value.type != Token::Type::Number) {
                    failed = true;
                    return Node::makeError(Err::Value);
                }
            }
            if (value.type == Token::Type::Number) {
                row.append(sign * value.text.toDouble());
            } else if (value.type == Token::Type::String) {
                row.append(value.text);
            } else if (value.type == Token::Type::ErrorLit) {
                row.append(errFromExport(value.text));
            } else if (value.type == Token::Type::Identifier
                       && (value.text.compare(QLatin1String("TRUE"), Qt::CaseInsensitive) == 0
                           || value.text.compare(QLatin1String("FALSE"), Qt::CaseInsensitive) == 0)) {
                row.append(value.text.compare(QLatin1String("TRUE"), Qt::CaseInsensitive) == 0);
            } else {
                failed = true;
                return Node::makeError(Err::Value);
            }
            const Token separator = take();
            const bool endRow = separator.type == Token::Type::Op
                && (separator.text == QLatin1String(";") || separator.text == QLatin1String("}"));
            if (endRow) {
                if (array.rows > 0 && row.size() != array.cols) {
                    failed = true; // ragged rows
                    return Node::makeError(Err::Value);
                }
                array.cols = qint32(row.size());
                array.cells += row;
                ++array.rows;
                row.clear();
                if (separator.text == QLatin1String("}")) {
                    return Node::makeArray(array);
                }
            } else if (separator.type != Token::Type::Op || separator.text != QLatin1String(",")) {
                failed = true;
                return Node::makeError(Err::Value);
            }
        }
    }

    // A Ref token as a node. A range written with the reference-trim
    // operator's dots beside its colon (A1:.E10, A1.:E10, A1.:.E10 — M102,
    // D-118) is the internal call _TRO_TRAILING / _TRO_LEADING / _TRO_ALL
    // of the plain range, which is also how Excel files store it
    // (xlsx_formula.cpp); nodeText prints the dots again.
    static NodePtr refNode(const QString &text, const QString &sheetName, const QString &sheetDisplay)
    {
        const bool leading = text.contains(QLatin1String(".:"));
        const bool trailing = text.contains(QLatin1String(":."));
        if (!leading && !trailing) {
            return Node::makeRef(parseRefText(text, sheetName, sheetDisplay));
        }
        QString plain = text;
        plain.remove(QLatin1Char('.'));
        const NodePtr ref = Node::makeRef(parseRefText(plain, sheetName, sheetDisplay));
        return Node::makeCall(leading && trailing ? QStringLiteral("_TRO_ALL")
                                                  : (leading ? QStringLiteral("_TRO_LEADING") : QStringLiteral("_TRO_TRAILING")),
                              {ref});
    }

    static RangeRef parseRefText(const QString &text, const QString &sheetName,
                                 const QString &sheetDisplay)
    {
        RangeRef ref;
        ref.sheet = sheetDisplay.isEmpty() ? sheetName : sheetDisplay;
        const int colon = text.indexOf(QLatin1Char(':'));
        const QString a = colon < 0 ? text : text.left(colon);
        const QString b = colon < 0 ? text : text.mid(colon + 1);
        auto parseCell = [](const QString &part, CellAddr &addr, bool &absRow, bool &absCol) {
            QString p = part;
            absCol = p.startsWith(QLatin1Char('$'));
            if (absCol) {
                p.remove(0, 1);
            }
            int split = 0;
            while (split < p.size() && p.at(split) >= QLatin1Char('A')
                   && p.at(split) <= QLatin1Char('Z')) {
                ++split;
            }
            const QString letters = p.left(split);
            QString digits = p.mid(split);
            absRow = digits.startsWith(QLatin1Char('$'));
            if (absRow) {
                digits.remove(0, 1);
            }
            addr.col = colFromName(letters).value_or(0);
            addr.row = digits.toInt() - 1;
        };
        // Whole columns ($A:C) and whole rows (1:$3): the '$' anchors land
        // in the same abs flags a cell range uses, so printing and shifting
        // treat both forms alike (M61, D-069).
        const auto anchored = [](const QString &side) { return side.startsWith(QLatin1Char('$')); };
        const auto bare = [&anchored](const QString &side) { return anchored(side) ? side.mid(1) : side; };
        const bool wholeA = colon >= 0 && colFromName(bare(a)).has_value()
            && colFromName(bare(b)).has_value();
        const auto digits = [](const QString &x) {
            return !x.isEmpty() && std::all_of(x.begin(), x.end(), [](QChar c) { return c.isDigit(); });
        };
        const bool wholeRowA = colon >= 0 && digits(bare(a)) && digits(bare(b));
        if (wholeA) {
            ref.wholeCols = true;
            ref.absCol0 = anchored(a);
            ref.absCol1 = anchored(b);
            ref.range.topLeft.col = colFromName(bare(a)).value_or(0);
            ref.range.bottomRight.col = colFromName(bare(b)).value_or(0);
            ref.range.topLeft.row = 0;
            ref.range.bottomRight.row = 1048575;
            return ref;
        }
        if (wholeRowA) {
            ref.wholeRows = true;
            ref.absRow0 = anchored(a);
            ref.absRow1 = anchored(b);
            ref.range.topLeft.row = bare(a).toInt() - 1;
            ref.range.bottomRight.row = bare(b).toInt() - 1;
            // AGENT-GUARD: a whole row spans every column. The columns were
            // left at -1 before M61, so the range was invalid and SUM(1:1)
            // evaluated to #REF!.
            ref.range.topLeft.col = 0;
            ref.range.bottomRight.col = 16383;
            return ref;
        }
        parseCell(a, ref.range.topLeft, ref.absRow0, ref.absCol0);
        if (colon >= 0) {
            parseCell(b, ref.range.bottomRight, ref.absRow1, ref.absCol1);
        } else {
            ref.range.bottomRight = ref.range.topLeft;
            ref.absRow1 = ref.absRow0;
            ref.absCol1 = ref.absCol0;
        }
        return ref;
    }
};

} // namespace

ParseResult parseFormula(const QString &input)
{
    Parser parser{lexFormula(input), 0};
    if (parser.peek().type == Token::Type::End) {
        return {Node::makeText(QString()), QString(), -1};
    }
    NodePtr root = parser.parseBinary(0);
    if (parser.failed) {
        return {nullptr, QStringLiteral("missing or invalid operand"), input.size()};
    }
    if (parser.peek().type != Token::Type::End) {
        return {nullptr, QStringLiteral("unexpected trailing input"),
                parser.peek().pos};
    }
    return {std::move(root), QString(), -1};
}

// nodeText and shiftNode live in formula_print.cpp (M61, D-069).

} // namespace QindaOffice::Calc
