// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Shared by the AutoFilter engine tests (tst_calc_filter.cpp and
// tst_calc_filter_state.cpp, M108, D-125): a one-sheet workbook with a
// Region and Amount list under an active filter, and readers of what stays
// visible.

#include "filter_apply.h"
#include "filter_dates.h"
#include "filter_text.h"
#include "structure.h"

#include "functions/functions.h"
#include "sheet.h"
#include "workbook.h"

#include <QtTest>

using namespace QindaOffice::Calc;


using namespace QindaOffice::Calc;

namespace FilterTest {

inline const QDate kToday(2026, 11, 3); // a Tuesday

inline CellAddr at(qint32 row, qint32 col)
{
    return {row, col};
}

inline void put(Workbook &book, qint32 row, qint32 col, const QString &input)
{
    book.setCellInput(0, at(row, col), input);
}

// The data rows (1-based sheet rows are +1) the filter leaves visible.
inline QList<qint32> shown(const Workbook &book, qint32 first, qint32 last)
{
    QList<qint32> rows;
    const QSet<qint32> hidden = book.sheetAt(0).filteredOutRows();
    for (qint32 r = first; r <= last; ++r) {
        if (!hidden.contains(r)) {
            rows.append(r);
        }
    }
    return rows;
}

// A one-sheet book: A Region, B Amount; rows 1..8 hold the data.
struct Fixture {
    Workbook book;
    Sheet *sheet = nullptr;
    Fixture()
    {
        sheet = &book.addSheet(QStringLiteral("S"));
        put(book, 0, 0, QStringLiteral("Region"));
        put(book, 0, 1, QStringLiteral("Amount"));
        const QStringList regions{QStringLiteral("East"), QStringLiteral("West"), QStringLiteral("East"), QStringLiteral("North"),
                                  QStringLiteral("west"), QStringLiteral("South"), QStringLiteral(""), QStringLiteral("East")};
        const QList<double> amounts{10, 25, 40, 25, 60, 5, 90, 40};
        for (int i = 0; i < regions.size(); ++i) {
            if (!regions.at(i).isEmpty()) {
                put(book, i + 1, 0, regions.at(i));
            }
            put(book, i + 1, 1, QString::number(amounts.at(i)));
        }
        AutoFilter filter;
        filter.range = {at(0, 0), at(8, 1)};
        filter.active = true;
        sheet->setAutoFilter(filter);
    }
    void set(qint32 col, const FilterColumn &criterion)
    {
        AutoFilter filter = sheet->autoFilter();
        filter.columns.insert(col, criterion);
        sheet->setAutoFilter(filter);
        applyFilters(book, 0, kToday);
    }
    void clear()
    {
        AutoFilter filter = sheet->autoFilter();
        filter.columns.clear();
        sheet->setAutoFilter(filter);
        applyFilters(book, 0, kToday);
    }
};

inline double serial(int y, int m, int d)
{
    return serialFromDate(QDate(y, m, d));
}

} // namespace FilterTest
