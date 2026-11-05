// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "excel_package.h"
#include <QBuffer>
#include <QImage>

namespace QindaOffice::Test::PictureFixture {
inline QByteArray picture(QColor color = Qt::blue)
{
    QImage image(40, 20, QImage::Format_RGB32); image.fill(color);
    QByteArray bytes; QBuffer buffer(&bytes); buffer.open(QIODevice::WriteOnly); image.save(&buffer, "PNG"); return bytes;
}
inline QByteArray marker(const QByteArray &kind, int row, int col, int dx, int dy)
{
    return '<' + kind + "><s:col>" + QByteArray::number(col) + "</s:col><s:colOff>" + QByteArray::number(dx)
        + "</s:colOff><s:row>" + QByteArray::number(row) + "</s:row><s:rowOff>" + QByteArray::number(dy) + "</s:rowOff></" + kind + '>';
}
inline ExcelWorkbook fixture()
{
    ExcelWorkbook book;
    ExcelSheet sheet(QStringLiteral("Pictures"));
    sheet.afterData = "<drawing r:id=\"art\"/>";
    sheet.rels = {{QStringLiteral("art"), officeRel("drawing"), QStringLiteral("odd/art/objects.xml")}};
    book.sheets.append(sheet);
    QByteArray anchors;
    const QList<QByteArray> modes{"oneCellAnchor", "twoCellAnchor", "twoCellAnchor", "twoCellAnchor", "absoluteAnchor"};
    for (int i = 0; i < modes.size(); ++i) {
        anchors += '<' + QByteArray("s:") + modes[i];
        if (i == 2) anchors += " editAs=\"oneCell\"";
        if (i == 3) anchors += " editAs=\"absolute\"";
        anchors += '>';
        if (i == 4) anchors += "<s:pos x=\"1234567\" y=\"2345678\"/>";
        else anchors += marker("s:from", 3, 2, 9526, 19051);
        if (i >= 1 && i <= 3) anchors += marker("s:to", 9, 5, 28576, 38101);
        else anchors += "<s:ext cx=\"1905001\" cy=\"952501\"/>";
        anchors += "<s:pic><s:nvPicPr><s:cNvPr id=\"" + QByteArray::number(i + 1) + "\" name=\"Keep " + QByteArray::number(i) + "\" descr=\"Source description\"><d:hlinkClick z:id=\"link\"/></s:cNvPr>"
            "<s:cNvPicPr><d:picLocks noChangeAspect=\"1\" noCrop=\"1\"/></s:cNvPicPr></s:nvPicPr>"
            "<s:blipFill><d:blip z:embed=\"photo\"><d:extLst><d:ext uri=\"urn:picture-test\"><test:detail xmlns:test=\"urn:test\" value=\"kept\"/></d:ext></d:extLst></d:blip>"
            "<d:srcRect l=\"25000\" t=\"10000\" r=\"-10000\" b=\"0\"/><d:stretch><d:fillRect/></d:stretch></s:blipFill>"
            "<s:spPr><d:xfrm rot=\"5400000\" flipH=\"1\" flipV=\"true\"><d:off x=\"777\" y=\"888\"/><d:ext cx=\"1905001\" cy=\"952501\"/></d:xfrm>"
            "<d:prstGeom prst=\"rect\"><d:avLst/></d:prstGeom><d:ln w=\"12700\"><d:solidFill><d:srgbClr val=\"123456\"/></d:solidFill></d:ln>"
            "<d:effectLst><d:outerShdw blurRad=\"10000\" dist=\"20000\" dir=\"2700000\"><d:srgbClr val=\"000000\"/></d:outerShdw></d:effectLst></s:spPr></s:pic>"
            "<s:clientData fLocksWithSheet=\"0\" fPrintsWithSheet=\"0\"/></s:" + modes[i] + '>';
    }
    const QByteArray xml = "<s:wsDr xmlns:s=\"http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing\" xmlns:d=\"http://schemas.openxmlformats.org/drawingml/2006/main\" xmlns:z=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">" + anchors + "</s:wsDr>";
    book.parts.append({QStringLiteral("odd/art/objects.xml"), xml, QStringLiteral("application/vnd.openxmlformats-officedocument.drawing+xml"),
        {{QStringLiteral("photo"), officeRel("image"), QStringLiteral("odd/assets/picture.png")},
         {QStringLiteral("link"), officeRel("hyperlink"), QStringLiteral("https://example.org/picture"), true}}});
    book.parts.append({QStringLiteral("odd/assets/picture.png"), picture(), QStringLiteral("image/png"), {}});
    return book;
}
}
