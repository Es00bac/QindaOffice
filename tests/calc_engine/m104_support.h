// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Shared helpers of the M104 (D-121) engine tests (audit, error rules, defined
// names): an A1 string as a cell, a scratch workbook of two sheets, and the
// error rules found at a cell.

#include "audit.h"
#include "defined_names.h"
#include "error_check.h"
#include "structure.h"
#include "workbook.h"

#include <QtTest>

namespace M104 {

using namespace QindaOffice::Calc;

inline CellAddr at(const char *a1)
{
    const QString text = QString::fromLatin1(a1);
    qint32 letters = 0;
    while (letters < text.size() && text.at(letters).isLetter()) {
        ++letters;
    }
    return {text.mid(letters).toInt() - 1, *colFromName(text.left(letters).toUpper())};
}

inline CellKey key(const char *a1, qint32 sheet = 0)
{
    return CellKey(sheet, at(a1).row, at(a1).col);
}

inline void put(Workbook &wb, const char *a1, const QString &input, qint32 sheet = 0)
{
    QVERIFY(wb.setCellInput(sheet, at(a1), input));
}

inline Workbook book()
{
    Workbook wb;
    wb.addSheet(QStringLiteral("Sheet1"));
    wb.addSheet(QStringLiteral("Other"));
    return wb;
}

inline CellRange range(const char *first, const char *last)
{
    return {at(first), at(last)};
}

inline bool has(const QList<ErrorRule> &rules, ErrorRule rule)
{
    return rules.contains(rule);
}

inline QList<ErrorRule> rulesAt(const Workbook &wb, const char *a1, const ErrorCheckOptions &options = {})
{
    return errorsAt(wb, 0, at(a1), options);
}

} // namespace M104
