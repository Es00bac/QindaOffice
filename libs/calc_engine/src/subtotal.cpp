// SPDX-License-Identifier: GPL-3.0-or-later
// Data ▸ Subtotal (subtotal.h, M108, D-125). Auto Outline is auto_outline.cpp.

#include "subtotal.h"

#include "filter_apply.h"
#include "structure.h"
#include "workbook.h"

#include <algorithm>

namespace QindaOffice::Calc {

int subtotalFunctionNumber(SubtotalFunction function)
{
    switch (function) {
    case SubtotalFunction::Sum: return 9;
    case SubtotalFunction::Count: return 3;
    case SubtotalFunction::Average: return 1;
    case SubtotalFunction::Max: return 4;
    case SubtotalFunction::Min: return 5;
    case SubtotalFunction::Product: return 6;
    case SubtotalFunction::CountNumbers: return 2;
    case SubtotalFunction::StdDev: return 7;
    case SubtotalFunction::StdDevP: return 8;
    case SubtotalFunction::Var: return 10;
    case SubtotalFunction::VarP: return 11;
    }
    return 9;
}

QString subtotalLabelWord(SubtotalFunction function)
{
    switch (function) {
    case SubtotalFunction::Sum: return QStringLiteral("Total");
    case SubtotalFunction::Count:
    case SubtotalFunction::CountNumbers: return QStringLiteral("Count");
    case SubtotalFunction::Average: return QStringLiteral("Average");
    case SubtotalFunction::Max: return QStringLiteral("Max");
    case SubtotalFunction::Min: return QStringLiteral("Min");
    case SubtotalFunction::Product: return QStringLiteral("Product");
    case SubtotalFunction::StdDev: return QStringLiteral("StdDev");
    case SubtotalFunction::StdDevP: return QStringLiteral("StdDevp");
    case SubtotalFunction::Var: return QStringLiteral("Var");
    case SubtotalFunction::VarP: return QStringLiteral("Varp");
    }
    return QStringLiteral("Total");
}

namespace {

bool callsSubtotal(const NodePtr &node)
{
    if (!node) {
        return false;
    }
    if (node->kind == Node::Kind::Call && node->text.compare(QLatin1String("SUBTOTAL"), Qt::CaseInsensitive) == 0) {
        return true;
    }
    if (callsSubtotal(node->left) || callsSubtotal(node->right)) {
        return true;
    }
    return std::any_of(node->args.cbegin(), node->args.cend(), [](const NodePtr &arg) { return callsSubtotal(arg); });
}

// A row a Subtotal made: a SUBTOTAL formula in one of the list's columns.
bool isSubtotalRow(const Sheet &sheet, qint32 row, const CellRange &list)
{
    for (qint32 c = list.topLeft.col; c <= list.bottomRight.col; ++c) {
        const Cell *cell = sheet.cellAt({row, c});
        if (cell != nullptr && callsSubtotal(cell->ast)) {
            return true;
        }
    }
    return false;
}

struct Group {
    qint32 first = 0; // original rows
    qint32 last = 0;
    QString name;
};

bool sameGroup(const Value &a, const Value &b)
{
    if (isBlank(a) || isBlank(b)) {
        return isBlank(a) && isBlank(b);
    }
    if (isNumber(a) && isNumber(b)) {
        return std::get<double>(a) == std::get<double>(b);
    }
    return isNumber(a) == isNumber(b) && toText(a).compare(toText(b), Qt::CaseInsensitive) == 0;
}

QString labelFor(const QString &name, SubtotalFunction function)
{
    return (name.isEmpty() ? QStringLiteral("(blank)") : name) + QLatin1Char(' ') + subtotalLabelWord(function);
}

void boldRow(Workbook &book, qint32 sheetIndex, qint32 row, const CellRange &list)
{
    Sheet &sheet = book.sheetAt(sheetIndex);
    for (qint32 c = list.topLeft.col; c <= list.bottomRight.col; ++c) {
        const CellStyle *base = book.style(sheet.styleIdAt({row, c}));
        CellStyle style = base != nullptr ? *base : CellStyle{};
        style.bold = true;
        sheet.setStyleIdAt({row, c}, book.addStyle(style));
    }
}

} // namespace

SubtotalResult removeSubtotals(Workbook &book, qint32 sheetIndex, const CellRange &list)
{
    SubtotalResult result;
    result.list = list;
    if (sheetIndex < 0 || sheetIndex >= book.sheetCount() || !list.isValid()) {
        return result;
    }
    for (qint32 row = list.bottomRight.row; row > list.topLeft.row; --row) {
        if (isSubtotalRow(book.sheetAt(sheetIndex), row, list)) {
            applyStructureEdit(book, {StructureOp::RemoveRows, sheetIndex, row, 1});
            --result.list.bottomRight.row;
        }
    }
    // The outline of the list goes with them; what its groups hid is shown.
    Sheet &sheet = book.sheetAt(sheetIndex);
    SheetOutline outline = sheet.outline();
    for (qint32 row = result.list.topLeft.row; row <= result.list.bottomRight.row; ++row) {
        LineOutline line = outline.line(OutlineAxis::Rows, row);
        line.level = 0;
        line.collapsed = false;
        line.hidden = line.hidden && line.filtered;
        outline.setLine(OutlineAxis::Rows, row, line);
    }
    sheet.setOutline(outline);
    return result;
}

SubtotalResult subtotal(Workbook &book, qint32 sheetIndex, const SubtotalRequest &request)
{
    SubtotalResult result;
    result.list = request.list;
    if (sheetIndex < 0 || sheetIndex >= book.sheetCount()) {
        return result;
    }
    CellRange list = request.list;
    if (!list.isValid() || list.bottomRight.row <= list.topLeft.row) {
        result.error = QStringLiteral("Subtotal needs a list with a row of column labels and at least one row of data.");
        return result;
    }
    if (request.groupColumn < list.topLeft.col || request.groupColumn > list.bottomRight.col) {
        result.error = QStringLiteral("Choose a column of the list to subtotal at each change in.");
        return result;
    }
    if (request.columns.isEmpty()) {
        result.error = QStringLiteral("Select at least one column to add the subtotal to.");
        return result;
    }
    for (const qint32 column : request.columns) {
        if (column < list.topLeft.col || column > list.bottomRight.col) {
            result.error = QStringLiteral("A column to add the subtotal to is not in the list.");
            return result;
        }
    }
    const Sheet &sheet = book.sheetAt(sheetIndex);
    for (const TableSpec &table : sheet.tables()) {
        if (table.range.topLeft.row <= list.bottomRight.row && table.range.bottomRight.row >= list.topLeft.row
            && table.range.topLeft.col <= list.bottomRight.col && table.range.bottomRight.col >= list.topLeft.col) {
            result.error = QStringLiteral("The Subtotal command cannot be used on a table. Convert the table to a range first.");
            return result;
        }
    }
    for (const CellRange &merge : sheet.merges()) {
        if (merge.topLeft.row <= list.bottomRight.row && merge.bottomRight.row >= list.topLeft.row
            && merge.topLeft.col <= list.bottomRight.col && merge.bottomRight.col >= list.topLeft.col) {
            result.error = QStringLiteral("The Subtotal command cannot be used on merged cells.");
            return result;
        }
    }
    bool hadSubtotals = false;
    for (qint32 row = list.topLeft.row + 1; row <= list.bottomRight.row && !hadSubtotals; ++row) {
        hadSubtotals = isSubtotalRow(sheet, row, list);
    }
    if (request.replace && hadSubtotals) {
        list = removeSubtotals(book, sheetIndex, list).list;
        hadSubtotals = false;
    }

    // The groups: runs of one value in the group column, ended by a subtotal row.
    QList<Group> groups;
    const qint32 firstData = list.topLeft.row + 1;
    const qint32 lastData = list.bottomRight.row;
    std::optional<Value> current;
    for (qint32 row = firstData; row <= lastData; ++row) {
        if (isSubtotalRow(book.sheetAt(sheetIndex), row, list)) {
            current.reset();
            continue;
        }
        const Value key = book.cellValue(sheetIndex, row, request.groupColumn);
        if (current.has_value() && sameGroup(*current, key)) {
            groups.last().last = row;
        } else {
            groups.append({row, row, cellDisplayText(book, sheetIndex, {row, request.groupColumn})});
            current = key;
        }
    }
    if (groups.isEmpty()) {
        result.error = QStringLiteral("There is no data to subtotal.");
        return result;
    }
    const qint32 count = qint32(groups.size());

    // Insert the rows, bottom to top, so the original rows above stay put.
    const auto insertAt = [&](qint32 row) { applyStructureEdit(book, {StructureOp::InsertRows, sheetIndex, row, 1}); };
    if (request.summaryBelow) {
        insertAt(lastData + 1);
        for (qint32 i = count - 1; i >= 0; --i) {
            insertAt(groups.at(i).last + 1);
        }
    } else {
        for (qint32 i = count - 1; i >= 0; --i) {
            insertAt(groups.at(i).first);
        }
        insertAt(firstData);
    }
    const qint32 grown = count + 1;
    result.list = {list.topLeft, {list.bottomRight.row + grown, list.bottomRight.col}};
    result.groups = count;

    // Where everything is now.
    const auto subtotalRow = [&](qint32 i) { return request.summaryBelow ? groups.at(i).last + i + 1 : groups.at(i).first + i + 1; };
    const auto detailFirst = [&](qint32 i) { return request.summaryBelow ? groups.at(i).first + i : groups.at(i).first + i + 2; };
    const auto detailLast = [&](qint32 i) { return request.summaryBelow ? groups.at(i).last + i : groups.at(i).last + i + 2; };
    const qint32 grandRow = request.summaryBelow ? lastData + count + 1 : firstData;
    const qint32 allFirst = request.summaryBelow ? firstData : firstData + 1;
    const qint32 allLast = request.summaryBelow ? lastData + count : lastData + count + 1;

    const int number = subtotalFunctionNumber(request.function);
    // The label sits in the group column, or — when that is a subtotal column — in the first free one.
    qint32 labelColumn = request.groupColumn;
    if (request.columns.contains(labelColumn)) {
        labelColumn = -1;
        for (qint32 c = list.topLeft.col; c <= list.bottomRight.col && labelColumn < 0; ++c) {
            labelColumn = request.columns.contains(c) ? -1 : c;
        }
    }
    const auto write = [&](qint32 row, const QString &label, qint32 from, qint32 to) {
        book.beginBatch();
        if (labelColumn >= 0) {
            book.setCellValue(sheetIndex, {row, labelColumn}, Value(label));
        }
        for (const qint32 column : request.columns) {
            book.setCellInput(sheetIndex, {row, column},
                              QStringLiteral("=SUBTOTAL(%1,%2:%3)")
                                  .arg(number)
                                  .arg(addrText({from, column}), addrText({to, column})));
        }
        book.endBatch();
        boldRow(book, sheetIndex, row, result.list);
    };
    for (qint32 i = 0; i < count; ++i) {
        write(subtotalRow(i), labelFor(groups.at(i).name, request.function), detailFirst(i), detailLast(i));
    }
    write(grandRow, QStringLiteral("Grand %1").arg(subtotalLabelWord(request.function)), allFirst, allLast);

    // The outline: the whole body one level in (the Grand row summarises it),
    // each group's details another (its subtotal row summarises them).
    Sheet &changed = book.sheetAt(sheetIndex);
    SheetOutline outline = changed.outline();
    outline.summaryBelow = request.summaryBelow;
    if (!hadSubtotals) {
        groupLines(outline, OutlineAxis::Rows, allFirst, allLast);
    }
    for (qint32 i = 0; i < count; ++i) {
        groupLines(outline, OutlineAxis::Rows, detailFirst(i), detailLast(i));
    }
    changed.setOutline(outline);
    if (request.pageBreaks && count > 1) {
        Sheet::PageSetup setup = changed.pageSetup();
        for (qint32 i = 0; i + 1 < count; ++i) {
            const qint32 start = request.summaryBelow ? subtotalRow(i) + 1 : subtotalRow(i + 1);
            if (!setup.rowBreaks.contains(start)) {
                setup.rowBreaks.append(start);
            }
        }
        std::sort(setup.rowBreaks.begin(), setup.rowBreaks.end());
        changed.setPageSetup(setup);
    }
    book.recalcAll();
    return result;
}

} // namespace QindaOffice::Calc
