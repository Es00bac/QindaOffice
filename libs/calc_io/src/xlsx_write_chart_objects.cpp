// SPDX-License-Identifier: GPL-3.0-or-later
// The charts of a workbook on their way to a package (xlsx_write.cpp;
// M105, D-122): which charts the manifest carries, patches or writes anew, the
// chart part's bytes with live caches, and the anchor's corners from the sheet's
// geometry.

#include "chart_ex.h"
#include "drawing_geometry.h"
#include "ooxml_package.h"
#include "xlsx_write_charts.h"

#include "xlsx_manifest.h"
#include "xlsx_chart_anchor.h"
#include "xlsx_post.h"

#include "chart_data.h"
#include "chart_xml.h"
#include "pivot_chart.h"
#include "chart_resolver.h"
#include "chart_paint.h"
#include "number_format.h"

#include <xlsxchart.h>
#include <xlsxdocument.h>
#include <xlsxworkbook.h>
#include <xlsxworksheet.h>

#include <algorithm>

namespace QindaOffice::Calc::IO {

namespace {

// The chart part's bytes with the caches the live cells say. Empty when the
// source part stands as it is (`untouched`), unless `force`d. `detach` is
// only for a new part without retained source assets. A moved/copied imported
// chart keeps sourcePart, and the carry stage copies its relationship graph.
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
    const bool stale = !importedPivot && Chart::refreshCaches(*copy, chartResolver(wb, chart.sheet));
    *untouched = chart.part && !chart.part->sourcePart.isEmpty() && !chart.part->edited && !stale && !sourceChanged;
    if (*untouched && !force) {
        return {};
    }
    return Ooxml::serializeDocument(detach ? *Chart::detachedFromParts(*copy) : *copy);
}

} // namespace

// The normal manifest path writes canonical chart parts and shared drawing
// placement. The no-manifest compatibility path below still uses QXlsx for
// legacy single-range charts.
void writeCharts(QXlsx::Document *doc, const Workbook &wb, PatchManifest *manifest)
{
    if (manifest != nullptr) {
        const auto sourcePackage = wb.source.carried.isEmpty() ? nullptr : Ooxml::Package::fromData(wb.source.carried);
        QHash<QString, Ooxml::XmlElementPtr> sourceDrawings;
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
                sheetPatch.chartSheetAnchor = chart;
                sheetPatch.chartSheetAnchor.placement = DrawingAnchor::Placement::Free;
                sheetPatch.chartSheetFrame = drawingFrame(chart, sheet);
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
                carry.anchor = chart;
                carry.frame = drawingFrame(chart, sheet);
                carry.geometry = chart.geometryEdited || !sheet.source().steps.isEmpty() || carry.frame != chart.sourceFrame;
                // editAs=absolute/oneCell still stores two cell markers. If
                // dimensions changed, replaying those old markers would move
                // or resize a fixed frame when the workbook is reopened.
                if (!carry.geometry && sourcePackage) {
                    const auto owner = chart.part->sourceSheet;
                    if (!sourceDrawings.contains(owner)) {
                        const auto rel = sourcePackage->firstOfType(owner, QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/drawing"));
                        sourceDrawings.insert(owner, rel ? sourcePackage->xml(sourcePackage->targetPart(owner, *rel)) : nullptr);
                    }
                    const auto original = sourceDrawings.value(owner);
                    if (original && chart.part->sourceObject < original->elements().size()) {
                        ChartSpec sourcePlacement;
                        if (!readChartAnchor(*original->elements()[chart.part->sourceObject], sheet, &sourcePlacement).isEmpty())
                            carry.geometry = drawingFrame(sourcePlacement, sheet) != carry.frame;
                    }
                }
                if (carry.geometry) setDrawingFrame(carry.anchor, sheet, carry.frame);
                sheetPatch.chartCarries.insert(chart.part->sourceObject, carry);
                continue;
            }
            // New on this sheet (made here, or moved from another sheet).
            PatchManifest::ChartPatch patch;
            patch.generate = true;
            patch.spec = chart;
            patch.partXml = chartBytes(chart, wb, manifest->outputFileName, !chart.part || chart.part->sourcePart.isEmpty(), true, &untouched);
            patch.sheetPart = QStringLiteral("xl/worksheets/sheet%1.xml").arg(chart.sheet + 1);
            patch.frame = drawingFrame(chart, sheet);
            setDrawingFrame(patch.spec, sheet, patch.frame);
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
