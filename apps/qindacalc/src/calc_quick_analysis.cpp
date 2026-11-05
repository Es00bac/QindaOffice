// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_quick_analysis.h"
#include "calc_host.h"
#include "calc_condformat_maps.h"
#include "chart_data.h"
#include "standard_actions.h"
#include <QKeySequence>
#include <QUndoStack>
namespace QindaOffice::Apps::QindaCalc {
namespace {
struct Choice { const char *id; const char *group; const char *label; const char *icon; const char *chartKind = nullptr; };
const Choice choices[] = {
    {"calcQuickDataBars", "Formatting", "Data Bars", "chart-bar"},
    {"calcQuickColorScale", "Formatting", "Color Scale", "blend"},
    {"calcQuickIconSet", "Formatting", "Icon Set", "flag"},
    {"calcQuickAboveAverage", "Formatting", "Above Average", "trending-up"},
    {"calcQuickUnique", "Formatting", "Unique Values", "list-filter"},
    {"calcQuickClear", "Formatting", "Clear Rules", "eraser"},
    {"calcQuickMoreRules", "Formatting", "New Rule…", "list-filter-plus"},
    {"calcQuickDuplicates", "Formatting", "Duplicate Values", "copy"},
    {"calcQuickColumn", "Charts", "Clustered Column", "chart-column", "column.clustered"},
    {"calcQuickLine", "Charts", "Line", "chart-line", "line.standard"},
    {"calcQuickHistogram", "Charts", "Histogram", "chart-column", "histogram"},
    {"calcQuickBoxWhisker", "Charts", "Box and Whisker", "chart-candlestick", "boxWhisker"},
    {"calcQuickWaterfall", "Charts", "Waterfall", "chart-no-axes-column", "waterfall"},
    {"calcQuickTreemap", "Charts", "Treemap", "layout-grid", "treemap"},
    {"calcQuickSunburst", "Charts", "Sunburst", "sun", "sunburst"},
    {"calcQuickPareto", "Charts", "Pareto", "chart-no-axes-combined", "pareto"},
    {"calcQuickScatter", "Charts", "Scatter", "chart-scatter", "scatter.markers"},
    {"calcQuickBar", "Charts", "Clustered Bar", "chart-bar", "bar.clustered"},
    {"calcQuickLineMarkers", "Charts", "Line with Markers", "chart-line", "line.markers"},
    {"calcQuickMoreCharts", "Charts", "More Charts…", "chart-no-axes-combined"},
    {"calcQuickPie", "Charts", "Pie", "chart-pie", "pie.standard"},
    {"calcQuickSumBelow", "Totals", "Sum Below", "sigma"},
    {"calcQuickAverageBelow", "Totals", "Average Below", "sigma"},
    {"calcQuickCountBelow", "Totals", "Count Numbers Below", "hash"},
    {"calcQuickCountAllBelow", "Totals", "Count All Below", "hash"},
    {"calcQuickPercentBelow", "Totals", "% Total Below", "percent"},
    {"calcQuickRunningBelow", "Totals", "Running Total Below", "trending-up"},
    {"calcQuickSumRight", "Totals", "Sum Right", "sigma"},
    {"calcQuickAverageRight", "Totals", "Average Right", "sigma"},
    {"calcQuickCountRight", "Totals", "Count Numbers Right", "hash"},
    {"calcQuickCountAllRight", "Totals", "Count All Right", "hash"},
    {"calcQuickPercentRight", "Totals", "% Total Right", "percent"},
    {"calcQuickRunningRight", "Totals", "Running Total Right", "trending-up"},
    {"calcQuickTable", "Tables", "Table", "table"},
    {"calcQuickPivot", "Tables", "Recommended PivotTables…", "table-properties"},
    {"calcQuickSparkLine", "Sparklines", "Line", "chart-line"},
    {"calcQuickSparkColumn", "Sparklines", "Column", "chart-column"},
    {"calcQuickSparkWinLoss", "Sparklines", "Win/Loss", "chart-no-axes-column"}
};
}
CalcQuickAnalysis::CalcQuickAnalysis(CalcHost *host) : QObject(host), m_host(host)
{
    connect(host->spreadsheetDocument(), &SpreadsheetDocument::contentChanged, this, [this] { clearPreview(); emit dismissed(); });
    connect(host, &CalcHost::sheetsChanged, this, [this] { clearPreview(); emit dismissed(); });
}
CalcQuickAnalysis::~CalcQuickAnalysis() = default;
void CalcQuickAnalysis::createActions()
{
    auto *action = m_host->actions()->add(QString::fromLatin1(Quick::ActionId::kCalcQuickAnalysis),
        tr("Quick Analysis…"), QKeySequence(QStringLiteral("Ctrl+Shift+Q")), QStringLiteral("chart-no-axes-combined"));
    connect(action, &Quick::ActionEntry::triggered, this, &CalcQuickAnalysis::requested);
    for (const auto &choice : choices) {
        const QString id = QString::fromLatin1(choice.id);
        auto *entry = m_host->actions()->add(id, tr(choice.label), {}, QString::fromLatin1(choice.icon));
        connect(entry, &Quick::ActionEntry::triggered, this, [this, id] {
            const auto error = apply(id); if (error.isEmpty()) emit applied(); else emit failed(error);
        });
    }
}
void CalcQuickAnalysis::insertMenus()
{
    using Quick::MenuNode;
    m_host->menuTree()->insertInto(QStringLiteral("calcInsertMenu"), QString::fromLatin1(Quick::ActionId::kInsertChart),
        MenuNode::action(QString::fromLatin1(Quick::ActionId::kCalcQuickAnalysis)));
}
QString CalcQuickAnalysis::selectionProblem() const
{
    const auto *grid = m_host->grid(); const auto *document = m_host->spreadsheetDocument();
    if (!grid || document->isGrouped() || document->workbook()->sheetAt(document->activeSheet()).isChartSheet())
        return tr("Select a data range on one worksheet.");
    if (!grid->selectedSelector().isNull() || !grid->selectedShape().isNull() || !grid->selectedPicture().isNull() || grid->selectedChart() >= 0)
        return tr("Select worksheet cells to use Quick Analysis.");
    const auto areas = grid->selectionAreas();
    if (areas.size() != 1 || !areas.first().isValid() || areas.first().cellCount() <= 1)
        return tr("Select one rectangular range containing more than one cell.");
    return {};
}
QVariantMap CalcQuickAnalysis::selection() const
{
    if (!m_host->grid()) return {};
    const auto area = m_host->grid()->selectionRange();
    return {{QStringLiteral("row0"), area.topLeft.row}, {QStringLiteral("col0"), area.topLeft.col},
            {QStringLiteral("row1"), area.bottomRight.row}, {QStringLiteral("col1"), area.bottomRight.col}};
}
bool CalcQuickAnalysis::available() const { return selectionProblem().isEmpty(); }
void CalcQuickAnalysis::sync()
{
    const bool enabled = available();
    if (!enabled) { clearPreview(); emit dismissed(); }
    m_host->actions()->setEnabled(QString::fromLatin1(Quick::ActionId::kCalcQuickAnalysis), enabled);
    for (const auto &choice : choices) m_host->actions()->setEnabled(QString::fromLatin1(choice.id), enabled);
    emit changed();
}
QVariantList CalcQuickAnalysis::groups() const
{
    QVariantList result;
    bool numbers = false;
    if (m_host->grid()) {
        const auto area = m_host->grid()->selectionRange();
        const auto &sheet = m_host->spreadsheetDocument()->workbook()->sheetAt(m_host->spreadsheetDocument()->activeSheet());
        for (auto it = sheet.cells().cbegin(); it != sheet.cells().cend(); ++it) {
            const Calc::CellAddr at{qint32(it.key() & 0xffffffffu), qint32(it.key() >> 32)};
            if (area.contains(at) && std::holds_alternative<double>(it->value)) { numbers = true; break; }
        }
    }
    for (const auto *group : {"Formatting", "Charts", "Totals", "Tables", "Sparklines"}) {
        QVariantList actions;
        if (QLatin1String(group) == u"Charts" && m_host->grid()) {
            const auto recommended = m_host->chartTools()->recommended(sqrefText({m_host->grid()->selectionRange()}));
            for (const auto &entry : recommended) for (const auto &choice : choices)
                if (choice.chartKind && entry.toMap().value(QStringLiteral("id")).toString() == QLatin1String(choice.chartKind))
                    actions.append(QString::fromLatin1(choice.id));
            if (actions.isEmpty()) actions.append(QStringLiteral("calcQuickColumn"));
            actions.append(QStringLiteral("calcQuickMoreCharts"));
        } else for (const auto &choice : choices) if (QString::fromLatin1(choice.group) == QLatin1String(group)) {
            const auto id = QString::fromLatin1(choice.id);
            if (!numbers && (id == u"calcQuickDataBars" || id == u"calcQuickColorScale" || id == u"calcQuickIconSet" || id == u"calcQuickAboveAverage")) continue;
            actions.append(id);
        }
        result.append(QVariantMap{{QStringLiteral("title"), tr(group)}, {QStringLiteral("actions"), actions}});
    }
    return result;
}
QString CalcQuickAnalysis::apply(const QString &id)
{
    if (const auto problem = selectionProblem(); !problem.isEmpty()) return problem;
    clearPreview();
    if (id == u"calcQuickPivot" || id == u"calcQuickMoreCharts" || id == u"calcQuickMoreRules") {
        emit dismissed();
        const char *target = id == u"calcQuickPivot" ? Quick::ActionId::kCalcRecommendedPivots
            : id == u"calcQuickMoreCharts" ? Quick::ActionId::kInsertChart : Quick::ActionId::kCalcCondFormatNewRule;
        m_host->actions()->trigger(QString::fromLatin1(target));
        return {};
    }
    return applyTo(m_host->spreadsheetDocument(), m_host->grid()->selectionRange(), id);
}
QString CalcQuickAnalysis::applyTo(SpreadsheetDocument *document, const Calc::CellRange &selected, const QString &id)
{
    const int undo = document->undoStack()->index();
    if (id == u"calcQuickTable") {
        if (selected.topLeft.row == selected.bottomRight.row && selected.bottomRight.row >= Calc::Sheet::kMaxRows - 1)
            return tr("The table needs a data row below its header.");
        if (!document->insertTable(selected)) return tr("The selection cannot become a table.");
        return {};
    }
    QString kind;
    for (const auto &choice : choices) if (choice.chartKind && id == QLatin1String(choice.id)) kind = QString::fromLatin1(choice.chartKind);
    if (!kind.isEmpty()) {
        auto *book = document->workbook();
        auto chart = Calc::makeChart(*book, kind, document->activeSheet(), selected,
            Calc::guessChartLayout(*book, document->activeSheet(), selected, kind), {},
            selected.topLeft.row, qMin(Calc::Sheet::kMaxCols - 1, selected.bottomRight.col + 2));
        if (!chart.part) return tr("That selection cannot make this chart.");
        chart.sheet = document->activeSheet(); chart.widthPx = 480; chart.heightPx = 288;
        document->addChart(chart);
        return document->undoStack()->index() == undo ? tr("The chart could not be added.") : QString();
    }
    if (id == u"calcQuickSparkLine" || id == u"calcQuickSparkColumn" || id == u"calcQuickSparkWinLoss")
        return sparkline(document, selected, id == u"calcQuickSparkLine" ? 0 : id == u"calcQuickSparkColumn" ? 1 : 2);
    if (id.endsWith(QLatin1String("Below")) || id.endsWith(QLatin1String("Right"))) {
        QString operation;
        if (id.startsWith(QLatin1String("calcQuickSum"))) operation = QStringLiteral("sum");
        else if (id.startsWith(QLatin1String("calcQuickAverage"))) operation = QStringLiteral("average");
        else if (id.startsWith(QLatin1String("calcQuickCountAll"))) operation = QStringLiteral("counta");
        else if (id.startsWith(QLatin1String("calcQuickCount"))) operation = QStringLiteral("count");
        else if (id.startsWith(QLatin1String("calcQuickPercent"))) operation = QStringLiteral("percentage");
        else if (id.startsWith(QLatin1String("calcQuickRunning"))) operation = QStringLiteral("running");
        if (!operation.isEmpty()) return totals(document, selected, operation, id.endsWith(QLatin1String("Right")));
    }
    if (id == u"calcQuickClear") {
        const auto original = document->workbook()->sheetAt(document->activeSheet()).condFormats();
        const auto cleared = rulesWithout(original, selected);
        if (cleared == original) return {};
        document->setCondFormats(cleared);
        return document->undoStack()->index() == undo ? tr("The rules could not be cleared.") : QString();
    }
    Calc::CondFormatRule rule;
    if (id == u"calcQuickDataBars") rule = defaultDataBar(selected);
    else if (id == u"calcQuickColorScale") rule = defaultColorScale(selected);
    else if (id == u"calcQuickIconSet") rule = defaultIconSet(selected);
    else if (id == u"calcQuickAboveAverage" || id == u"calcQuickDuplicates" || id == u"calcQuickUnique") {
        rule.range = selected; rule.op = id == u"calcQuickAboveAverage" ? Calc::CondFormatRule::Op::AboveAverage
            : id == u"calcQuickUnique" ? Calc::CondFormatRule::Op::Unique : Calc::CondFormatRule::Op::Duplicate;
        rule.format.background = Calc::Rgb{255, 199, 206}; rule.format.foreground = Calc::Rgb{156, 0, 6};
    } else return tr("Choose a Quick Analysis action.");
    auto rules = document->workbook()->sheetAt(document->activeSheet()).condFormats(); rules.prepend(rule);
    document->setCondFormats(rules);
    return document->undoStack()->index() == undo ? tr("The conditional formatting could not be added.") : QString();
}
}
