// SPDX-License-Identifier: GPL-3.0-or-later
// How Evaluate Formula shows values and worked-out arguments (eval_steps.h,
// M104, D-121): numbers as typed, text in quotes, TRUE / FALSE, errors, an array as
// {1,2;3,4} cut after a few dozen cells.

#include "eval_steps.h"
#include "eval_steps_internal.h"

#include "eval_lambda.h"
#include "sheet.h"

#include <functional>

namespace QindaOffice::Calc {

namespace {

constexpr qsizetype kMaxShownCells = 64;

QString valueText(const Value &value, bool inArray)
{
    if (const auto *number = std::get_if<double>(&value)) {
        return QString::number(*number, 'g', 15);
    }
    if (const auto *text = std::get_if<QString>(&value)) {
        return QLatin1Char('"') + QString(*text).replace(QLatin1Char('"'), QStringLiteral("\"\"")) + QLatin1Char('"');
    }
    if (const auto *flag = std::get_if<bool>(&value)) {
        return *flag ? QStringLiteral("TRUE") : QStringLiteral("FALSE");
    }
    if (const auto *err = std::get_if<Err>(&value)) {
        return errText(*err);
    }
    return inArray ? QStringLiteral("\"\"") : QStringLiteral("0"); // an empty cell
}

QString arrayText(qint32 rows, qint32 cols, const std::function<Value(qint32, qint32)> &at)
{
    QString out = QStringLiteral("{");
    qsizetype shown = 0;
    for (qint32 r = 0; r < rows; ++r) {
        for (qint32 c = 0; c < cols; ++c) {
            if (shown++ >= kMaxShownCells) {
                return out + QStringLiteral("…}");
            }
            if (c > 0) {
                out += QLatin1Char(',');
            }
            out += valueText(at(r, c), true);
        }
        if (r + 1 < rows) {
            out += QLatin1Char(';');
        }
    }
    return out + QLatin1Char('}');
}

} // namespace

namespace Steps {

QString argText(const Arg &arg, const Workbook &book)
{
    if (const auto *value = std::get_if<Value>(&arg)) {
        return valueText(*value, false);
    }
    if (const auto *view = std::get_if<RangeView>(&arg)) {
        if (!view->isValid()) {
            return errText(Err::Ref);
        }
        if (view->isUnion()) {
            return QStringLiteral("(") + QString::number(view->areaCount()) + QStringLiteral(" areas)");
        }
        if (view->range.cellCount() == 1) {
            return valueText(book.cellValue(view->sheet, view->range.topLeft.row, view->range.topLeft.col), false);
        }
        const CellRange &range = view->range;
        const qint32 rows = range.bottomRight.row - range.topLeft.row + 1;
        const qint32 cols = range.bottomRight.col - range.topLeft.col + 1;
        return arrayText(rows, cols, [&](qint32 r, qint32 c) {
            return book.cellValue(view->sheet, range.topLeft.row + r, range.topLeft.col + c);
        });
    }
    if (const auto *array = std::get_if<ArrayValue>(&arg)) {
        if (array->isSingleCell()) {
            return valueText(array->cells.first(), false);
        }
        return arrayText(array->rows, array->cols, [&](qint32 r, qint32 c) { return array->cells.value(r * array->cols + c); });
    }
    return valueText(lambdaAsValue(std::get<LambdaValue>(arg)), false);
}

// The one value an argument holds; false when it holds several.
bool oneValue(const Arg &arg, const Workbook &book, Value *out)
{
    if (const auto *value = std::get_if<Value>(&arg)) {
        *out = *value;
        return true;
    }
    if (const auto *view = std::get_if<RangeView>(&arg)) {
        if (!view->isValid() || view->range.cellCount() != 1 || view->isUnion()) {
            return false;
        }
        *out = book.cellValue(view->sheet, view->range.topLeft.row, view->range.topLeft.col);
        return true;
    }
    if (const auto *array = std::get_if<ArrayValue>(&arg); array != nullptr && array->isSingleCell()) {
        *out = array->cells.first();
        return true;
    }
    return false;
}

// The first element of what a formula's evaluation gave: the cell's value.
Value firstValue(const Arg &arg, const Workbook &book)
{
    Value out;
    if (oneValue(arg, book, &out)) {
        return out;
    }
    if (const auto *view = std::get_if<RangeView>(&arg); view != nullptr && view->isValid() && !view->isUnion()) {
        return book.cellValue(view->sheet, view->range.topLeft.row, view->range.topLeft.col);
    }
    if (const auto *array = std::get_if<ArrayValue>(&arg); array != nullptr && !array->cells.isEmpty()) {
        return array->cells.first();
    }
    if (const auto *fn = std::get_if<LambdaValue>(&arg)) {
        return lambdaAsValue(*fn);
    }
    return Err::Value;
}

} // namespace Steps

QString evaluationText(const Value &value)
{
    return valueText(value, false);
}

QString evaluationText(const Arg &arg, const Workbook &book)
{
    return Steps::argText(arg, book);
}

} // namespace QindaOffice::Calc
