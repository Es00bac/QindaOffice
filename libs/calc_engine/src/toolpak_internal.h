// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Internal to calc_engine's Analysis ToolPak (toolpak.h, M108, D-125): the
// input readers, the statistics the tools share and the helpers that lay a
// table out. Each tool is a function of one of the toolpak_*.cpp files.

#include "toolpak.h"

#include <QMap>
#include <QPair>
#include <QVector>

#include <cmath>

namespace QindaOffice::Calc::ToolPak::Detail {

// One input variable: a column (or a row) of the input range.
struct Series {
    QString label;            // the header cell, or "Column 1" / "Row 1" …
    QVector<double> values;   // blank cells skipped
};

struct Block {
    QList<Series> series;
    QString error;
};

// The input range as variables, by columns (rows), labels from the first row
// (column). A text cell where a number is expected is Excel's "Input range
// contains non-numeric data"; blanks are left out.
[[nodiscard]] Block readSeries(const Workbook &book, qint32 sheet, const CellRange &range, bool byRows, bool labels);
// The same, but every variable must be as long as the first (the tools that
// pair observations); `rectangular` set when they are.
[[nodiscard]] Block readPaired(const Workbook &book, qint32 sheet, const CellRange &range, bool byRows, bool labels);

// ---- statistics ----
[[nodiscard]] double sum(const QVector<double> &x);
[[nodiscard]] double mean(const QVector<double> &x);
[[nodiscard]] double sumSquares(const QVector<double> &x);                    // about the mean
[[nodiscard]] double variance(const QVector<double> &x);                      // sample (n-1)
[[nodiscard]] double covariance(const QVector<double> &x, const QVector<double> &y, bool population);
[[nodiscard]] double correlation(const QVector<double> &x, const QVector<double> &y);
[[nodiscard]] double median(QVector<double> x);
// P(T > t), the right tail, and the two-tail P(|T| > |t|); the quantiles.
[[nodiscard]] double studentRight(double t, double df);
[[nodiscard]] double studentCritical(double probabilityInTail, double df);     // T.INV.RT-like: t with that probability to its right
[[nodiscard]] double fRight(double f, double df1, double df2);
[[nodiscard]] double fLeft(double f, double df1, double df2);
[[nodiscard]] double fCriticalRight(double alpha, double df1, double df2);
[[nodiscard]] double fCriticalLeft(double alpha, double df1, double df2);
[[nodiscard]] double normalRight(double z);
[[nodiscard]] double normalCritical(double probabilityInTail);

// ---- table cells ----
inline Value num(double x) { return Value(x); }
inline Value text(const QString &s) { return Value(s); }
inline Value blank() { return Value(); }
inline Value notAvailable() { return Value(Err::NA); }
inline Value divZero() { return Value(Err::Div0); }
using Row = QList<Value>;
// Appends `row`, padded with blanks to `width` when given.
void append(QList<Row> *grid, const Row &row, int width = 0);
// A table written next to the first one starts `gap` columns past it.
[[nodiscard]] QList<Row> sideBySide(const QList<Row> &left, const QList<Row> &right, int gap = 1);

// Variable names Excel gives unlabelled input: "Column 1" … or "Row 1" ….
[[nodiscard]] QString defaultName(bool byRows, int index);

// Each tool.
Output runAnova(Tool tool, const Workbook &book, qint32 sheet, const Params &p);
Output runSummary(Tool tool, const Workbook &book, qint32 sheet, const Params &p);
Output runSeries(Tool tool, const Workbook &book, qint32 sheet, const Params &p);
Output runRegression(const Workbook &book, qint32 sheet, const Params &p);
Output runTests(Tool tool, const Workbook &book, qint32 sheet, const Params &p);
Output runRandom(const Workbook &book, qint32 sheet, const Params &p);

} // namespace QindaOffice::Calc::ToolPak::Detail
