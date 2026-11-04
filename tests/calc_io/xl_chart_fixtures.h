// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Excel-shaped chart parts for the M105 gates (D-122): the chart types and
// elements of Excel's Insert Chart, written the way Excel 2016 writes them
// from [ECMA-376] and [MS-ODRAWXML] — the c16r2 namespace on the root, the
// mc:AlternateContent style, series with c16:uniqueId extensions, text and
// shape properties on every element, the chart style and colour parts
// related from the part. Hand-built text, independent of the generator in
// libs/office_chart, so reading them tests the reader against markup it did
// not write itself.

#include "excel_package.h"

namespace QindaOffice::Test::XlCharts {

inline const char *kRoot =
    "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
    "<c:chartSpace xmlns:c=\"http://schemas.openxmlformats.org/drawingml/2006/chart\""
    " xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\""
    " xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\""
    " xmlns:c16r2=\"http://schemas.microsoft.com/office/drawing/2015/06/chart\">"
    "<c:date1904 val=\"0\"/><c:lang val=\"en-US\"/><c:roundedCorners val=\"0\"/>"
    "<mc:AlternateContent xmlns:mc=\"http://schemas.openxmlformats.org/markup-compatibility/2006\">"
    "<mc:Choice Requires=\"c14\" xmlns:c14=\"http://schemas.microsoft.com/office/drawing/2007/8/2/chart\">"
    "<c14:style val=\"102\"/></mc:Choice><mc:Fallback><c:style val=\"2\"/></mc:Fallback></mc:AlternateContent>";

inline const char *kGreyText =
    "<c:txPr><a:bodyPr rot=\"-60000000\" spcFirstLastPara=\"1\" vertOverflow=\"ellipsis\" vert=\"horz\" wrap=\"square\" anchor=\"ctr\""
    " anchorCtr=\"1\"/><a:lstStyle/><a:p><a:pPr><a:defRPr sz=\"900\" b=\"0\" i=\"0\" u=\"none\" strike=\"noStrike\" kern=\"1200\" baseline=\"0\">"
    "<a:solidFill><a:schemeClr val=\"tx1\"><a:lumMod val=\"65000\"/><a:lumOff val=\"35000\"/></a:schemeClr></a:solidFill>"
    "<a:latin typeface=\"+mn-lt\"/><a:ea typeface=\"+mn-ea\"/><a:cs typeface=\"+mn-cs\"/></a:defRPr></a:pPr>"
    "<a:endParaRPr lang=\"en-US\"/></a:p></c:txPr>";

inline const char *kNoShape = "<c:spPr><a:noFill/><a:ln><a:noFill/></a:ln><a:effectLst/></c:spPr>";

inline QByteArray title(const char *text)
{
    return QByteArray("<c:title><c:tx><c:rich><a:bodyPr rot=\"0\" spcFirstLastPara=\"1\" vertOverflow=\"ellipsis\" vert=\"horz\""
                      " wrap=\"square\" anchor=\"ctr\" anchorCtr=\"1\"/><a:lstStyle/><a:p><a:pPr><a:defRPr sz=\"1400\" b=\"0\"><a:solidFill>"
                      "<a:schemeClr val=\"tx1\"><a:lumMod val=\"65000\"/><a:lumOff val=\"35000\"/></a:schemeClr></a:solidFill>"
                      "<a:latin typeface=\"+mn-lt\"/></a:defRPr></a:pPr><a:r><a:rPr lang=\"en-US\"/><a:t>")
        + text + "</a:t></a:r></a:p></c:rich></c:tx><c:overlay val=\"0\"/>" + kNoShape + "</c:title><c:autoTitleDeleted val=\"0\"/>";
}

inline QByteArray tail(bool legend = true)
{
    return QByteArray("<c:spPr><a:noFill/><a:ln><a:noFill/></a:ln><a:effectLst/></c:spPr></c:plotArea>")
        + (legend ? QByteArray("<c:legend><c:legendPos val=\"b\"/><c:overlay val=\"0\"/>") + kNoShape + kGreyText + "</c:legend>" : QByteArray())
        + "<c:plotVisOnly val=\"1\"/><c:dispBlanksAs val=\"gap\"/></c:chart>"
          "<c:spPr><a:solidFill><a:schemeClr val=\"bg1\"/></a:solidFill><a:ln w=\"9525\" cap=\"flat\" cmpd=\"sng\" algn=\"ctr\"><a:solidFill>"
          "<a:schemeClr val=\"tx1\"><a:lumMod val=\"15000\"/><a:lumOff val=\"85000\"/></a:schemeClr></a:solidFill><a:round/></a:ln><a:effectLst/></c:spPr>"
          "<c:txPr><a:bodyPr/><a:lstStyle/><a:p><a:pPr><a:defRPr/></a:pPr><a:endParaRPr lang=\"en-US\"/></a:p></c:txPr>"
          "<c:printSettings><c:headerFooter/><c:pageMargins b=\"0.75\" l=\"0.7\" r=\"0.7\" t=\"0.75\" header=\"0.3\" footer=\"0.3\"/>"
          "<c:pageSetup/></c:printSettings></c:chartSpace>";
}

inline QByteArray ext(int n)
{
    return QByteArray("<c:extLst><c:ext uri=\"{C3380CC4-5D6E-409C-BE32-E72D297353CC}\""
                      " xmlns:c16=\"http://schemas.microsoft.com/office/drawing/2014/chart\"><c16:uniqueId val=\"{0000000")
        + QByteArray::number(n) + "-8F5C-4A1B-9C2D-3E4F5A6B7C8D}\"/></c:ext></c:extLst>";
}

inline QByteArray strRef(const char *f, const QStringList &points)
{
    QByteArray cache = "<c:strCache><c:ptCount val=\"" + QByteArray::number(points.size()) + "\"/>";
    for (int i = 0; i < points.size(); ++i) {
        cache += "<c:pt idx=\"" + QByteArray::number(i) + "\"><c:v>" + points.at(i).toUtf8() + "</c:v></c:pt>";
    }
    return QByteArray("<c:strRef><c:f>") + f + "</c:f>" + cache + "</c:strCache></c:strRef>";
}

inline QByteArray numRef(const char *f, const QList<double> &points, const char *format = "General")
{
    QByteArray cache = QByteArray("<c:numCache><c:formatCode>") + format + "</c:formatCode><c:ptCount val=\"" + QByteArray::number(points.size()) + "\"/>";
    for (int i = 0; i < points.size(); ++i) {
        cache += "<c:pt idx=\"" + QByteArray::number(i) + "\"><c:v>" + QByteArray::number(points.at(i), 'g', 15) + "</c:v></c:pt>";
    }
    return QByteArray("<c:numRef><c:f>") + f + "</c:f>" + cache + "</c:numCache></c:numRef>";
}

inline QByteArray fill(int accent)
{
    return "<c:spPr><a:solidFill><a:schemeClr val=\"accent" + QByteArray::number(accent) + "\"/></a:solidFill><a:ln><a:noFill/></a:ln><a:effectLst/></c:spPr>";
}

inline QByteArray lineLook(int accent, int w = 28575)
{
    return "<c:spPr><a:ln w=\"" + QByteArray::number(w) + "\" cap=\"rnd\"><a:solidFill><a:schemeClr val=\"accent" + QByteArray::number(accent)
        + "\"/></a:solidFill><a:round/></a:ln><a:effectLst/></c:spPr>";
}

inline const QStringList kQuarters{QStringLiteral("Q1"), QStringLiteral("Q2"), QStringLiteral("Q3"), QStringLiteral("Q4")};

// <c:tx>, <c:cat>, <c:val> of the data sheet's column `col` (B..E).
inline QByteArray tx(const char *cell, const char *name)
{
    return "<c:tx>" + strRef(cell, {QString::fromLatin1(name)}) + "</c:tx>";
}
inline QByteArray cat()
{
    return "<c:cat>" + strRef("Data!$A$2:$A$5", kQuarters) + "</c:cat>";
}
inline QByteArray val(const char *range, const QList<double> &v)
{
    return "<c:val>" + numRef(range, v) + "</c:val>";
}

inline QByteArray catAx(int id, int cross, bool deleted = false, const char *pos = "b")
{
    return "<c:catAx><c:axId val=\"" + QByteArray::number(id) + "\"/><c:scaling><c:orientation val=\"minMax\"/></c:scaling><c:delete val=\""
        + (deleted ? "1" : "0") + "\"/><c:axPos val=\"" + pos + "\"/><c:numFmt formatCode=\"General\" sourceLinked=\"1\"/><c:majorTickMark val=\"none\"/>"
          "<c:minorTickMark val=\"none\"/><c:tickLblPos val=\"nextTo\"/><c:spPr><a:noFill/><a:ln w=\"9525\" cap=\"flat\" cmpd=\"sng\" algn=\"ctr\">"
          "<a:solidFill><a:schemeClr val=\"tx1\"><a:lumMod val=\"15000\"/><a:lumOff val=\"85000\"/></a:schemeClr></a:solidFill><a:round/></a:ln>"
          "<a:effectLst/></c:spPr>"
        + kGreyText + "<c:crossAx val=\"" + QByteArray::number(cross) + "\"/><c:crosses val=\"autoZero\"/><c:auto val=\"1\"/><c:lblAlgn val=\"ctr\"/>"
                      "<c:lblOffset val=\"100\"/><c:noMultiLvlLbl val=\"0\"/></c:catAx>";
}

inline QByteArray valAx(int id, int cross, bool grid = true, const char *pos = "l", const char *crosses = "autoZero", const char *between = "between")
{
    return "<c:valAx><c:axId val=\"" + QByteArray::number(id) + "\"/><c:scaling><c:orientation val=\"minMax\"/></c:scaling><c:delete val=\"0\"/>"
        "<c:axPos val=\"" + pos + "\"/>"
        + (grid ? QByteArray("<c:majorGridlines><c:spPr><a:ln w=\"9525\" cap=\"flat\" cmpd=\"sng\" algn=\"ctr\"><a:solidFill><a:schemeClr val=\"tx1\">"
                             "<a:lumMod val=\"15000\"/><a:lumOff val=\"85000\"/></a:schemeClr></a:solidFill><a:round/></a:ln><a:effectLst/></c:spPr></c:majorGridlines>")
                : QByteArray())
        + "<c:numFmt formatCode=\"General\" sourceLinked=\"1\"/><c:majorTickMark val=\"none\"/><c:minorTickMark val=\"none\"/><c:tickLblPos val=\"nextTo\"/>"
        + kNoShape + kGreyText + "<c:crossAx val=\"" + QByteArray::number(cross) + "\"/><c:crosses val=\"" + crosses + "\"/><c:crossBetween val=\"" + between + "\"/></c:valAx>";
}

inline QByteArray dLblsOff()
{
    return "<c:dLbls><c:showLegendKey val=\"0\"/><c:showVal val=\"0\"/><c:showCatName val=\"0\"/><c:showSerName val=\"0\"/><c:showPercent val=\"0\"/>"
           "<c:showBubbleSize val=\"0\"/></c:dLbls>";
}

// ---- the charts ------------------------------------------------------------------------

// 1. Columns and a line on a secondary axis (Excel's Combo ▸ Clustered Column – Line on Secondary Axis).
inline QByteArray combo()
{
    QByteArray xml = QByteArray(kRoot) + "<c:chart>" + title("Quarterly sales") + "<c:plotArea><c:layout/>"
        "<c:barChart><c:barDir val=\"col\"/><c:grouping val=\"clustered\"/><c:varyColors val=\"0\"/>"
        "<c:ser><c:idx val=\"0\"/><c:order val=\"0\"/>" + tx("Data!$B$1", "North") + fill(1) + "<c:invertIfNegative val=\"0\"/>" + cat()
        + val("Data!$B$2:$B$5", {10, 14, 9, 17}) + ext(0) + "</c:ser>" + dLblsOff()
        + "<c:gapWidth val=\"219\"/><c:overlap val=\"-27\"/><c:axId val=\"111111111\"/><c:axId val=\"111111112\"/></c:barChart>"
        "<c:lineChart><c:grouping val=\"standard\"/><c:varyColors val=\"0\"/>"
        "<c:ser><c:idx val=\"1\"/><c:order val=\"1\"/>" + tx("Data!$C$1", "South") + lineLook(2)
        + "<c:marker><c:symbol val=\"circle\"/><c:size val=\"5\"/><c:spPr><a:solidFill><a:schemeClr val=\"accent2\"/></a:solidFill><a:ln w=\"9525\">"
          "<a:solidFill><a:schemeClr val=\"accent2\"/></a:solidFill></a:ln><a:effectLst/></c:spPr></c:marker>" + cat()
        + val("Data!$C$2:$C$5", {6, 8, 12, 7}) + "<c:smooth val=\"0\"/>" + ext(1) + "</c:ser>" + dLblsOff()
        + "<c:marker val=\"1\"/><c:axId val=\"111111113\"/><c:axId val=\"111111114\"/></c:lineChart>"
        + catAx(111111111, 111111112) + valAx(111111112, 111111111)
        + valAx(111111114, 111111113, false, "r", "max") + catAx(111111113, 111111114, true)
        + tail();
    return xml;
}

// 2. A doughnut with per-point colours, data labels and a hole.
inline QByteArray doughnut()
{
    QByteArray points;
    for (int i = 0; i < 4; ++i) {
        points += "<c:dPt><c:idx val=\"" + QByteArray::number(i) + "\"/><c:bubble3D val=\"0\"/><c:spPr><a:solidFill><a:schemeClr val=\"accent"
            + QByteArray::number(i + 1) + "\"/></a:solidFill><a:ln w=\"19050\"><a:solidFill><a:schemeClr val=\"lt1\"/></a:solidFill></a:ln><a:effectLst/></c:spPr></c:dPt>";
    }
    return QByteArray(kRoot) + "<c:chart>" + title("Share") + "<c:plotArea><c:layout/><c:doughnutChart><c:varyColors val=\"1\"/>"
        "<c:ser><c:idx val=\"0\"/><c:order val=\"0\"/>" + tx("Data!$B$1", "North") + points
        + "<c:dLbls><c:spPr><a:noFill/><a:ln><a:noFill/></a:ln></c:spPr>" + kGreyText
        + "<c:showLegendKey val=\"0\"/><c:showVal val=\"0\"/><c:showCatName val=\"0\"/><c:showSerName val=\"0\"/><c:showPercent val=\"1\"/>"
          "<c:showBubbleSize val=\"0\"/><c:showLeaderLines val=\"1\"/></c:dLbls>" + cat() + val("Data!$B$2:$B$5", {10, 14, 9, 17}) + ext(0)
        + "</c:ser><c:dLbls><c:showLegendKey val=\"0\"/><c:showVal val=\"0\"/><c:showCatName val=\"0\"/><c:showSerName val=\"0\"/><c:showPercent val=\"1\"/>"
          "<c:showBubbleSize val=\"0\"/><c:showLeaderLines val=\"1\"/></c:dLbls><c:firstSliceAng val=\"0\"/><c:holeSize val=\"60\"/></c:doughnutChart>"
        + tail();
}

// 3. A scatter chart with a polynomial trendline (equation and R²) and custom error bars.
inline QByteArray scatterTrend()
{
    return QByteArray(kRoot) + "<c:chart><c:autoTitleDeleted val=\"1\"/><c:plotArea><c:layout/><c:scatterChart><c:scatterStyle val=\"lineMarker\"/>"
        "<c:varyColors val=\"0\"/><c:ser><c:idx val=\"0\"/><c:order val=\"0\"/>" + tx("Data!$B$1", "North")
        + "<c:spPr><a:ln w=\"25400\" cap=\"rnd\"><a:noFill/><a:round/></a:ln><a:effectLst/></c:spPr>"
          "<c:marker><c:symbol val=\"circle\"/><c:size val=\"7\"/><c:spPr><a:solidFill><a:schemeClr val=\"accent1\"/></a:solidFill>"
          "<a:ln w=\"9525\"><a:solidFill><a:schemeClr val=\"accent1\"/></a:solidFill></a:ln><a:effectLst/></c:spPr></c:marker>"
          "<c:trendline><c:spPr><a:ln w=\"19050\" cap=\"rnd\"><a:solidFill><a:schemeClr val=\"accent1\"/></a:solidFill><a:prstDash val=\"sysDot\"/></a:ln>"
          "<a:effectLst/></c:spPr><c:trendlineType val=\"poly\"/><c:order val=\"2\"/><c:forward val=\"1\"/><c:dispRSqr val=\"1\"/><c:dispEq val=\"1\"/>"
          "<c:trendlineLbl><c:layout/><c:numFmt formatCode=\"General\" sourceLinked=\"0\"/></c:trendlineLbl></c:trendline>"
          "<c:errBars><c:errDir val=\"y\"/><c:errBarType val=\"both\"/><c:errValType val=\"cust\"/><c:noEndCap val=\"0\"/>"
        + "<c:plus>" + numRef("Data!$D$2:$D$5", {4, 5, 3, 9}) + "</c:plus><c:minus>" + numRef("Data!$D$2:$D$5", {4, 5, 3, 9})
        + "</c:minus><c:spPr><a:noFill/><a:ln w=\"9525\"><a:solidFill><a:schemeClr val=\"tx1\"><a:lumMod val=\"65000\"/><a:lumOff val=\"35000\"/>"
          "</a:schemeClr></a:solidFill></a:ln></c:spPr></c:errBars>"
        + "<c:xVal>" + numRef("Data!$E$2:$E$5", {20, 40, 30, 50}) + "</c:xVal><c:yVal>" + numRef("Data!$B$2:$B$5", {10, 14, 9, 17})
        + "</c:yVal><c:smooth val=\"0\"/>" + ext(0) + "</c:ser>" + dLblsOff()
        + "<c:axId val=\"222222221\"/><c:axId val=\"222222222\"/></c:scatterChart>"
        + valAx(222222221, 222222222, false, "b", "autoZero", "midCat") + valAx(222222222, 222222221, true, "l", "autoZero", "midCat")
        + tail(false);
}

// 4. Bubbles sized by the last column.
inline QByteArray bubble()
{
    return QByteArray(kRoot) + "<c:chart><c:autoTitleDeleted val=\"1\"/><c:plotArea><c:layout/><c:bubbleChart><c:varyColors val=\"0\"/>"
        "<c:ser><c:idx val=\"0\"/><c:order val=\"0\"/>" + tx("Data!$C$1", "South")
        + "<c:spPr><a:solidFill><a:schemeClr val=\"accent1\"><a:alpha val=\"75000\"/></a:schemeClr></a:solidFill><a:ln w=\"9525\"><a:solidFill>"
          "<a:schemeClr val=\"accent1\"/></a:solidFill></a:ln><a:effectLst/></c:spPr><c:invertIfNegative val=\"0\"/>"
        + "<c:xVal>" + numRef("Data!$B$2:$B$5", {10, 14, 9, 17}) + "</c:xVal><c:yVal>" + numRef("Data!$C$2:$C$5", {6, 8, 12, 7})
        + "</c:yVal><c:bubbleSize>" + numRef("Data!$E$2:$E$5", {20, 40, 30, 50}) + "</c:bubbleSize><c:bubble3D val=\"0\"/></c:ser>" + dLblsOff()
        + "<c:bubbleScale val=\"100\"/><c:showNegBubbles val=\"0\"/><c:axId val=\"333333331\"/><c:axId val=\"333333332\"/></c:bubbleChart>"
        + valAx(333333331, 333333332, false, "b", "autoZero", "midCat") + valAx(333333332, 333333331, true, "l", "autoZero", "midCat") + tail(false);
}

// 5. A filled radar.
inline QByteArray radar()
{
    return QByteArray(kRoot) + "<c:chart>" + title("Profile") + "<c:plotArea><c:layout/><c:radarChart><c:radarStyle val=\"filled\"/>"
        "<c:varyColors val=\"0\"/><c:ser><c:idx val=\"0\"/><c:order val=\"0\"/>" + tx("Data!$B$1", "North") + fill(1) + cat()
        + val("Data!$B$2:$B$5", {10, 14, 9, 17}) + ext(0) + "</c:ser><c:ser><c:idx val=\"1\"/><c:order val=\"1\"/>" + tx("Data!$C$1", "South") + fill(2)
        + cat() + val("Data!$C$2:$C$5", {6, 8, 12, 7}) + ext(1) + "</c:ser>" + dLblsOff()
        + "<c:axId val=\"444444441\"/><c:axId val=\"444444442\"/></c:radarChart>" + catAx(444444441, 444444442) + valAx(444444442, 444444441) + tail();
}

// 6. Open-high-low-close with up and down bars.
inline QByteArray stock()
{
    QByteArray series;
    const struct { const char *cell; const char *name; const char *range; QList<double> v; } rows[] = {
        {"Data!$B$1", "North", "Data!$B$2:$B$5", {10, 14, 9, 17}},   // open
        {"Data!$E$1", "Size", "Data!$E$2:$E$5", {20, 40, 30, 50}},   // high
        {"Data!$D$1", "East", "Data!$D$2:$D$5", {4, 5, 3, 9}},       // low
        {"Data!$C$1", "South", "Data!$C$2:$C$5", {6, 8, 12, 7}},     // close
    };
    int i = 0;
    for (const auto &r : rows) {
        series += "<c:ser><c:idx val=\"" + QByteArray::number(i) + "\"/><c:order val=\"" + QByteArray::number(i) + "\"/>" + tx(r.cell, r.name)
            + "<c:spPr><a:ln w=\"19050\" cap=\"rnd\"><a:noFill/><a:round/></a:ln><a:effectLst/></c:spPr><c:marker><c:symbol val=\"none\"/></c:marker>"
            + cat() + val(r.range, r.v) + "<c:smooth val=\"0\"/>" + ext(i) + "</c:ser>";
        ++i;
    }
    return QByteArray(kRoot) + "<c:chart>" + title("Prices") + "<c:plotArea><c:layout/><c:stockChart>" + series
        + dLblsOff() + "<c:hiLowLines><c:spPr><a:ln w=\"9525\" cap=\"flat\" cmpd=\"sng\" algn=\"ctr\"><a:solidFill><a:schemeClr val=\"tx1\"><a:lumMod val=\"75000\"/>"
          "<a:lumOff val=\"25000\"/></a:schemeClr></a:solidFill><a:round/></a:ln><a:effectLst/></c:spPr></c:hiLowLines><c:upDownBars><c:gapWidth val=\"150\"/>"
          "<c:upBars><c:spPr><a:solidFill><a:schemeClr val=\"lt1\"/></a:solidFill><a:ln w=\"9525\"><a:solidFill><a:schemeClr val=\"tx1\"><a:lumMod val=\"15000\"/>"
          "<a:lumOff val=\"85000\"/></a:schemeClr></a:solidFill></a:ln><a:effectLst/></c:spPr></c:upBars><c:downBars><c:spPr><a:solidFill><a:schemeClr val=\"tx1\">"
          "<a:lumMod val=\"65000\"/><a:lumOff val=\"35000\"/></a:schemeClr></a:solidFill><a:ln w=\"9525\"><a:solidFill><a:schemeClr val=\"tx1\"><a:lumMod val=\"65000\"/>"
          "<a:lumOff val=\"35000\"/></a:schemeClr></a:solidFill></a:ln><a:effectLst/></c:spPr></c:downBars></c:upDownBars>"
          "<c:axId val=\"555555551\"/><c:axId val=\"555555552\"/></c:stockChart>" + catAx(555555551, 555555552) + valAx(555555552, 555555551) + tail(false);
}

// 7. A 3-D clustered column.
inline QByteArray column3d()
{
    return QByteArray(kRoot) + "<c:chart>" + title("Depth") + "<c:view3D><c:rotX val=\"15\"/><c:rotY val=\"20\"/><c:depthPercent val=\"100\"/>"
        "<c:rAngAx val=\"1\"/></c:view3D><c:floor><c:thickness val=\"0\"/>" + kNoShape + "</c:floor><c:sideWall><c:thickness val=\"0\"/>" + kNoShape
        + "</c:sideWall><c:backWall><c:thickness val=\"0\"/>" + kNoShape + "</c:backWall><c:plotArea><c:layout/><c:bar3DChart><c:barDir val=\"col\"/>"
          "<c:grouping val=\"clustered\"/><c:varyColors val=\"0\"/><c:ser><c:idx val=\"0\"/><c:order val=\"0\"/>" + tx("Data!$B$1", "North") + fill(1)
        + "<c:invertIfNegative val=\"0\"/>" + cat() + val("Data!$B$2:$B$5", {10, 14, 9, 17}) + ext(0) + "</c:ser>" + dLblsOff()
        + "<c:gapWidth val=\"150\"/><c:shape val=\"box\"/><c:axId val=\"666666661\"/><c:axId val=\"666666662\"/><c:axId val=\"0\"/></c:bar3DChart>"
        + catAx(666666661, 666666662) + valAx(666666662, 666666661) + tail();
}

// 8. A contour chart.
inline QByteArray contour()
{
    QByteArray series;
    const char *cols[] = {"B", "C", "D", "E"};
    const char *names[] = {"North", "South", "East", "Size"};
    const QList<double> data[] = {{10, 14, 9, 17}, {6, 8, 12, 7}, {4, 5, 3, 9}, {20, 40, 30, 50}};
    for (int i = 0; i < 4; ++i) {
        const QByteArray col = cols[i];
        series += "<c:ser><c:idx val=\"" + QByteArray::number(i) + "\"/><c:order val=\"" + QByteArray::number(i) + "\"/>"
            + tx(("Data!$" + col + "$1").constData(), names[i]) + cat() + val(("Data!$" + col + "$2:$" + col + "$5").constData(), data[i]) + "</c:ser>";
    }
    return QByteArray(kRoot) + "<c:chart>" + title("Contour") + "<c:view3D><c:rotX val=\"90\"/><c:rotY val=\"0\"/><c:rAngAx val=\"0\"/>"
        "<c:perspective val=\"0\"/></c:view3D><c:plotArea><c:layout/><c:surfaceChart><c:wireframe val=\"0\"/>" + series
        + "<c:bandFmts/><c:axId val=\"777777771\"/><c:axId val=\"777777772\"/><c:axId val=\"777777773\"/></c:surfaceChart>"
        + catAx(777777771, 777777772) + valAx(777777772, 777777771)
        + "<c:serAx><c:axId val=\"777777773\"/><c:scaling><c:orientation val=\"minMax\"/></c:scaling><c:delete val=\"0\"/><c:axPos val=\"b\"/>"
          "<c:majorTickMark val=\"out\"/><c:minorTickMark val=\"none\"/><c:tickLblPos val=\"nextTo\"/><c:crossAx val=\"777777772\"/>"
          "<c:crosses val=\"autoZero\"/></c:serAx>"
        + tail();
}

// 9. A bar of pie.
inline QByteArray barOfPie()
{
    return QByteArray(kRoot) + "<c:chart>" + title("Of which") + "<c:plotArea><c:layout/><c:ofPieChart><c:ofPieType val=\"bar\"/><c:varyColors val=\"1\"/>"
        "<c:ser><c:idx val=\"0\"/><c:order val=\"0\"/>" + tx("Data!$B$1", "North") + cat() + val("Data!$B$2:$B$5", {10, 14, 9, 17}) + ext(0)
        + "</c:ser>" + dLblsOff() + "<c:gapWidth val=\"100\"/><c:splitType val=\"pos\"/><c:splitPos val=\"2\"/><c:secondPieSize val=\"75\"/>"
          "<c:serLines><c:spPr><a:ln w=\"9525\" cap=\"flat\" cmpd=\"sng\" algn=\"ctr\"><a:solidFill><a:schemeClr val=\"tx1\"><a:lumMod val=\"35000\"/>"
          "<a:lumOff val=\"65000\"/></a:schemeClr></a:solidFill><a:round/></a:ln><a:effectLst/></c:spPr></c:serLines></c:ofPieChart>" + tail();
}

// 10. Stacked areas on a date axis with a number format.
inline QByteArray dateAreas()
{
    return QByteArray(kRoot) + "<c:chart><c:autoTitleDeleted val=\"1\"/><c:plotArea><c:layout/><c:areaChart><c:grouping val=\"stacked\"/>"
        "<c:varyColors val=\"0\"/><c:ser><c:idx val=\"0\"/><c:order val=\"0\"/>" + tx("Data!$B$1", "North") + fill(1)
        + "<c:cat>" + numRef("Data!$E$2:$E$5", {20, 40, 30, 50}, "d\\-mmm") + "</c:cat>" + val("Data!$B$2:$B$5", {10, 14, 9, 17}) + ext(0)
        + "</c:ser><c:ser><c:idx val=\"1\"/><c:order val=\"1\"/>" + tx("Data!$C$1", "South") + fill(2) + "<c:cat>"
        + numRef("Data!$E$2:$E$5", {20, 40, 30, 50}, "d\\-mmm") + "</c:cat>" + val("Data!$C$2:$C$5", {6, 8, 12, 7}) + ext(1) + "</c:ser>"
        + dLblsOff() + "<c:axId val=\"888888881\"/><c:axId val=\"888888882\"/></c:areaChart>"
        "<c:dateAx><c:axId val=\"888888881\"/><c:scaling><c:orientation val=\"minMax\"/></c:scaling><c:delete val=\"0\"/><c:axPos val=\"b\"/>"
        "<c:numFmt formatCode=\"d\\-mmm\" sourceLinked=\"1\"/><c:majorTickMark val=\"none\"/><c:minorTickMark val=\"none\"/><c:tickLblPos val=\"nextTo\"/>"
        + QByteArray(kNoShape) + kGreyText + "<c:crossAx val=\"888888882\"/><c:crosses val=\"autoZero\"/><c:auto val=\"1\"/><c:lblOffset val=\"100\"/>"
        "<c:baseTimeUnit val=\"days\"/></c:dateAx>" + valAx(888888882, 888888881, true, "l", "autoZero", "midCat") + tail();
}

// 11. Lines with data labels, drop lines and smoothing.
inline QByteArray labelledLines()
{
    return QByteArray(kRoot) + "<c:chart>" + title("Trend") + "<c:plotArea><c:layout/><c:lineChart><c:grouping val=\"standard\"/><c:varyColors val=\"0\"/>"
        "<c:ser><c:idx val=\"0\"/><c:order val=\"0\"/>" + tx("Data!$B$1", "North") + lineLook(1)
        + "<c:marker><c:symbol val=\"diamond\"/><c:size val=\"8\"/></c:marker>"
          "<c:dLbls><c:dLbl><c:idx val=\"2\"/><c:delete val=\"1\"/></c:dLbl><c:numFmt formatCode=\"0.0\" sourceLinked=\"0\"/>" + QByteArray(kNoShape)
        + kGreyText + "<c:dLblPos val=\"t\"/><c:showLegendKey val=\"0\"/><c:showVal val=\"1\"/><c:showCatName val=\"0\"/><c:showSerName val=\"0\"/>"
          "<c:showPercent val=\"0\"/><c:showBubbleSize val=\"0\"/></c:dLbls>" + cat() + val("Data!$B$2:$B$5", {10, 14, 9, 17}) + "<c:smooth val=\"1\"/>" + ext(0)
        + "</c:ser>" + dLblsOff() + "<c:dropLines><c:spPr><a:ln w=\"9525\"><a:solidFill><a:schemeClr val=\"tx1\"><a:lumMod val=\"35000\"/>"
          "<a:lumOff val=\"65000\"/></a:schemeClr></a:solidFill></a:ln></c:spPr></c:dropLines><c:marker val=\"1\"/><c:axId val=\"999999991\"/>"
          "<c:axId val=\"999999992\"/></c:lineChart>" + catAx(999999991, 999999992) + valAx(999999992, 999999991) + tail();
}

struct Fixture {
    const char *name;
    QByteArray (*build)();
};

inline QList<Fixture> all()
{
    return {{"combo", combo},       {"doughnut", doughnut}, {"scatterTrend", scatterTrend}, {"bubble", bubble},   {"radar", radar},
            {"stock", stock},       {"column3d", column3d}, {"contour", contour},           {"barOfPie", barOfPie}, {"dateAreas", dateAreas},
            {"labelledLines", labelledLines}};
}

// The data sheet the charts read: A1:E5.
inline QByteArray dataRows()
{
    const auto text = [](const char *ref, const char *t) {
        return QByteArray("<c r=\"") + ref + "\" t=\"inlineStr\"><is><t>" + t + "</t></is></c>";
    };
    const auto num = [](const char *ref, double v) {
        return QByteArray("<c r=\"") + ref + "\"><v>" + QByteArray::number(v, 'g', 15) + "</v></c>";
    };
    QByteArray rows = "<row r=\"1\">" + text("A1", "Quarter") + text("B1", "North") + text("C1", "South") + text("D1", "East") + text("E1", "Size") + "</row>";
    const double b[] = {10, 14, 9, 17}, c[] = {6, 8, 12, 7}, d[] = {4, 5, 3, 9}, e[] = {20, 40, 30, 50};
    for (int i = 0; i < 4; ++i) {
        const QByteArray r = QByteArray::number(i + 2);
        rows += "<row r=\"" + r + "\">" + text(("A" + r).constData(), qPrintable(QStringLiteral("Q%1").arg(i + 1))) + num(("B" + r).constData(), b[i])
            + num(("C" + r).constData(), c[i]) + num(("D" + r).constData(), d[i]) + num(("E" + r).constData(), e[i]) + "</row>";
    }
    return rows;
}

} // namespace QindaOffice::Test::XlCharts
