// SPDX-License-Identifier: GPL-3.0-or-later
// CalcHost's chart wiring (M105, D-122): the chart commands (calc_charts.h),
// the Chart Tools menu, the "chart" ribbon context — shown while a chart is selected
// on the sheet or a chart sheet is — and the grid's chart signals.

#include "calc_host.h"

#include "standard_actions.h"

#include "chart_data.h"

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;
namespace ActionId = Quick::ActionId;

void CalcHost::createChartActions()
{
    m_charts = new CalcCharts(this);
    m_charts->createActions(actions());
    // Insert ▸ Chart (the entry exists since the first release) asks the
    // window for the dialog, with the data the selection (or the cursor's
    // region) holds.
    if (Quick::ActionEntry *insert = actions()->entry(QString::fromLatin1(ActionId::kInsertChart)); insert != nullptr) {
        insert->setEnabled(true);
    }
}

void CalcHost::insertChartMenus()
{
    m_charts->insertMenus(menuTree());
}

void CalcHost::syncChartsFromCursor()
{
    m_syncing = true;
    const bool chart = m_charts->sync(actions());
    actions()->setEnabled(QString::fromLatin1(ActionId::kInsertChart), !sheet().isChartSheet());
    m_syncing = false;
    QStringList contexts = ribbonContexts();
    contexts.removeAll(QStringLiteral("chart"));
    if (chart) {
        contexts.append(QStringLiteral("chart"));
    }
    setRibbonContexts(contexts);
}

void CalcHost::wireChartGrid()
{
    connect(m_grid, &SpreadsheetItem::selectedChartChanged, this, [this] { syncFromCursor(); });
    connect(m_grid, &SpreadsheetItem::chartFrameRequested, this, [this](int index, const QRectF &frame) {
        static_cast<void>(m_document->setChartFrame(index, frame)); refreshGrid();
    });
    connect(m_grid, &SpreadsheetItem::chartGeometryRequested, this,
            [this](int index, int row, int col, int offsetX, int offsetY, int widthPx, int heightPx) {
                static_cast<void>(m_document->setChartGeometry(index, row, col, offsetX, offsetY, widthPx, heightPx));
                refreshGrid();
            });
    connect(m_grid, &SpreadsheetItem::chartDeleteRequested, this, [this](int index) {
        static_cast<void>(m_document->deleteChart(index));
        refreshGrid();
    });
    connect(m_grid, &SpreadsheetItem::chartActivated, this, [this](int) { emit m_charts->formatRequested(QStringLiteral("chartArea")); });
}

// ---- the lists the window and the tests read ------------------------------------------------------

bool CalcHost::chartsAvailable() const
{
    return true; // the chart painter is office_chart: no optional dependency (D-122)
}

QVariantList CalcHost::charts() const
{
    QVariantList list;
    int index = -1;
    const Workbook *wb = m_document->workbook();
    for (const ChartSpec &spec : wb->charts) {
        ++index; // the workbook's index, which CalcCharts and ChartItem take
        if (spec.sheet >= 0 && spec.sheet < wb->sheetCount() && wb->sheetAt(spec.sheet).isChartSheet()) {
            continue; // a chart sheet shows it in the grid's place (M69)
        }
        const Chart::Model model = chartModel(spec, *wb);
        list.append(QVariantMap{{QStringLiteral("index"), index},
                                {QStringLiteral("title"), spec.title},
                                {QStringLiteral("kindId"), model.isEmpty() ? QString() : Chart::kindIdOf(model, 0)},
                                {QStringLiteral("sheet"), spec.sheet},
                                {QStringLiteral("anchorRow"), spec.anchorRow},
                                {QStringLiteral("anchorCol"), spec.anchorCol},
                                {QStringLiteral("widthPx"), spec.widthPx},
                                {QStringLiteral("heightPx"), spec.heightPx}});
    }
    return list;
}

} // namespace QindaOffice::Apps::QindaCalc
