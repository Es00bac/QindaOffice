// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "value.h"
#include <QList>
#include <QString>
#include <functional>
namespace QindaOffice::Calc
{
class Workbook;
}
namespace QindaOffice::Apps::QindaCalc
{
// AGENT-CONTRACT: GUI-thread, short-lived plans owned by SpreadsheetDocument.
// Checks may prepare detached data but cannot mutate the workbook or evaluate
// user functions. Writes cannot refuse and run after all checks/permissions.
// Capture values/indices, never borrowed workbook references across prompts.
struct WorkbookEditPlan {
    struct Access {
        qint32 sheet;
        QindaOffice::Calc::CellRange area;
    };
    // Structural writes need one final dependency rebuild after all positions move.
    bool reindex = false;
    QList<Access> access;
    QList<std::function<QString(const QindaOffice::Calc::Workbook &)>> checks;
    QList<std::function<bool(QindaOffice::Calc::Workbook &)>> writes; // true if changed
    // Data validation may evaluate a formula. Run after all static checks and
    // permissions, before any write; false means it already reported refusal.
    std::function<bool()> validate;
};
[[nodiscard]] QString cellWriteRefusal(const QindaOffice::Calc::Workbook &, qint32 sheet,
                                       const QindaOffice::Calc::CellRange &,
                                       const QList<QindaOffice::Calc::CellRange> &clearing = {});
[[nodiscard]] QString formatExpansionRefusal(const QindaOffice::Calc::Workbook &, qint32 sheet,
                                             const QList<QindaOffice::Calc::CellRange> &);
[[nodiscard]] QString protectedActionRefusal(const QindaOffice::Calc::Workbook &, qint32 sheet, bool actionLocked,
                                             const QString &action);
} // namespace QindaOffice::Apps::QindaCalc
