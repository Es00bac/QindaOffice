// SPDX-License-Identifier: GPL-3.0-or-later
// SpreadsheetDocument's chart commands (M105, D-122): change a chart through
// office_chart's edit operations, move and resize it on the sheet, delete it,
// and Move Chart between a worksheet and a chart sheet of its own. Each is
// one undo step like every other document mutation (snapshot, push, dirty,
// notify): charts ride the workbook snapshot as shared DrawingML trees, so
// the step costs a pointer per chart.

#include "spreadsheet_document.h"

#include "calc_undo.h"
#include "chart_data.h"
#include "chart_doc.h"
#include "structure.h"
#include "workbook.h"

namespace QindaOffice::Apps::QindaCalc {

namespace CalcEng = QindaOffice::Calc;

bool SpreadsheetDocument::editChart(int index, const QString &undoText, const std::function<bool(QindaOffice::Chart::Doc &)> &edit)
{
    if (index < 0 || index >= m_workbook.charts.size()) {
        return false;
    }
    const CalcEng::ChartSpec &shown = m_workbook.charts.at(index);
    if (shown.sheet >= 0 && shown.sheet < m_workbook.sheetCount()
        && m_workbook.sheetAt(shown.sheet).protection().isProtected() && m_workbook.sheetAt(shown.sheet).protection().objects) {
        emit editRefused(tr("“%1” is protected: you cannot change its charts there. Unprotect the sheet (Review ▸ Unprotect Sheet) first.")
                             .arg(m_workbook.sheetName(shown.sheet)));
        return false;
    }
    const Ooxml::XmlElementPtr tree = CalcEng::chartTree(shown, m_workbook);
    if (!tree) {
        return false;
    }
    QindaOffice::Chart::Doc doc(*tree);
    if (!edit(doc)) {
        return false;
    }
    const WorkbookSnapshot before = takeSnapshot(m_workbook, m_activeSheet);
    // AGENT-GUARD: the chart is fetched with the non-const operator[] AFTER the
    // snapshot — it shares the list (QList is copy-on-write), and a reference
    // taken before would write through to the "before" state and make Undo a
    // no-op for this edit.
    CalcEng::setChartTree(m_workbook.charts[index], doc.tree());
    pushUndo(before, undoText);
    setDirty(true);
    return true;
}

bool SpreadsheetDocument::setChartGeometry(int index, int row, int col, int offsetX, int offsetY, int widthPx, int heightPx)
{
    if (index < 0 || index >= m_workbook.charts.size()) {
        return false;
    }
    const CalcEng::ChartSpec &shown = m_workbook.charts.at(index);
    row = qBound(0, row, int(CalcEng::Sheet::kMaxRows) - 1);
    col = qBound(0, col, int(CalcEng::Sheet::kMaxCols) - 1);
    widthPx = qBound(60, widthPx, 4000);
    heightPx = qBound(40, heightPx, 4000);
    offsetX = qMax(0, offsetX);
    offsetY = qMax(0, offsetY);
    if (shown.anchorRow == row && shown.anchorCol == col && shown.offsetX == offsetX && shown.offsetY == offsetY && shown.widthPx == widthPx
        && shown.heightPx == heightPx) {
        return false;
    }
    if (shown.sheet >= 0 && shown.sheet < m_workbook.sheetCount() && m_workbook.sheetAt(shown.sheet).protection().isProtected()
        && m_workbook.sheetAt(shown.sheet).protection().objects) {
        emit editRefused(tr("“%1” is protected: you cannot move or resize its charts there.").arg(m_workbook.sheetName(shown.sheet)));
        return false;
    }
    const bool moved = shown.anchorRow != row || shown.anchorCol != col || shown.offsetX != offsetX || shown.offsetY != offsetY;
    const WorkbookSnapshot before = takeSnapshot(m_workbook, m_activeSheet);
    CalcEng::ChartSpec &chart = m_workbook.charts[index]; // after the snapshot: see editChart
    chart.anchorRow = row;
    chart.anchorCol = col;
    chart.offsetX = offsetX;
    chart.offsetY = offsetY;
    chart.widthPx = widthPx;
    chart.heightPx = heightPx;
    chart.geometryEdited = true;
    pushUndo(before, moved ? tr("Move chart") : tr("Resize chart"));
    setDirty(true);
    return true;
}

bool SpreadsheetDocument::deleteChart(int index)
{
    if (index < 0 || index >= m_workbook.charts.size()) {
        return false;
    }
    const CalcEng::ChartSpec &chart = m_workbook.charts.at(index);
    if (chart.sheet >= 0 && chart.sheet < m_workbook.sheetCount() && m_workbook.sheetAt(chart.sheet).isChartSheet()) {
        emit editRefused(tr("A chart sheet holds its chart: delete the sheet instead."));
        return false;
    }
    if (chart.sheet >= 0 && chart.sheet < m_workbook.sheetCount() && m_workbook.sheetAt(chart.sheet).protection().isProtected()
        && m_workbook.sheetAt(chart.sheet).protection().objects) {
        emit editRefused(tr("“%1” is protected: you cannot delete its charts there.").arg(m_workbook.sheetName(chart.sheet)));
        return false;
    }
    const WorkbookSnapshot before = takeSnapshot(m_workbook, m_activeSheet);
    m_workbook.charts.removeAt(index);
    pushUndo(before, tr("Delete chart"));
    setDirty(true);
    return true;
}

QString SpreadsheetDocument::sheetNameProblem(const QString &name) const
{
    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty()) {
        return tr("Give the sheet a name.");
    }
    if (trimmed.size() > 31) {
        return tr("A sheet name is at most 31 characters.");
    }
    for (const QChar c : QStringView(u"[]:*?/\\")) {
        if (trimmed.contains(c)) {
            return tr("A sheet name cannot contain %1.").arg(c);
        }
    }
    if (m_workbook.sheetIndex(trimmed) >= 0) {
        return tr("A sheet called “%1” already exists.").arg(trimmed);
    }
    return {};
}

bool SpreadsheetDocument::moveChart(int index, bool toNewChartSheet, const QString &name, qint32 targetSheet)
{
    if (index < 0 || index >= m_workbook.charts.size() || refuseStructureChange()) {
        return false;
    }
    const qint32 from = m_workbook.charts.at(index).sheet;
    const bool onChartSheet = from >= 0 && from < m_workbook.sheetCount() && m_workbook.sheetAt(from).isChartSheet();
    if (toNewChartSheet) {
        if (onChartSheet || !sheetNameProblem(name).isEmpty()) {
            return false;
        }
    } else if (targetSheet < 0 || targetSheet >= m_workbook.sheetCount() || m_workbook.sheetAt(targetSheet).isChartSheet()
               || (!onChartSheet && targetSheet == from)) {
        return false;
    }
    const WorkbookSnapshot before = takeSnapshot(m_workbook, m_activeSheet);
    if (toNewChartSheet) {
        m_workbook.addSheet(name.trimmed());
        const qint32 created = m_workbook.sheetCount() - 1;
        m_workbook.sheetAt(created).setChartSheet(true);
        CalcEng::ChartSpec &chart = m_workbook.charts[index];
        chart.sheet = created;
        chart.anchorRow = 0;
        chart.anchorCol = 0;
        chart.geometryEdited = false;
        m_activeSheet = created;
        m_workbook.setActiveTab(created);
    } else if (!onChartSheet) {
        // Worksheet to worksheet: the chart keeps its place on the sheet it lands on.
        CalcEng::ChartSpec &chart = m_workbook.charts[index];
        chart.sheet = targetSheet;
        chart.geometryEdited = true;
        m_activeSheet = targetSheet;
        m_workbook.setActiveTab(targetSheet);
    } else {
        CalcEng::ChartSpec &chart = m_workbook.charts[index];
        chart.sheet = targetSheet;
        chart.anchorRow = 0;
        chart.anchorCol = 0;
        chart.widthPx = 480;
        chart.heightPx = 288;
        chart.geometryEdited = true;
        // The chart sheet goes: removeSheet drops charts on it (this one has
        // left) and renumbers the sheets after it; the worksheet the chart
        // landed on becomes the active one.
        CalcEng::removeSheet(m_workbook, from);
        m_activeSheet = targetSheet > from ? targetSheet - 1 : targetSheet;
        m_workbook.setActiveTab(m_activeSheet);
    }
    pushUndo(before, tr("Move chart"));
    setDirty(true);
    return true;
}

} // namespace QindaOffice::Apps::QindaCalc
