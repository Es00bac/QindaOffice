// SPDX-License-Identifier: GPL-3.0-or-later
#include "spreadsheet_document.h"
#include "calc_edit_plan.h"
#include "range_math.h"
#include "style_edit.h"
#include "table_edit.h"
namespace QindaOffice::Apps::QindaCalc {
bool SpreadsheetDocument::applyInputsToEmptyRange(const QList<QPair<CalcEng::CellAddr, QString>> &edits,
    const CalcEng::CellRange &target, const QString &numberFormat, const QString &undoText, QString *error)
{
    if (edits.isEmpty()) return true;
    WorkbookEditPlan plan;
    for (const auto index : editingSheets()) {
        plan.access.append({index, target});
        plan.checks.append([index, target, edits, numberFormat](const CalcEng::Workbook &book) {
            if (const auto error = cellWriteRefusal(book, index, target); !error.isEmpty()) return error;
            const auto &sheet = book.sheetAt(index);
            for (const auto &[at, input] : edits) {
                Q_UNUSED(input);
                if (!target.contains(at)) return tr("The calculated cells extend beyond their destination.");
            }
            for (const auto &merge : sheet.merges()) if (CalcEng::rangesOverlap(merge, target))
                return tr("Choose unmerged cells for the totals.");
            for (auto it = sheet.cells().cbegin(); it != sheet.cells().cend(); ++it) {
                const CalcEng::CellAddr at{qint32(it.key() & 0xffffffffu), qint32(it.key() >> 32)};
                if (target.contains(at) && (!CalcEng::isBlank(it->value) || !it->formula.isEmpty() || it->hasFormula() || it->isSpilled()))
                    return tr("The cells for the totals already contain data. Clear them or choose a different selection.");
            }
            if (numberFormat.isEmpty()) return QString();
            const auto refusal = protectedActionRefusal(book, index, sheet.protection().formatCells, tr("format cells"));
            return refusal.isEmpty() ? formatExpansionRefusal(book, index, {target}) : refusal;
        });
        plan.writes.append([index, edits, target, numberFormat](CalcEng::Workbook &book) {
            for (const auto &[at, input] : edits) CalcEng::setTableAwareInput(book, index, at, input);
            if (!numberFormat.isEmpty()) {
                StylePatch format; format.numberFormat = numberFormat;
                CalcEng::editStyles(book, index, target, CalcEng::LineKind::Cells,
                    [&format](CalcEng::CellStyle *style, qint32, qint32) { applyStylePatch(style, format); });
            }
            return true;
        });
    }
    return commitEditPlan(plan, undoText, error);
}
bool SpreadsheetDocument::appendSparklinesToEmptyRange(const CalcEng::CellRange &target,
    const CalcEng::SparklineGroup &group, QString *error)
{
    const auto index = m_activeSheet;
    WorkbookEditPlan plan;
    plan.access.append({index, target});
    plan.checks.append([index, target, group](const CalcEng::Workbook &book) {
        if (const auto error = cellWriteRefusal(book, index, target); !error.isEmpty()) return error;
        const auto &sheet = book.sheetAt(index);
        if (const auto error = protectedActionRefusal(book, index, sheet.protection().objects, tr("change sparklines")); !error.isEmpty()) return error;
        for (const auto &line : group.sparklines) if (!target.contains(line.location)) return tr("A sparkline extends beyond its destination.");
        for (const auto &merge : sheet.merges()) if (CalcEng::rangesOverlap(merge, target)) return tr("Choose unmerged cells for the sparklines.");
        for (const auto &existing : sheet.sparklineGroups()) for (const auto &line : existing.sparklines)
            if (target.contains(line.location)) return tr("The destination already contains sparklines.");
        for (auto it = sheet.cells().cbegin(); it != sheet.cells().cend(); ++it) {
            const CalcEng::CellAddr at{qint32(it.key() & 0xffffffffu), qint32(it.key() >> 32)};
            if (target.contains(at) && (!CalcEng::isBlank(it->value) || !it->formula.isEmpty() || it->hasFormula() || it->isSpilled()))
                return tr("The destination already contains data.");
        }
        return QString();
    });
    plan.writes.append([index, group](CalcEng::Workbook &book) {
        auto groups = book.sheetAt(index).sparklineGroups(); groups.append(group);
        book.sheetAt(index).setSparklineGroups(groups);
        return true;
    });
    return commitEditPlan(plan, tr("Quick Analysis Sparklines"), error);
}

}
