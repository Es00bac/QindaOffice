// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Internal to calc_engine: evaluating a filter's criteria over a sheet's rows
// (filter_eval.cpp), shared by applying a filter and by the dropdown's lists
// (filter_apply.cpp, filter_items.cpp). Public entry points: filter_apply.h.

#include "filter_apply.h"
#include "number_format.h"

#include <QHash>
#include <QSet>
#include <QVector>

namespace QindaOffice::Calc {

// Reads a view's body one column at a time, caching what a column needs:
// display texts (number formats compile once per style) and values.
class FilterEvaluator {
public:
    FilterEvaluator(const Workbook &book, qint32 sheet, const FilterView &view, const QDate &today);

    // The body rows that pass the criteria of every column but `skipColumn`,
    // one flag per body row (index 0 is the first body row). Columns are
    // applied left to right; the statistical filters measure what is left.
    [[nodiscard]] QVector<bool> run(const QMap<qint32, FilterColumn> &criteria, qint32 skipColumn = -1) const;

    // Whether the cell at (row, column) passes one column's criterion, with
    // the statistics prepared from `alive` rows (see run).
    struct Prepared {
        FilterColumn column;
        QSet<QString> values;       // Values: lower-cased texts
        double cutoff = 0.0;        // Top10: the value a row must reach
        bool cutoffValid = false;
        double average = 0.0;       // aboveAverage / belowAverage
        bool averageValid = false;
    };
    [[nodiscard]] Prepared prepare(const FilterColumn &column, qint32 absoluteColumn, const QVector<bool> &alive) const;
    [[nodiscard]] bool passes(const Prepared &prepared, qint32 row, qint32 absoluteColumn) const;

    [[nodiscard]] QString text(qint32 row, qint32 column) const;
    [[nodiscard]] Value value(qint32 row, qint32 column) const;
    [[nodiscard]] qint32 firstRow() const { return m_view.firstBodyRow(); }
    [[nodiscard]] qint32 bodyRows() const { return m_view.hasBody() ? m_view.lastBodyRow() - m_view.firstBodyRow() + 1 : 0; }

private:
    const Workbook &m_book;
    qint32 m_sheet;
    FilterView m_view;
    QDate m_today;
    mutable QHash<qint32, NumberFormat> m_formats; // by style id
};

// One <customFilter> against a cell: `value` is the cell's value, `text` its
// display text. Numbers compare as numbers when the criterion is a number
// (a text cell is "not equal" to it and nothing else); otherwise text
// compares without regard to case, = and <> with Excel's wildcards.
[[nodiscard]] bool customPasses(const FilterCustom &custom, const Value &value, const QString &text);

} // namespace QindaOffice::Calc
