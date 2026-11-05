// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "pivot_fixtures.h"
namespace QindaOffice::Test {
// Excel-shaped import fixture independent of the selector writer: the x14
// cache identity deliberately differs from workbook cacheId, the view shares
// its definition part with an opaque entry, and MC wraps the graphic frame
// inside the anchor rather than wrapping the anchor itself.
inline ExcelWorkbook nativeSlicerBook()
{
    auto book = regionsByProductBook();
    for (auto &part : book.parts) if (part.name.contains(QStringLiteral("pivotCacheDefinition")))
        part.data.replace("pivotCacheId=\"1\"", "pivotCacheId=\"42\"");
    auto &sheet = book.sheets[1];
    sheet.rootAttributes += QByteArrayLiteral(" xmlns:x14=\"http://schemas.microsoft.com/office/spreadsheetml/2009/9/main\"");
    sheet.rels.append({QStringLiteral("rIdSelectorDrawing"), officeRel("drawing"), QStringLiteral("xl/drawings/selectors.xml")});
    sheet.rels.append({QStringLiteral("rIdSelectors"), QStringLiteral("http://schemas.microsoft.com/office/2007/relationships/slicer"), QStringLiteral("xl/slicers/native.xml")});
    sheet.afterData += QByteArrayLiteral("<drawing r:id=\"rIdSelectorDrawing\"/><extLst><ext uri=\"{A8765BA9-456A-4dab-B4F3-ACF838C121DE}\"><x14:slicerList><x14:slicer r:id=\"rIdSelectors\"/></x14:slicerList></ext></extLst>");
    book.workbookRootAttributes += QByteArrayLiteral(" xmlns:x14=\"http://schemas.microsoft.com/office/spreadsheetml/2009/9/main\"");
    book.workbookRels.append({QStringLiteral("rIdSelectorCache"), QStringLiteral("http://schemas.microsoft.com/office/2007/relationships/slicerCache"), QStringLiteral("xl/slicerCaches/native.xml")});
    book.afterCalcPr += QByteArrayLiteral("<extLst><ext uri=\"{BBE1A952-AA13-448e-AADC-164F8A28A991}\"><x14:slicerCaches><x14:slicerCache r:id=\"rIdSelectorCache\"/></x14:slicerCaches></ext></extLst>");
    book.parts.append({QStringLiteral("xl/slicerCaches/native.xml"), QByteArrayLiteral(
        "<slicerCacheDefinition xmlns=\"http://schemas.microsoft.com/office/spreadsheetml/2009/9/main\" xmlns:xr10=\"http://schemas.microsoft.com/office/spreadsheetml/2016/revision10\" xmlns:test=\"urn:qinda:selector-test\" xmlns:mc=\"http://schemas.openxmlformats.org/markup-compatibility/2006\" mc:Ignorable=\"test\" test:preserve=\"cache\" name=\"Slicer_Region\" sourceName=\"Region\" xr10:uid=\"{CA8D448D-53C1-4F10-922A-899C3B240F31}\">"
        "<pivotTables><pivotTable tabId=\"2\" name=\"PivotTable1\"/></pivotTables><data><tabular pivotCacheId=\"42\"><items count=\"3\"><i x=\"0\" s=\"1\"/><i x=\"2\" s=\"1\"/><i x=\"1\" s=\"1\"/></items></tabular></data></slicerCacheDefinition>"),
        QStringLiteral("application/vnd.ms-excel.slicerCache+xml"), {}});
    book.parts.append({QStringLiteral("xl/slicers/native.xml"), QByteArrayLiteral(
        "<slicers xmlns=\"http://schemas.microsoft.com/office/spreadsheetml/2009/9/main\" xmlns:xr10=\"http://schemas.microsoft.com/office/spreadsheetml/2016/revision10\" xmlns:test=\"urn:qinda:selector-test\" xmlns:mc=\"http://schemas.openxmlformats.org/markup-compatibility/2006\" mc:Ignorable=\"test\">"
        "<slicer name=\"RegionView\" cache=\"Slicer_Region\" caption=\"Region choices\" rowHeight=\"228600\" xr10:uid=\"{A11D2A8E-B6B3-441D-BE56-9BC22E7D14C5}\" test:preserve=\"view\"/>"
        "<slicer name=\"OpaqueView\" cache=\"Slicer_Region\" caption=\"Retained extension view\" rowHeight=\"228600\" level=\"0\" xr10:uid=\"{502F7ED5-D9A8-4BDA-886E-F0B34DD02342}\"/></slicers>"), QStringLiteral("application/vnd.ms-excel.slicer+xml"), {}});
    book.parts.append({QStringLiteral("xl/drawings/selectors.xml"), QByteArrayLiteral(
        "<xdr:wsDr xmlns:xdr=\"http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing\" xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" xmlns:mc=\"http://schemas.openxmlformats.org/markup-compatibility/2006\" xmlns:sle=\"http://schemas.microsoft.com/office/drawing/2010/slicer\">"
        "<xdr:oneCellAnchor><xdr:from><xdr:col>6</xdr:col><xdr:colOff>0</xdr:colOff><xdr:row>2</xdr:row><xdr:rowOff>0</xdr:rowOff></xdr:from><xdr:ext cx=\"2286000\" cy=\"2571750\"/><mc:AlternateContent><mc:Choice Requires=\"sle\">"
        "<xdr:graphicFrame><xdr:nvGraphicFramePr><xdr:cNvPr id=\"12\" name=\"RegionView\"><a:hlinkClick r:id=\"rIdHelp\"/></xdr:cNvPr><xdr:cNvGraphicFramePr/></xdr:nvGraphicFramePr><xdr:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"0\" cy=\"0\"/></xdr:xfrm><a:graphic><a:graphicData uri=\"http://schemas.microsoft.com/office/drawing/2010/slicer\"><sle:slicer name=\"RegionView\"/></a:graphicData></a:graphic></xdr:graphicFrame>"
        "</mc:Choice><mc:Fallback><xdr:sp><xdr:nvSpPr><xdr:cNvPr id=\"12\" name=\"RegionView\"/><xdr:cNvSpPr/></xdr:nvSpPr><xdr:spPr><a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom></xdr:spPr></xdr:sp></mc:Fallback></mc:AlternateContent><xdr:clientData/></xdr:oneCellAnchor></xdr:wsDr>"),
        QStringLiteral("application/vnd.openxmlformats-officedocument.drawing+xml"),
        {{QStringLiteral("rIdHelp"), officeRel("hyperlink"), QStringLiteral("https://example.test/help"), true}}});
    return book;
}
}
