// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "excel_package.h"
#include "chart_ex.h"
#include "chart_new.h"
#include <QBuffer>
#include <QImage>
namespace ChartAnchorFixture {
using namespace QindaOffice;
using namespace QindaOffice::Test;
inline QByteArray marker(const QByteArray &tag, int row, int col, int dx, int dy)
{
    return "<s:" + tag + "><s:col>" + QByteArray::number(col) + "</s:col><s:colOff>" + QByteArray::number(dx)
        + "</s:colOff><s:row>" + QByteArray::number(row) + "</s:row><s:rowOff>" + QByteArray::number(dy) + "</s:rowOff></s:" + tag + '>';
}
inline QByteArray frame(int id, bool native = true)
{
    return "<s:graphicFrame macro=\"\"><s:nvGraphicFramePr><s:cNvPr id=\"" + QByteArray::number(id)
        + "\" name=\"Distribution\"><d:hlinkClick z:id=\"link\"/></s:cNvPr><s:cNvGraphicFramePr><d:graphicFrameLocks noChangeAspect=\"1\" noMove=\"1\"/></s:cNvGraphicFramePr></s:nvGraphicFramePr>"
          "<s:xfrm><d:off x=\"0\" y=\"0\"/><d:ext cx=\"0\" cy=\"0\"/></s:xfrm><d:graphic><d:graphicData uri=\""
        + (native ? Chart::Ex::ns().toUtf8() : QString::fromUtf16(Ooxml::Ns::C).toUtf8()) + "\">"
        + (native ? "<modern:chart z:id=\"native\"/>" : "<c:chart z:id=\"classic\"/>") + "</d:graphicData></d:graphic></s:graphicFrame>";
}
inline QByteArray picture(int id)
{
    return "<s:pic><s:nvPicPr><s:cNvPr id=\"" + QByteArray::number(id) + "\" name=\"Fallback\"/><s:cNvPicPr/></s:nvPicPr>"
        "<s:blipFill><d:blip z:embed=\"fallback\"/><d:stretch><d:fillRect/></d:stretch></s:blipFill>"
        "<s:spPr><d:prstGeom prst=\"rect\"><d:avLst/></d:prstGeom></s:spPr></s:pic>";
}
inline QByteArray anchor(const QByteArray &mode, const QByteArray &object, const QByteArray &editAs = {})
{
    QByteArray xml = "<s:" + mode + (editAs.isEmpty() ? QByteArray() : " editAs=\"" + editAs + '"') + '>';
    xml += mode == "absoluteAnchor" ? QByteArray("<s:pos x=\"1234567\" y=\"2345678\"/>") : marker("from", 3, 2, 9526, 19051);
    xml += mode == "twoCellAnchor" ? marker("to", 9, 5, 28576, 38101) : QByteArray("<s:ext cx=\"1905001\" cy=\"952501\"/>");
    return xml + object + "<s:clientData fLocksWithSheet=\"0\" fPrintsWithSheet=\"0\"/></s:" + mode + '>';
}
inline QByteArray drawing(const QByteArray &contents)
{
    return "<s:wsDr xmlns:s=\"http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing\" xmlns:d=\"http://schemas.openxmlformats.org/drawingml/2006/main\""
        " xmlns:z=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" xmlns:mc=\"http://schemas.openxmlformats.org/markup-compatibility/2006\""
        " xmlns:c=\"http://schemas.openxmlformats.org/drawingml/2006/chart\" xmlns:modern=\"http://schemas.microsoft.com/office/drawing/2014/chartex\" mc:Ignorable=\"modern\">" + contents + "</s:wsDr>";
}
inline ExcelWorkbook fixture()
{
    ExcelWorkbook book; ExcelSheet sheet(QStringLiteral("Data")); sheet.afterData = "<drawing r:id=\"art\"/>";
    sheet.rels = {{QStringLiteral("art"), officeRel("drawing"), QStringLiteral("odd/art/drawing.xml")}}; book.sheets.append(sheet);
    QByteArray anchors = anchor("oneCellAnchor", frame(1)) + anchor("twoCellAnchor", frame(2))
        + anchor("twoCellAnchor", frame(3), "oneCell") + anchor("twoCellAnchor", frame(4), "absolute") + anchor("absoluteAnchor", frame(5));
    anchors += "<mc:AlternateContent><mc:Choice Requires=\"modern\">" + anchor("oneCellAnchor", frame(6))
        + "</mc:Choice><mc:Fallback>" + anchor("oneCellAnchor", picture(7)) + "</mc:Fallback></mc:AlternateContent>";
    anchors += anchor("oneCellAnchor", "<mc:AlternateContent><mc:Choice Requires=\"modern\">" + frame(8)
        + "</mc:Choice><mc:Fallback>" + frame(9, false) + "</mc:Fallback></mc:AlternateContent>");
    book.parts.append({QStringLiteral("odd/art/drawing.xml"), drawing(anchors), QStringLiteral("application/vnd.openxmlformats-officedocument.drawing+xml"),
        {{QStringLiteral("native"), QStringLiteral("http://schemas.microsoft.com/office/2014/relationships/chartEx"), QStringLiteral("odd/charts/native.xml")},
         {QStringLiteral("classic"), officeRel("chart"), QStringLiteral("odd/charts/classic.xml")},
         {QStringLiteral("fallback"), officeRel("image"), QStringLiteral("odd/media/fallback.png")},
         {QStringLiteral("link"), officeRel("hyperlink"), QStringLiteral("https://example.org/chart"), true}}});
    Chart::NewSeries series; series.values = {1, 2, 3, 5, 8, 13}; Chart::NewChart chart; chart.kindId = QStringLiteral("histogram"); chart.series = {series};
    book.parts.append({QStringLiteral("odd/charts/native.xml"), Ooxml::serializeDocument(*Chart::newChartSpace(chart)), QStringLiteral("application/vnd.ms-office.chartex+xml"), {}});
    chart.kindId = QStringLiteral("column.clustered");
    book.parts.append({QStringLiteral("odd/charts/classic.xml"), Ooxml::serializeDocument(*Chart::newChartSpace(chart)), QStringLiteral("application/vnd.openxmlformats-officedocument.drawingml.chart+xml"), {}});
    QImage image(20, 10, QImage::Format_RGB32); image.fill(Qt::blue); QByteArray png; QBuffer bytes(&png); bytes.open(QIODevice::WriteOnly); image.save(&bytes, "PNG");
    book.parts.append({QStringLiteral("odd/media/fallback.png"), png, QStringLiteral("image/png"), {}});
    return book;
}
}
