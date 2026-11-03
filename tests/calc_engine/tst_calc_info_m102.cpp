// SPDX-License-Identifier: GPL-3.0-or-later
// M102 (D-118): CELL and INFO (every info_type the workbook can answer),
// EUROCONVERT, and FILTERXML over an XPath 1.0 subset. Expected values are
// worked by hand from Microsoft's documentation; the rows LibreOffice agrees
// on are in fixtures/functions/functions_m102.tsv (tst_calc_functions).

#include "m102_support.h"

#include <QSysInfo>

using namespace QindaOffice::Calc;
using namespace M102;

class CalcInfoM102Test : public QObject {
    Q_OBJECT
private slots:
    void cellAddressRowColumnAndContents();
    void cellFormatCodes();
    void cellProtectionPrefixAndWidth();
    void cellFilenameAndOtherSheets();
    void cellRefusesWhatItDoesNotKnow();
    void infoAnswers();
    void euroConvert();
    void filterXmlSelectsNodes();
    void filterXmlPredicatesAndAxes();
    void filterXmlFunctionsAndTypes();
    void filterXmlRefusals();
};

namespace {

Workbook block()
{
    Workbook book;
    fillBlock(book);
    return book;
}

qint32 styled(Workbook &book, const QString &format, int alignment = 0, bool locked = true)
{
    CellStyle style;
    style.numberFormat = format;
    style.alignment = alignment;
    style.locked = locked;
    return book.addStyle(style);
}

QString text(Workbook &book, const QString &formula)
{
    return toText(eval(book, formula));
}

} // namespace

void CalcInfoM102Test::cellAddressRowColumnAndContents()
{
    Workbook book = block();
    M102_CHECK(book, "CELL(\"address\",B3)", "$B$3");
    M102_CHECK(book, "CELL(\"address\",A1:C3)", "$A$1");                   // the top-left cell of a range
    M102_CHECK(book, "CELL(\"address\",XFD1048576)", "$XFD$1048576");
    M102_CHECK(book, "CELL(\"col\",C5)", "3");
    M102_CHECK(book, "CELL(\"row\",C5)", "5");
    M102_CHECK(book, "CELL(\"contents\",A2)", "4");
    M102_CHECK(book, "CELL(\"contents\",E1)", "ant");
    M102_CHECK(book, "CELL(\"contents\",A9)", "0");                         // a blank shows as 0 in the cell
    M102_CHECK(book, "CELL(\"type\",A1)", "v");
    M102_CHECK(book, "CELL(\"type\",E1)", "l");
    M102_CHECK(book, "CELL(\"type\",A9)", "b");
    M102_CHECK(book, "CELL(\"TYPE\",A1)", "v");                              // info_type ignores case
    M102_CHECK(book, "CELL(\" row \",A4)", "4");
    // Without a reference: the cell the formula is in (AE301 is the scratch cell).
    M102_CHECK(book, "CELL(\"address\")", "$AE$301");
    M102_CHECK(book, "CELL(\"col\")", "31");
    M102_CHECK(book, "CELL(\"row\")+CELL(\"col\")", "332");
    M102_CHECK(book, "CELL(\"type\",A1/0)", "#DIV/0!");
    // A formula cell's type is its result's.
    QVERIFY(book.setCellInput(0, {20, 0}, QStringLiteral("=\"x\"&\"y\"")));
    QVERIFY(book.setCellInput(0, {21, 0}, QStringLiteral("=1+1")));
    M102_CHECK(book, "CELL(\"type\",A21)", "l");
    M102_CHECK(book, "CELL(\"type\",A22)", "v");
    M102_CHECK(book, "CELL(\"contents\",A21)", "xy");
    // CELL follows its reference's cell edits: it is volatile.
    QVERIFY(book.setCellInput(0, {23, 0}, QStringLiteral("=CELL(\"contents\",B1)")));
    QCOMPARE(book.cellValue(0, 23, 0), Value(2.0));
    book.setCellValue(0, {0, 1}, 77.0);
    QCOMPARE(book.cellValue(0, 23, 0), Value(77.0));
}

void CalcInfoM102Test::cellFormatCodes()
{
    Workbook book = block();
    const QList<QPair<QString, QString>> formats = {
        {QStringLiteral("General"), QStringLiteral("G")},
        {QStringLiteral("0"), QStringLiteral("F0")},
        {QStringLiteral("0.00"), QStringLiteral("F2")},
        {QStringLiteral("#,##0"), QStringLiteral(",0")},
        {QStringLiteral("#,##0.00"), QStringLiteral(",2")},
        {QStringLiteral("$#,##0_);($#,##0)"), QStringLiteral("C0")},
        {QStringLiteral("$#,##0_);[Red]($#,##0)"), QStringLiteral("C0-")},
        {QStringLiteral("$#,##0.00_);($#,##0.00)"), QStringLiteral("C2")},
        {QStringLiteral("$#,##0.00_);[Red]($#,##0.00)"), QStringLiteral("C2-")},
        {QStringLiteral("0%"), QStringLiteral("P0")},
        {QStringLiteral("0.00%"), QStringLiteral("P2")},
        {QStringLiteral("0.00E+00"), QStringLiteral("S2")},
        {QStringLiteral("# ?/?"), QStringLiteral("G")},
        {QStringLiteral("# ??/??"), QStringLiteral("G")},
        {QStringLiteral("m/d/yy"), QStringLiteral("D4")},
        {QStringLiteral("mm/dd/yy"), QStringLiteral("D4")},
        {QStringLiteral("m/d/yy h:mm"), QStringLiteral("D4")},
        {QStringLiteral("d-mmm-yy"), QStringLiteral("D1")},
        {QStringLiteral("dd-mmm-yy"), QStringLiteral("D1")},
        {QStringLiteral("d-mmm"), QStringLiteral("D2")},
        {QStringLiteral("dd-mmm"), QStringLiteral("D2")},
        {QStringLiteral("mmm-yy"), QStringLiteral("D3")},
        {QStringLiteral("mm/dd"), QStringLiteral("D5")},
        {QStringLiteral("h:mm AM/PM"), QStringLiteral("D7")},
        {QStringLiteral("h:mm:ss AM/PM"), QStringLiteral("D6")},
        {QStringLiteral("h:mm"), QStringLiteral("D9")},
        {QStringLiteral("h:mm:ss"), QStringLiteral("D8")},
        {QStringLiteral("0.0;[Red]-0.0"), QStringLiteral("F1-")},                // coloured negatives
        {QStringLiteral("(0.00)"), QStringLiteral("F2()")},                      // parentheses on all numbers
        {QStringLiteral("0.00_);(0.00)"), QStringLiteral("F2")},                 // only on negatives: none appended
        {QStringLiteral("\"Qty \"0"), QStringLiteral("F0")},                     // literal text is not the pattern
        {QStringLiteral("@"), QStringLiteral("G")},
    };
    for (qsizetype i = 0; i < formats.size(); ++i) {
        book.sheetAt(0).setStyleIdAt({qint32(40 + i), 0}, styled(book, formats.at(i).first));
        const QString formula = QStringLiteral("CELL(\"format\",A%1)").arg(41 + i);
        QCOMPARE(text(book, formula), formats.at(i).second);
    }
    // colour and parentheses have their own types
    const qint32 red = styled(book, QStringLiteral("$#,##0_);[Red]($#,##0)"));
    const qint32 paren = styled(book, QStringLiteral("(#,##0)"));
    book.sheetAt(0).setStyleIdAt({10, 8}, red);
    book.sheetAt(0).setStyleIdAt({11, 8}, paren);
    M102_CHECK(book, "CELL(\"color\",I11)", "1");
    M102_CHECK(book, "CELL(\"parentheses\",I11)", "0");                          // negatives only
    M102_CHECK(book, "CELL(\"parentheses\",I12)", "1");
    M102_CHECK(book, "CELL(\"color\",I12)", "0");
    M102_CHECK(book, "CELL(\"format\",A1)", "G");
}

void CalcInfoM102Test::cellProtectionPrefixAndWidth()
{
    Workbook book = block();
    book.sheetAt(0).setStyleIdAt({0, 6}, styled(book, QStringLiteral("General"), 0, false)); // G1 unlocked
    M102_CHECK(book, "CELL(\"protect\",A1)", "1");                              // locked by default
    M102_CHECK(book, "CELL(\"protect\",G1)", "0");
    book.setCellValue(0, {0, 7}, QStringLiteral("left"));
    book.setCellValue(0, {1, 7}, QStringLiteral("mid"));
    book.setCellValue(0, {2, 7}, QStringLiteral("right"));
    book.setCellValue(0, {3, 7}, QStringLiteral("fill"));
    for (qint32 row = 0; row < 4; ++row) {
        book.sheetAt(0).setStyleIdAt({row, 7}, styled(book, QStringLiteral("General"), row == 0 ? 0 : (row == 1 ? 1 : (row == 2 ? 2 : 3))));
    }
    QCOMPARE(text(book, QStringLiteral("CELL(\"prefix\",H1)")), QStringLiteral("'"));
    QCOMPARE(text(book, QStringLiteral("CELL(\"prefix\",H2)")), QStringLiteral("^"));
    QCOMPARE(text(book, QStringLiteral("CELL(\"prefix\",H3)")), QStringLiteral("\""));
    QCOMPARE(text(book, QStringLiteral("CELL(\"prefix\",H4)")), QStringLiteral("\\"));
    QCOMPARE(text(book, QStringLiteral("CELL(\"prefix\",E1)")), QStringLiteral("'"));    // text at General alignment
    QCOMPARE(text(book, QStringLiteral("CELL(\"prefix\",A1)")), QString());               // a number: none
    QCOMPARE(text(book, QStringLiteral("CELL(\"prefix\",A9)")), QString());
    // width: the default column, then a column set to 124 px (17 characters)
    book.sheetAt(0).setColumnWidth(2, 124);
    QVERIFY(M102::check(book, QStringLiteral("TRANSPOSE(CELL(\"width\",C1))"), QStringLiteral("17,FALSE")));
    M102_CHECK(book, "INDEX(CELL(\"width\",C1),1)", "17");
    M102_CHECK(book, "INDEX(CELL(\"width\",C1),2)", "FALSE");
    QVERIFY(M102::check(book, QStringLiteral("CELL(\"width\",A1)"), QStringLiteral("13;TRUE")));
}

void CalcInfoM102Test::cellFilenameAndOtherSheets()
{
    Workbook book = block();
    book.addSheet(QStringLiteral("My Data"));
    QCOMPARE(text(book, QStringLiteral("CELL(\"filename\",A1)")), QString());
    QCOMPARE(text(book, QStringLiteral("CELL(\"address\",Sheet2!B3)")), QStringLiteral("#REF!")); // no such sheet
    QCOMPARE(text(book, QStringLiteral("CELL(\"address\",'My Data'!B3)")), QStringLiteral("'My Data'!$B$3"));
    book.setDocumentPath(QStringLiteral("/home/u/Budget 2026.xlsx"));
    QCOMPARE(text(book, QStringLiteral("CELL(\"filename\",A1)")), QStringLiteral("/home/u/[Budget 2026.xlsx]Sheet1"));
    QCOMPARE(text(book, QStringLiteral("CELL(\"filename\",'My Data'!A1)")), QStringLiteral("/home/u/[Budget 2026.xlsx]My Data"));
    QCOMPARE(text(book, QStringLiteral("CELL(\"address\",'My Data'!B3)")), QStringLiteral("'[Budget 2026.xlsx]My Data'!$B$3"));
    QCOMPARE(text(book, QStringLiteral("CELL(\"address\",A1)")), QStringLiteral("$A$1"));     // same sheet: just the cell
}

void CalcInfoM102Test::cellRefusesWhatItDoesNotKnow()
{
    Workbook book = block();
    M102_CHECK(book, "CELL(\"nothing\",A1)", "#VALUE!");
    M102_CHECK(book, "CELL(\"\",A1)", "#VALUE!");
    M102_CHECK(book, "CELL(\"row\",5)", "#VALUE!");                             // not a reference
    M102_CHECK(book, "CELL(\"row\",\"A1\")", "#VALUE!");
    M102_CHECK(book, "CELL(\"row\",(A1,B2))", "#VALUE!");
    M102_CHECK(book, "CELL(1/0,A1)", "#DIV/0!");
    M102_CHECK(book, "CELL(\"row\",1/0)", "#DIV/0!");
}

void CalcInfoM102Test::infoAnswers()
{
    Workbook book = block();
    M102_CHECK(book, "INFO(\"recalc\")", "Automatic");
    M102_CHECK(book, "INFO(\"release\")", "'16.0");
    M102_CHECK(book, "INFO(\"origin\")", "$A:$A$1");
    M102_CHECK(book, "INFO(\"numfile\")", "1");
    book.addSheet(QStringLiteral("Two"));
    M102_CHECK(book, "INFO(\"NUMFILE\")", "2");
    const QString system = text(book, QStringLiteral("INFO(\"system\")"));
#if defined(Q_OS_LINUX)
    QCOMPARE(system, QStringLiteral("linux"));
#else
    QVERIFY(!system.isEmpty());
#endif
    QCOMPARE(text(book, QStringLiteral("INFO(\"osversion\")")), QSysInfo::kernelType() + QLatin1Char(' ') + QSysInfo::kernelVersion());
    const QString directory = text(book, QStringLiteral("INFO(\"directory\")"));
    QVERIFY(directory.endsWith(QLatin1Char('/')));
    book.setDocumentPath(QStringLiteral("/home/u/docs/book.xlsx"));
    M102_CHECK(book, "INFO(\"directory\")", "/home/u/docs/");
    M102_CHECK(book, "INFO(\"memavail\")", "#N/A");                              // removed from Excel
    M102_CHECK(book, "INFO(\"totmem\")", "#N/A");
    M102_CHECK(book, "INFO(\"nonsense\")", "#VALUE!");
    M102_CHECK(book, "INFO(1/0)", "#DIV/0!");
}

void CalcInfoM102Test::euroConvert()
{
    Workbook book = block();
    M102_CHECK(book, "EUROCONVERT(1,\"EUR\",\"DEM\")", "1.96");                  // rounded to the mark's two decimals
    M102_CHECK(book, "EUROCONVERT(1,\"EUR\",\"DEM\",TRUE)", "1.95583");          // full precision
    M102_CHECK(book, "EUROCONVERT(100,\"DEM\",\"EUR\")", "51.13");
    M102_CHECK(book, "EUROCONVERT(1.95583,\"DEM\",\"EUR\",TRUE)", "1");
    M102_CHECK(book, "EUROCONVERT(1,\"EUR\",\"ITL\")", "1936");                  // the lira has no decimals
    M102_CHECK(book, "EUROCONVERT(1,\"EUR\",\"ITL\",TRUE)", "1936.27");
    M102_CHECK(book, "EUROCONVERT(1000,\"ITL\",\"EUR\")", "0.52");
    M102_CHECK(book, "EUROCONVERT(1,\"EUR\",\"FRF\")", "6.56");
    M102_CHECK(book, "EUROCONVERT(1,\"EUR\",\"BEF\")", "40");
    M102_CHECK(book, "EUROCONVERT(1,\"EUR\",\"ESP\")", "166");
    M102_CHECK(book, "EUROCONVERT(1,\"EUR\",\"GRD\")", "340.75");
    M102_CHECK(book, "EUROCONVERT(1,\"EUR\",\"IEP\")", "0.79");
    M102_CHECK(book, "EUROCONVERT(1,\"EUR\",\"NLG\")", "2.2");
    M102_CHECK(book, "EUROCONVERT(1,\"EUR\",\"PTE\")", "200.48");
    M102_CHECK(book, "EUROCONVERT(1,\"EUR\",\"ATS\")", "13.76");
    M102_CHECK(book, "EUROCONVERT(1,\"EUR\",\"FIM\")", "5.95");
    M102_CHECK(book, "EUROCONVERT(1,\"EUR\",\"LUF\")", "40");
    // Between two national currencies the amount passes through the euro.
    M102_CHECK(book, "EUROCONVERT(100,\"DEM\",\"FRF\")", "335.39");
    M102_CHECK(book, "EUROCONVERT(100,\"DEM\",\"FRF\",TRUE)", "335.38548851");      // 100 / 1.95583 * 6.55957
    M102_CHECK(book, "EUROCONVERT(100,\"BEF\",\"LUF\")", "100");
    // triangulation_precision: significant digits of the euro in between
    // (LibreOffice reads decimals: 335.38). 100 DEM = 51.129… EUR; 3 digits is 51.1.
    M102_CHECK(book, "EUROCONVERT(100,\"DEM\",\"FRF\",FALSE,3)", "335.19");          // 51.1 * 6.55957 = 335.19
    M102_CHECK(book, "EUROCONVERT(100,\"DEM\",\"FRF\",TRUE,5)", "335.38425453");     // 5 digits of 51.12918… are 51.129; * 6.55957
    M102_CHECK(book, "EUROCONVERT(100,\"DEM\",\"EUR\",FALSE,3)", "51.13");           // no euro in between: not used
    M102_CHECK(book, "EUROCONVERT(5.678,\"DEM\",\"DEM\")", "5.678");                 // nothing to convert
    M102_CHECK(book, "EUROCONVERT(1,\"eur\",\"dem\")", "1.96");                      // codes ignore case
    M102_CHECK(book, "EUROCONVERT(-100,\"DEM\",\"EUR\")", "-51.13");
    M102_CHECK(book, "EUROCONVERT(1,\"EUR\",\"USD\")", "#VALUE!");
    M102_CHECK(book, "EUROCONVERT(1,\"XXX\",\"EUR\")", "#VALUE!");
    M102_CHECK(book, "EUROCONVERT(\"x\",\"EUR\",\"DEM\")", "#VALUE!");
    M102_CHECK(book, "EUROCONVERT(100,\"DEM\",\"FRF\",FALSE,2)", "#NUM!");            // at least 3
    M102_CHECK(book, "EUROCONVERT(1,\"EUR\",\"DEM\",\"x\")", "#VALUE!");
    M102_CHECK(book, "EUROCONVERT(1/0,\"EUR\",\"DEM\")", "#DIV/0!");
}

void CalcInfoM102Test::filterXmlSelectsNodes()
{
    Workbook book = block();
    M102_CHECK(book, "FILTERXML(\"<a><b>x</b><b>y</b></a>\",\"//b\")", "x;y");           // several: a column
    M102_CHECK(book, "FILTERXML(\"<a><b>x</b></a>\",\"//b\")", "x");
    M102_CHECK(book, "FILTERXML(\"<a><b>1</b><b>2.5</b></a>\",\"//b\")", "1;2.5");        // numeric text is a number
    M102_CHECK(book, "FILTERXML(\"<a><b>1</b><b>2.5</b></a>\",\"//b\")*2", "2;5");
    M102_CHECK(book, "FILTERXML(\"<a><b>007x</b><b>0x10</b><b>1e3</b></a>\",\"//b\")", "007x;0x10;1000");
    M102_CHECK(book, "FILTERXML(\"<a><b id='7'>x</b><b id='8'>y</b></a>\",\"//b/@id\")", "7;8");
    M102_CHECK(book, "FILTERXML(\"<a><b>x</b><c>y</c></a>\",\"/a/*\")", "x;y");
    M102_CHECK(book, "FILTERXML(\"<a>1<b>x</b>2</a>\",\"/a\")", "1x2");                     // an element's text, markup removed
    M102_CHECK(book, "FILTERXML(\"<a>1<b>x</b>2</a>\",\"/a/text()\")", "1;2");
    M102_CHECK(book, "FILTERXML(\"<?xml version='1.0'?><a><b>x</b></a>\",\"/a/b\")", "x");
    M102_CHECK(book, "FILTERXML(\"<a><b>&lt;t&amp;&gt;</b></a>\",\"//b\")", "<t&>");        // entities
    M102_CHECK(book, "FILTERXML(\"<a><b><![CDATA[1 < 2]]></b></a>\",\"//b\")", "1 < 2");
    M102_CHECK(book, "FILTERXML(\"<a><b/></a>\",\"//b\")", "");                              // an empty element
    M102_CHECK(book, "FILTERXML(\"<a><b>x</b></a>\",\"/\")", "x");                           // the document itself
    M102_CHECK(book, "FILTERXML(\"<a><b>x</b><c><b>y</b></c></a>\",\"//b\")", "x;y");         // document order
    M102_CHECK(book, "FILTERXML(\"<a><b>x</b><c><b>y</b></c></a>\",\"/a/b\")", "x");
    M102_CHECK(book, "FILTERXML(\"<a><b>x</b><c>y</c></a>\",\"//c | //b\")", "x;y");          // a union, in document order
    M102_CHECK(book, "FILTERXML(\"<a><b>x</b></a>\",\"b\")", "#VALUE!");                      // relative to the document, not the root element
    M102_CHECK(book, "FILTERXML(\"<a><b>x</b></a>\",\"a/b\")", "x");
    // The XML and the path can come from cells.
    book.setCellValue(0, {5, 0}, QStringLiteral("<r><i>p</i><i>q</i></r>"));
    book.setCellValue(0, {5, 1}, QStringLiteral("//i[2]"));
    M102_CHECK(book, "FILTERXML(A6,B6)", "q");
}

void CalcInfoM102Test::filterXmlPredicatesAndAxes()
{
    Workbook book = block();
    const QString doc = QStringLiteral(
        "<l><i k='1' j='a'><n>3</n></i><i k='2'><n>5</n></i><i k='3' j='c'><n>8</n></i></l>");
    const auto q = [&](const QString &path) {
        const QString formula = QStringLiteral("FILTERXML(\"%1\",\"%2\")").arg(QString(doc).replace(QLatin1Char('"'), QStringLiteral("\"\"")), path);
        QStringList out;
        eval(book, formula);
        for (qint32 r = 0; r < 6; ++r) {
            const Value v = book.cellValue(0, kRow + r, kCol);
            if (isBlank(v) && r > 0) break;
            out.append(toText(v));
        }
        return out.join(QLatin1Char(','));
    };
    QCOMPARE(q(QStringLiteral("/l/i[2]/n")), QStringLiteral("5"));
    QCOMPARE(q(QStringLiteral("/l/i[last()]/n")), QStringLiteral("8"));
    QCOMPARE(q(QStringLiteral("/l/i[position()<3]/n")), QStringLiteral("3,5"));
    QCOMPARE(q(QStringLiteral("/l/i[@j]/n")), QStringLiteral("3,8"));
    QCOMPARE(q(QStringLiteral("/l/i[not(@j)]/n")), QStringLiteral("5"));
    QCOMPARE(q(QStringLiteral("/l/i[@j='c']/n")), QStringLiteral("8"));
    QCOMPARE(q(QStringLiteral("/l/i[@k>1 and @j]/n")), QStringLiteral("8"));
    QCOMPARE(q(QStringLiteral("/l/i[@k=1 or @k=3]/n")), QStringLiteral("3,8"));
    QCOMPARE(q(QStringLiteral("/l/i[n>4]/@k")), QStringLiteral("2,3"));                      // a child compared with a number
    QCOMPARE(q(QStringLiteral("/l/i[n=5]/@k")), QStringLiteral("2"));
    QCOMPARE(q(QStringLiteral("/l/i[n!=5]/@k")), QStringLiteral("1,3"));
    QCOMPARE(q(QStringLiteral("//i[contains(@j,'a')]/@k")), QStringLiteral("1"));
    QCOMPARE(q(QStringLiteral("//i[starts-with(@j,'c')]/@k")), QStringLiteral("3"));
    QCOMPARE(q(QStringLiteral("//n[. > 4]")), QStringLiteral("5,8"));
    QCOMPARE(q(QStringLiteral("(//n)[2]")), QStringLiteral("5"));                             // a parenthesised set is indexed whole
    QCOMPARE(q(QStringLiteral("//n[2]")), QStringLiteral("#VALUE!"));                          // each i has one n: none is second
    QCOMPARE(q(QStringLiteral("/l/i[2]/preceding-sibling::i/@k")), QStringLiteral("1"));
    QCOMPARE(q(QStringLiteral("/l/i[1]/following-sibling::i/@k")), QStringLiteral("2,3"));
    QCOMPARE(q(QStringLiteral("/l/i[1]/following-sibling::i[1]/@k")), QStringLiteral("2"));
    QCOMPARE(q(QStringLiteral("//n[. = 8]/parent::i/@k")), QStringLiteral("3"));
    QCOMPARE(q(QStringLiteral("//n[. = 8]/../@k")), QStringLiteral("3"));
    QCOMPARE(q(QStringLiteral("//n[. = 8]/ancestor::*[1]/@k")), QStringLiteral("3"));         // the nearest ancestor
    QCOMPARE(q(QStringLiteral("name(//n[. = 8]/ancestor::*[2])")), QStringLiteral("l"));
    QCOMPARE(q(QStringLiteral("name(//n[. = 8]/ancestor-or-self::*[1])")), QStringLiteral("n"));
    QCOMPARE(q(QStringLiteral("/l/descendant::n")), QStringLiteral("3,5,8"));
    QCOMPARE(q(QStringLiteral("count(/l/i[2]/descendant-or-self::*)")), QStringLiteral("2"));
    QCOMPARE(q(QStringLiteral("/l/i[1]/self::i/@k")), QStringLiteral("1"));
    QCOMPARE(q(QStringLiteral("/l/i[1]/following::n")), QStringLiteral("5,8"));
    QCOMPARE(q(QStringLiteral("/l/i[3]/preceding::n")), QStringLiteral("3,5"));
    QCOMPARE(q(QStringLiteral("//i/attribute::k")), QStringLiteral("1,2,3"));
    QCOMPARE(q(QStringLiteral("//i/@*")), QStringLiteral("1,a,2,3,c"));                        // attributes in document order
    QCOMPARE(q(QStringLiteral("//*[@k=2]/n")), QStringLiteral("5"));
    QCOMPARE(q(QStringLiteral("//n[count(../@*)=2]")), QStringLiteral("3,8"));
}

void CalcInfoM102Test::filterXmlFunctionsAndTypes()
{
    Workbook book = block();
    const QString d = QStringLiteral("<a><n>3</n><n>4</n><s>hello world</s></a>");
    const auto f = [&](const QString &path) {
        return eval(book, QStringLiteral("FILTERXML(\"%1\",\"%2\")").arg(d, path));
    };
    QCOMPARE(f(QStringLiteral("count(//n)")), Value(2.0));
    QCOMPARE(f(QStringLiteral("sum(//n)")), Value(7.0));
    QCOMPARE(f(QStringLiteral("sum(//n) div count(//n)")), Value(3.5));
    QCOMPARE(f(QStringLiteral("5 mod 3")), Value(2.0));
    QCOMPARE(f(QStringLiteral("-sum(//n)")), Value(-7.0));
    QCOMPARE(f(QStringLiteral("string-length(//s)")), Value(11.0));
    QCOMPARE(f(QStringLiteral("substring(//s,7)")), Value(QStringLiteral("world")));
    QCOMPARE(f(QStringLiteral("substring(//s,1,5)")), Value(QStringLiteral("hello")));
    QCOMPARE(f(QStringLiteral("substring-before(//s,' ')")), Value(QStringLiteral("hello")));
    QCOMPARE(f(QStringLiteral("substring-after(//s,' ')")), Value(QStringLiteral("world")));
    QCOMPARE(f(QStringLiteral("translate(//s,'lo','01')")), Value(QStringLiteral("he001 w1r0d")));
    QCOMPARE(f(QStringLiteral("normalize-space('  a   b ')")), Value(QStringLiteral("a b")));
    QCOMPARE(f(QStringLiteral("concat(//s,'!',count(//n))")), Value(QStringLiteral("hello world!2")));
    QCOMPARE(f(QStringLiteral("contains(//s,'wor')")), Value(true));
    QCOMPARE(f(QStringLiteral("starts-with(//s,'x')")), Value(false));
    QCOMPARE(f(QStringLiteral("true() and not(false())")), Value(true));
    QCOMPARE(f(QStringLiteral("//n[1] < //n[2]")), Value(true));
    QCOMPARE(f(QStringLiteral("//n = 4")), Value(true));                                      // any n equals 4
    QCOMPARE(f(QStringLiteral("//n != 4")), Value(true));                                     // some n differs: node-set rules
    QCOMPARE(f(QStringLiteral("floor(2.7)")), Value(2.0));
    QCOMPARE(f(QStringLiteral("ceiling(2.1)")), Value(3.0));
    QCOMPARE(f(QStringLiteral("round(2.5)")), Value(3.0));
    QCOMPARE(f(QStringLiteral("round(-2.5)")), Value(-2.0));
    QCOMPARE(f(QStringLiteral("number('12')+1")), Value(13.0));
    QCOMPARE(f(QStringLiteral("name(/*)")), Value(QStringLiteral("a")));
    QCOMPARE(f(QStringLiteral("string(//n[2])")), Value(4.0));                                // numeric text comes back a number
    QCOMPARE(f(QStringLiteral("local-name(//s)")), Value(QStringLiteral("s")));
    QCOMPARE(f(QStringLiteral("1 div 3")), Value(1.0 / 3.0));
    // namespaces: a bare name is in no namespace
    const QString ns = QStringLiteral("<r xmlns='urn:u' xmlns:p='urn:p'><a>1</a><p:a>2</p:a></r>");
    const auto g = [&](const QString &path) { return eval(book, QStringLiteral("FILTERXML(\"%1\",\"%2\")").arg(ns, path)); };
    QCOMPARE(g(QStringLiteral("//a")), Value(Err::Value));
    QCOMPARE(g(QStringLiteral("//*[local-name()='a'][1]")), Value(1.0));
    QCOMPARE(g(QStringLiteral("//p:a")), Value(2.0));
    QCOMPARE(g(QStringLiteral("namespace-uri(//*[local-name()='a'][2])")), Value(QStringLiteral("urn:p")));
}

void CalcInfoM102Test::filterXmlRefusals()
{
    Workbook book = block();
    M102_CHECK(book, "FILTERXML(\"<a><b>x</b></a>\",\"//c\")", "#VALUE!");        // nothing selected
    M102_CHECK(book, "FILTERXML(\"<a><b>x</b>\",\"//b\")", "#VALUE!");            // not well-formed
    M102_CHECK(book, "FILTERXML(\"\",\"//b\")", "#VALUE!");
    M102_CHECK(book, "FILTERXML(\"just text\",\"/\")", "#VALUE!");
    M102_CHECK(book, "FILTERXML(\"<a><b>x</b></a>\",\"//b[\")", "#VALUE!");       // not XPath
    M102_CHECK(book, "FILTERXML(\"<a><b>x</b></a>\",\"//b[1\")", "#VALUE!");
    M102_CHECK(book, "FILTERXML(\"<a><b>x</b></a>\",\"//\")", "#VALUE!");
    M102_CHECK(book, "FILTERXML(\"<a><b>x</b></a>\",\"nosuchfunction()\")", "#VALUE!");
    M102_CHECK(book, "FILTERXML(\"<a><b>x</b></a>\",\"$var\")", "#VALUE!");        // variables are not covered
    M102_CHECK(book, "FILTERXML(\"<a><b>x</b></a>\",\"id('x')\")", "#VALUE!");
    M102_CHECK(book, "FILTERXML(\"<a><b>x</b></a>\",\"//b/namespace::*\")", "#VALUE!");
    M102_CHECK(book, "FILTERXML(\"<a><b>x</b></a>\",\"count(5)\")", "#VALUE!");
    M102_CHECK(book, "FILTERXML(1/0,\"//b\")", "#DIV/0!");
    M102_CHECK(book, "FILTERXML(\"<a/>\",1/0)", "#DIV/0!");
    // An expression chained or nested past the limits is refused, not recursed into.
    QString sum = QStringLiteral("1");
    for (int i = 0; i < 100; ++i) {
        sum += QStringLiteral("+1");
    }
    QCOMPARE(eval(book, QStringLiteral("FILTERXML(\"<a/>\",\"%1\")").arg(sum)), Value(101.0));
    for (int i = 0; i < 700; ++i) {
        sum += QStringLiteral("+1");
    }
    QCOMPARE(eval(book, QStringLiteral("FILTERXML(\"<a/>\",\"%1\")").arg(sum)), Value(Err::Value));
    QCOMPARE(eval(book, QStringLiteral("FILTERXML(\"<a/>\",\"%1 1\")").arg(QString(200, QLatin1Char('-')))), Value(Err::Value));
    // A document nested past the limit is refused, not recursed into.
    QString deep;
    for (int i = 0; i < 300; ++i) {
        deep += QStringLiteral("<d>");
    }
    deep += QStringLiteral("x");
    for (int i = 0; i < 300; ++i) {
        deep += QStringLiteral("</d>");
    }
    QCOMPARE(eval(book, QStringLiteral("FILTERXML(\"%1\",\"//d\")").arg(deep)), Value(Err::Value));
}

QTEST_APPLESS_MAIN(CalcInfoM102Test)
#include "tst_calc_info_m102.moc"
