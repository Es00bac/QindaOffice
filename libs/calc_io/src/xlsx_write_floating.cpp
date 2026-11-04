// SPDX-License-Identifier: GPL-3.0-or-later
// Floating charts of a workbook being written (xlsx_write_floating.h; the chart parts themselves
// are xlsx_write_charts.h).

#include "xlsx_write_floating.h"

#include "xlsx_text.h"

#include <algorithm>

#include <xlsxchart.h>
#include <xlsxdocument.h>
#include <xlsxworksheet.h>

namespace QindaOffice::Calc::IO {

// Floating charts (plan section 7.2). Charts with an explicit series list
// (imported, usually multi-range) cannot go through QXlsx's single-range
// chart API — they travel in the manifest and the post-pass generates their
// parts and drawing anchors. rangeText charts keep the QXlsx path;
// StackedBar gets its grouping in the post-pass (QXlsx's grouping
// serialization is commented out upstream).
void writeCharts(QXlsx::Document *doc, const Workbook &wb, PatchManifest *manifest)
{
    int qxlsxChartCount = 0;
    for (const ChartSpec &chart : wb.charts) {
        // A chart sheet's chart travels with its carried part (M69), a
        // PivotChart with its carried anchor (M74, D-083).
        if (chart.sheet < 0 || chart.sheet >= wb.sheetCount() || wb.sheetAt(chart.sheet).isChartSheet()
            || !chart.pivotSource.isEmpty()) {
            continue;
        }
        if (manifest != nullptr && !chart.series.isEmpty()) {
            const Sheet &sheet = wb.sheetAt(chart.sheet);
            PatchManifest::ChartPatch patch;
            patch.generate = true;
            patch.spec = chart;
            patch.sheetPart = QStringLiteral("xl/worksheets/sheet%1.xml").arg(chart.sheet + 1);
            // The anchor's far corner, from the pixel size against the
            // sheet's actual geometry.
            int width = 0;
            int col = chart.anchorCol;
            while (col < Sheet::kMaxCols && width < chart.widthPx) {
                width += int(sheet.columnWidth(col));
                ++col;
            }
            int height = 0;
            int row = chart.anchorRow;
            while (row < Sheet::kMaxRows && height < chart.heightPx) {
                height += int(sheet.rowHeight(row));
                ++row;
            }
            patch.toCol = col;
            patch.toRow = row;
            manifest->charts.append(patch);
            continue;
        }
        const CellRange range = parseChartRange(chart.rangeText);
        if (!range.isValid()) {
            continue;
        }
        doc->selectSheet(wb.sheetName(chart.sheet));
        auto *worksheet = static_cast<QXlsx::Worksheet *>(doc->sheet(wb.sheetName(chart.sheet)));
        if (worksheet == nullptr) {
            continue;
        }
        QXlsx::Chart *qxChart =
            worksheet->insertChart(chart.anchorRow + 1, chart.anchorCol + 1, QSize(chart.widthPx, chart.heightPx));
        if (qxChart == nullptr) {
            continue;
        }
        qxChart->addSeries(QXlsx::CellRange(range.topLeft.row + 1, range.topLeft.col + 1,
                                            range.bottomRight.row + 1, range.bottomRight.col + 1),
                           worksheet, chart.headerH, chart.headerV);
        QXlsx::Chart::ChartType type = QXlsx::Chart::CT_BarChart;
        switch (chart.kind) {
        case ChartSpec::Kind::Line: type = QXlsx::Chart::CT_LineChart; break;
        case ChartSpec::Kind::Area: type = QXlsx::Chart::CT_AreaChart; break;
        case ChartSpec::Kind::Pie: type = QXlsx::Chart::CT_PieChart; break;
        case ChartSpec::Kind::Scatter: type = QXlsx::Chart::CT_ScatterChart; break;
        case ChartSpec::Kind::Bar:
        case ChartSpec::Kind::StackedBar: type = QXlsx::Chart::CT_BarChart; break;
        }
        qxChart->setChartType(type);
        qxChart->setChartTitle(chart.title);
        ++qxlsxChartCount;
        if (manifest != nullptr && chart.kind == ChartSpec::Kind::StackedBar) {
            PatchManifest::ChartPatch patch;
            patch.stacked = true;
            patch.sheetPart = QStringLiteral("xl/worksheets/sheet%1.xml").arg(chart.sheet + 1);
            // QXlsx names chart parts xl/charts/chart<N>.xml in insertion
            // order (xlsxdocument.cpp) — the post-pass asserts existence.
            patch.qxlsxChartPart = QStringLiteral("xl/charts/chart%1.xml").arg(qxlsxChartCount);
            manifest->charts.append(patch);
        }
    }
}

} // namespace QindaOffice::Calc::IO
