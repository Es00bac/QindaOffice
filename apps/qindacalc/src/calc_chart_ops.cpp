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
#include "drawing_geometry.h"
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
    if (shown.locked && shown.sheet >= 0 && shown.sheet < m_workbook.sheetCount()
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
    if (shown.sheet < 0 || shown.sheet >= m_workbook.sheetCount()) return false;
    const auto &sheet = m_workbook.sheetAt(shown.sheet);
    const auto filtered = sheet.filteredOutRows();
    const QRectF frame(CalcEng::imageAxisPosition(sheet, col, false, filtered) + offsetX,
                       CalcEng::imageAxisPosition(sheet, row, true, filtered) + offsetY, widthPx, heightPx);
    return setChartFrame(index, frame);
}

bool SpreadsheetDocument::setChartFrame(int index, const QRectF &frame)
{
    if (index < 0 || index >= m_workbook.charts.size()) return false;
    const auto &shown = m_workbook.charts.at(index);
    if (shown.sheet < 0 || shown.sheet >= m_workbook.sheetCount() || frame.width() < 60 || frame.height() < 40
        || frame.width() > 4000 || frame.height() > 4000) return false;
    const auto &sheet = m_workbook.sheetAt(shown.sheet);
    const auto filtered = sheet.filteredOutRows();
    const QRectF previous = CalcEng::drawingFrame(shown, sheet, {}, filtered);
    CalcEng::ChartSpec changed = shown;
    if (previous == frame || !CalcEng::setDrawingFrame(changed, sheet, frame, filtered)) return false;
    if (shown.locked && shown.sheet >= 0 && shown.sheet < m_workbook.sheetCount() && m_workbook.sheetAt(shown.sheet).protection().isProtected()
        && m_workbook.sheetAt(shown.sheet).protection().objects) {
        emit editRefused(tr("“%1” is protected: you cannot move or resize its charts there.").arg(m_workbook.sheetName(shown.sheet)));
        return false;
    }
    const bool moved = previous.topLeft() != frame.topLeft();
    const WorkbookSnapshot before = takeSnapshot(m_workbook, m_activeSheet);
    CalcEng::ChartSpec &chart = m_workbook.charts[index]; // after the snapshot: see editChart
    chart = changed;
    chart.geometryEdited = true;
    pushUndo(before, moved ? tr("Move chart") : tr("Resize chart"));
    setDirty(true);
    return true;
}

bool SpreadsheetDocument::setChartPlacement(int index, const QVariantMap &options)
{
    if (index < 0 || index >= m_workbook.charts.size()) return false;
    const auto shown = m_workbook.charts.at(index);
    if (shown.sheet < 0 || shown.sheet >= m_workbook.sheetCount()) return false;
    const auto &sheet = m_workbook.sheetAt(shown.sheet);
    if (sheet.isChartSheet()) return false;
    if (shown.locked && sheet.protection().isProtected() && sheet.protection().objects) {
        emit editRefused(tr("“%1” is protected: you cannot change its chart placement.").arg(m_workbook.sheetName(shown.sheet)));
        return false;
    }
    auto changed = shown;
    const int placement = options.value(QStringLiteral("placement"), int(shown.placement)).toInt();
    if (placement < 0 || placement > 2) return false;
    if (options.contains(QStringLiteral("lockAspect"))) changed.lockAspect = options.value(QStringLiteral("lockAspect")).toBool();
    if (options.contains(QStringLiteral("locked"))) changed.locked = options.value(QStringLiteral("locked")).toBool();
    if (options.contains(QStringLiteral("printable"))) changed.printable = options.value(QStringLiteral("printable")).toBool();
    changed.placement = CalcEng::DrawingAnchor::Placement(placement);
    if (changed.placement != shown.placement) {
        const auto filtered = sheet.filteredOutRows();
        if (!CalcEng::setDrawingFrame(changed, sheet, CalcEng::drawingFrame(shown, sheet, {}, filtered), filtered)) return false;
    }
    if (changed == shown) return false;
    changed.geometryEdited = true;
    const auto before = takeSnapshot(m_workbook, m_activeSheet);
    m_workbook.charts[index] = changed;
    pushUndo(before, tr("Chart placement")); setDirty(true);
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
    if (chart.locked && chart.sheet >= 0 && chart.sheet < m_workbook.sheetCount() && m_workbook.sheetAt(chart.sheet).protection().isProtected()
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
    const auto lockedObjects = [&](qint32 sheet) {
        return sheet >= 0 && sheet < m_workbook.sheetCount() && m_workbook.sheetAt(sheet).protection().isProtected()
            && m_workbook.sheetAt(sheet).protection().objects;
    };
    if ((m_workbook.charts.at(index).locked && lockedObjects(from)) || (!toNewChartSheet && lockedObjects(targetSheet))) {
        emit editRefused(tr("Unprotect the worksheet's objects before moving this chart."));
        return false;
    }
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
        chart.placement = CalcEng::DrawingAnchor::Placement::Free;
        CalcEng::setDrawingFrame(chart, m_workbook.sheetAt(created), QRectF(0, 0, chart.widthPx, chart.heightPx));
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
        chart.placement = CalcEng::DrawingAnchor::Placement::Move;
        CalcEng::setDrawingFrame(chart, m_workbook.sheetAt(targetSheet), QRectF(0, 0, 480, 288));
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
