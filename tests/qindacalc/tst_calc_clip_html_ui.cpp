// SPDX-License-Identifier: GPL-3.0-or-later
// M106 (D-123): the clipboard's other formats — the HTML table a copy puts on
// the clipboard (inline CSS, x:num / x:fmla), the HTML of other programs read
// back (hand-written in LibreOffice's and Excel's shapes), a browser's table,
// and tab-separated text typed in.

#include "calc_paste_support.h"

#include <QClipboard>
#include <QGuiApplication>
#include <QMimeData>
#include <QUndoStack>

using namespace CalcTest;
using namespace CalcTest::M78;
using namespace CalcTest::M106Paste;
namespace ActionId = QindaOffice::Quick::ActionId;

class CalcClipHtmlUiTest final : public QObject {
    Q_OBJECT

private slots:
    void copyPutsAFormattedHtmlTableOnTheClipboard()
    {
        Scene scene;
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        type(scene, 0, 0, QStringLiteral("5"));
        type(scene, 0, 1, QStringLiteral("a <b> & \"c\""));
        type(scene, 1, 0, QStringLiteral("=A1*2"));
        setStyle(scene, 0, 0, fancy());
        scene.doc->mergeCells({{1, 0}, {1, 1}});
        copyRange(scene, 0, 0, 1, 1);
        const QMimeData *mime = QGuiApplication::clipboard()->mimeData();
        QVERIFY(mime->hasHtml() && mime->hasText() && mime->hasFormat(QString::fromLatin1(App::richCellsMimeType())));
        const QString html = mime->html();
        QVERIFY(html.contains(QStringLiteral("<table")));
        QVERIFY(html.contains(QStringLiteral("x:num=\"5\"")));
        QVERIFY(html.contains(QStringLiteral("font-weight:700")));
        QVERIFY(html.contains(QStringLiteral("background:#ffee99")));
        QVERIFY(html.contains(QStringLiteral("border-bottom:2px solid #112233")));
        QVERIFY(html.contains(QStringLiteral("a &lt;b&gt; &amp; &quot;c&quot;")));
        QVERIFY(html.contains(QStringLiteral("colspan=\"2\"")));
        QVERIFY(html.contains(QStringLiteral("x:fmla=\"=A1*2\"")));
        // The text is the display text, tab separated.
        // (A field with a quote is quoted, its quotes doubled, as Excel writes it.)
        QCOMPARE(mime->text(), QStringLiteral("5.00\t\"a <b> & \"\"c\"\"\"\n10\t")); // "0.00" shows 5.00
        // And the HTML reads back as the table it is.
        const App::ClipBlock back = App::clipFromHtml(html);
        QCOMPARE(back.rows, 2);
        QCOMPARE(back.cols, 2);
        QCOMPARE(back.at(0, 0).value, Calc::Value(5.0));
        QVERIFY(back.at(0, 0).style.has_value() && back.at(0, 0).style->bold);
        QCOMPARE(back.at(0, 0).style->bg->r, quint8(0xFF));
        QCOMPARE(back.at(0, 0).style->borders.bottom.style, Calc::BorderStyle::Medium);
        QCOMPARE(Calc::toText(back.at(0, 1).value), QStringLiteral("a <b> & \"c\""));
        QCOMPARE(back.merges.size(), 1);
        QCOMPARE(back.merges.first().bottomRight.col, qint32(1));
    }

    void libreOfficeHtmlIsRead()
    {
        // The shape LibreOffice Calc puts on the clipboard (upper-case tags, SDVAL/SDNUM,
        // BGCOLOR, <FONT>, <COLGROUP>), abbreviated.
        const QString html = QStringLiteral(
            "<!DOCTYPE HTML PUBLIC \"-//W3C//DTD HTML 4.0 Transitional//EN\"><HTML><HEAD>"
            "<META HTTP-EQUIV=\"CONTENT-TYPE\" CONTENT=\"text/html; charset=utf-8\"><TITLE></TITLE>"
            "<META NAME=\"GENERATOR\" CONTENT=\"LibreOffice 24.2\">"
            "<STYLE TYPE=\"text/css\"> body,div,table,thead,tbody,tfoot,tr,th,td,p { font-family:\"Liberation Sans\"; font-size:x-small } </STYLE>"
            "</HEAD><BODY TEXT=\"#000000\"><TABLE FRAME=VOID CELLSPACING=0 COLS=3 RULES=NONE BORDER=0>"
            "<COLGROUP><COL WIDTH=86><COL WIDTH=86><COL WIDTH=120></COLGROUP><TBODY>"
            "<TR><TD STYLE=\"border-top: 1px solid #000000\" ALIGN=LEFT VALIGN=BOTTOM><B>Name</B></TD>"
            "<TD ALIGN=RIGHT SDVAL=\"1234.5\" SDNUM=\"1033;0;#,##0.00\">1,234.50</TD>"
            "<TD BGCOLOR=\"#FFFF00\" ALIGN=CENTER><FONT COLOR=\"#FF0000\">Red&nbsp;on yellow</FONT></TD></TR>"
            "<TR><TD COLSPAN=2 ALIGN=LEFT>merged</TD><TD><BR></TD></TR></TBODY></TABLE></BODY></HTML>");
        const App::ClipBlock clip = App::clipFromHtml(html);
        QCOMPARE(clip.rows, 2);
        QCOMPARE(clip.cols, 3);
        QCOMPARE(Calc::toText(clip.at(0, 0).value), QStringLiteral("Name"));
        QVERIFY(clip.at(0, 0).style.has_value() && clip.at(0, 0).style->bold);
        QVERIFY(clip.at(0, 0).style->borders.top.visible());
        QCOMPARE(clip.at(0, 1).value, Calc::Value(1234.5)); // SDVAL, not the shown "1,234.50"
        QCOMPARE(clip.at(0, 1).style->alignment, Calc::kAlignRight);
        QCOMPARE(Calc::toText(clip.at(0, 2).value), QStringLiteral("Red on yellow"));
        QCOMPARE(clip.at(0, 2).style->bg->g, quint8(0xFF));
        QCOMPARE(clip.at(0, 2).style->bg->b, quint8(0x00));
        QCOMPARE(clip.at(0, 2).style->fg->r, quint8(0xFF));
        QCOMPARE(clip.at(0, 2).style->alignment, Calc::kAlignCenter);
        QCOMPARE(clip.at(0, 0).style->fontFamily, QStringLiteral("Liberation Sans")); // from the <STYLE> block
        QCOMPARE(clip.merges.size(), 1);
        QCOMPARE(clip.merges.first().topLeft.row, qint32(1));
        QCOMPARE(clip.merges.first().bottomRight.col, qint32(1));
        QVERIFY(!clip.at(1, 2).present);
        QVERIFY(qFuzzyCompare(clip.colWidths.at(0), 86.0));
        QVERIFY(qFuzzyCompare(clip.colWidths.at(2), 120.0));
    }

    void excelHtmlIsRead()
    {
        // Excel's: a <style> block hidden in a comment with class rules and mso-number-format,
        // classes on the cells, x:num, a <br> in a cell, the hidden spacer row.
        const QString html = QStringLiteral(
            "<html xmlns:o=\"urn:schemas-microsoft-com:office:office\" xmlns:x=\"urn:schemas-microsoft-com:office:excel\" "
            "xmlns=\"http://www.w3.org/TR/REC-html40\"><head><meta name=ProgId content=Excel.Sheet>"
            "<style><!--table {mso-displayed-decimal-separator:\"\\.\";}\n"
            ".xl65 {mso-number-format:\"\\#\\,\\#\\#0\\.00\"; font-weight:700; text-align:center; color:#C00000;}\n"
            ".xl66 {mso-number-format:\"Short Date\";}\n"
            "td {padding-top:1px; font-size:11.0pt; font-family:Calibri; vertical-align:bottom;}\n--></style></head><body>"
            "<table border=0 cellpadding=0 cellspacing=0 width=192 style='border-collapse:collapse;width:144pt'>"
            "<col width=64 span=3 style='width:48pt'>"
            "<tr height=20 style='height:15.0pt'><td height=20 class=xl65 align=right x:num=\"1234.5\" width=64>1,234.50</td>"
            "<td class=xl66 align=right x:num=\"45292\">1/1/2024</td><td>plain<br>second</td></tr>"
            "<![if supportMisalignedColumns]><tr height=0 style='display:none'><td width=64 style='width:48pt'></td></tr><![endif]>"
            "</table></body></html>");
        const App::ClipBlock clip = App::clipFromHtml(html);
        QCOMPARE(clip.rows, 1);
        QCOMPARE(clip.cols, 3);
        QCOMPARE(clip.at(0, 0).value, Calc::Value(1234.5));
        QVERIFY(clip.at(0, 0).style.has_value());
        QCOMPARE(clip.at(0, 0).style->numberFormat, QStringLiteral("#,##0.00"));
        QVERIFY(clip.at(0, 0).style->bold);
        QCOMPARE(clip.at(0, 0).style->alignment, Calc::kAlignCenter); // the class beats the align attribute
        QCOMPARE(clip.at(0, 0).style->fg->r, quint8(0xC0));
        QCOMPARE(clip.at(0, 0).style->fontFamily, QStringLiteral("Calibri"));
        QCOMPARE(clip.at(0, 1).value, Calc::Value(45292.0));
        QCOMPARE(clip.at(0, 1).style->numberFormat, QStringLiteral("m/d/yyyy"));
        QCOMPARE(clip.at(0, 2).text, QStringLiteral("plain\nsecond"));
    }

    void htmlOnTheClipboardIsPasted()
    {
        Scene scene;
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        auto *mime = new QMimeData;
        mime->setHtml(QStringLiteral("<table><tr><td style=\"font-weight:bold;background:#00ff00\">12%</td>"
                                     "<td>1,234.50</td><td><a href=\"https://example.org/\">site</a></td></tr>"
                                     "<tr><td>2024-03-05</td><td>TRUE</td><td>plain</td></tr></table>"));
        mime->setText(QStringLiteral("12%\t1,234.50\tsite\n2024-03-05\tTRUE\tplain"));
        QGuiApplication::clipboard()->setMimeData(mime);
        QVERIFY(App::pasteClipboardAt(scene.doc, {2, 1}));
        QCOMPARE(scene.doc->workbook()->cellValue(0, 2, 1), Calc::Value(0.12));
        QCOMPARE(styleAt(scene, 2, 1)->numberFormat, QStringLiteral("0%"));
        QVERIFY(styleAt(scene, 2, 1)->bold && styleAt(scene, 2, 1)->bg.has_value());
        QCOMPARE(scene.doc->workbook()->cellValue(0, 2, 2), Calc::Value(1234.5));
        QCOMPARE(styleAt(scene, 2, 2)->numberFormat, QStringLiteral("#,##0.00"));
        QCOMPARE(shown(scene, 2, 3), QStringLiteral("site"));
        QVERIFY(scene.doc->workbook()->sheetAt(0).hyperlinkAt({2, 3}) != nullptr);
        QCOMPARE(scene.doc->workbook()->cellValue(0, 3, 2), Calc::Value(true));
        QCOMPARE(shown(scene, 3, 3), QStringLiteral("plain"));
    }

    void tabSeparatedTextIsTypedIn()
    {
        Scene scene;
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QGuiApplication::clipboard()->setText(QStringLiteral("a\t\"b\tc\"\r\n\"d\"\"e\"\t=1+2\r\n"));
        QVERIFY(App::pasteClipboardAt(scene.doc, {0, 0}));
        QCOMPARE(shown(scene, 0, 0), QStringLiteral("a"));
        QCOMPARE(shown(scene, 0, 1), QStringLiteral("b\tc"));
        QCOMPARE(shown(scene, 1, 0), QStringLiteral("d\"e"));
        QCOMPARE(shown(scene, 1, 1), QStringLiteral("3"));
        QVERIFY(scene.doc->workbook()->sheetAt(0).cellAt({2, 0}) == nullptr); // the trailing line break is no row
        // And a copy writes the same quoting.
        copyRange(scene, 0, 0, 1, 1);
        QCOMPARE(QGuiApplication::clipboard()->mimeData()->text(), QStringLiteral("a\t\"b\tc\"\n\"d\"\"e\"\t3"));
    }
};

CALC_TEST_MAIN(CalcClipHtmlUiTest)
#include "tst_calc_clip_html_ui.moc"
