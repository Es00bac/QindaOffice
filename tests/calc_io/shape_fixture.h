// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// moc does not need native XML fixture bodies (its macro lexer misreads raw XML).
#ifndef Q_MOC_RUN
#include "picture_fixture.h"
#include <QFile>
#include <QTemporaryDir>
namespace QindaOffice::Test::ShapeFixture {
const QString xdr = QStringLiteral("http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing");
const QString a = QString::fromUtf16(Ooxml::Ns::A), r = QString::fromUtf16(Ooxml::Ns::R);
inline QByteArray input()
{
    auto fixture = PictureFixture::fixture();
    const auto tree = Ooxml::parseXml(fixture.parts[0].data);
    const auto picture = tree->elements().first()->clone();
    // Independently authored DrawingML, deliberately using nonsequential IDs
    // and placing a shape below a picture and its attached connector above it.
    const auto source = Ooxml::parseXml(QByteArrayLiteral(R"XML(<xdr:wsDr xmlns:xdr="http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing" xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships">
<xdr:oneCellAnchor><xdr:from><xdr:col>2</xdr:col><xdr:colOff>12345</xdr:colOff><xdr:row>3</xdr:row><xdr:rowOff>23456</xdr:rowOff></xdr:from><xdr:ext cx="1905000" cy="952500"/>
<xdr:sp><xdr:nvSpPr><xdr:cNvPr id="42" name="Native text" descr="Keep description"><a:hlinkClick r:id="link"/></xdr:cNvPr><xdr:cNvSpPr txBox="1"><a:spLocks noMove="1"/></xdr:cNvSpPr></xdr:nvSpPr><xdr:spPr><a:xfrm rot="1800000"><a:off x="777" y="888"/><a:ext cx="1905000" cy="952500"/></a:xfrm><a:prstGeom prst="roundRect"><a:avLst/></a:prstGeom><a:blipFill><a:blip r:embed="photo"/><a:stretch><a:fillRect/></a:stretch></a:blipFill><a:ln w="12700"><a:solidFill><a:schemeClr val="accent2"/></a:solidFill></a:ln></xdr:spPr><xdr:txBody><a:bodyPr wrap="square"/><a:lstStyle/><a:p><a:r><a:rPr b="1" lang="fr-FR"><a:solidFill><a:schemeClr val="accent1"/></a:solidFill><a:latin typeface="+mn-lt"/></a:rPr><a:t>Keep </a:t></a:r><a:r><a:rPr i="1"/><a:t>format</a:t></a:r></a:p></xdr:txBody></xdr:sp><xdr:clientData fLocksWithSheet="0" fPrintsWithSheet="1"/></xdr:oneCellAnchor>
<xdr:oneCellAnchor><xdr:from><xdr:col>3</xdr:col><xdr:colOff>0</xdr:colOff><xdr:row>8</xdr:row><xdr:rowOff>0</xdr:rowOff></xdr:from><xdr:ext cx="1905000" cy="0"/><xdr:cxnSp><xdr:nvCxnSpPr><xdr:cNvPr id="43" name="Connection"/><xdr:cNvCxnSpPr><a:stCxn id="42" idx="0"/><a:endCxn id="1" idx="0"/></xdr:cNvCxnSpPr></xdr:nvCxnSpPr><xdr:spPr><a:prstGeom prst="line"><a:avLst/></a:prstGeom><a:ln w="12700"><a:solidFill><a:srgbClr val="000000"/></a:solidFill><a:tailEnd type="triangle"/></a:ln></xdr:spPr></xdr:cxnSp><xdr:clientData/></xdr:oneCellAnchor>
</xdr:wsDr>)XML"));
    source->children.insert(1, {picture, {}});
    fixture.parts[0].data = Ooxml::serializeDocument(*source);
    return fixture.build();
}
inline QString saveInput(const QTemporaryDir &dir)
{
    const auto path = dir.filePath(QStringLiteral("input.xlsx"));
    QFile file(path); if (!file.open(QIODevice::WriteOnly)) return {};
    file.write(input()); return path;
}
inline const Ooxml::XmlElement *connection(const Ooxml::XmlElement &tree, const char16_t *name)
{ return tree.descendant(a, name); }
}

#endif
