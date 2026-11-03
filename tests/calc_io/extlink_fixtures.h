// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Excel-shaped packages for the M103 gates (D-119), built by hand: Jan/Feb/Mar
// 2026 with a Summary that reads them across (3-D references, a span name and
// a span formula name) and a workbook with an externalLink part for
// Book2.xlsx (sheetNames, definedNames, a sheetDataSet for Sheet1 only).
// No binary file, and none of the owner's documents, enters the repository.

#include "excel_package.h"

#include "workbook.h"

namespace QindaOffice::Test::ExtLink {


const QString kWorkbook = QStringLiteral("xl/workbook.xml");

inline QByteArray xmlHead()
{
    return QByteArrayLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n");
}

inline QByteArray smlRoot()
{
    return QByteArrayLiteral("xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" "
                             "xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"");
}

// B2 and B3 of a month sheet.
inline QByteArray monthRows(int b2, int b3)
{
    return "<row r=\"2\"><c r=\"B2\"><v>" + QByteArray::number(b2) + "</v></c></row><row r=\"3\"><c r=\"B3\"><v>"
        + QByteArray::number(b3) + "</v></c></row>";
}

inline QByteArray formulaCell(const QByteArray &ref, const QByteArray &formula, const QByteArray &cached)
{
    return "<c r=\"" + ref + "\"><f>" + formula + "</f><v>" + cached + "</v></c>";
}

// Jan/Feb/Mar 2026 (B2 = 100/200/300, B3 = 1/2/3), North/South/East (A1 = 1/2/3)
// and a Summary that reads them across. Excel's own spellings throughout.
inline ExcelWorkbook spanBook()
{
    ExcelWorkbook book;
    book.sheets = {ExcelSheet(QStringLiteral("Jan 2026"), monthRows(100, 1)),
                   ExcelSheet(QStringLiteral("Feb 2026"), monthRows(200, 2)),
                   ExcelSheet(QStringLiteral("Mar 2026"), monthRows(300, 3)),
                   ExcelSheet(QStringLiteral("North"), "<row r=\"1\"><c r=\"A1\"><v>1</v></c></row>"),
                   ExcelSheet(QStringLiteral("South"), "<row r=\"1\"><c r=\"A1\"><v>2</v></c></row>"),
                   ExcelSheet(QStringLiteral("East"), "<row r=\"1\"><c r=\"A1\"><v>3</v></c></row>")};
    book.sheets.append(ExcelSheet(
        QStringLiteral("Summary"),
        "<row r=\"1\">" + formulaCell("A1", "SUM('Jan 2026:Mar 2026'!B2)", "600") + "</row>"
            "<row r=\"2\">" + formulaCell("A2", "AVERAGE('Jan 2026:Mar 2026'!B2:B3)", "101") + "</row>"
            "<row r=\"3\">" + formulaCell("A3", "SUM(Q1Total)", "600") + "</row>"
            "<row r=\"4\">" + formulaCell("A4", "Q1Formula", "606") + "</row>"
            "<row r=\"5\">" + formulaCell("A5", "_xlfn.STDEV.S('Jan 2026:Mar 2026'!B2)", "100") + "</row>"
            "<row r=\"6\">" + formulaCell("A6", "SUM(North:East!A1)", "6") + "</row>"
            "<row r=\"7\">" + formulaCell("A7", "COUNT('Jan 2026:Mar 2026'!$B$2:$B$3)", "6") + "</row>"));
    book.definedNames = QByteArrayLiteral("<definedName name=\"Q1Total\">'Jan 2026:Mar 2026'!$B$2</definedName>"
                                          "<definedName name=\"Q1Formula\">SUM('Jan 2026:Mar 2026'!$B$2:$B$3)</definedName>");
    return book;
}

// The externalLink part Excel writes for Book2.xlsx: sheets Sheet1 and Sheet2,
// one name, and a cache for Sheet1 only.
inline QByteArray externalLinkPart()
{
    return xmlHead() + "<externalLink " + smlRoot()
        + "><externalBook r:id=\"rId1\"><sheetNames><sheetName val=\"Sheet1\"/><sheetName val=\"Sheet2\"/></sheetNames>"
          "<definedNames><definedName name=\"Total\" refersTo=\"=Sheet1!$A$1\"/></definedNames>"
          "<sheetDataSet><sheetData sheetId=\"0\"><row r=\"1\"><cell r=\"A1\"><v>10</v></cell>"
          "<cell r=\"B1\" t=\"str\"><v>hello</v></cell></row><row r=\"2\"><cell r=\"A2\"><v>20</v></cell></row>"
          "<row r=\"3\"><cell r=\"A3\"><v>30</v></cell></row></sheetData></sheetDataSet></externalBook></externalLink>";
}

inline void addExternalLink(ExcelWorkbook *book, int number, const QString &target, const QByteArray &part)
{
    const QString name = QStringLiteral("xl/externalLinks/externalLink%1.xml").arg(number);
    book->parts.append({name, part, smlType("externalLink+xml"),
                        {{QStringLiteral("rId1"), officeRel("externalLinkPath"), target, true}}});
    book->workbookRels.append({QStringLiteral("rIdExt%1").arg(number), officeRel("externalLink"), name});
}

inline ExcelWorkbook linkBook()
{
    ExcelWorkbook book;
    book.sheets = {ExcelSheet(
        QStringLiteral("Calc"),
        "<row r=\"1\">" + formulaCell("A1", "[1]Sheet1!A1*2", "20") + "</row>"
            "<row r=\"2\">" + formulaCell("A2", "SUM([1]Sheet1!A1:A3)", "60") + "</row>"
            "<row r=\"3\"><c r=\"A3\" t=\"str\"><f>[1]Sheet1!B1</f><v>hello</v></c></row>"
            "<row r=\"4\">" + formulaCell("A4", "[1]!Total", "10") + "</row>"
            "<row r=\"5\"><c r=\"A5\" t=\"e\"><f>[1]Sheet2!A1</f><v>#REF!</v></c></row>")};
    addExternalLink(&book, 1, QStringLiteral("Book2.xlsx"), externalLinkPart());
    book.afterSheets = QByteArrayLiteral("<externalReferences><externalReference r:id=\"rIdExt1\"/></externalReferences>");
    return book;
}

inline QString formulaOf(const Calc::Workbook &wb, qint32 sheet, const Calc::CellAddr &addr)
{
    const Calc::Cell *cell = wb.sheetAt(sheet).cellAt(addr);
    return cell != nullptr ? cell->formula : QString();
}


} // namespace QindaOffice::Test::ExtLink
