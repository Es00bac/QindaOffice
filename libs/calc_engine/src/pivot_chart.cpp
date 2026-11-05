// SPDX-License-Identifier: GPL-3.0-or-later
#include "pivot_chart.h"

#include "chart_build.h"
#include "chart_data.h"
#include "chart_doc.h"
#include "chart_new.h"
#include "chart_xml.h"
#include "pivot_compute.h"
#include "sheet.h"
#include "workbook.h"

#include <QObject>
#include <cmath>

namespace QindaOffice::Calc {
namespace {
using namespace Chart::Xml;

QString sourceName(const Workbook &book, const PivotRef &ref)
{
    return quotedSheetName(book.sheetName(ref.sheet)) + QLatin1Char('!') + pivotOf(book, ref)->name;
}

QString pathCaption(const PivotCache &cache, const PivotAxis &axis, const QVector<qint32> &path)
{
    QStringList labels;
    for (qsizetype i = 0; i < path.size() && i < axis.fields.size(); ++i)
        labels.append(pivotItemCaption(cache, axis.fields.at(i), path.at(i)));
    return labels.join(QStringLiteral(" / "));
}

QString unionFormula(const QStringList &cells)
{
    if (cells.size() == 1) return cells.first();
    return QLatin1Char('(') + cells.join(QLatin1Char(',')) + QLatin1Char(')');
}

QList<Chart::NewSeries> seriesOf(const Workbook &book, const PivotRef &ref)
{
    const auto *pivot = pivotOf(book, ref);
    const auto *cache = pivot ? pivotCacheOf(book, pivot->cacheId) : nullptr;
    if (!pivot || !cache || !pivot->modelled || !pivot->render || !pivot->result) return {};
    const auto &render = *pivot->render;
    const auto &result = *pivot->result;
    QList<Chart::NewSeries> series;
    const QString qualifier = quotedSheetName(book.sheetName(ref.sheet)) + QLatin1Char('!');
    for (qsizetype c = 0; c < render.colLines.size(); ++c) {
        const auto &column = render.colLines.at(c);
        if (column.type != PivotLine::Type::Data) continue;
        Chart::NewSeries made;
        const qint32 data = column.dataIndex >= 0 ? column.dataIndex : 0;
        if (data >= pivot->dataFields.size()) continue;
        made.name = pathCaption(*cache, result.cols, result.cols.nodes.at(column.node).path);
        if (made.name.isEmpty()) made.name = pivot->dataFields.at(data).name;
        else if (pivot->dataFields.size() > 1) made.name += QStringLiteral(" / ") + pivot->dataFields.at(data).name;
        made.valueFormat = pivot->dataFields.at(data).numberFormat;
        QStringList references;
        for (qsizetype r = 0; r < render.rowLines.size(); ++r) {
            const auto &row = render.rowLines.at(r);
            if (row.type != PivotLine::Type::Data || !row.hasValues || row.group) continue;
            QString category = pathCaption(*cache, result.rows, result.rows.nodes.at(row.node).path);
            if (result.rows.valuesAt >= 0 && row.dataIndex >= 0 && row.dataIndex < pivot->dataFields.size()) {
                if (!category.isEmpty()) category += QStringLiteral(" / ");
                category += pivot->dataFields.at(row.dataIndex).name;
            }
            if (category.isEmpty()) category = pivot->dataFields.at(data).name;
            made.categories.append(category);
            const CellAddr cell{render.body.topLeft.row + render.firstDataRow + qint32(r),
                                render.body.topLeft.col + render.firstDataCol + qint32(c)};
            references.append(qualifier + addrText(cell, true, true));
            const Value value = book.cellValue(ref.sheet, cell.row, cell.col);
            made.values.append(isNumber(value) ? std::get<double>(value) : std::nan(""));
        }
        if (made.values.isEmpty()) continue;
        made.valueFormula = unionFormula(references);
        series.append(made);
    }
    return series;
}

void setSource(Ooxml::XmlElement &tree, const QString &source)
{
    auto *pivot = ensureChild(tree, QStringLiteral("pivotSource"));
    auto name = make(QStringLiteral("name"));
    name->appendText(source);
    replaceChild(*pivot, QStringLiteral("name"), name);
    if (!pivot->child(nsC(), u"fmtId")) insertOrdered(*pivot, valued(QStringLiteral("fmtId"), 0));
}

void setCategories(Ooxml::XmlElement &tree, const QList<Chart::NewSeries> &series)
{
    auto *area = plotAreaOf(tree);
    if (!area) return;
    for (auto *plot : plotsOf(*area)) {
        for (auto &child : plot->children) {
            auto *ser = child.element.get();
            if (!ser || !ser->is(nsC(), u"ser")) continue;
            const int order = int(numVal(ser->child(nsC(), u"order")));
            if (order < 0 || order >= series.size()) continue;
            auto categories = Chart::Build::strCache(series.at(order).categories);
            categories->name = QStringLiteral("strLit");
            auto holder = make(QStringLiteral("cat"));
            holder->appendElement(categories);
            replaceChild(*ser, QStringLiteral("cat"), holder, plot->name);
        }
    }
}
}

PivotRef pivotChartRef(const Workbook &book, const ChartSpec &chart)
{
    if (chart.pivotSource.isEmpty()) return {};
    const QString name = chart.pivotSource.mid(chart.pivotSource.lastIndexOf(QLatin1Char('!')) + 1).trimmed();
    for (qint32 s = 0; s < book.sheetCount(); ++s) {
        const auto &pivots = book.sheetAt(s).pivots();
        for (qsizetype p = 0; p < pivots.size(); ++p)
            if (pivots.at(p).name.compare(name, Qt::CaseInsensitive) == 0) return {s, qint32(p)};
    }
    return {};
}

bool pivotChartKindAllowed(const QString &kindId)
{
    const auto *kind = Chart::kindById(kindId);
    if (!kind) return false;
    // Excel's PivotChart type restrictions (Microsoft Support, Overview of
    // PivotTables and PivotCharts): scatter, stock and bubble aren't available.
    return QStringList{QStringLiteral("column"), QStringLiteral("bar"), QStringLiteral("line"), QStringLiteral("area"),
                       QStringLiteral("pie"), QStringLiteral("doughnut"), QStringLiteral("radar"), QStringLiteral("surface")}
        .contains(kind->family);
}

std::optional<ChartSpec> makePivotChart(const Workbook &book, const PivotRef &ref, const QString &kindId, QString *error)
{
    const auto fail = [&](const QString &message) -> std::optional<ChartSpec> {
        if (error) *error = message;
        return {};
    };
    const auto *pivot = pivotOf(book, ref);
    if (!pivot || !pivot->modelled || !pivotChartKindAllowed(kindId))
        return fail(QObject::tr("Choose a PivotTable and a supported PivotChart type."));
    Chart::NewChart request;
    request.kindId = kindId;
    request.series = seriesOf(book, ref);
    if (request.series.isEmpty()) return fail(QObject::tr("Add fields and values to the PivotTable before creating a PivotChart."));
    request.title = pivot->name;
    auto tree = Chart::newChartSpace(request);
    if (!tree) return fail(QObject::tr("This chart type cannot display the PivotTable's data."));
    ChartSpec chart;
    chart.sheet = ref.sheet;
    chart.anchorRow = pivot->location.row;
    chart.anchorCol = qMin(pivot->extent.bottomRight.col + 2, Sheet::kMaxCols - 8);
    chart.pivotSource = sourceName(book, ref);
    setSource(*tree, chart.pivotSource);
    setCategories(*tree, request.series);
    setChartTree(chart, tree);
    return chart;
}

void refreshPivotCharts(Workbook &book, const PivotRef &ref, const QString &previousName)
{
    const auto *pivot = pivotOf(book, ref);
    if (!pivot || !pivot->modelled) return;
    QList<Chart::NewSeries> data;
    bool prepared = false;
    for (auto &chart : book.charts) {
        const QString oldName = chart.pivotSource.mid(chart.pivotSource.lastIndexOf(QLatin1Char('!')) + 1).trimmed();
        const bool renamed = !previousName.isEmpty() && oldName.compare(previousName, Qt::CaseInsensitive) == 0;
        if ((pivotChartRef(book, chart) != ref && !renamed) || !chart.part || !chart.part->tree) continue;
        // Ordinary pivots must not allocate chart series on every refresh.
        if (!prepared) {
            data = seriesOf(book, ref);
            // Keep an editable series when filters hide every source row.
            if (data.isEmpty()) data.append(Chart::NewSeries{});
            prepared = true;
        }
        Chart::Doc document(*chart.part->tree);
        const auto old = Chart::seriesRefs(*chart.part->tree);
        QList<Chart::SeriesRef> refs;
        for (qsizetype i = 0; i < data.size(); ++i) {
            Chart::SeriesRef series;
            series.index = -1;
            for (const auto &previous : old) {
                if (previous.name == data.at(i).name) { series.index = previous.index; break; }
            }
            // Imported PivotCharts often name series by header references
            // without a text cache. Preserve their formatting on the first
            // refresh; later refreshes can match the explicit member names.
            if (series.index < 0 && i < old.size() && old.at(i).name.isEmpty()) series.index = old.at(i).index;
            if (data.size() == 1 && data.first().name.isEmpty() && !old.isEmpty()) series.index = old.first().index;
            series.name = data.at(i).name;
            series.valueFormula = data.at(i).valueFormula;
            refs.append(series);
        }
        auto tree = chart.part->tree->clone();
        if (!refs.isEmpty() && document.setSeries(refs)) tree = document.tree();
        else if (auto *area = plotAreaOf(*tree)) {
            for (auto *plot : plotsOf(*area)) plot->removeChildren(nsC(), u"ser");
        }
        setCategories(*tree, data);
        Chart::refreshCaches(*tree, chartResolver(book));
        chart.pivotSource = sourceName(book, ref);
        setSource(*tree, chart.pivotSource);
        if (Ooxml::serializeDocument(*tree) != Ooxml::serializeDocument(*chart.part->tree)) setChartTree(chart, tree);
    }
}

void detachOrphanPivotCharts(Workbook &book)
{
    for (auto &chart : book.charts) {
        if (chart.pivotSource.isEmpty() || pivotChartRef(book, chart).isValid() || !chart.part || !chart.part->tree) continue;
        auto tree = chart.part->tree->clone();
        removeChildren(*tree, u"pivotSource");
        const auto literal = [&](auto &&self, Ooxml::XmlElement &parent) -> void {
            for (auto &child : parent.children) {
                if (!child.element) continue;
                auto &element = *child.element;
                if (element.is(nsC(), u"numRef") || element.is(nsC(), u"strRef")) {
                    const bool numeric = element.name == u"numRef";
                    const auto *cache = element.child(nsC(), numeric ? u"numCache" : u"strCache");
                    if (!cache) continue;
                    if (parent.name == u"tx") {
                        auto value = make(QStringLiteral("v"));
                        if (const auto *point = cache->child(nsC(), u"pt")) value->appendText(point->text());
                        child.element = value;
                    } else {
                        child.element = cache->clone();
                        child.element->name = numeric ? QStringLiteral("numLit") : QStringLiteral("strLit");
                    }
                } else self(self, element);
            }
        };
        literal(literal, *tree);
        chart.pivotSource.clear();
        setChartTree(chart, tree);
    }
}
} // namespace QindaOffice::Calc
