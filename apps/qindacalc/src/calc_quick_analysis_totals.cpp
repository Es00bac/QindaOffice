// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_quick_analysis.h"
#include "calc_host.h"
#include "range_math.h"
#include "spreadsheet_item.h"
#include <QUndoStack>
namespace QindaOffice::Apps::QindaCalc {
namespace {
QString range(const Calc::CellRange &value, bool absolute = false)
{
    const auto cell = [absolute](const Calc::CellAddr &at) {
        return (absolute ? QStringLiteral("$") : QString()) + Calc::colName(at.col)
            + (absolute ? QStringLiteral("$") : QString()) + QString::number(at.row + 1);
    };
    return cell(value.topLeft) + QLatin1Char(':') + cell(value.bottomRight);
}
}
QString CalcQuickAnalysis::totals(SpreadsheetDocument *document, const Calc::CellRange &selected, const QString &operation, bool rows)
{
    const int first = rows ? selected.topLeft.row : selected.topLeft.col;
    const int last = rows ? selected.bottomRight.row : selected.bottomRight.col;
    if ((rows ? selected.bottomRight.col : selected.bottomRight.row) >= (rows ? Calc::Sheet::kMaxCols : Calc::Sheet::kMaxRows) - 1)
        return tr("The totals would extend beyond the worksheet.");
    Calc::CellRange target = rows
        ? Calc::CellRange{{first, selected.bottomRight.col + 1}, {last, selected.bottomRight.col + 1}}
        : Calc::CellRange{{selected.bottomRight.row + 1, first}, {selected.bottomRight.row + 1, last}};
    // Preview cells contain frozen values. Destination permission/occupancy
    // still comes from the real source so a cached blank formula/spill does
    // not appear replaceable just because its preview has no AST.
    if (document != m_host->spreadsheetDocument()) {
        const auto &original = m_host->spreadsheetDocument()->workbook()->sheetAt(m_host->spreadsheetDocument()->activeSheet());
        for (const auto &merge : original.merges()) if (Calc::rangesOverlap(merge, target))
            return tr("Choose unmerged cells for the totals.");
        for (auto it = original.cells().cbegin(); it != original.cells().cend(); ++it) {
            const Calc::CellAddr at{qint32(it.key() & 0xffffffffu), qint32(it.key() >> 32)};
            if (target.contains(at) && (!Calc::isBlank(it->value) || !it->formula.isEmpty() || it->hasFormula() || it->isSpilled()))
                return tr("The cells for the totals already contain data.");
        }
    }
    QList<QPair<Calc::CellAddr, QString>> edits;
    for (int line = first; line <= last; ++line) {
        auto source = rows ? Calc::CellRange{{line, selected.topLeft.col}, {line, selected.bottomRight.col}}
                           : Calc::CellRange{{selected.topLeft.row, line}, {selected.bottomRight.row, line}};
        const auto at = rows ? Calc::CellAddr{line, target.topLeft.col} : Calc::CellAddr{target.topLeft.row, line};
        QString formula;
        if (operation == u"percentage") formula = QStringLiteral("=IFERROR(SUM(%1)/SUM(%2),0)").arg(range(source), range(selected, true));
        else if (operation == u"running") {
            source.topLeft = selected.topLeft;
            formula = QStringLiteral("=SUM(%1)").arg(range(source));
        } else formula = QStringLiteral("=%1(%2)").arg(operation.toUpper(), range(source));
        edits.append({at, formula});
    }
    const int undo = document->undoStack()->index();
    QString error;
    if (!document->applyInputsToEmptyRange(edits, target,
        operation == u"percentage" ? QStringLiteral("0.00%") : QString(), tr("Quick Analysis Totals"), &error)) return error;
    return document->undoStack()->index() == undo ? tr("The totals could not be added.") : QString();
}
QString CalcQuickAnalysis::sparkline(SpreadsheetDocument *document, const Calc::CellRange &selected, int type)
{
    if (selected.bottomRight.col >= Calc::Sheet::kMaxCols - 1) return tr("The sparklines would extend beyond the worksheet.");
    const Calc::CellRange target{{selected.topLeft.row, selected.bottomRight.col + 1},
                                 {selected.bottomRight.row, selected.bottomRight.col + 1}};
    const auto &sheet = m_host->spreadsheetDocument()->workbook()->sheetAt(m_host->spreadsheetDocument()->activeSheet());
    for (const auto &merge : sheet.merges()) if (Calc::rangesOverlap(merge, target))
        return tr("Choose unmerged cells for the sparklines.");
    for (const auto &group : sheet.sparklineGroups()) for (const auto &line : group.sparklines)
        if (target.contains(line.location)) return tr("The destination already contains sparklines.");
    for (auto it = sheet.cells().cbegin(); it != sheet.cells().cend(); ++it) {
        const Calc::CellAddr at{qint32(it.key() & 0xffffffffu), qint32(it.key() >> 32)};
        if (target.contains(at) && (!Calc::isBlank(it->value) || it->hasFormula() || it->isSpilled()))
            return tr("The destination already contains data.");
    }
    const int undo = document->undoStack()->index();
    QString error;
    const auto lines = Calc::sparklinesFor(*document->workbook(), document->activeSheet(), range(selected), range(target), &error);
    if (!lines) return error;
    auto group = Calc::defaultSparklineGroup(Calc::SparklineGroup::Type(qBound(0, type, 2)));
    group.sparklines = *lines;
    if (!document->appendSparklinesToEmptyRange(target, group, &error)) return error;
    return document->undoStack()->index() == undo ? tr("The sparklines could not be added.") : QString();
}
}
