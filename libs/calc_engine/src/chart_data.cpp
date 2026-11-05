// SPDX-License-Identifier: GPL-3.0-or-later
#include "chart_data.h"

#include "chart_doc.h"

#include "chart_new.h"
#include "chart_read.h"
#include "chart_xml.h"
#include "number_format.h"
#include "parser.h"

#include <cmath>

namespace QindaOffice::Calc {

namespace {

// Every plain reference of a formula (a union gives several), in order.
void collectRefs(const NodePtr &node, QList<RangeRef> *out, bool *ok)
{
    if (!node) {
        *ok = false;
        return;
    }
    if (node->kind == Node::Kind::Ref) {
        out->append(node->ref);
    } else if (node->kind == Node::Kind::Binary && node->op == Op::Union) {
        collectRefs(node->left, out, ok);
        collectRefs(node->right, out, ok);
    } else {
        *ok = false;
    }
}

QString displayText(const Workbook &book, qint32 sheet, const CellAddr &at, const Value &value, QString *format)
{
    const qint32 id = book.sheetAt(sheet).styleIdAt(at);
    const CellStyle *style = book.style(id);
    const QString code = style != nullptr ? style->numberFormat : QStringLiteral("General");
    if (format != nullptr && format->isEmpty()) {
        *format = code == u"General" ? QString() : code;
    }
    if (isBlank(value)) {
        return {};
    }
    return formatWithCode(value, code).text;
}

} // namespace

Chart::Resolver chartResolver(const Workbook &book)
{
    return [&book](const QString &formula, bool visibleOnly, Chart::CellData *out) -> bool {
        const ParseResult parsed = parseFormula(formula);
        QList<RangeRef> refs;
        bool ok = true;
        collectRefs(parsed.root, &refs, &ok);
        if (!ok || refs.isEmpty()) {
            return false;
        }
        Chart::CellData data;
        data.allNumbers = true;
        bool firstArea = true;
        for (const RangeRef &ref : refs) {
            const qint32 sheet = ref.sheet.isEmpty() ? 0 : book.sheetIndex(unquotedSheetName(ref.sheet));
            if (sheet < 0 || sheet >= book.sheetCount() || !ref.range.isValid()) {
                return false;
            }
            const Sheet &s = book.sheetAt(sheet);
            const CellRange &r = ref.range;
            const qint32 rows = r.bottomRight.row - r.topLeft.row + 1;
            const qint32 cols = r.bottomRight.col - r.topLeft.col + 1;
            if (qint64(rows) * cols > 2000000) {
                return false;
            }
            // A multi-line category range reads as levels: the last column
            // (row) of a vertical (horizontal) range is the innermost.
            const bool vertical = rows >= cols;
            const qint32 innerCols = vertical ? 1 : cols;
            const qint32 innerRows = vertical ? rows : 1;
            const qint32 levels = vertical ? cols : rows;
            QList<QStringList> outer;
            for (qint32 level = 0; level < levels - 1; ++level) {
                outer.append(QStringList());
            }
            QStringList texts;
            for (qint32 a = 0; a < (vertical ? innerRows : innerCols); ++a) {
                // One point of the innermost level at position a.
                const qint32 row = r.topLeft.row + (vertical ? a : levels - 1);
                const qint32 col = r.topLeft.col + (vertical ? levels - 1 : a);
                if (visibleOnly && (s.isRowHidden(row) || s.isColumnHidden(col))) {
                    continue;
                }
                const CellAddr at{row, col};
                const Value v = book.cellValue(sheet, row, col);
                QString format;
                texts.append(displayText(book, sheet, at, v, firstArea && data.formatCode.isEmpty() ? &format : nullptr));
                if (firstArea && data.formatCode.isEmpty() && !format.isEmpty()) {
                    data.formatCode = format;
                }
                double number = Chart::kNaN;
                if (std::holds_alternative<double>(v)) {
                    number = std::get<double>(v);
                } else if (std::holds_alternative<bool>(v)) {
                    number = std::get<bool>(v) ? 1.0 : 0.0;
                } else if (std::holds_alternative<QString>(v)) {
                    data.allNumbers = false;
                    number = 0.0; // Excel plots text as zero
                } else if (std::holds_alternative<Err>(v)) {
                    data.allNumbers = false;
                }
                data.numbers.append(number);
                data.rawNumbers.append(std::holds_alternative<double>(v) ? std::get<double>(v) : Chart::kNaN);
                for (qint32 level = 0; level < levels - 1; ++level) {
                    const qint32 orow = r.topLeft.row + (vertical ? a : level);
                    const qint32 ocol = r.topLeft.col + (vertical ? level : a);
                    outer[level].append(displayText(book, sheet, {orow, ocol}, book.cellValue(sheet, orow, ocol), nullptr));
                }
            }
            if (!firstArea && !data.outer.isEmpty()) {
                outer.clear();
            }
            if (firstArea) {
                // Nearest level first: the column next to the innermost one.
                QList<QStringList> nearestFirst;
                for (qsizetype i = outer.size() - 1; i >= 0; --i) {
                    nearestFirst.append(outer.at(i));
                }
                data.outer = nearestFirst;
            }
            data.texts += texts;
            firstArea = false;
            data.isSingleCell = refs.size() == 1 && rows == 1 && cols == 1;
        }
        // A blank cell is no number: a gap (or a zero, as the chart says).
        for (qsizetype i = 0; i < data.numbers.size() && i < data.texts.size(); ++i) {
            if (data.texts.at(i).isEmpty() && std::isfinite(data.numbers.at(i)) && data.numbers.at(i) == 0.0) {
                data.numbers[i] = Chart::kNaN;
            }
        }
        *out = data;
        return true;
    };
}

Ooxml::Theme workbookTheme(const Workbook &book)
{
    if (!book.source.themeXml.isEmpty()) {
        if (const Ooxml::XmlElementPtr root = Ooxml::parseXml(book.source.themeXml)) {
            const Ooxml::Theme theme = Ooxml::parseTheme(*root);
            if (theme.isValid()) {
                return theme;
            }
        }
    }
    return Ooxml::defaultOfficeTheme();
}

// ---- from the older fields ----------------------------------------------------------

namespace {

QString kindIdOfLegacy(ChartSpec::Kind kind)
{
    switch (kind) {
    case ChartSpec::Kind::StackedBar: return QStringLiteral("column.stacked");
    case ChartSpec::Kind::Line: return QStringLiteral("line.markers");
    case ChartSpec::Kind::Area: return QStringLiteral("area.standard");
    case ChartSpec::Kind::Pie: return QStringLiteral("pie.standard");
    case ChartSpec::Kind::Scatter: return QStringLiteral("scatter.markers");
    default: return QStringLiteral("column.clustered");
    }
}

QString sheetNameOf(const Workbook &book, qint32 sheet)
{
    return sheet >= 0 && sheet < book.sheetCount() ? book.sheetName(sheet) : QStringLiteral("Sheet1");
}

Chart::RangeText rangeOf(const QString &sheet, qint32 row1, qint32 col1, qint32 row2, qint32 col2)
{
    Chart::RangeText range;
    range.sheet = sheet;
    range.row1 = row1;
    range.col1 = col1;
    range.row2 = row2;
    range.col2 = col2;
    range.valid = true;
    return range;
}

void fillCaches(Chart::NewSeries &s, const Chart::Resolver &resolve, bool raw = false)
{
    Chart::CellData d;
    if (!s.nameFormula.isEmpty() && resolve(s.nameFormula, true, &d)) {
        s.name = d.texts.join(QLatin1Char(' '));
    }
    if (!s.categoryFormula.isEmpty() && resolve(s.categoryFormula, true, &d)) {
        s.categories = d.texts;
        s.outerLevels = d.outer;
        s.categoryFormat = d.formatCode;
        if (d.allNumbers && !d.numbers.isEmpty()) {
            s.categoriesNumeric = true;
            s.categories.clear();
            for (const double v : d.numbers) {
                s.categories.append(std::isfinite(v) ? QString::number(v, 'g', 15) : QString());
            }
        }
    }
    if (!s.valueFormula.isEmpty() && resolve(s.valueFormula, true, &d)) {
        s.values = raw && d.rawNumbers.size() == d.numbers.size() ? d.rawNumbers : d.numbers;
        s.valueFormat = d.formatCode;
    }
    if (!s.xFormula.isEmpty() && resolve(s.xFormula, true, &d)) {
        s.xValues = d.numbers;
        s.categoryFormat = d.formatCode;
    }
    if (!s.sizeFormula.isEmpty() && resolve(s.sizeFormula, true, &d)) {
        s.sizes = d.numbers;
    }
}

} // namespace

Ooxml::XmlElementPtr chartTree(const ChartSpec &spec, const Workbook &book)
{
    if (spec.part && spec.part->tree) {
        return spec.part->tree;
    }
    Chart::NewChart chart;
    chart.kindId = kindIdOfLegacy(spec.kind);
    chart.title = spec.title;
    const Chart::Resolver resolve = chartResolver(book);
    if (!spec.series.isEmpty()) {
        for (const ChartSeriesSpec &ser : spec.series) {
            Chart::NewSeries s;
            if (ser.name.contains(QLatin1Char('!'))) {
                s.nameFormula = ser.name;
            } else {
                s.name = ser.name;
            }
            const bool xy = spec.kind == ChartSpec::Kind::Scatter;
            (xy ? s.xFormula : s.categoryFormula) = ser.catRange;
            s.valueFormula = ser.valRange;
            fillCaches(s, resolve);
            chart.series.append(s);
        }
    } else {
        const CellRange range = parseChartRange(spec.rangeText);
        if (range.isValid()) {
            ChartLayout layout;
            layout.headerRow = spec.headerH;
            layout.headerColumn = spec.headerV;
            const ChartSpec made = makeChart(book, chart.kindId, spec.sheet, range, layout, spec.title, spec.anchorRow, spec.anchorCol);
            if (made.part) {
                return made.part->tree;
            }
        }
    }
    chart.legendPosition = QStringLiteral("b");
    return Chart::newChartSpace(chart);
}

Chart::Model chartModel(const ChartSpec &spec, const Workbook &book)
{
    const Ooxml::XmlElementPtr tree = chartTree(spec, book);
    if (!tree) {
        return {};
    }
    Chart::ReadOptions options;
    options.theme = workbookTheme(book);
    Chart::Model model = Chart::readModel(*tree, options);
    Chart::applyData(model, chartResolver(book));
    return model;
}

void syncChartFields(ChartSpec &spec)
{
    if (!spec.part || !spec.part->tree) {
        return;
    }
    const Chart::Model model = Chart::readModel(*spec.part->tree);
    spec.title = model.title.text;
    if (!model.plots.isEmpty()) {
        const Chart::Plot &plot = model.plots.first();
        switch (plot.kind) {
        case Chart::PlotKind::Bar:
            spec.kind = plot.stacked() ? ChartSpec::Kind::StackedBar : ChartSpec::Kind::Bar;
            break;
        case Chart::PlotKind::Area: spec.kind = ChartSpec::Kind::Area; break;
        case Chart::PlotKind::Pie:
        case Chart::PlotKind::Doughnut:
        case Chart::PlotKind::OfPie: spec.kind = ChartSpec::Kind::Pie; break;
        case Chart::PlotKind::Scatter:
        case Chart::PlotKind::Bubble: spec.kind = ChartSpec::Kind::Scatter; break;
        default: spec.kind = ChartSpec::Kind::Line; break;
        }
    }
    spec.rangeText.clear();
    spec.series.clear();
    for (const Chart::SeriesRef &ref : Chart::seriesRefs(*spec.part->tree)) {
        ChartSeriesSpec s;
        s.name = ref.nameFormula.isEmpty() ? ref.name : ref.name.isEmpty() ? ref.nameFormula : ref.name;
        s.catRange = ref.xFormula.isEmpty() ? ref.categoryFormula : ref.xFormula;
        s.valRange = ref.valueFormula;
        spec.series.append(s);
    }
}

void setChartTree(ChartSpec &spec, Ooxml::XmlElementPtr tree, bool edited)
{
    ChartPart part = spec.part ? *spec.part : ChartPart{};
    part.tree = std::move(tree);
    part.edited = part.edited || edited;
    spec.part = std::make_shared<const ChartPart>(part);
    syncChartFields(spec);
}

// ---- Insert Chart --------------------------------------------------------------------

namespace {

bool isTextCell(const Workbook &book, qint32 sheet, qint32 row, qint32 col)
{
    return std::holds_alternative<QString>(book.cellValue(sheet, row, col));
}

bool isDateCell(const Workbook &book, qint32 sheet, qint32 row, qint32 col)
{
    if (!std::holds_alternative<double>(book.cellValue(sheet, row, col))) {
        return false;
    }
    const CellStyle *style = book.style(book.sheetAt(sheet).styleIdAt({row, col}));
    if (style == nullptr) {
        return false;
    }
    const QString code = style->numberFormat.toLower();
    return (code.contains(QLatin1Char('y')) || code.contains(QLatin1Char('d')) || code.contains(QLatin1String("mmm"))) && !code.contains(QLatin1Char('['));
}

} // namespace

ChartLayout guessChartLayout(const Workbook &book, qint32 sheet, const CellRange &range, const QString &kindId)
{
    ChartLayout layout;
    const qint32 rows = range.bottomRight.row - range.topLeft.row + 1;
    const qint32 cols = range.bottomRight.col - range.topLeft.col + 1;
    const Chart::ChartKind *kind = Chart::kindById(kindId);
    const bool xy = kind != nullptr && (kind->family == u"scatter" || kind->family == u"bubble");
    if (cols >= 2) {
        int labels = 0;
        int counted = 0;
        for (qint32 r = range.topLeft.row + (rows > 1 ? 1 : 0); r <= range.bottomRight.row; ++r) {
            ++counted;
            labels += isTextCell(book, sheet, r, range.topLeft.col) || isDateCell(book, sheet, r, range.topLeft.col) ? 1 : 0;
        }
        layout.headerColumn = xy || (counted > 0 && labels * 2 > counted);
    }
    if (rows >= 2) {
        int text = 0;
        int counted = 0;
        for (qint32 c = range.topLeft.col + (layout.headerColumn ? 1 : 0); c <= range.bottomRight.col; ++c) {
            ++counted;
            text += isTextCell(book, sheet, range.topLeft.row, c) ? 1 : 0;
        }
        layout.headerRow = counted > 0 && text == counted;
        // A blank top-left corner over a text row and column is Excel's tell.
        if (!layout.headerRow && layout.headerColumn && isBlank(book.cellValue(sheet, range.topLeft.row, range.topLeft.col))) {
            layout.headerRow = true;
        }
    }
    const qint32 dataRows = rows - (layout.headerRow ? 1 : 0);
    const qint32 dataCols = cols - (layout.headerColumn ? 1 : 0);
    layout.seriesInColumns = xy || (kind != nullptr && kind->family == u"stock") || dataRows >= dataCols;
    return layout;
}

ChartSpec makeChart(const Workbook &book, const QString &kindId, qint32 sheet, const CellRange &range, const ChartLayout &layout,
                    const QString &title, int row, int col)
{
    ChartSpec spec;
    spec.sheet = sheet;
    spec.anchorRow = row;
    spec.anchorCol = col;
    // Excel's combination presets (Insert Chart ▸ Combo): the last series is
    // drawn as a line (on the secondary axis for the second preset) over
    // clustered columns, or as columns over stacked areas.
    if (kindId.startsWith(QLatin1String("combo."))) {
        const bool areaBase = kindId == u"combo.areaColumn";
        ChartSpec base = makeChart(book, areaBase ? QStringLiteral("area.stacked") : QStringLiteral("column.clustered"), sheet, range, layout,
                                   title, row, col);
        const int count = base.part ? int(Chart::seriesRefs(*base.part->tree).size()) : 0;
        if (count < 2) {
            return spec; // a combination needs two kinds of series: the dialog says so
        }
        Chart::Doc doc(*base.part->tree);
        if (!doc.setSeriesKind(count - 1, areaBase ? QStringLiteral("column.clustered") : QStringLiteral("line.markers"),
                               kindId == u"combo.columnLineSecondary")) {
            return spec;
        }
        setChartTree(base, doc.tree(), false);
        return base;
    }
    const Chart::ChartKind *kind = Chart::kindById(kindId);
    if (kind == nullptr || !range.isValid()) {
        return spec;
    }
    const QString sheetName = sheetNameOf(book, sheet);
    const Chart::Resolver resolve = chartResolver(book);
    const qint32 r0 = range.topLeft.row;
    const qint32 c0 = range.topLeft.col;
    const qint32 r1 = range.bottomRight.row;
    const qint32 c1 = range.bottomRight.col;
    const qint32 bodyR0 = r0 + (layout.headerRow ? 1 : 0);
    const qint32 bodyC0 = c0 + (layout.headerColumn ? 1 : 0);
    Chart::NewChart chart;
    chart.kindId = kindId;
    chart.title = title;
    chart.legendPosition = Chart::defaultLegendPosition(*kind);
    const bool xy = kind->family == u"scatter" || kind->family == u"bubble";
    const auto formula = [&sheetName](qint32 a, qint32 b, qint32 c, qint32 d) { return Chart::formatRange(rangeOf(sheetName, a, b, c, d)); };
    if (kind->family == u"hierarchy" && c1 > c0) {
        Chart::NewSeries s;
        s.categoryFormula = formula(bodyR0, c0, r1, c1 - 1);
        s.valueFormula = formula(bodyR0, c1, r1, c1);
        if (layout.headerRow) s.nameFormula = formula(r0, c1, r0, c1);
        fillCaches(s, resolve, kind->extended); chart.series.append(s);
        setChartTree(spec, Chart::newChartSpace(chart), false); return spec;
    }
    chart.modern.aggregateCategories = kindId == u"pareto" && layout.headerColumn;
    const int lines = layout.seriesInColumns ? (c1 - bodyC0 + 1) : (r1 - bodyR0 + 1);
    for (int k = 0; k < lines; ++k) {
        Chart::NewSeries s;
        if (layout.seriesInColumns) {
            const qint32 c = bodyC0 + k;
            s.valueFormula = formula(bodyR0, c, r1, c);
            if (layout.headerRow) {
                s.nameFormula = formula(r0, c, r0, c);
            } else {
                s.name = QStringLiteral("Series%1").arg(k + 1);
            }
            if (layout.headerColumn) {
                (xy ? s.xFormula : s.categoryFormula) = formula(bodyR0, c0, r1, c0);
            }
        } else {
            const qint32 r = bodyR0 + k;
            s.valueFormula = formula(r, bodyC0, r, c1);
            if (layout.headerColumn) {
                s.nameFormula = formula(r, c0, r, c0);
            } else {
                s.name = QStringLiteral("Series%1").arg(k + 1);
            }
            if (layout.headerRow) {
                (xy ? s.xFormula : s.categoryFormula) = formula(r0, bodyC0, r0, c1);
            }
        }
        chart.series.append(s);
    }
    // Kinds with a fixed series count or shape.
    if (kind->family == u"pie" && kind->element != u"doughnutChart" && chart.series.size() > 1) {
        chart.series = chart.series.mid(0, 1);
    }
    if (kind->family == u"stock") {
        const int need = Chart::minimumSeries(*kind);
        if (chart.series.size() < need) {
            return spec; // not enough columns: no chart (the dialog says so)
        }
        chart.series = chart.series.mid(0, need);
    }
    if (kind->family == u"bubble") {
        // x, y, size per series: the second column of each pair is the size.
        QList<Chart::NewSeries> bubbles;
        for (int k = 0; k + 1 < chart.series.size(); k += 2) {
            Chart::NewSeries s = chart.series.at(k);
            s.sizeFormula = chart.series.at(k + 1).valueFormula;
            bubbles.append(s);
        }
        if (bubbles.isEmpty() && !chart.series.isEmpty()) {
            Chart::NewSeries s = chart.series.first();
            s.sizeFormula = s.valueFormula; // one column: it sizes itself
            bubbles.append(s);
        }
        chart.series = bubbles;
    }
    if (xy && !layout.headerColumn) {
        for (Chart::NewSeries &s : chart.series) {
            s.xFormula.clear();
        }
    }
    for (Chart::NewSeries &s : chart.series) {
        fillCaches(s, resolve, kind->extended);
    }
    Ooxml::XmlElementPtr tree = Chart::newChartSpace(chart);
    if (!tree) {
        return spec;
    }
    ChartPart part;
    part.tree = tree;
    part.edited = true;
    spec.part = std::make_shared<const ChartPart>(part);
    syncChartFields(spec);
    return spec;
}

// ---- structural edits -----------------------------------------------------------------

std::shared_ptr<const ChartPart> mappedPart(const ChartPart &part, const std::function<QString(const QString &)> &fn)
{
    ChartPart next = part;
    next.tree = Chart::mapFormulas(*part.tree, fn);
    // A series whose values pointed into the removed band has nothing left.
    std::function<void(Ooxml::XmlElement &)> prune = [&prune](Ooxml::XmlElement &e) {
        e.children.removeIf([](const Ooxml::XmlChild &c) {
            if (!c.element || !c.element->is(Chart::Xml::nsC(), u"ser")) {
                return false;
            }
            for (const char16_t *holder : {u"val", u"yVal"}) {
                if (const Ooxml::XmlElement *h = c.element->child(Chart::Xml::nsC(), holder)) {
                    return Chart::formulasOf(*h).join(QLatin1Char(' ')).contains(QLatin1String("#REF!"));
                }
            }
            return false;
        });
        for (Ooxml::XmlChild &c : e.children) {
            if (c.element) {
                prune(*c.element);
            }
        }
    };
    prune(*next.tree);
    return std::make_shared<const ChartPart>(next);
}

bool chartHasSeries(const ChartSpec &spec)
{
    if (!spec.part || !spec.part->tree) {
        return !spec.series.isEmpty() || parseChartRange(spec.rangeText).isValid();
    }
    return !Chart::seriesRefs(*spec.part->tree).isEmpty();
}

} // namespace QindaOffice::Calc
