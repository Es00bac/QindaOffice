// SPDX-License-Identifier: GPL-3.0-or-later
// Data ▸ Advanced Filter (advanced_filter.h, M108, D-125).

#include "advanced_filter.h"

#include "cond_format_internal.h"
#include "filter_apply.h"
#include "filter_text.h"
#include "functions/functions.h"
#include "workbook.h"

#include <cmath>

namespace QindaOffice::Calc {

namespace {

// One condition of a criteria row: against a list field, or a computed one.
struct Clause {
    qint32 field = -1;  // the list column (absolute), -1 for a computed criterion
    Value criterion;
    NodePtr formula;
};

std::optional<double> numberOf(const QString &text)
{
    bool ok = false;
    const double value = text.trimmed().toDouble(&ok);
    if (ok && !text.trimmed().isEmpty()) {
        return value;
    }
    const Value typed = Workbook::inputValue(text.trimmed()); // a date typed as one
    if (isNumber(typed) && !text.trimmed().isEmpty()) {
        return std::get<double>(typed);
    }
    return std::nullopt;
}

bool blankCell(const Value &cell, const QString &text)
{
    return isBlank(cell) || (isText(cell) && text.isEmpty());
}

// `cell` (shown as `text`) against one criterion as the database functions read it.
bool criterionHolds(const Value &criterion, const Value &cell, const QString &text)
{
    if (isBool(criterion)) {
        return isBool(cell) && std::get<bool>(cell) == std::get<bool>(criterion);
    }
    if (isNumber(criterion)) {
        return isNumber(cell) && std::get<double>(cell) == std::get<double>(criterion);
    }
    if (!isText(criterion)) {
        return false;
    }
    const QString written = std::get<QString>(criterion);
    QString op;
    for (const QString &candidate : {QStringLiteral("<>"), QStringLiteral(">="), QStringLiteral("<="), QStringLiteral(">"),
                                     QStringLiteral("<"), QStringLiteral("=")}) {
        if (written.startsWith(candidate)) {
            op = candidate;
            break;
        }
    }
    const QString operand = written.mid(op.size());
    const std::optional<double> wanted = numberOf(operand);
    const bool plain = op.isEmpty();
    if (op == QLatin1String("<>") || op == QLatin1String("=")) {
        bool equal = false;
        if (operand.isEmpty()) {
            equal = blankCell(cell, text);
        } else if (wanted.has_value() && isNumber(cell)) {
            equal = std::get<double>(cell) == *wanted;
        } else {
            equal = !isBlank(cell) && wildcardMatch(operand, text);
        }
        return op == QLatin1String("=") ? equal : !equal;
    }
    if (plain) {
        // Text begins with it; a number equals it.
        if (wanted.has_value() && isNumber(cell)) {
            return std::get<double>(cell) == *wanted;
        }
        return !isBlank(cell) && wildcardMatch(written + QLatin1Char('*'), text);
    }
    // Ordering: numbers against numbers, text against text.
    if (wanted.has_value()) {
        if (!isNumber(cell)) {
            return false;
        }
        const double got = std::get<double>(cell);
        if (op == QLatin1String(">")) return got > *wanted;
        if (op == QLatin1String("<")) return got < *wanted;
        if (op == QLatin1String(">=")) return got >= *wanted;
        return got <= *wanted;
    }
    if (!isText(cell)) {
        return false;
    }
    const int order = QString::compare(text, operand, Qt::CaseInsensitive);
    if (op == QLatin1String(">")) return order > 0;
    if (op == QLatin1String("<")) return order < 0;
    if (op == QLatin1String(">=")) return order >= 0;
    return order <= 0;
}

bool truthy(const Value &value)
{
    if (const auto *flag = std::get_if<bool>(&value)) {
        return *flag;
    }
    if (const auto *number = std::get_if<double>(&value)) {
        return *number != 0.0;
    }
    return false;
}

// The criteria rows below the field names; each is the clauses that must all hold.
QList<QList<Clause>> parseCriteria(const Workbook &book, qint32 sheet, const CellRange &list, const CellRange &criteria)
{
    const Sheet &target = book.sheetAt(sheet);
    const auto fieldOf = [&](qint32 column) {
        const Cell *header = target.cellAt({criteria.topLeft.row, column});
        const QString name = header != nullptr ? toText(header->value).trimmed() : QString();
        if (name.isEmpty()) {
            return qint32(-1);
        }
        for (qint32 c = list.topLeft.col; c <= list.bottomRight.col; ++c) {
            const Cell *field = target.cellAt({list.topLeft.row, c});
            if (field != nullptr && toText(field->value).trimmed().compare(name, Qt::CaseInsensitive) == 0) {
                return c;
            }
        }
        return qint32(-1);
    };
    QList<QList<Clause>> rows;
    for (qint32 row = criteria.topLeft.row + 1; row <= criteria.bottomRight.row; ++row) {
        QList<Clause> clauses;
        for (qint32 column = criteria.topLeft.col; column <= criteria.bottomRight.col; ++column) {
            const Cell *cell = target.cellAt({row, column});
            if (cell == nullptr || (isBlank(cell->value) && cell->ast == nullptr)) {
                continue;
            }
            const qint32 field = fieldOf(column);
            if (field >= 0) {
                if (!isBlank(cell->value)) {
                    clauses.append({field, cell->value, nullptr});
                }
            } else if (cell->ast != nullptr) {
                clauses.append({-1, Value(), cell->ast});
            }
        }
        rows.append(clauses);
    }
    return rows;
}

QString uniqueKey(const Workbook &book, qint32 sheet, qint32 row, const CellRange &list)
{
    QString key;
    for (qint32 c = list.topLeft.col; c <= list.bottomRight.col; ++c) {
        const Value v = book.cellValue(sheet, row, c);
        if (const auto *n = std::get_if<double>(&v)) {
            key += QStringLiteral("n") + QString::number(*n, 'g', 15);
        } else if (isBlank(v)) {
            key += QStringLiteral("b");
        } else {
            key += QStringLiteral("t") + toText(v).toLower();
        }
        key += QChar(0x1f);
    }
    return key;
}

// A sheet-local built-in name set to `range`.
void defineSheetName(Workbook &book, qint32 sheet, const QString &name, const CellRange &range, bool hidden)
{
    QList<DefinedName> names = book.definedNames();
    const QString body = quotedSheetName(book.sheetName(sheet)) + QLatin1Char('!') + addrText(range.topLeft, true, true)
        + QLatin1Char(':') + addrText(range.bottomRight, true, true);
    bool found = false;
    for (DefinedName &entry : names) {
        if (entry.sheet == sheet && entry.name.compare(name, Qt::CaseInsensitive) == 0) {
            entry.formula = body;
            entry.ast = nullptr;
            entry.hidden = hidden;
            found = true;
        }
    }
    if (!found) {
        DefinedName entry;
        entry.name = name;
        entry.sheet = sheet;
        entry.formula = body;
        entry.hidden = hidden;
        names.append(entry);
    }
    book.setDefinedNames(names);
}

} // namespace

AdvancedFilterResult advancedFilter(Workbook &book, qint32 sheet, const AdvancedFilterRequest &request)
{
    AdvancedFilterResult result;
    if (sheet < 0 || sheet >= book.sheetCount()) {
        return result;
    }
    const CellRange list = request.list;
    if (!list.isValid() || list.bottomRight.row <= list.topLeft.row) {
        result.error = QStringLiteral("The list range needs a row of field names and at least one record.");
        return result;
    }
    if (request.criteria.has_value()
        && (!request.criteria->isValid() || request.criteria->bottomRight.row <= request.criteria->topLeft.row)) {
        result.error = QStringLiteral("The criteria range needs a row of field names and at least one row of conditions.");
        return result;
    }
    Sheet &target = book.sheetAt(sheet);
    QList<QList<Clause>> rows;
    if (request.criteria.has_value()) {
        rows = parseCriteria(book, sheet, list, *request.criteria);
    }
    // Which records pass.
    QList<qint32> passing;
    QSet<QString> seen;
    QSet<qint32> failing;
    const qint32 firstRecord = list.topLeft.row + 1;
    for (qint32 row = firstRecord; row <= list.bottomRight.row; ++row) {
        bool pass = rows.isEmpty();
        for (const QList<Clause> &clauses : rows) {
            bool all = true;
            for (const Clause &clause : clauses) {
                if (clause.field >= 0) {
                    const Value cell = book.cellValue(sheet, row, clause.field);
                    all = criterionHolds(clause.criterion, cell, cellDisplayText(book, sheet, {row, clause.field}));
                } else {
                    all = truthy(evalShifted(clause.formula, {firstRecord, 0}, {row, 0}, book, sheet));
                }
                if (!all) {
                    break;
                }
            }
            if (all) {
                pass = true;
                break;
            }
        }
        if (pass && request.uniqueOnly) {
            const QString key = uniqueKey(book, sheet, row, list);
            if (seen.contains(key)) {
                pass = false;
            }
            seen.insert(key);
        }
        if (pass) {
            passing.append(row);
        } else {
            failing.insert(row);
        }
    }
    result.matched = passing.size();

    defineSheetName(book, sheet, QStringLiteral("_xlnm._FilterDatabase"), list, true);
    if (request.criteria.has_value()) {
        defineSheetName(book, sheet, QStringLiteral("_xlnm.Criteria"), *request.criteria, false);
    }
    if (!request.copy) {
        setFilteredRows(target, firstRecord, list.bottomRight.row, failing);
        book.reindexAll();
        return result;
    }

    // Copy to another location: the headers, then the records that passed.
    if (!request.copyTo.isValid()) {
        result.error = QStringLiteral("Choose where to copy the records to.");
        return result;
    }
    // The fields to copy: all of them, or the ones named in the Copy to row.
    QList<qint32> fields;
    if (request.copyTo.topLeft == request.copyTo.bottomRight) {
        for (qint32 c = list.topLeft.col; c <= list.bottomRight.col; ++c) {
            fields.append(c);
        }
    } else {
        for (qint32 c = request.copyTo.topLeft.col; c <= request.copyTo.bottomRight.col; ++c) {
            const QString name = toText(book.cellValue(sheet, request.copyTo.topLeft.row, c)).trimmed();
            qint32 match = -1;
            for (qint32 f = list.topLeft.col; f <= list.bottomRight.col && match < 0; ++f) {
                if (toText(book.cellValue(sheet, list.topLeft.row, f)).trimmed().compare(name, Qt::CaseInsensitive) == 0) {
                    match = f;
                }
            }
            fields.append(match); // -1: a field the list does not have stays as typed
        }
    }
    const CellAddr origin = request.copyTo.topLeft;
    const CellRange output{origin, {origin.row + qint32(passing.size()), origin.col + qint32(fields.size()) - 1}};
    const bool overlaps = output.topLeft.row <= list.bottomRight.row && output.bottomRight.row >= list.topLeft.row
        && output.topLeft.col <= list.bottomRight.col && output.bottomRight.col >= list.topLeft.col;
    if (overlaps) {
        result.error = QStringLiteral("The records cannot be copied over the list they come from.");
        return result;
    }
    book.beginBatch();
    for (qint32 i = 0; i < qint32(fields.size()); ++i) {
        for (qint32 k = -1; k < qint32(passing.size()); ++k) {
            const qint32 sourceRow = k < 0 ? list.topLeft.row : passing.at(k);
            const CellAddr to{origin.row + k + 1, origin.col + i};
            if (fields.at(i) < 0) {
                continue;
            }
            const CellAddr from{sourceRow, fields.at(i)};
            if (const Cell *cell = target.cellAt(from); cell != nullptr && cell->ast != nullptr) {
                const NodePtr shifted = shiftNode(cell->ast, to.row - from.row, to.col - from.col);
                book.installFormula(sheet, to, shifted, nodeText(shifted), cell->dynamicArray);
            } else if (cell != nullptr) {
                book.setCellValue(sheet, to, cell->value);
            } else {
                book.setCellValue(sheet, to, Value());
            }
            target.setStyleIdAt(to, target.styleIdAt(from));
        }
    }
    book.endBatch();
    defineSheetName(book, sheet, QStringLiteral("_xlnm.Extract"), {origin, {origin.row, origin.col + qint32(fields.size()) - 1}}, false);
    book.reindexAll();
    result.output = output;
    return result;
}

} // namespace QindaOffice::Calc
