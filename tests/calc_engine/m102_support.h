// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Shared helpers of the M102 (D-118) engine tests: type a formula into a
// scratch cell the way the formula bar does (a dynamic-array formula, so an
// array result spills) and compare what lands in the sheet with a
// hand-worked expectation written as text.
//
// An expectation is one value ("12", "abc", "TRUE", "#N/A") or a grid:
// ',' between columns, ';' between rows ("1,2;3,4"). Text that reads as a
// number is a number; write text digits as "'12". The grid check also
// requires the cell after the last row and column to be empty, so a spill
// that came out bigger than expected fails.

#include "workbook.h"

#include <QtTest>

#include <cmath>

namespace M102 {

using namespace QindaOffice::Calc;

constexpr qint32 kRow = 300; // the scratch anchor, far below the data blocks
constexpr qint32 kCol = 30;

inline Value parseCell(const QString &raw)
{
    const QString text = raw.trimmed();
    if (text == QLatin1String("TRUE") || text == QLatin1String("FALSE")) {
        return text == QLatin1String("TRUE");
    }
    if (text.startsWith(QLatin1Char('#'))) {
        return errFromExport(text);
    }
    if (text.startsWith(QLatin1Char('\''))) {
        return text.mid(1);
    }
    if (text == QLatin1String("<blank>")) {
        return Value();
    }
    bool ok = false;
    const double number = text.toDouble(&ok);
    return ok ? Value(number) : Value(text);
}

inline bool sameValue(const Value &got, const Value &want)
{
    if (isNumber(got) && isNumber(want)) {
        const double a = std::get<double>(got);
        const double b = std::get<double>(want);
        return std::abs(a - b) <= std::max(1e-9, std::abs(b) * 1e-9);
    }
    if (isBlank(got) && isNumber(want)) {
        return std::get<double>(want) == 0.0; // a blank element spills as 0
    }
    return got == want;
}

inline QString show(const Value &value)
{
    if (isBlank(value)) {
        return QStringLiteral("<blank>");
    }
    if (isText(value)) {
        return QLatin1Char('"') + std::get<QString>(value) + QLatin1Char('"');
    }
    if (isBool(value)) {
        return std::get<bool>(value) ? QStringLiteral("TRUE") : QStringLiteral("FALSE");
    }
    return toText(value);
}

// Types `=formula` at the scratch anchor and returns the anchor's value.
inline Value eval(Workbook &book, const QString &formula, qint32 sheet = 0)
{
    const CellAddr at{kRow, kCol};
    book.setCellInput(sheet, at, QLatin1Char('=') + formula);
    return book.cellValue(sheet, at.row, at.col);
}

// The cells of the spill (or just the anchor) as the expectation's text.
inline QString actualGrid(const Workbook &book, qint32 rows, qint32 cols, qint32 sheet = 0)
{
    QStringList lines;
    for (qint32 r = 0; r < rows; ++r) {
        QStringList cells;
        for (qint32 c = 0; c < cols; ++c) {
            cells.append(show(book.cellValue(sheet, kRow + r, kCol + c)));
        }
        lines.append(cells.join(QLatin1Char(',')));
    }
    return lines.join(QLatin1Char(';'));
}

// Checks `formula` against `expected` (see the file comment). Returns false
// (after reporting) on a mismatch.
inline bool check(Workbook &book, const QString &formula, const QString &expected, qint32 sheet = 0)
{
    const QStringList rows = expected.split(QLatin1Char(';'));
    QList<QList<Value>> want;
    for (const QString &row : rows) {
        QList<Value> cells;
        for (const QString &cell : row.split(QLatin1Char(','))) {
            cells.append(parseCell(cell));
        }
        want.append(cells);
    }
    (void)eval(book, formula, sheet);
    const qint32 height = qint32(want.size());
    const qint32 width = qint32(want.first().size());
    bool ok = true;
    for (qint32 r = 0; r < height && ok; ++r) {
        for (qint32 c = 0; c < width; ++c) {
            if (!sameValue(book.cellValue(sheet, kRow + r, kCol + c), want.at(r).at(c))) {
                ok = false;
                break;
            }
        }
    }
    // Nothing spills past the expected block.
    for (qint32 c = 0; c <= width && ok; ++c) {
        ok = isBlank(book.cellValue(sheet, kRow + height, kCol + c));
    }
    for (qint32 r = 0; r <= height && ok; ++r) {
        ok = isBlank(book.cellValue(sheet, kRow + r, kCol + width));
    }
    if (!ok) {
        qWarning("=%s\n  expected: %s\n  got:      %s", qPrintable(formula), qPrintable(expected),
                 qPrintable(actualGrid(book, height + 1, width + 1, sheet)));
    }
    return ok;
}

// A workbook with one sheet and a 3x3 block of numbers in A1:C3 (1..9) and
// a text column in E1:E3.
inline void fillBlock(Workbook &book)
{
    book.addSheet(QStringLiteral("Sheet1"));
    for (qint32 r = 0; r < 3; ++r) {
        for (qint32 c = 0; c < 3; ++c) {
            book.setCellValue(0, {r, c}, double(r * 3 + c + 1));
        }
    }
    book.setCellValue(0, {0, 4}, QStringLiteral("ant"));
    book.setCellValue(0, {1, 4}, QStringLiteral("bee"));
    book.setCellValue(0, {2, 4}, QStringLiteral("cat"));
}

} // namespace M102

#define M102_CHECK(book, formula, expected) QVERIFY(M102::check(book, QStringLiteral(formula), QStringLiteral(expected)))
