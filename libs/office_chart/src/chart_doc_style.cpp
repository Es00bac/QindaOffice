// SPDX-License-Identifier: GPL-3.0-or-later
// Chart edit operations, part 5 (chart_doc.h; M105, D-122): Chart Design —
// Change Colors (the colourful and monochromatic palettes), Chart Styles
// (fourteen looks applied as explicit formatting, as Excel applies a style),
// and Quick Layout (a set of elements in one command).
//
// AGENT-NOTE: Excel's chart styles are `cs:chartStyle` parts it regenerates
// from its own gallery; their markup is carried untouched and is not
// reproduced here. A style applied in QindaCalc writes the formatting it
// stands for into the chart part itself (c:spPr, c:txPr, gap widths, lines),
// which is what every consumer reads, so the chart looks the same everywhere.

#include "chart_ex.h"
#include "chart_doc_internal.h"

#include <QCoreApplication>
#include <algorithm>

namespace QindaOffice::Chart {

using namespace DocImpl;
using namespace Build;

namespace {

// ---- palettes ----------------------------------------------------------------------

struct PaletteDef {
    int id;
    const char *name;
    int firstAccent;     // 1..6; 0 = greys
    bool monochrome;
    int shift;           // colourful: the accent order starts here
};

const PaletteDef kPalettes[] = {
    {1, "Colorful Palette 1", 1, false, 0},
    {2, "Colorful Palette 2", 1, false, 1},
    {3, "Colorful Palette 3", 1, false, 2},
    {4, "Colorful Palette 4", 1, false, 3},
    {5, "Monochromatic Palette 1", 1, true, 0},
    {6, "Monochromatic Palette 2", 2, true, 0},
    {7, "Monochromatic Palette 3", 3, true, 0},
    {8, "Monochromatic Palette 4", 4, true, 0},
    {9, "Monochromatic Palette 5", 5, true, 0},
    {10, "Monochromatic Palette 6", 6, true, 0},
    {11, "Monochromatic Palette 7", 0, true, 0},
};

// The colour element of series/point `i` of `count` in a palette.
XmlElementPtr paletteColour(const PaletteDef &p, int i, int count)
{
    if (!p.monochrome) {
        const int accentNumber = (i + p.shift) % 6;
        XmlElementPtr base = accent(accentNumber);
        const int round = i / 6;
        if (round == 0) {
            return base;
        }
        return accent(accentNumber + 6 * round);
    }
    // Shades of one accent from dark to light across the series.
    const QString slot = p.firstAccent == 0 ? QStringLiteral("tx1") : QStringLiteral("accent%1").arg(p.firstAccent);
    const double t = count <= 1 ? 0.5 : double(i) / (count - 1);
    const int lumMod = int(60000 + 30000 * t);       // 60 % .. 90 %
    const int lumOff = int(10000 + 60000 * t * t);   // lighter towards the end
    return scheme(slot, {{"lumMod", qBound(20000, lumMod, 100000)}, {"lumOff", qBound(0, lumOff, 90000)}});
}

void recolourSeries(XmlElement &ser, const XmlElementPtr &colour, const QString &plotName)
{
    const bool lineKind = plotName == u"lineChart" || plotName == u"line3DChart" || plotName == u"scatterChart" || plotName == u"radarChart";
    XmlElement *spPr = shapeOf(ser, plotName);
    if (lineKind) {
        XmlElement *ln = spPr->child(nsA(), u"ln");
        if (ln == nullptr) {
            spPr->insertElementBefore(line(28575, solid(colour), true, true), {u"effectLst", u"extLst"});
        } else if (ln->child(nsA(), u"noFill") == nullptr) {
            ln->removeChildren(nsA(), u"solidFill");
            ln->insertElementBefore(solid(colour), {u"prstDash", u"custDash", u"round", u"bevel", u"miter", u"headEnd", u"tailEnd", u"extLst"});
        }
    } else {
        for (const char16_t *name : {u"noFill", u"solidFill", u"gradFill", u"blipFill", u"pattFill", u"grpFill"}) {
            spPr->removeChildren(nsA(), name);
        }
        spPr->insertElementBefore(solid(colour), {u"ln", u"effectLst", u"effectDag", u"scene3d", u"sp3d", u"extLst"});
    }
    if (XmlElement *marker = ser.child(nsC(), u"marker")) {
        if (XmlElement *mp = marker->child(nsC(), u"spPr")) {
            for (const char16_t *name : {u"solidFill"}) {
                mp->removeChildren(nsA(), name);
            }
            mp->insertElementBefore(solid(colour->clone()), {u"ln", u"effectLst", u"extLst"});
            if (XmlElement *ln = mp->child(nsA(), u"ln")) {
                ln->removeChildren(nsA(), u"solidFill");
                ln->insertElementBefore(solid(colour->clone()), {u"prstDash", u"round", u"bevel", u"miter", u"extLst"});
            }
        }
    }
}

// ---- styles ------------------------------------------------------------------------

enum class SeriesLook { Solid, Gradient, Outline, Pattern, Soft };

struct StyleDef {
    const char *name;
    SeriesLook look;
    int chartFill;        // 0 white, 1 light grey, 2 dark, 3 pale blue, 4 black
    int plotFill;         // 0 none, 1 white, 2 light grey
    bool gridlines;
    bool labels;
    int gapWidth;         // 0 = leave
    int lineWidthEmu;     // 0 = leave
    int textSize;         // hundredths of a point for axis and legend text, 0 = leave
};

const StyleDef kStyles[] = {
    {"Style 1", SeriesLook::Solid, 0, 0, true, false, 0, 0, 0},
    {"Style 2", SeriesLook::Solid, 0, 0, false, true, 0, 0, 0},
    {"Style 3", SeriesLook::Solid, 2, 0, true, false, 0, 0, 0},
    {"Style 4", SeriesLook::Solid, 1, 1, true, false, 0, 0, 0},
    {"Style 5", SeriesLook::Gradient, 0, 0, true, false, 0, 0, 0},
    {"Style 6", SeriesLook::Outline, 0, 0, true, false, 0, 38100, 0},
    {"Style 7", SeriesLook::Solid, 0, 0, true, false, 40, 38100, 1100},
    {"Style 8", SeriesLook::Pattern, 0, 0, true, false, 0, 0, 0},
    {"Style 9", SeriesLook::Soft, 0, 2, true, false, 0, 0, 0},
    {"Style 10", SeriesLook::Solid, 3, 1, true, false, 0, 0, 0},
    {"Style 11", SeriesLook::Solid, 0, 0, false, true, 60, 0, 0},
    {"Style 12", SeriesLook::Outline, 3, 0, false, false, 0, 28575, 0},
    {"Style 13", SeriesLook::Soft, 1, 0, false, true, 0, 0, 0},
    {"Style 14", SeriesLook::Solid, 4, 0, true, true, 0, 0, 0},
};

XmlElementPtr chartFill(int kind)
{
    switch (kind) {
    case 1: return solid(scheme(QStringLiteral("bg1"), {{"lumMod", 95000}}));
    case 2: return solid(scheme(QStringLiteral("tx1"), {{"lumMod", 75000}, {"lumOff", 25000}}));
    case 3: return solid(scheme(QStringLiteral("accent1"), {{"lumMod", 20000}, {"lumOff", 80000}}));
    case 4: return solid(scheme(QStringLiteral("tx1")));
    default: return solid(scheme(QStringLiteral("bg1")));
    }
}

XmlElementPtr textColourFill(bool dark)
{
    return dark ? solid(scheme(QStringLiteral("bg1"), {{"lumMod", 95000}})) : solid(grey(65000, 35000));
}

// Every a:defRPr colour in a txPr/rich tree becomes `fill`.
void recolourText(XmlElement &e, const XmlElementPtr &fill)
{
    if (e.ns == nsA() && e.name == u"defRPr") {
        e.removeChildren(nsA(), u"solidFill");
        e.insertElementBefore(fill->clone(), {u"effectLst", u"highlight", u"uLnTx", u"uLn", u"uFillTx", u"uFill", u"latin", u"ea", u"cs", u"sym", u"hlinkClick", u"extLst"});
    }
    for (XmlChild &c : e.children) {
        if (c.element) {
            recolourText(*c.element, fill);
        }
    }
}

void resizeText(XmlElement &e, int size)
{
    if (e.ns == nsA() && e.name == u"defRPr") {
        e.setAttribute(QString(), QStringLiteral("sz"), QString::number(size));
    }
    for (XmlChild &c : e.children) {
        if (c.element) {
            resizeText(*c.element, size);
        }
    }
}

} // namespace

QList<ColorPalette> colorPalettes(const QList<QColor> &accents)
{
    static const QList<QColor> office{QColor(0x44, 0x72, 0xC4), QColor(0xED, 0x7D, 0x31), QColor(0xA5, 0xA5, 0xA5),
                                      QColor(0xFF, 0xC0, 0x00), QColor(0x5B, 0x9B, 0xD5), QColor(0x70, 0xAD, 0x47)};
    const QList<QColor> &a = accents.size() >= 6 ? accents : office;
    QList<ColorPalette> out;
    for (const PaletteDef &p : kPalettes) {
        ColorPalette palette;
        palette.id = p.id;
        palette.name = QCoreApplication::translate("ChartPalette", p.name);
        for (int i = 0; i < 6; ++i) {
            if (!p.monochrome) {
                palette.swatch.append(a.at((i + p.shift) % 6));
            } else {
                const QColor base = p.firstAccent == 0 ? QColor(0x40, 0x40, 0x40) : a.at(p.firstAccent - 1);
                float h, s, l;
                base.getHslF(&h, &s, &l);
                const double t = double(i) / 5.0;
                palette.swatch.append(QColor::fromHslF(h < 0 ? 0 : h, s, qBound(0.0, double(l) * (0.6 + 0.3 * t) + 0.1 + 0.6 * t * t, 0.95)));
            }
        }
        out.append(palette);
    }
    return out;
}

QString styleName(int style)
{
    return style >= 1 && style <= 14 ? QCoreApplication::translate("ChartStyle", kStyles[style - 1].name) : QString();
}

QString quickLayoutName(int layout)
{
    static const char *names[] = {"Layout 1", "Layout 2", "Layout 3", "Layout 4", "Layout 5", "Layout 6",
                                  "Layout 7", "Layout 8", "Layout 9", "Layout 10", "Layout 11"};
    return layout >= 1 && layout <= 11 ? QCoreApplication::translate("ChartLayout", names[layout - 1]) : QString();
}

bool Doc::applyColors(int paletteId)
{
    if (Ex::isChart(*m_root)) {
        const auto m = model(); const auto palettes = colorPalettes(m.palette);
        const auto it = std::find_if(palettes.cbegin(), palettes.cend(), [paletteId](const ColorPalette &p) { return p.id == paletteId; });
        if (it == palettes.cend()) return false;
        for (int i = 0; i < m.series.size(); ++i) {
            Fill fill; fill.kind = Fill::Kind::Solid; fill.color = it->swatch.value(i % 6);
            setSeriesFill(i, fill);
            if (m.plots[m.series[i].plot].kind == PlotKind::Funnel || m.plots[m.series[i].plot].kind == PlotKind::Treemap || m.plots[m.series[i].plot].kind == PlotKind::Sunburst) {
                for (int point = 0; point < m.series[i].pointCount(); ++point) { fill.color = it->swatch.value(point % 6); setPointFill(i, point, fill); }
            }
        }
        return true;
    }
    const PaletteDef *palette = nullptr;
    for (const PaletteDef &p : kPalettes) {
        if (p.id == paletteId) {
            palette = &p;
        }
    }
    XmlElement *area = plotAreaEl(*m_root);
    if (palette == nullptr || area == nullptr) {
        return false;
    }
    const Model m = model();
    int total = 0;
    for (const XmlElement *plot : plotsOf(*area)) {
        total += int(plot->elements(nsC(), u"ser").size());
    }
    int i = 0;
    for (XmlElement *plot : plotsOf(*area)) {
        const bool byPoint = plot->name.startsWith(u"pie") || plot->name == u"doughnutChart" || plot->name == u"ofPieChart";
        for (XmlChild &c : plot->children) {
            if (!c.element || !c.element->is(nsC(), u"ser")) {
                continue;
            }
            XmlElement &ser = *c.element;
            if (byPoint) {
                // Slices take the palette by point.
                int points = 0;
                for (const char16_t *name : {u"val", u"cat"}) {
                    if (const XmlElement *holder = ser.child(nsC(), name)) {
                        if (const XmlElement *count = holder->descendant(nsC(), u"ptCount")) {
                            points = qMax(points, int(numVal(count, 0)));
                        }
                    }
                }
                for (int k = 0; k < points; ++k) {
                    XmlElement *spPr = shapeOf(*pointElement(ser, plot->name, k));
                    for (const char16_t *name : {u"noFill", u"solidFill", u"gradFill", u"blipFill", u"pattFill"}) {
                        spPr->removeChildren(nsA(), name);
                    }
                    spPr->insertElementBefore(solid(paletteColour(*palette, k, points)), {u"ln", u"effectLst", u"extLst"});
                }
            } else {
                recolourSeries(ser, paletteColour(*palette, i, total), plot->name);
            }
            ++i;
        }
    }
    return true;
}

bool Doc::applyStyle(int styleNumber)
{
    if (styleNumber < 1 || styleNumber > 14) {
        return false;
    }
    const StyleDef &s = kStyles[styleNumber - 1];
    const bool native = Ex::isChart(*m_root);
    const QString chartNs = native ? Ex::ns() : nsC();
    XmlElement *chart = native ? m_root->child(chartNs, u"chart") : chartEl(*m_root);
    XmlElement *area = native && chart ? chart->child(chartNs, u"plotArea") : plotAreaEl(*m_root);
    if (area == nullptr) {
        return false;
    }
    const bool dark = s.chartFill == 2 || s.chartFill == 4;
    // The chart area and plot area.
    XmlElement *chartShape = shapeOf(*m_root);
    for (const char16_t *name : {u"noFill", u"solidFill", u"gradFill", u"blipFill", u"pattFill", u"grpFill"}) {
        chartShape->removeChildren(nsA(), name);
    }
    chartShape->insertElementBefore(chartFill(s.chartFill), {u"ln", u"effectLst", u"extLst"});
    XmlElement *plotShape = shapeOf(*area);
    for (const char16_t *name : {u"noFill", u"solidFill", u"gradFill", u"blipFill", u"pattFill", u"grpFill"}) {
        plotShape->removeChildren(nsA(), name);
    }
    plotShape->insertElementBefore(s.plotFill == 0 ? aEl(QStringLiteral("noFill")) : solid(scheme(QStringLiteral("bg1"), {{"lumMod", s.plotFill == 2 ? 95000 : 100000}})),
                                   {u"ln", u"effectLst", u"extLst"});
    // Text.
    QList<XmlElement *> styleAxes;
    if (native) {
        for (auto &child : area->children) if (child.element && child.element->is(chartNs, u"axis")) styleAxes.append(child.element.get());
        // Native charts may carry only literal titles. Supply DrawingML text
        // defaults before recolouring so dark styles remain readable.
        auto styleText = [&](XmlElement *target, int size) {
            if (!target) return;
            if (!target->child(chartNs, u"txPr")) { auto tx = textProps(size); tx->ns = chartNs; Ex::put(*target, QStringLiteral("txPr"), tx); }
            recolourText(*target, textColourFill(dark));
            if (s.textSize > 0) resizeText(*target, s.textSize);
        };
        styleText(m_root.get(), 1000);
        styleText(chart->child(chartNs, u"title"), 1400); styleText(chart->child(chartNs, u"legend"), 1000);
        for (auto *axis : styleAxes) { styleText(axis, 1000); styleText(axis->child(chartNs, u"title"), 1000); }
    } else styleAxes = axesOf(*area);
    for (XmlElement *target : {chart != nullptr ? chart->child(chartNs, u"title") : nullptr, chart != nullptr ? chart->child(chartNs, u"legend") : nullptr}) {
        if (target != nullptr) {
            recolourText(*target, textColourFill(dark));
        }
    }
    for (XmlElement *axis : styleAxes) {
        recolourText(*axis, textColourFill(dark));
        if (s.textSize > 0) {
            resizeText(*axis, s.textSize);
        }
    }
    if (XmlElement *legend = chart != nullptr ? chart->child(chartNs, u"legend") : nullptr) {
        if (s.textSize > 0) {
            resizeText(*legend, s.textSize);
        }
    }
    // Gridlines on the value axes.
    for (XmlElement *axis : styleAxes) {
        if (native) {
            if (!axis->child(chartNs, u"valScaling")) continue;
            Ex::put(*axis, QStringLiteral("majorGridlines"), nullptr);
            if (s.gridlines && axis->attr(u"hidden") != u"1") {
                auto grid = Ex::element(QStringLiteral("majorGridlines"));
                auto sp = shape({line(9525, solid(dark ? grey(50000, 50000) : grey(15000, 85000)), false, true)}); sp->ns = chartNs;
                grid->appendElement(sp); Ex::put(*axis, QStringLiteral("majorGridlines"), grid);
            }
            continue;
        }
        if (axis->name != u"valAx") {
            continue;
        }
        removeChildren(*axis, u"majorGridlines");
        if (s.gridlines && axis->child(nsC(), u"delete") != nullptr && !boolVal(axis->child(nsC(), u"delete"), false)) {
            insertOrdered(*axis, el(QStringLiteral("majorGridlines"), {shape({line(9525, solid(dark ? scheme(QStringLiteral("tx1"), {{"lumMod", 50000}, {"lumOff", 50000}}) : grey(15000, 85000)), false, true)})}));
        }
    }
    // Series.
    QList<XmlElement *> plots;
    if (native) { if (auto *region = area->child(chartNs, u"plotAreaRegion")) plots.append(region); }
    else plots = plotsOf(*area);
    int index = 0;
    for (XmlElement *plot : plots) {
        const QString name = plot->name;
        const bool lineKind = name == u"lineChart" || name == u"line3DChart" || name == u"scatterChart" || name == u"radarChart" || name == u"stockChart";
        if (s.gapWidth > 0 && (name == u"barChart" || name == u"bar3DChart")) {
            setValued(*plot, QStringLiteral("gapWidth"), QString::number(s.gapWidth), name);
        }
        for (XmlChild &c : plot->children) {
            if (!c.element || !c.element->is(chartNs, native ? u"series" : u"ser")) {
                continue;
            }
            XmlElement &ser = *c.element;
            if (native && (ser.attr(u"layoutId") == u"paretoLine" || ser.attr(u"layoutId") == u"regionMap" || ser.attr(u"hidden") == u"1" || ser.attr(u"hidden") == u"true")) continue;
            const int idx = int(numVal(ser.child(nsC(), u"idx"), index));
            if (lineKind) {
                if (s.lineWidthEmu > 0) {
                    if (XmlElement *ln = shapeOf(ser, name)->child(nsA(), u"ln")) {
                        if (ln->child(nsA(), u"noFill") == nullptr) {
                            ln->setAttribute(QString(), QStringLiteral("w"), QString::number(s.lineWidthEmu));
                        }
                    }
                }
            } else if (name != u"surfaceChart" && name != u"surface3DChart") {
                XmlElement *spPr = shapeOf(ser, name);
                XmlElementPtr base = firstColour(*spPr, idx);
                for (const char16_t *fill : {u"noFill", u"solidFill", u"gradFill", u"blipFill", u"pattFill", u"grpFill"}) {
                    spPr->removeChildren(nsA(), fill);
                }
                spPr->removeChildren(nsA(), u"ln");
                XmlElementPtr fill;
                XmlElementPtr outline = noLine();
                switch (s.look) {
                case SeriesLook::Gradient: {
                    XmlElementPtr grad = makeA(QStringLiteral("gradFill"));
                    grad->setAttribute(QString(), QStringLiteral("rotWithShape"), QStringLiteral("1"));
                    XmlElementPtr list = makeA(QStringLiteral("gsLst"));
                    for (const auto &[pos, lum] : {std::pair{0, 105000}, std::pair{100000, 85000}}) {
                        XmlElementPtr gs = makeA(QStringLiteral("gs"));
                        gs->setAttribute(QString(), QStringLiteral("pos"), QString::number(pos));
                        XmlElementPtr colour = base->clone();
                        colour->appendElement(aVal(QStringLiteral("lumMod"), lum > 100000 ? 100000 : lum));
                        gs->appendElement(colour);
                        list->appendElement(gs);
                    }
                    grad->appendElement(list);
                    XmlElementPtr lin = aEl(QStringLiteral("lin"));
                    lin->setAttribute(QString(), QStringLiteral("ang"), QStringLiteral("5400000"));
                    grad->appendElement(lin);
                    fill = grad;
                    break;
                }
                case SeriesLook::Outline:
                    fill = aEl(QStringLiteral("noFill"));
                    outline = line(s.lineWidthEmu > 0 ? s.lineWidthEmu : 28575, solid(base->clone()), true, true);
                    break;
                case SeriesLook::Pattern: {
                    XmlElementPtr patt = makeA(QStringLiteral("pattFill"));
                    patt->setAttribute(QString(), QStringLiteral("prst"), QStringLiteral("wdUpDiag"));
                    patt->appendElement(aEl(QStringLiteral("fgClr"), {base->clone()}));
                    patt->appendElement(aEl(QStringLiteral("bgClr"), {scheme(QStringLiteral("bg1"))}));
                    fill = patt;
                    outline = line(9525, solid(base->clone()), false);
                    break;
                }
                case SeriesLook::Soft: {
                    XmlElementPtr colour = base->clone();
                    colour->removeChildren(nsA(), u"alpha");
                    colour->appendElement(aVal(QStringLiteral("alpha"), 70000));
                    fill = solid(colour);
                    break;
                }
                default:
                    fill = solid(base->clone());
                    break;
                }
                if (native && ser.attr(u"layoutId") == u"boxWhisker" && outline->child(nsA(), u"noFill")) {
                    // Whiskers, median and mean markers need a stroke even
                    // in gallery styles whose ordinary bars have no outline.
                    outline = line(s.lineWidthEmu > 0 ? s.lineWidthEmu : 12700, solid(base->clone()), true, true);
                }
                spPr->insertElementBefore(fill, {u"effectLst", u"effectDag", u"scene3d", u"sp3d", u"extLst"});
                spPr->insertElementBefore(outline, {u"effectLst", u"effectDag", u"scene3d", u"sp3d", u"extLst"});
            }
            // Data labels on or off.
            if (native) {
                if (s.labels) setDataLabels(index, DataLabelOptions{});
                else if (styleNumber == 1) setDataLabels(index, std::nullopt);
            } else if (s.labels && name != u"surfaceChart" && name != u"surface3DChart" && name != u"stockChart") {
                if (ser.child(nsC(), u"dLbls") == nullptr) {
                    XmlElementPtr labels = dataLabelsOff();
                    labels->removeChildren(nsC(), u"showVal");
                    insertOrdered(*labels, flag(QStringLiteral("showVal"), true));
                    insertOrdered(ser, labels, name);
                }
            } else if (!s.labels && styleNumber == 1) {
                // Style 1 is the plain look: labels the earlier styles added go.
                if (const XmlElement *labels = ser.child(nsC(), u"dLbls")) {
                    if (labels->child(nsC(), u"dLbl") == nullptr && boolVal(labels->child(nsC(), u"showVal"), false)) {
                        removeChildren(ser, u"dLbls");
                    }
                }
            }
            ++index;
        }
    }
    if (!native) setValued(*m_root, QStringLiteral("style"), QString::number(styleNumber + 1));
    return true;
}

bool Doc::applyQuickLayout(int layout)
{
    if (layout < 1 || layout > 11) {
        return false;
    }
    struct Def {
        TitleMode title;
        LegendMode legend;
        bool labels;
        bool major;
        bool minor;
        bool axisTitles;
        bool table;
    };
    static const Def defs[] = {
        {TitleMode::Above, LegendMode::Right, false, true, false, false, false},
        {TitleMode::Above, LegendMode::Top, true, false, false, false, false},
        {TitleMode::Above, LegendMode::Bottom, false, true, false, false, false},
        {TitleMode::None, LegendMode::Bottom, true, true, false, false, false},
        {TitleMode::Above, LegendMode::None, false, true, false, true, true},
        {TitleMode::Above, LegendMode::Right, false, true, false, true, false},
        {TitleMode::Above, LegendMode::Right, false, true, true, true, false},
        {TitleMode::Above, LegendMode::None, true, false, false, true, false},
        {TitleMode::Above, LegendMode::Right, false, true, false, true, false},
        {TitleMode::Above, LegendMode::Right, false, true, true, false, false},
        {TitleMode::None, LegendMode::Right, false, true, false, false, false},
    };
    const Def &d = defs[layout - 1];
    const Model m = model();
    if (m.plots.isEmpty()) {
        return false;
    }
    const bool axes = m.plots.first().hasAxes();
    setChartTitle(d.title);
    setLegend(d.legend);
    setDataTable(d.table && axes, true);
    setDataLabels(-1, d.labels ? std::optional<DataLabelOptions>(DataLabelOptions{}) : std::nullopt);
    if (axes) {
        for (const AxisRole role : {AxisRole::PrimaryVertical, AxisRole::PrimaryHorizontal}) {
            setAxisTitle(role, QString());
        }
        setGridlines(AxisRole::PrimaryVertical, d.major, d.minor);
        setGridlines(AxisRole::PrimaryHorizontal, false, false);
        if (d.axisTitles) {
            setAxisTitle(AxisRole::PrimaryHorizontal, QStringLiteral("Axis Title"));
            setAxisTitle(AxisRole::PrimaryVertical, QStringLiteral("Axis Title"));
        }
        setAxisVisible(AxisRole::PrimaryVertical, !(layout == 2));
    }
    return true;
}

} // namespace QindaOffice::Chart
