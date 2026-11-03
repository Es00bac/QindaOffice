// SPDX-License-Identifier: GPL-3.0-or-later
// Excel's error-checking rules (error_check.h, M104, D-121).

#include "error_check.h"

#include "eval.h"
#include "sheet.h"

#include <QObject>
#include <QRegularExpression>

#include <algorithm>
#include <functional>

namespace QindaOffice::Calc {

namespace {

// ---- the shape of a formula, for "inconsistent with the ones around it" ----

// The formula with every relative reference counted from a fixed origin, so
// two formulas that differ only in where they sit read the same (Excel
// compares R1C1 forms).
QString relativeForm(const Cell &cell, const CellAddr &at)
{
    return nodeText(shiftNode(cell.ast, 2000000 - at.row, 20000 - at.col));
}

const Cell *formulaCellAt(const Sheet &sheet, qint32 row, qint32 col)
{
    if (row < 0 || col < 0) {
        return nullptr;
    }
    const Cell *cell = sheet.cellAt({row, col});
    return cell != nullptr && cell->ast ? cell : nullptr;
}

bool inconsistentFormula(const Sheet &sheet, const CellAddr &addr, const Cell &cell)
{
    const QString own = relativeForm(cell, addr);
    for (const auto &[dr, dc] : {std::pair{1, 0}, std::pair{0, 1}}) {
        const Cell *before = formulaCellAt(sheet, addr.row - dr, addr.col - dc);
        const Cell *after = formulaCellAt(sheet, addr.row + dr, addr.col + dc);
        if (before == nullptr || after == nullptr) {
            continue;
        }
        const QString a = relativeForm(*before, {addr.row - dr, addr.col - dc});
        const QString b = relativeForm(*after, {addr.row + dr, addr.col + dc});
        if (a == b && a != own) {
            return true;
        }
    }
    return false;
}

// ---- walking a formula ----

void walk(const NodePtr &node, const std::function<void(const NodePtr &, const Node *parent)> &visit,
          const Node *parent = nullptr)
{
    if (!node) {
        return;
    }
    visit(node, parent);
    walk(node->left, visit, node.get());
    walk(node->right, visit, node.get());
    for (const NodePtr &arg : node->args) {
        walk(arg, visit, node.get());
    }
}

// The sheet index a reference names (own sheet when unqualified); -1 when none.
qint32 refSheet(const Workbook &book, qint32 own, const RangeRef &ref)
{
    return ref.sheet.isEmpty() ? own : book.sheetIndex(unquotedSheetName(ref.sheet));
}

bool numericCell(const Workbook &book, qint32 sheet, qint32 row, qint32 col)
{
    return row >= 0 && col >= 0 && sheet >= 0 && isNumber(book.cellValue(sheet, row, col));
}

// One omitted neighbour of a range: where it is, so a fix can include it.
struct Omission {
    qint32 sheet = 0;
    CellRange range;
};

// The cells the formula's range arguments leave out beside them (a number
// directly before or after a one-row / one-column range that the formula
// reads nowhere else).
QList<Omission> omittedCells(const Workbook &book, qint32 sheet, const CellAddr &at, const Cell &cell)
{
    QList<Omission> out;
    const EvalContext ctx{&book, sheet, at};
    const QVector<DepTarget> read = collectTargets(cell.ast, ctx);
    const auto isRead = [&read](qint32 s, qint32 row, qint32 col) {
        return std::any_of(read.cbegin(), read.cend(), [&](const DepTarget &t) { return t.sheet == s && t.range.contains({row, col}); });
    };
    walk(cell.ast, [&](const NodePtr &node, const Node *parent) {
        if (node->kind != Node::Kind::Ref || parent == nullptr || parent->kind != Node::Kind::Call) {
            return;
        }
        const RangeRef &ref = node->ref;
        if (ref.wholeCols || ref.wholeRows || ref.isSingleCell()) {
            return;
        }
        const qint32 s = refSheet(book, sheet, ref);
        if (s < 0) {
            return;
        }
        const CellRange &range = ref.range;
        const bool column = range.topLeft.col == range.bottomRight.col;
        const bool row = range.topLeft.row == range.bottomRight.row;
        if (column == row) {
            return; // two-dimensional blocks are not looked at
        }
        const auto consider = [&](qint32 r, qint32 c) {
            if (numericCell(book, s, r, c) && !(s == sheet && r == at.row && c == at.col) && !isRead(s, r, c)) {
                out.append({s, {{r, c}, {r, c}}});
            }
        };
        if (column) {
            consider(range.topLeft.row - 1, range.topLeft.col);
            consider(range.bottomRight.row + 1, range.topLeft.col);
        } else {
            consider(range.topLeft.row, range.topLeft.col - 1);
            consider(range.topLeft.row, range.bottomRight.col + 1);
        }
    });
    return out;
}

bool refersToEmptyCell(const Workbook &book, qint32 sheet, const CellAddr &at, const Cell &cell)
{
    bool found = false;
    walk(cell.ast, [&](const NodePtr &node, const Node *parent) {
        if (found || node->kind != Node::Kind::Ref || !node->ref.isSingleCell()) {
            return;
        }
        if (parent != nullptr && parent->kind == Node::Kind::Call && parent->text.startsWith(QLatin1String("IS"))) {
            return; // ISBLANK(A1) asks whether it is empty
        }
        const qint32 s = refSheet(book, sheet, node->ref);
        const CellAddr target = node->ref.range.topLeft;
        if (s >= 0 && !(s == sheet && target == at) && isBlank(book.cellValue(s, target.row, target.col))) {
            found = true;
        }
    });
    return found;
}

// ---- text constants ----

bool looksLikeNumber(const QString &text)
{
    static const QRegularExpression number(QStringLiteral("^[+-]?(\\d{1,3}(,\\d{3})+|\\d+)?(\\.\\d+)?([eE][+-]?\\d+)?%?$"));
    const QString t = text.trimmed();
    return !t.isEmpty() && t.at(0) != QLatin1Char('\'') && std::any_of(t.cbegin(), t.cend(), [](QChar c) { return c.isDigit(); })
        && number.match(t).hasMatch();
}

bool twoDigitYearText(const QString &text)
{
    static const QRegularExpression numeric(QStringLiteral("^\\s*\\d{1,2}[/.-]\\d{1,2}[/.-]\\d{2}\\s*$"));
    static const QRegularExpression dayMonth(
        QStringLiteral("^\\s*\\d{1,2}[ -](jan|feb|mar|apr|may|jun|jul|aug|sep|oct|nov|dec)[a-z]*[ ,-]+\\d{2}\\s*$"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression monthDay(
        QStringLiteral("^\\s*(jan|feb|mar|apr|may|jun|jul|aug|sep|oct|nov|dec)[a-z]*\\.? \\d{1,2}, ?\\d{2}\\s*$"),
        QRegularExpression::CaseInsensitiveOption);
    return numeric.match(text).hasMatch() || dayMonth.match(text).hasMatch() || monthDay.match(text).hasMatch();
}

// ---- tables ----

// The calculated column formula the cell should hold, empty when its column is not calculated.
QString expectedColumnFormula(const Sheet &sheet, const CellAddr &addr)
{
    const TableSpec *table = sheet.tableCovering(addr);
    if (table == nullptr) {
        return {};
    }
    const qint32 first = table->range.topLeft.row + (table->headerRow ? 1 : 0);
    const qint32 last = table->range.bottomRight.row - (table->totalsRow ? 1 : 0);
    if (addr.row < first || addr.row > last) {
        return {};
    }
    const QString base = table->calculatedColumns.value(addr.col - table->range.topLeft.col);
    if (base.isEmpty()) {
        return {};
    }
    const ParseResult parsed = parseFormula(base);
    return parsed.root ? nodeText(shiftNode(parsed.root, addr.row - first, 0)) : QString();
}

bool breaksCalculatedColumn(const Sheet &sheet, const CellAddr &addr, const Cell &cell)
{
    const QString expected = expectedColumnFormula(sheet, addr);
    if (expected.isEmpty()) {
        return false;
    }
    return !cell.ast || nodeText(cell.ast) != expected;
}

} // namespace

QList<ErrorRule> errorsAt(const Workbook &book, qint32 sheetIndex, const CellAddr &addr, const ErrorCheckOptions &options)
{
    QList<ErrorRule> out;
    if (sheetIndex < 0 || sheetIndex >= book.sheetCount()) {
        return out;
    }
    const Sheet &sheet = book.sheetAt(sheetIndex);
    const Cell *cell = sheet.cellAt(addr);
    if (cell == nullptr || cell->isSpilled()) {
        return out;
    }
    const auto add = [&](ErrorRule rule, bool broken) {
        if (broken && options.isOn(rule) && !sheet.isErrorIgnored(addr, rule)) {
            out.append(rule);
        }
    };
    const bool formula = cell->ast != nullptr;
    add(ErrorRule::EvalError, formula && isErr(cell->value));
    if (options.isOn(ErrorRule::CalculatedColumn) && (formula || !isBlank(cell->value))) {
        add(ErrorRule::CalculatedColumn, breaksCalculatedColumn(sheet, addr, *cell));
    }
    const bool text = !formula && isText(cell->value);
    add(ErrorRule::TwoDigitYear, text && twoDigitYearText(std::get<QString>(cell->value)));
    add(ErrorRule::NumberAsText, text && looksLikeNumber(std::get<QString>(cell->value)));
    add(ErrorRule::InconsistentFormula, formula && options.isOn(ErrorRule::InconsistentFormula) && inconsistentFormula(sheet, addr, *cell));
    add(ErrorRule::FormulaRange,
        formula && options.isOn(ErrorRule::FormulaRange) && !omittedCells(book, sheetIndex, addr, *cell).isEmpty());
    if (formula) {
        const CellStyle *style = book.style(sheet.styleIdAt(addr));
        add(ErrorRule::UnlockedFormula, style != nullptr && !style->locked);
    }
    add(ErrorRule::EmptyCellReference,
        formula && options.isOn(ErrorRule::EmptyCellReference) && refersToEmptyCell(book, sheetIndex, addr, *cell));
    if (options.isOn(ErrorRule::TableDataInvalid) && sheet.tableCovering(addr) != nullptr) {
        const ValidationRule *rule = sheet.validationAt(addr);
        add(ErrorRule::TableDataInvalid,
            rule != nullptr && !validationAcceptsValue(*rule, addr, cell->value, book, sheetIndex));
    }
    return out;
}

QList<CellError> checkSheet(const Workbook &book, qint32 sheet, const ErrorCheckOptions &options)
{
    QList<CellError> out;
    if (sheet < 0 || sheet >= book.sheetCount()) {
        return out;
    }
    QList<quint64> keys = book.sheetAt(sheet).cells().keys();
    // Row by row, left to right: the key packs the column high.
    std::sort(keys.begin(), keys.end(), [](quint64 a, quint64 b) {
        const quint32 rowA = quint32(a & 0xffffffffu);
        const quint32 rowB = quint32(b & 0xffffffffu);
        return rowA != rowB ? rowA < rowB : (a >> 32) < (b >> 32);
    });
    for (const quint64 key : std::as_const(keys)) {
        const CellAddr addr{qint32(key & 0xffffffffu), qint32(key >> 32)};
        for (const ErrorRule rule : errorsAt(book, sheet, addr, options)) {
            out.append({sheet, addr, rule});
        }
    }
    return out;
}

QString errorTitle(ErrorRule rule, const Value &shown)
{
    switch (rule) {
    case ErrorRule::EvalError:
        if (const auto *err = std::get_if<Err>(&shown)) {
            switch (*err) {
            case Err::Div0: return QObject::tr("Divide by Zero Error");
            case Err::NA: return QObject::tr("Value Not Available Error");
            case Err::Name: return QObject::tr("Invalid Name Error");
            case Err::Null: return QObject::tr("Null Error");
            case Err::Num: return QObject::tr("Number Error");
            case Err::Ref: return QObject::tr("Invalid Cell Reference Error");
            case Err::Value: return QObject::tr("Value Error");
            case Err::Spill: return QObject::tr("Spill Error");
            case Err::Calc: return QObject::tr("Calculation Error");
            case Err::Circular: return QObject::tr("Circular Reference Error");
            }
        }
        return QObject::tr("Error in Formula");
    case ErrorRule::CalculatedColumn: return QObject::tr("Inconsistent Calculated Column Formula");
    case ErrorRule::TwoDigitYear: return QObject::tr("Text Date with 2-Digit Year");
    case ErrorRule::NumberAsText: return QObject::tr("Number Stored as Text");
    case ErrorRule::InconsistentFormula: return QObject::tr("Inconsistent Formula");
    case ErrorRule::FormulaRange: return QObject::tr("Formula Omits Adjacent Cells");
    case ErrorRule::UnlockedFormula: return QObject::tr("Unlocked Cell Containing Formula");
    case ErrorRule::EmptyCellReference: return QObject::tr("Formula Refers to Empty Cells");
    case ErrorRule::TableDataInvalid: return QObject::tr("Data Entered in a Table Is Invalid");
    }
    return {};
}

QString errorMessage(ErrorRule rule, const Value &shown)
{
    switch (rule) {
    case ErrorRule::EvalError:
        if (const auto *err = std::get_if<Err>(&shown)) {
            switch (*err) {
            case Err::Div0: return QObject::tr("The formula or function used is dividing by zero or empty cells.");
            case Err::NA: return QObject::tr("A value is not available to the formula or function.");
            case Err::Name: return QObject::tr("The formula contains an unrecognized function or name.");
            case Err::Null: return QObject::tr("The formula refers to two ranges that do not intersect.");
            case Err::Num: return QObject::tr("A formula or function contains invalid numeric values.");
            case Err::Ref: return QObject::tr("The formula refers to a cell that is not valid.");
            case Err::Value: return QObject::tr("A value used in the formula is of the wrong data type.");
            case Err::Spill: return QObject::tr("The formula's result cannot spill into the cells below and to its right: something is in the way.");
            case Err::Calc: return QObject::tr("The formula has no result to show, or returns a function that was never called.");
            case Err::Circular: return QObject::tr("The formula refers to its own cell, directly or indirectly.");
            }
        }
        return QObject::tr("The formula results in an error.");
    case ErrorRule::CalculatedColumn:
        return QObject::tr("The formula in this cell differs from the calculated column formula of its table column.");
    case ErrorRule::TwoDigitYear:
        return QObject::tr("This cell contains a text date with a 2-digit year that can be misinterpreted as the wrong century.");
    case ErrorRule::NumberAsText:
        return QObject::tr("The cell holds a number stored as text, or a number preceded by an apostrophe.");
    case ErrorRule::InconsistentFormula:
        return QObject::tr("The formula in this cell differs from the formulas on both sides of it.");
    case ErrorRule::FormulaRange:
        return QObject::tr("The formula in this cell refers to a range that has additional numbers next to it.");
    case ErrorRule::UnlockedFormula:
        return QObject::tr("This cell holds a formula and is not locked: protecting the sheet would not keep it from being changed.");
    case ErrorRule::EmptyCellReference:
        return QObject::tr("The formula in this cell refers to a cell that is empty.");
    case ErrorRule::TableDataInvalid:
        return QObject::tr("The value in this table cell does not satisfy the data validation set for it.");
    }
    return {};
}

QString errorHelp(ErrorRule rule, const Value &shown)
{
    switch (rule) {
    case ErrorRule::EvalError:
        if (const auto *err = std::get_if<Err>(&shown)) {
            switch (*err) {
            case Err::Div0:
                return QObject::tr("A number was divided by zero or by an empty cell. Check the divisor, or wrap the division in IF or IFERROR to handle it.");
            case Err::NA:
                return QObject::tr("A lookup found nothing, or NA() was used. Check the value you are looking for and the range it is looked up in; IFNA handles an expected miss.");
            case Err::Name:
                return QObject::tr("A function or name is misspelled or does not exist. Check the spelling, or define the name in the Name Manager.");
            case Err::Null:
                return QObject::tr("Two ranges separated by a space do not share a cell. Use a comma or a colon, or correct the references.");
            case Err::Num:
                return QObject::tr("A number is too large or small, or a function was given an argument it cannot use (the square root of a negative number, an iteration that did not converge).");
            case Err::Ref:
                return QObject::tr("The formula refers to a cell that was deleted or moved over, or to a sheet that is gone. Correct the reference.");
            case Err::Value:
                return QObject::tr("An argument or operand is of the wrong type, such as text where a number is needed. Check the cells the formula reads.");
            case Err::Spill:
                return QObject::tr("The formula returns several values that need empty cells below and to the right. Clear what is in the way, or make the result smaller.");
            case Err::Calc:
                return QObject::tr("The formula returned an empty array, or a LAMBDA that was not called. Call it with its arguments.");
            case Err::Circular:
                return QObject::tr("The formula depends on its own result. Change one of the formulas on the loop, or turn on iterative calculation in the formula options.");
            }
        }
        return QObject::tr("Evaluate the formula step by step to see where the error arises.");
    case ErrorRule::CalculatedColumn:
        return QObject::tr("The cells of a calculated column all hold the same formula. Restore the column's formula, or leave the exception and ignore the error.");
    case ErrorRule::TwoDigitYear:
        return QObject::tr("A year given as two digits (24) may be read as 1924 or 2024. Convert the text to a date with a four-digit year.");
    case ErrorRule::NumberAsText:
        return QObject::tr("Numbers stored as text are left out of sums and sorted as text. Convert the cell to a number, or leave it if it is an identifier such as a code or a phone number.");
    case ErrorRule::InconsistentFormula:
        return QObject::tr("The cells beside this one hold the same formula pattern and this one does not. Copy the formula from a neighbour, or ignore the error if the difference is meant.");
    case ErrorRule::FormulaRange:
        return QObject::tr("The range in the formula stops short of numbers next to it. Update the formula to include them, or ignore the error if they are meant to be left out.");
    case ErrorRule::UnlockedFormula:
        return QObject::tr("Lock the cell so that protecting the sheet keeps its formula from being changed, or ignore the error if it should stay editable.");
    case ErrorRule::EmptyCellReference:
        return QObject::tr("A formula that reads an empty cell treats it as zero or as empty text. Fill the cell or correct the reference.");
    case ErrorRule::TableDataInvalid:
        return QObject::tr("Enter a value the cell's data validation accepts, or change the validation.");
    }
    return {};
}

QString errorRuleName(ErrorRule rule)
{
    switch (rule) {
    case ErrorRule::EvalError: return QObject::tr("Cells containing formulas that result in an error");
    case ErrorRule::CalculatedColumn: return QObject::tr("Inconsistent calculated column formula in tables");
    case ErrorRule::TwoDigitYear: return QObject::tr("Cells containing years represented as 2 digits");
    case ErrorRule::NumberAsText: return QObject::tr("Numbers formatted as text or preceded by an apostrophe");
    case ErrorRule::InconsistentFormula: return QObject::tr("Formulas inconsistent with other formulas in the region");
    case ErrorRule::FormulaRange: return QObject::tr("Formulas which omit cells in a region");
    case ErrorRule::UnlockedFormula: return QObject::tr("Unlocked cells containing formulas");
    case ErrorRule::EmptyCellReference: return QObject::tr("Formulas referring to empty cells");
    case ErrorRule::TableDataInvalid: return QObject::tr("Data entered in a table is invalid");
    }
    return {};
}

QString convertToNumberInput(const Workbook &book, qint32 sheet, const CellAddr &addr)
{
    const Value value = book.cellValue(sheet, addr.row, addr.col);
    if (!isText(value) || !looksLikeNumber(std::get<QString>(value))) {
        return {};
    }
    QString text = std::get<QString>(value).trimmed();
    text.remove(QLatin1Char(','));
    return text;
}

QString convertTwoDigitYearInput(const Workbook &book, qint32 sheet, const CellAddr &addr, int century)
{
    const Value value = book.cellValue(sheet, addr.row, addr.col);
    if (!isText(value) || !twoDigitYearText(std::get<QString>(value))) {
        return {};
    }
    QString text = std::get<QString>(value).trimmed();
    int end = int(text.size());
    int start = end;
    while (start > 0 && text.at(start - 1).isDigit()) {
        --start;
    }
    if (end - start != 2) {
        return {};
    }
    text.insert(start, QString::number(century));
    // A text date is typed as one: m/d/yyyy reads as the date it names.
    const auto numeric = QRegularExpression(QStringLiteral("^(\\d{1,2})[/.-](\\d{1,2})[/.-](\\d{4})$")).match(text);
    if (numeric.hasMatch()) {
        return QStringLiteral("%1-%2-%3")
            .arg(numeric.captured(3), numeric.captured(1).rightJustified(2, QLatin1Char('0')),
                 numeric.captured(2).rightJustified(2, QLatin1Char('0')));
    }
    return text;
}

QString copyFormulaInput(const Workbook &book, qint32 sheet, const CellAddr &addr, int rowOffset, int colOffset)
{
    if (sheet < 0 || sheet >= book.sheetCount()) {
        return {};
    }
    const Cell *source = formulaCellAt(book.sheetAt(sheet), addr.row + rowOffset, addr.col + colOffset);
    return source != nullptr ? QStringLiteral("=") + nodeText(shiftNode(source->ast, -rowOffset, -colOffset)) : QString();
}

QString includeAdjacentCellsInput(const Workbook &book, qint32 sheet, const CellAddr &addr)
{
    const Cell *cell = sheet >= 0 && sheet < book.sheetCount() ? book.sheetAt(sheet).cellAt(addr) : nullptr;
    if (cell == nullptr || !cell->ast) {
        return {};
    }
    const QList<Omission> omitted = omittedCells(book, sheet, addr, *cell);
    if (omitted.isEmpty()) {
        return {};
    }
    // Widen each one-row / one-column range over the omitted cell beside it.
    const std::function<NodePtr(const NodePtr &, const Node *)> rebuild = [&](const NodePtr &node, const Node *parent) -> NodePtr {
        if (!node) {
            return node;
        }
        if (node->kind == Node::Kind::Ref && parent != nullptr && parent->kind == Node::Kind::Call && !node->ref.isSingleCell()
            && !node->ref.wholeCols && !node->ref.wholeRows) {
            RangeRef ref = node->ref;
            const qint32 s = refSheet(book, sheet, ref);
            for (const Omission &gap : omitted) {
                if (gap.sheet != s) {
                    continue;
                }
                const CellAddr cellAt = gap.range.topLeft;
                const bool column = ref.range.topLeft.col == ref.range.bottomRight.col && cellAt.col == ref.range.topLeft.col;
                const bool row = ref.range.topLeft.row == ref.range.bottomRight.row && cellAt.row == ref.range.topLeft.row;
                if (column && cellAt.row == ref.range.topLeft.row - 1) {
                    ref.range.topLeft.row = cellAt.row;
                } else if (column && cellAt.row == ref.range.bottomRight.row + 1) {
                    ref.range.bottomRight.row = cellAt.row;
                } else if (row && cellAt.col == ref.range.topLeft.col - 1) {
                    ref.range.topLeft.col = cellAt.col;
                } else if (row && cellAt.col == ref.range.bottomRight.col + 1) {
                    ref.range.bottomRight.col = cellAt.col;
                }
            }
            return Node::makeRef(ref);
        }
        switch (node->kind) {
        case Node::Kind::Unary: return Node::makeUnary(node->op, rebuild(node->left, node.get()));
        case Node::Kind::Binary: return Node::makeBinary(node->op, rebuild(node->left, node.get()), rebuild(node->right, node.get()));
        case Node::Kind::Call: {
            QVector<NodePtr> args;
            for (const NodePtr &arg : node->args) {
                args.append(rebuild(arg, node.get()));
            }
            return Node::makeCall(node->text, std::move(args));
        }
        default: return node;
        }
    };
    return QStringLiteral("=") + nodeText(rebuild(cell->ast, nullptr));
}

QString calculatedColumnInput(const Workbook &book, qint32 sheet, const CellAddr &addr)
{
    if (sheet < 0 || sheet >= book.sheetCount()) {
        return {};
    }
    const QString expected = expectedColumnFormula(book.sheetAt(sheet), addr);
    return expected.isEmpty() ? QString() : QStringLiteral("=") + expected;
}

} // namespace QindaOffice::Calc
