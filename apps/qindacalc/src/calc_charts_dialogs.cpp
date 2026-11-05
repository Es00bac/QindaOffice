// SPDX-License-Identifier: GPL-3.0-or-later
// Charts in QindaCalc (calc_charts.h, M105, D-122): the state and the answers
// of the dialogs — Insert Chart, Select Data, Change Chart Type and Move
// Chart. The dialogs are QML; every rule they enforce is here.

#include "calc_charts.h"
#include "pivot_chart.h"

#include "calc_host.h"
#include "spreadsheet_document.h"

#include "chart_data.h"
#include "chart_ex.h"
#include "chart_resolver.h"
#include "data_tools.h"
#include "parser.h"
#include "workbook.h"

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;
namespace Chart = QindaOffice::Chart;

namespace {

QString rangeText(const CellRange &range)
{
    return addrText(range.topLeft) + QLatin1Char(':') + addrText(range.bottomRight);
}

// "A1:B5", "$A$1:$B$5" or "Sheet1!A1:B5": the cells, and the sheet they are on
// (`fallback` when none is named); false when it is no one block of cells or
// the sheet does not exist.
bool parseDataRange(const Workbook &book, qint32 fallback, const QString &text, CellRange *range, qint32 *sheet)
{
    const Chart::RangeText parsed = Chart::parseRange(text.trimmed());
    if (!parsed.valid) {
        return false;
    }
    *sheet = fallback;
    if (!parsed.sheet.isEmpty()) {
        *sheet = book.sheetIndex(parsed.sheet);
        if (*sheet < 0 || book.sheetAt(*sheet).isChartSheet()) {
            return false;
        }
    }
    range->topLeft = {parsed.row1, parsed.col1};
    range->bottomRight = {parsed.row2, parsed.col2};
    return true;
}

// The same source expressions the renderer resolves, including defined names,
// structured references and array formulas; ordinary ranges are not scanned.
bool validFormula(const Workbook &book, const QString &formula, qint32 owner)
{
    return chartSourceAvailable(book, formula, owner);
}

QVariantMap seriesMap(const Chart::SeriesRef &ref, const QString &shownName)
{
    return {{QStringLiteral("index"), ref.index},
            {QStringLiteral("name"), ref.nameFormula.isEmpty() ? ref.name : ref.nameFormula},
            {QStringLiteral("shownName"), shownName},
            {QStringLiteral("categoryFormula"), ref.categoryFormula},
            {QStringLiteral("valueFormula"), ref.valueFormula},
            {QStringLiteral("xFormula"), ref.xFormula},
            {QStringLiteral("sizeFormula"), ref.sizeFormula}};
}

bool isSecondary(const Chart::Model &model, int plot)
{
    if (plot <= 0 || plot >= model.plots.size() || model.plots.first().axisIds.size() < 2 || model.plots.at(plot).axisIds.size() < 2) {
        return false;
    }
    return model.plots.at(plot).axisIds.mid(0, 2) != model.plots.first().axisIds.mid(0, 2);
}

} // namespace

// ---- Insert Chart --------------------------------------------------------------------------------

QVariantList CalcCharts::families() const
{
    QVariantList out;
    for (const QString &family : Chart::chartFamilies()) {
        QVariantList kinds;
        for (const Chart::ChartKind *kind : Chart::kindsOfFamily(family)) {
            kinds.append(QVariantMap{{QStringLiteral("id"), kind->id},
                                     {QStringLiteral("label"), kind->label},
                                     {QStringLiteral("icon"), kind->icon},
                                     {QStringLiteral("threeD"), kind->threeD}});
        }
        out.append(QVariantMap{{QStringLiteral("id"), family}, {QStringLiteral("label"), Chart::familyLabel(family)}, {QStringLiteral("kinds"), kinds}});
    }
    // Combo: Excel's presets (a custom combination is Change Chart Type's).
    const auto preset = [](const char *id, const QString &label, const char *icon) {
        return QVariantMap{{QStringLiteral("id"), QString::fromLatin1(id)}, {QStringLiteral("label"), label},
                           {QStringLiteral("icon"), QString::fromLatin1(icon)}, {QStringLiteral("threeD"), false}};
    };
    out.append(QVariantMap{{QStringLiteral("id"), QStringLiteral("combo")},
                           {QStringLiteral("label"), tr("Combo")},
                           {QStringLiteral("kinds"), QVariantList{preset("combo.columnLine", tr("Clustered Column - Line"), "chart-column"),
                                                                  preset("combo.columnLineSecondary", tr("Clustered Column - Line on Secondary Axis"), "chart-line"),
                                                                  preset("combo.areaColumn", tr("Stacked Area - Clustered Column"), "chart-area")}}});
    return out;
}

QVariantList CalcCharts::recommended(const QString &range) const
{
    const Workbook *book = m_host->spreadsheetDocument()->workbook();
    CellRange cells; qint32 sheet = 0;
    if (!parseDataRange(*book, m_host->spreadsheetDocument()->activeSheet(), range, &cells, &sheet)) return {};
    const auto layout = guessChartLayout(*book, sheet, cells, QStringLiteral("column.clustered"));
    const int columns = cells.bottomRight.col - cells.topLeft.col + 1;
    const int rows = cells.bottomRight.row - cells.topLeft.row + 1 - (layout.headerRow ? 1 : 0);
    bool negative = false, dates = false;
    int labelColumns = 0;
    for (int c = cells.topLeft.col; c <= cells.bottomRight.col; ++c) {
        int texts = 0, numbers = 0;
        for (int r = cells.topLeft.row + (layout.headerRow ? 1 : 0); r <= qMin(cells.bottomRight.row, cells.topLeft.row + 1000); ++r) {
            const auto v = book->cellValue(sheet, r, c);
            if (std::holds_alternative<QString>(v)) ++texts;
            if (std::holds_alternative<double>(v)) { ++numbers; negative = negative || std::get<double>(v) < 0; }
        }
        if (texts > numbers) ++labelColumns;
    }
    if (const auto *style = book->style(book->sheetAt(sheet).styleIdAt({cells.topLeft.row + (layout.headerRow ? 1 : 0), cells.topLeft.col}))) {
        const QString code = style->numberFormat.toLower(); dates = code.contains(u'y') || code.contains(u'd');
    }
    QVariantList result;
    const auto add = [&](const QString &id, const QString &reason) {
        const auto *k = Chart::kindById(id); if (!k) return;
        result.append(QVariantMap{{QStringLiteral("id"), k->id}, {QStringLiteral("label"), k->label}, {QStringLiteral("icon"), k->icon},
                                  {QStringLiteral("threeD"), false}, {QStringLiteral("reason"), reason}});
    };
    if (labelColumns >= 2 && !negative) {
        add(QStringLiteral("treemap"), tr("Compare values within the selected category levels."));
        add(QStringLiteral("sunburst"), tr("Show each level of the category hierarchy."));
    } else if (columns == 1 && rows >= 5) {
        add(QStringLiteral("histogram"), tr("Show the distribution of these numeric observations."));
        add(QStringLiteral("boxWhisker"), tr("Compare the median, spread and outliers."));
    } else if (dates) add(QStringLiteral("line.markers"), tr("Follow changes along the selected dates."));
    else if (labelColumns == 0 && columns >= 2) add(QStringLiteral("scatter.markers"), tr("Compare two numeric variables."));
    else if (negative && columns <= 2) add(QStringLiteral("waterfall"), tr("Show how positive and negative changes accumulate."));
    add(QStringLiteral("column.clustered"), tr("Compare values across categories."));
    if (rows > 6) add(QStringLiteral("bar.clustered"), tr("Keep many category labels readable."));
    if (labelColumns == 1 && columns == 2 && !negative) {
        add(QStringLiteral("pareto"), tr("Rank category totals and show their cumulative contribution."));
        if (rows <= 6) add(QStringLiteral("pie.standard"), tr("Compare a small number of parts of a total."));
    }
    if (columns > 2 && labelColumns < 2) add(QStringLiteral("boxWhisker"), tr("Compare the distributions of the numeric columns."));
    return result;
}

QVariantMap CalcCharts::insertState() const
{
    CellRange range = m_host->selection();
    if (range.cellCount() <= 1) {
        range = currentRegion(m_host->sheet(), m_host->cursor());
    }
    return {{QStringLiteral("range"), range.isValid() ? rangeText(range) : QString()}, {QStringLiteral("kindId"), QStringLiteral("column.clustered")}};
}

QVariantMap CalcCharts::guessLayout(const QString &range, const QString &kindId) const
{
    const Workbook *book = m_host->spreadsheetDocument()->workbook();
    CellRange cells;
    qint32 sheet = 0;
    if (!parseDataRange(*book, m_host->spreadsheetDocument()->activeSheet(), range, &cells, &sheet)) {
        return {};
    }
    const ChartLayout layout = guessChartLayout(*book, sheet, cells, kindId);
    return {{QStringLiteral("headerRow"), layout.headerRow},
            {QStringLiteral("headerColumn"), layout.headerColumn},
            {QStringLiteral("seriesInColumns"), layout.seriesInColumns}};
}

ChartSpec CalcCharts::buildInsert(const QVariantMap &request, QString *problem) const
{
    SpreadsheetDocument *document = m_host->spreadsheetDocument();
    const Workbook *book = document->workbook();
    const QString kindId = request.value(QStringLiteral("kindId")).toString();
    const bool combo = kindId.startsWith(QLatin1String("combo."));
    const Chart::ChartKind *kind = Chart::kindById(kindId);
    if (kind == nullptr && !combo) {
        *problem = tr("Choose a chart type.");
        return {};
    }
    CellRange range;
    qint32 dataSheet = 0;
    if (!parseDataRange(*book, document->activeSheet(), request.value(QStringLiteral("range")).toString(), &range, &dataSheet)) {
        *problem = tr("The data range isn't valid. Type a block of cells such as A1:C6.");
        return {};
    }
    ChartLayout layout = guessChartLayout(*book, dataSheet, range, kindId);
    if (request.contains(QStringLiteral("headerRow"))) {
        layout.headerRow = request.value(QStringLiteral("headerRow")).toBool();
    }
    if (request.contains(QStringLiteral("headerColumn"))) {
        layout.headerColumn = request.value(QStringLiteral("headerColumn")).toBool();
    }
    if (request.contains(QStringLiteral("seriesInColumns"))) {
        layout.seriesInColumns = request.value(QStringLiteral("seriesInColumns")).toBool();
    }
    const bool here = dataSheet == document->activeSheet();
    // Beside the data when it is on this sheet, else at the cursor.
    const int row = here ? range.topLeft.row : m_host->cursor().row;
    const int col = here ? range.bottomRight.col + 2 : m_host->cursor().col;
    ChartSpec made = makeChart(*book, kindId, dataSheet, range, layout, request.value(QStringLiteral("title")).toString(), row, col);
    if (!made.part) {
        *problem = combo ? tr("A combination chart needs at least two series of data.")
            : Chart::minimumSeries(*kind) > 1
            ? tr("“%1” needs at least %2 series of data: choose more columns.").arg(kind->label).arg(Chart::minimumSeries(*kind))
            : tr("That data cannot make this chart.");
        return {};
    }
    made.sheet = document->activeSheet();
    made.widthPx = 480;
    made.heightPx = 288;
    return made;
}

QString CalcCharts::insertProblem(const QVariantMap &request) const
{
    QString problem;
    static_cast<void>(buildInsert(request, &problem));
    return problem;
}

QString CalcCharts::insertChart(const QVariantMap &request)
{
    QString problem;
    const ChartSpec made = buildInsert(request, &problem);
    if (!problem.isEmpty()) {
        return problem;
    }
    SpreadsheetDocument *document = m_host->spreadsheetDocument();
    const int before = int(document->workbook()->charts.size());
    document->addChart(made);
    if (document->workbook()->charts.size() == before) {
        return {}; // a protected sheet said why (editRefused)
    }
    if (m_host->m_grid != nullptr) {
        m_host->m_grid->selectChart(before);
    }
    return {};
}

// ---- Select Data --------------------------------------------------------------------------------------

QVariantMap CalcCharts::selectDataState() const
{
    const int index = current();
    const Workbook *book = m_host->spreadsheetDocument()->workbook();
    if (index < 0) {
        return {};
    }
    const Ooxml::XmlElementPtr tree = chartTree(book->charts.at(index), *book);
    const Chart::Model model = currentModel();
    if (!tree || model.isEmpty()) {
        return {};
    }
    const QList<Chart::SeriesRef> refs = Chart::seriesRefs(*tree);
    QVariantList series; bool storedValues = false;
    const bool native = Chart::isModern(model.plots.first().kind);
    for (qsizetype i = 0; i < refs.size(); ++i) {
        auto entry = seriesMap(refs.at(i), i < model.series.size() ? model.series.at(i).name : QString());
        const bool stored = native && refs[i].valueFormula.isEmpty();
        entry.insert(QStringLiteral("storedValues"), stored); storedValues |= stored; series.append(entry);
    }
    const Chart::RangeText block = Chart::plottedBlock(refs);
    const bool xy = model.plots.first().kind == Chart::PlotKind::Scatter || model.plots.first().kind == Chart::PlotKind::Bubble;
    return {{QStringLiteral("series"), series},
            {QStringLiteral("range"), block.valid && !storedValues ? Chart::formatRange(block) : QString()},
            {QStringLiteral("xy"), xy},
            {QStringLiteral("classicCellOptions"), !Chart::isModern(model.plots.first().kind)},
            {QStringLiteral("visibleOnly"), model.plotVisibleOnly},
            {QStringLiteral("blanks"), model.blanksAs}};
}

QVariantList CalcCharts::seriesForRange(const QString &range, bool seriesInColumns) const
{
    const Workbook *book = m_host->spreadsheetDocument()->workbook();
    CellRange cells;
    qint32 sheet = 0;
    if (!parseDataRange(*book, m_host->spreadsheetDocument()->activeSheet(), range, &cells, &sheet)) {
        return {};
    }
    const Chart::Model model = currentModel();
    const QString kindId = model.isEmpty() ? QStringLiteral("column.clustered") : Chart::kindIdOf(model, 0);
    ChartLayout layout = guessChartLayout(*book, sheet, cells, kindId.isEmpty() ? QStringLiteral("column.clustered") : kindId);
    layout.seriesInColumns = seriesInColumns;
    const ChartSpec made = makeChart(*book, kindId.isEmpty() ? QStringLiteral("column.clustered") : kindId, sheet, cells, layout, QString(), 0, 0);
    QVariantList out;
    if (made.part && made.part->tree) {
        const QList<Chart::SeriesRef> refs = Chart::seriesRefs(*made.part->tree);
        for (qsizetype i = 0; i < refs.size(); ++i) {
            QVariantMap entry = seriesMap(refs.at(i), refs.at(i).name);
            // The first series' formatting stays with the first, and so on.
            entry.insert(QStringLiteral("index"), i < model.series.size() ? model.series.at(i).index : -1);
            out.append(entry);
        }
    }
    return out;
}

QString CalcCharts::selectDataProblem(const QVariantMap &state, QList<Chart::SeriesRef> *out) const
{
    const Workbook *book = m_host->spreadsheetDocument()->workbook();
    const qint32 owner = current() >= 0 ? book->charts[current()].sheet : m_host->spreadsheetDocument()->activeSheet();
    QSet<int> storedValues;
    QHash<int, Chart::SeriesRef> originals;
    if (current() >= 0) if (const auto tree = chartTree(book->charts[current()], *book))
        for (const auto &ref : Chart::seriesRefs(*tree)) originals.insert(ref.index, ref);
    const auto model = currentModel();
    if (!model.plots.isEmpty() && Chart::isModern(model.plots.first().kind))
        for (const auto &series : model.series) if (series.valueFormula.isEmpty()) storedValues.insert(series.index);
    QList<Chart::SeriesRef> refs;
    for (const QVariant &entry : state.value(QStringLiteral("series")).toList()) {
        const QVariantMap map = entry.toMap();
        Chart::SeriesRef ref;
        ref.index = map.value(QStringLiteral("index"), -1).toInt();
        const QString name = map.value(QStringLiteral("name")).toString().trimmed();
        // A name that is a reference is the series' name formula; anything else is typed text.
        if (name.startsWith(QLatin1Char('='))) {
            if (!(originals.contains(ref.index) && originals[ref.index].nameFormula == name.mid(1)) && !validFormula(*book, name.mid(1), owner)) {
                return tr("The series name isn't valid: type text or a reference such as =Sheet1!$B$1.");
            }
            ref.nameFormula = name.mid(1);
        } else if (!name.isEmpty() && name.contains(QLatin1Char('!')) && validFormula(*book, name, owner)) {
            ref.nameFormula = name;
        } else {
            ref.name = name;
        }
        if (!ref.nameFormula.isEmpty() && originals.contains(ref.index) && originals[ref.index].nameFormula == ref.nameFormula)
            ref.name = originals[ref.index].name; // a linked name's stored text is a cache, not a user edit
        ref.valueFormula = map.value(QStringLiteral("valueFormula")).toString().trimmed();
        ref.categoryFormula = map.value(QStringLiteral("categoryFormula")).toString().trimmed();
        ref.xFormula = map.value(QStringLiteral("xFormula")).toString().trimmed();
        ref.sizeFormula = map.value(QStringLiteral("sizeFormula")).toString().trimmed();
        if ((ref.valueFormula.isEmpty() && !storedValues.contains(ref.index))
            || (!ref.valueFormula.isEmpty() && !(originals.contains(ref.index) && originals[ref.index].valueFormula == ref.valueFormula)
                && !validFormula(*book, ref.valueFormula, owner))) {
            return tr("A series' values must be a valid range, defined name or array formula.");
        }
        for (const QString *formula : {&ref.categoryFormula, &ref.xFormula, &ref.sizeFormula}) {
            const auto old = originals.value(ref.index);
            const QString previous = formula == &ref.categoryFormula ? old.categoryFormula : formula == &ref.xFormula ? old.xFormula : old.sizeFormula;
            if (!formula->isEmpty() && !(originals.contains(ref.index) && *formula == previous) && !validFormula(*book, *formula, owner)) {
                return tr("“%1” isn't a valid reference.").arg(*formula);
            }
        }
        refs.append(ref);
    }
    if (refs.isEmpty()) {
        return tr("A chart needs at least one series.");
    }
    if (out != nullptr) {
        *out = refs;
    }
    return {};
}

QString CalcCharts::applySelectData(const QVariantMap &state)
{
    QList<Chart::SeriesRef> refs;
    if (const QString problem = selectDataProblem(state, &refs); !problem.isEmpty()) {
        return problem;
    }
    const QString blanks = state.value(QStringLiteral("blanks"), QStringLiteral("gap")).toString();
    const bool visibleOnly = state.value(QStringLiteral("visibleOnly"), true).toBool();
    const auto *book = m_host->spreadsheetDocument()->workbook();
    if (current() >= 0) if (const auto tree = chartTree(book->charts[current()], *book); tree && Chart::Ex::isChart(*tree)
        && refs == Chart::seriesRefs(*tree) && blanks == u"gap" && visibleOnly) return {};
    const bool done = change([refs, blanks, visibleOnly](Chart::Doc &doc) {
        return doc.setSeries(refs) && doc.setBlanks(blanks) && doc.setPlotVisibleOnly(visibleOnly);
    }, tr("Select data"));
    return done ? QString() : tr("The chart could not take that data.");
}

// ---- Change Chart Type ---------------------------------------------------------------------------------

QVariantMap CalcCharts::changeTypeState() const
{
    const Chart::Model model = currentModel();
    if (model.isEmpty()) {
        return {};
    }
    QVariantList series;
    QString common;
    bool mixed = false;
    for (int i = 0; i < model.series.size(); ++i) {
        const QString kind = Chart::kindIdOf(model, model.series.at(i).plot);
        mixed = mixed || (i > 0 && kind != common);
        common = kind;
        series.append(QVariantMap{{QStringLiteral("index"), i},
                                  {QStringLiteral("name"), model.series.at(i).name.isEmpty() ? tr("Series %1").arg(i + 1) : model.series.at(i).name},
                                  {QStringLiteral("kindId"), kind},
                                  {QStringLiteral("secondary"), isSecondary(model, model.series.at(i).plot)}});
    }
    return {{QStringLiteral("kindId"), mixed ? QString() : common}, {QStringLiteral("series"), series}};
}

QString CalcCharts::applyChangeType(const QString &kindId, const QVariantList &perSeries)
{
    const auto &charts = m_host->spreadsheetDocument()->workbook()->charts;
    const bool pivot = current() >= 0 && current() < charts.size() && !charts.at(current()).pivotSource.isEmpty();
    if (pivot) {
        bool allowed = perSeries.isEmpty() ? pivotChartKindAllowed(kindId) : true;
        for (const auto &series : perSeries) allowed &= pivotChartKindAllowed(series.toMap().value(QStringLiteral("kindId")).toString());
        if (!allowed) return tr("PivotCharts cannot use scatter, stock or bubble chart types.");
    }
    if (perSeries.isEmpty() && Chart::kindById(kindId) == nullptr) {
        return tr("Choose a chart type.");
    }
    const bool done = change([kindId, perSeries](Chart::Doc &doc) {
        if (!perSeries.isEmpty()) {
            bool ok = true;
            for (const QVariant &entry : perSeries) {
                const QVariantMap map = entry.toMap();
                ok = doc.setSeriesKind(map.value(QStringLiteral("index")).toInt(), map.value(QStringLiteral("kindId")).toString(),
                                       map.value(QStringLiteral("secondary")).toBool())
                    && ok;
            }
            return ok;
        }
        const Chart::Model model = doc.model();
        if (model.plots.size() == 1) {
            return doc.changeKind(0, kindId);
        }
        bool ok = true;
        for (int i = 0; i < model.series.size(); ++i) {
            ok = doc.setSeriesKind(i, kindId, isSecondary(model, model.series.at(i).plot)) && ok;
        }
        return ok;
    }, tr("Change chart type"));
    return done ? QString() : tr("This chart type can't be used with the chart's data.");
}

// ---- Move Chart ----------------------------------------------------------------------------------------------

QVariantMap CalcCharts::moveState() const
{
    const int index = current();
    const Workbook *book = m_host->spreadsheetDocument()->workbook();
    if (index < 0) {
        return {};
    }
    const qint32 sheet = book->charts.at(index).sheet;
    QVariantList sheets;
    for (qint32 i = 0; i < book->sheetCount(); ++i) {
        if (!book->sheetAt(i).isChartSheet()) {
            sheets.append(QVariantMap{{QStringLiteral("index"), i}, {QStringLiteral("name"), book->sheetName(i)}});
        }
    }
    QString suggested;
    for (int n = 1; suggested.isEmpty(); ++n) {
        const QString candidate = tr("Chart%1").arg(n);
        suggested = m_host->spreadsheetDocument()->sheetNameProblem(candidate).isEmpty() ? candidate : QString();
    }
    return {{QStringLiteral("onChartSheet"), book->sheetAt(sheet).isChartSheet()},
            {QStringLiteral("sheet"), book->sheetName(sheet)},
            {QStringLiteral("sheets"), sheets},
            {QStringLiteral("suggested"), suggested}};
}

QString CalcCharts::moveChart(bool newChartSheet, const QString &name, int targetSheet)
{
    const int index = current();
    SpreadsheetDocument *document = m_host->spreadsheetDocument();
    if (index < 0) {
        return tr("Select a chart first.");
    }
    if (newChartSheet) {
        if (const QString problem = document->sheetNameProblem(name); !problem.isEmpty()) {
            return problem;
        }
    }
    QString refused;
    const auto connection = connect(document, &SpreadsheetDocument::editRefused, this, [&refused](const QString &why) { refused = why; });
    const bool done = document->moveChart(index, newChartSheet, name, targetSheet);
    disconnect(connection);
    m_host->refreshGrid();
    if (!done) {
        return refused.isEmpty() ? tr("The chart could not be moved there.") : refused;
    }
    return {};
}

QString CalcCharts::sheetProblem(const QString &name) const
{
    return m_host->spreadsheetDocument()->sheetNameProblem(name);
}

QVariantMap CalcCharts::info() const
{
    const Chart::Model model = currentModel();
    if (model.isEmpty()) {
        return {};
    }
    const QString kind = Chart::kindIdOf(model, 0);
    const Chart::ChartKind *known = Chart::kindById(kind);
    bool combo = model.plots.size() > 1;
    return {{QStringLiteral("title"), model.title.text},
            {QStringLiteral("kindLabel"), combo ? tr("Combo") : (known != nullptr ? known->label : QString())},
            {QStringLiteral("series"), int(model.series.size())}};
}

} // namespace QindaOffice::Apps::QindaCalc
