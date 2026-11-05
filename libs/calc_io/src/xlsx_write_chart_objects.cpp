// SPDX-License-Identifier: GPL-3.0-or-later
// The charts of a workbook on their way to a package (xlsx_write.cpp;
// M105, D-122): which charts the manifest carries, patches or writes anew, the
// chart part's bytes with live caches, and the anchor's corners from the sheet's
// geometry.

#include "chart_ex.h"
#include "ooxml_package.h"
#include "xlsx_write_charts.h"

#include "xlsx_manifest.h"
#include "xlsx_post.h"

#include "chart_data.h"
#include "chart_xml.h"
#include "pivot_chart.h"
#include "chart_paint.h"
#include "number_format.h"

#include <xlsxchart.h>
#include <xlsxdocument.h>
#include <xlsxworkbook.h>
#include <xlsxworksheet.h>

#include <algorithm>

namespace QindaOffice::Calc::IO {

namespace {

// M105 (D-122): charts are written from their DrawingML trees. A chart
// read from a file and not changed since is carried byte for byte (the
// carry stage copies its part and anchor from the source package); one a
// chart command changed, or whose cached values the cells have moved on
// from, is written from its tree with refreshed caches; one made here is a
// new part. The anchor's far corner comes from the pixel size against the
// sheet's actual geometry.
struct Corner {
    int toCol = 0, toRow = 0;
    int toColOff = 0, toRowOff = 0; // EMU into the far corner's cell
};

Corner farCorner(const Sheet &sheet, const ChartSpec &chart)
{
    Corner corner;
    const int wantX = chart.offsetX + chart.widthPx;
    int width = 0;
    int col = chart.anchorCol;
    while (col < Sheet::kMaxCols && width + int(sheet.columnWidth(col)) <= wantX) {
        width += int(sheet.columnWidth(col));
        ++col;
    }
    const int wantY = chart.offsetY + chart.heightPx;
    int height = 0;
    int row = chart.anchorRow;
    while (row < Sheet::kMaxRows && height + int(sheet.rowHeight(row)) <= wantY) {
        height += int(sheet.rowHeight(row));
        ++row;
    }
    corner.toCol = col;
    corner.toRow = row;
    corner.toColOff = (wantX - width) * 9525;
    corner.toRowOff = (wantY - height) * 9525;
    return corner;
}

// The chart part's bytes with the caches the live cells say. Empty when the
// source part stands as it is (`untouched`), unless `force`d. `detach`: the
// part will not be written with its source's relationships (a chart made
// here, moved to another sheet or onto a chart sheet of its own), so the
// ids it names are taken out.
QByteArray chartBytes(const ChartSpec &chart, const Workbook &wb, const QString &fileName, bool detach, bool force, bool *untouched)
{
    QString source = chart.pivotSource;
    const auto ref = pivotChartRef(wb, chart);
    if (ref.isValid() && !fileName.isEmpty()) {
        // MS-OI29500 2.1.1503: Office does not associate a PivotChart unless
        // the name is [filename]sheet!pivot. The actual Save As destination
        // belongs here, not in the engine's document-independent model.
        source = QLatin1Char('[') + fileName + QLatin1Char(']') + wb.sheetName(ref.sheet)
            + QLatin1Char('!') + pivotOf(wb, ref)->name;
    }
    const bool sourceChanged = source != chart.pivotSource;
    // An imported PivotChart's caches describe its pivot cache, not arbitrary
    // edits to the rendered cells. Pivot edits explicitly refresh its tree.
    // Until then preserve it byte-for-byte, including OLAP-only chart details.
    if (!chart.pivotSource.isEmpty() && chart.part && !chart.part->sourcePart.isEmpty() && !chart.part->edited && !force && !sourceChanged) {
        *untouched = true;
        return {};
    }
    const Ooxml::XmlElementPtr tree = chartTree(chart, wb);
    *untouched = false;
    if (!tree) {
        return {};
    }
    Ooxml::XmlElementPtr copy = tree->clone();
    if (sourceChanged) {
        auto *pivot = Chart::Xml::ensureChild(*copy, QStringLiteral("pivotSource"));
        auto name = Chart::Xml::make(QStringLiteral("name"));
        name->appendText(source);
        Chart::Xml::replaceChild(*pivot, QStringLiteral("name"), name);
        if (!pivot->child(Chart::Xml::nsC(), u"fmtId"))
            Chart::Xml::setValued(*pivot, QStringLiteral("fmtId"), QStringLiteral("0"));
    }
    const bool importedPivot = !chart.pivotSource.isEmpty() && chart.part && !chart.part->sourcePart.isEmpty() && !chart.part->edited;
    const bool stale = !importedPivot && Chart::refreshCaches(*copy, chartResolver(wb));
    *untouched = chart.part && !chart.part->sourcePart.isEmpty() && !chart.part->edited && !stale && !sourceChanged;
    if (*untouched && !force) {
        return {};
    }
    return Ooxml::serializeDocument(detach ? *Chart::detachedFromParts(*copy) : *copy);
}

} // namespace

// Floating charts (plan section 7.2). Charts with an explicit series list
// (imported, usually multi-range) cannot go through QXlsx's single-range
// chart API — they travel in the manifest and the post-pass generates their
// parts and drawing anchors. rangeText charts keep the QXlsx path;
// StackedBar gets its grouping in the post-pass (QXlsx's grouping
// serialization is commented out upstream).
void writeCharts(QXlsx::Document *doc, const Workbook &wb, PatchManifest *manifest)
{
    if (manifest != nullptr) {
        const auto sourcePackage = wb.source.carried.isEmpty() ? nullptr : Ooxml::Package::fromData(wb.source.carried);
        for (const ChartSpec &chart : wb.charts) {
            if (chart.sheet < 0 || chart.sheet >= wb.sheetCount() || !chartHasSeries(chart)) {
                continue;
            }
            const Sheet &sheet = wb.sheetAt(chart.sheet);
            if (manifest->sheets.size() <= chart.sheet) {
                continue;
            }
            PatchManifest::SheetPatch &sheetPatch = manifest->sheets[chart.sheet];
            bool untouched = false;
            bool sameVocabulary = true;
            if (chart.part && chart.part->tree && sourcePackage && !chart.part->sourcePart.isEmpty()) {
                const auto original = Ooxml::parseXml(sourcePackage->data(chart.part->sourcePart));
                sameVocabulary = !original || original->ns == chart.part->tree->ns;
            }
            if (sheet.isChartSheet()) {
                // A chart sheet made here has no part to carry from: it gets its own.
                sheetPatch.chartSheetNew = sheet.source().part.isEmpty();
                sheetPatch.chartSheetInfo = chart.info;
                sheetPatch.chartSheetSourcePart = chart.part ? chart.part->sourcePart : QString();
                sheetPatch.chartSheetPartXml = chartBytes(chart, wb, manifest->outputFileName, sheetPatch.chartSheetNew && sheetPatch.chartSheetSourcePart.isEmpty(), sheetPatch.chartSheetNew, &untouched);
                continue;
            }
            const bool onSourceSheet = sameVocabulary && chart.part && chart.part->sourceObject >= 0 && !chart.part->sourceSheet.isEmpty()
                && chart.part->sourceSheet == sheet.source().part;
            if (onSourceSheet) {
                PatchManifest::SheetPatch::ChartCarry carry;
                carry.info = chart.info;
                carry.partXml = chartBytes(chart, wb, manifest->outputFileName, false, false, &untouched);
                carry.geometry = chart.geometryEdited;
                if (carry.geometry) {
                    const Corner far = farCorner(sheet, chart);
                    carry.fromCol = chart.anchorCol;
                    carry.fromRow = chart.anchorRow;
                    carry.fromColOff = chart.offsetX * 9525;
                    carry.fromRowOff = chart.offsetY * 9525;
                    carry.toCol = far.toCol;
                    carry.toRow = far.toRow;
                    carry.toColOff = far.toColOff;
                    carry.toRowOff = far.toRowOff;
                    carry.widthPx = chart.widthPx;
                    carry.heightPx = chart.heightPx;
                }
                sheetPatch.chartCarries.insert(chart.part->sourceObject, carry);
                continue;
            }
            // New on this sheet (made here, or moved from another sheet).
            PatchManifest::ChartPatch patch;
            patch.generate = true;
            patch.spec = chart;
            patch.partXml = chartBytes(chart, wb, manifest->outputFileName, !chart.part || chart.part->sourcePart.isEmpty(), true, &untouched);
            patch.sheetPart = QStringLiteral("xl/worksheets/sheet%1.xml").arg(chart.sheet + 1);
            const Corner far = farCorner(sheet, chart);
            patch.toCol = far.toCol;
            patch.toRow = far.toRow;
            patch.fromColOff = chart.offsetX * 9525;
            patch.fromRowOff = chart.offsetY * 9525;
            patch.toColOff = far.toColOff;
            patch.toRowOff = far.toRowOff;
            manifest->charts.append(patch);
        }
        return;
    }
    int qxlsxChartCount = 0;
    for (const ChartSpec &chart : wb.charts) {
        // A chart sheet's chart travels with its carried part (M69), a
        // PivotChart with its carried anchor (M74, D-083).
        if (chart.sheet < 0 || chart.sheet >= wb.sheetCount() || wb.sheetAt(chart.sheet).isChartSheet()
            || !chart.pivotSource.isEmpty()) {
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
