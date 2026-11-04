// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Shared by the Analysis ToolPak tests (tst_calc_toolpak.cpp and
// tst_calc_toolpak_tables.cpp, M108, D-125): columns of numbers on a sheet,
// the worksheet function that computes the same quantity, and the readers of
// a tool's output grid.

#include "toolpak.h"

#include "functions/functions.h"
#include "sheet.h"
#include "workbook.h"

#include <QtTest>

#include <cmath>

using namespace QindaOffice::Calc;
using namespace QindaOffice::Calc::ToolPak;

namespace ToolPakTest {

inline CellAddr at(qint32 row, qint32 col)
{
    return {row, col};
}

// Columns of numbers (or text, for a label) at the top-left corner, one list per column.
struct Data {
    Workbook book;
    Data(const QList<QVariantList> &columns)
    {
        book.addSheet(QStringLiteral("S"));
        for (int c = 0; c < columns.size(); ++c) {
            for (int r = 0; r < columns.at(c).size(); ++r) {
                const QVariant &v = columns.at(c).at(r);
                if (!v.isValid()) {
                    continue;
                }
                if (v.typeId() == QMetaType::QString) {
                    book.setCellInput(0, at(r, c), QStringLiteral("'") + v.toString());
                } else {
                    book.setCellValue(0, at(r, c), Value(v.toDouble()));
                }
            }
        }
    }
    // The worksheet function's answer to a formula, for cross-checks.
    double formula(const QString &text)
    {
        book.setCellInput(0, at(60, 20), QStringLiteral("=") + text);
        return toNumber(book.cellValue(0, 60, 20)).value_or(-9999.0);
    }
};

inline QVariantList list(std::initializer_list<double> values)
{
    QVariantList out;
    for (const double v : values) {
        out.append(v);
    }
    return out;
}

inline CellRange col(qint32 column, qint32 from, qint32 to)
{
    return {at(from, column), at(to, column)};
}

inline double cell(const Output &out, int row, int column)
{
    if (row >= out.grid.size() || column >= out.grid.at(row).size()) {
        return -99999.0;
    }
    return toNumber(out.grid.at(row).at(column)).value_or(-99999.0);
}

inline QString label(const Output &out, int row, int column)
{
    if (row >= out.grid.size() || column >= out.grid.at(row).size()) {
        return QStringLiteral("(missing)");
    }
    return toText(out.grid.at(row).at(column));
}

inline bool near(double a, double b, double tolerance = 1e-9)
{
    return std::abs(a - b) <= tolerance * std::max(1.0, std::abs(b));
}

// Student's sleep data (Cushny and Peebles 1905).
inline const QList<QVariantList> kSleep{
    {0.7, -1.6, -0.2, -1.2, -0.1, 3.4, 3.7, 0.8, 0.0, 2.0},
    {1.9, 0.8, 1.1, 0.1, -0.1, 4.4, 5.5, 1.6, 4.6, 3.4},
};

} // namespace ToolPakTest
