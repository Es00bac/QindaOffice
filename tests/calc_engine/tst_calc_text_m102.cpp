// SPDX-License-Identifier: GPL-3.0-or-later
// M102 (D-118): the text functions Excel 365 added (TEXTSPLIT, REGEXTEST,
// REGEXEXTRACT, REGEXREPLACE, ARRAYTOTEXT, VALUETOTEXT) and the byte,
// width, Thai and URL functions (LENB … REPLACEB, ASC, DBCS, JIS, BAHTTEXT,
// ENCODEURL). Expected values are worked by hand from Microsoft's
// documentation; the rows LibreOffice agrees on are in
// fixtures/functions/functions_m102.tsv (tst_calc_functions).

#include "m102_support.h"

#include <QLocale>

using namespace QindaOffice::Calc;
using namespace M102;

class CalcTextM102Test : public QObject {
    Q_OBJECT
private slots:
    void init() { QLocale::setDefault(QLocale::c()); }
    void cleanup() { QLocale::setDefault(QLocale::c()); }

    void textSplit();
    void textSplitEdges();
    void arrayAndValueToText();
    void encodeUrl();
    void regexTest();
    void regexExtract();
    void regexReplace();
    void regexOverArrays();
    void bytesWithoutADoubleByteLanguage();
    void bytesWithADoubleByteLanguage();
    void fullAndHalfWidth();
    void bahtText();
};

namespace {

Workbook words()
{
    Workbook book;
    fillBlock(book); // A1:C3 = 1..9, E1:E3 = ant, bee, cat
    return book;
}

// The anchor's text (for results with ',' or ';' in them).
QString text(Workbook &book, const char *formula)
{
    return toText(eval(book, QString::fromUtf8(formula)));
}

} // namespace

void CalcTextM102Test::textSplit()
{
    Workbook book = words();
    M102_CHECK(book, "TEXTSPLIT(\"a,b,c\",\",\")", "a,b,c");
    M102_CHECK(book, "TEXTSPLIT(\"a,b;c,d\",\",\",\";\")", "a,b;c,d");
    M102_CHECK(book, "TEXTSPLIT(\"a;b;c\",,\";\")", "a;b;c");                    // a row delimiter only: one column
    M102_CHECK(book, "TEXTSPLIT(\"a,b;c\",\",\",\";\")", "a,b;c,#N/A");         // short rows pad with #N/A
    M102_CHECK(book, "TEXTSPLIT(\"a,b;c\",\",\",\";\",FALSE,0,\"-\")", "a,b;c,-");
    M102_CHECK(book, "TEXTSPLIT(\"a,,b\",\",\")", "a,,b");                        // consecutive delimiters: an empty cell
    M102_CHECK(book, "TEXTSPLIT(\"a,,b\",\",\",,TRUE)", "a,b");
    M102_CHECK(book, "TEXTSPLIT(\",a,\",\",\",,TRUE)", "a");
    M102_CHECK(book, "TEXTSPLIT(\"a-b_c\",{\"-\",\"_\"})", "a,b,c");              // alternatives
    M102_CHECK(book, "TEXTSPLIT(\"a, b,c\",{\", \",\",\"})", "a,b,c");           // the longest delimiter wins
    M102_CHECK(book, "TEXTSPLIT(\"aXbxc\",\"x\")", "aXb,c");                       // case matters by default
    M102_CHECK(book, "TEXTSPLIT(\"aXbxc\",\"x\",,,1)", "a,b,c");
    M102_CHECK(book, "TEXTSPLIT(\"1-2/3-4\",\"-\",\"/\")", "'1,'2;'3,'4");        // pieces are text
    M102_CHECK(book, "TEXTSPLIT(123,2)", "'1,'3");                                  // a number's text
    M102_CHECK(book, "TEXTSPLIT(\"a b  c\",\" \",,TRUE)", "a,b,c");
    M102_CHECK(book, "TEXTSPLIT(\"a;b\",\";\",\",\")", "a,b");                      // both given, only one in the text
    M102_CHECK(book, "TEXTSPLIT(E1:E3,\"e\")", "ant;b;cat");                        // lifted over a range (first piece each)
    M102_CHECK(book, "TEXTSPLIT(\"1ant2bee3\",E1:E2)", "'1,'2,'3");                // a range of delimiters (ant, bee)
}

void CalcTextM102Test::textSplitEdges()
{
    Workbook book = words();
    M102_CHECK(book, "TEXTSPLIT(\"abc\",\"\")", "#VALUE!");                         // an empty delimiter
    M102_CHECK(book, "TEXTSPLIT(\"abc\",)", "#VALUE!");                             // no delimiter at all
    M102_CHECK(book, "TEXTSPLIT(\"abc\",\",\",\"\")", "#VALUE!");
    M102_CHECK(book, "TEXTSPLIT(\"abc\",\",\",,,2)", "#VALUE!");                    // match_mode is 0 or 1
    M102_CHECK(book, "TEXTSPLIT(\"\",\",\")", "");
    M102_CHECK(book, "TEXTSPLIT(\",,\",\",\",,TRUE)", "#CALC!");                    // nothing left
    M102_CHECK(book, "TEXTSPLIT(1/0,\",\")", "#DIV/0!");
    M102_CHECK(book, "TEXTSPLIT(\"a,b\",\",\",,\"x\")", "#VALUE!");
    // A row emptied by ignore_empty goes; the others pad.
    M102_CHECK(book, "TEXTSPLIT(\"a,b;;c\",\",\",\";\",TRUE)", "a,b;c,#N/A");
}

void CalcTextM102Test::arrayAndValueToText()
{
    Workbook book = words();
    QCOMPARE(text(book, "ARRAYTOTEXT({1,2;3,4})"), QStringLiteral("1, 2, 3, 4"));
    QCOMPARE(text(book, "ARRAYTOTEXT({1,2;3,4},1)"), QStringLiteral("{1,2;3,4}"));
    QCOMPARE(text(book, "ARRAYTOTEXT({\"a\",\"b\"})"), QStringLiteral("a, b"));
    QCOMPARE(text(book, "ARRAYTOTEXT({\"a\",\"b\"},1)"), QStringLiteral("{\"a\",\"b\"}"));
    QCOMPARE(text(book, "ARRAYTOTEXT({\"a\"\"b\"},1)"), QStringLiteral("{\"a\"\"b\"}"));
    QCOMPARE(text(book, "ARRAYTOTEXT({TRUE,#N/A,1.5},1)"), QStringLiteral("{TRUE,#N/A,1.5}"));
    QCOMPARE(text(book, "ARRAYTOTEXT(A1:B2)"), QStringLiteral("1, 2, 4, 5"));
    QCOMPARE(text(book, "ARRAYTOTEXT(A1:B2,1)"), QStringLiteral("{1,2;4,5}"));
    QCOMPARE(text(book, "ARRAYTOTEXT(E1:E3,1)"), QStringLiteral("{\"ant\";\"bee\";\"cat\"}"));
    QCOMPARE(text(book, "ARRAYTOTEXT(5)"), QStringLiteral("5"));
    QCOMPARE(text(book, "ARRAYTOTEXT(5,1)"), QStringLiteral("{5}"));
    M102_CHECK(book, "ARRAYTOTEXT({1},2)", "#VALUE!");
    M102_CHECK(book, "ARRAYTOTEXT({1},\"x\")", "#VALUE!");
    QCOMPARE(text(book, "VALUETOTEXT(\"abc\")"), QStringLiteral("abc"));
    QCOMPARE(text(book, "VALUETOTEXT(\"abc\",1)"), QStringLiteral("\"abc\""));
    QCOMPARE(text(book, "VALUETOTEXT(\"a\"\"b\",1)"), QStringLiteral("\"a\"\"b\""));
    QCOMPARE(text(book, "VALUETOTEXT(5,1)"), QStringLiteral("5"));
    QCOMPARE(text(book, "VALUETOTEXT(TRUE)"), QStringLiteral("TRUE"));
    QCOMPARE(text(book, "VALUETOTEXT(NA())"), QStringLiteral("#N/A"));
    M102_CHECK(book, "VALUETOTEXT(E1:E3,1)", "\"ant\";\"bee\";\"cat\"");          // lifted
}

void CalcTextM102Test::encodeUrl()
{
    Workbook book = words();
    QCOMPARE(text(book, "ENCODEURL(\"a b\")"), QStringLiteral("a%20b"));
    // Microsoft's own example.
    QCOMPARE(text(book, "ENCODEURL(\"http://contoso.sharepoint.com/Finance/Profit and Loss Statement.xlsx\")"),
             QStringLiteral("http%3A%2F%2Fcontoso.sharepoint.com%2FFinance%2FProfit%20and%20Loss%20Statement.xlsx"));
    QCOMPARE(text(book, "ENCODEURL(\"~-._\")"), QStringLiteral("~-._"));            // RFC 3986's unreserved
    QCOMPARE(text(book, "ENCODEURL(\"!*'()\")"), QStringLiteral("%21%2A%27%28%29"));
    QCOMPARE(text(book, "ENCODEURL(\"q=1&r=é\")"), QStringLiteral("q%3D1%26r%3D%C3%A9"));
    QCOMPARE(text(book, "ENCODEURL(\"日本\")"), QStringLiteral("%E6%97%A5%E6%9C%AC"));
    QCOMPARE(text(book, "ENCODEURL(12.5)"), QStringLiteral("12.5"));
    QCOMPARE(text(book, "ENCODEURL(\"\")"), QString());
    M102_CHECK(book, "ENCODEURL(1/0)", "#DIV/0!");
}

void CalcTextM102Test::regexTest()
{
    Workbook book = words();
    M102_CHECK(book, "REGEXTEST(\"abc123\",\"\\d+\")", "TRUE");
    M102_CHECK(book, "REGEXTEST(\"abc\",\"\\d\")", "FALSE");
    M102_CHECK(book, "REGEXTEST(\"ABC\",\"abc\")", "FALSE");                         // case matters by default
    M102_CHECK(book, "REGEXTEST(\"ABC\",\"abc\",1)", "TRUE");
    M102_CHECK(book, "REGEXTEST(\"ABC\",\"abc\",0)", "FALSE");
    M102_CHECK(book, "REGEXTEST(\"john@example.com\",\"^[\\w.]+@[\\w.]+\\.\\w+$\")", "TRUE");
    M102_CHECK(book, "REGEXTEST(\"a\nb\",\"a.b\")", "FALSE");                        // . stops at a line break
    M102_CHECK(book, "REGEXTEST(12345,\"^\\d{5}$\")", "TRUE");                       // a number's text
    M102_CHECK(book, "REGEXTEST(\"\",\"^$\")", "TRUE");
    M102_CHECK(book, "REGEXTEST(\"a\",\"(\")", "#VALUE!");                           // not a pattern
    M102_CHECK(book, "REGEXTEST(\"a\",\"a\",2)", "#VALUE!");
    M102_CHECK(book, "REGEXTEST(1/0,\"a\")", "#DIV/0!");
    M102_CHECK(book, "REGEXTEST(\"é\",\"^\\w$\")", "FALSE");                         // \w is ASCII, as PCRE2 without UCP
    M102_CHECK(book, "REGEXTEST(\"café\",\"caf.\")", "TRUE");
}

void CalcTextM102Test::regexExtract()
{
    Workbook book = words();
    M102_CHECK(book, "REGEXEXTRACT(\"a1b22c333\",\"\\d+\")", "'1");                  // the first match, as text
    M102_CHECK(book, "REGEXEXTRACT(\"a1b22c333\",\"\\d+\",0)", "'1");
    M102_CHECK(book, "REGEXEXTRACT(\"a1b22c333\",\"\\d+\",1)", "'1,'22,'333");       // every match, as a row
    M102_CHECK(book, "REGEXEXTRACT(\"John Smith\",\"(\\w+) (\\w+)\",2)", "John,Smith");
    M102_CHECK(book, "REGEXEXTRACT(\"John Smith\",\"(\\w+) (\\w+)\")", "John Smith");
    M102_CHECK(book, "REGEXEXTRACT(\"ac\",\"(a)(b)?(c)\",2)", "a,,c");               // a group that did not take part
    M102_CHECK(book, "REGEXEXTRACT(\"abc\",\"\\d+\")", "#N/A");
    M102_CHECK(book, "REGEXEXTRACT(\"abc\",\"\\d+\",1)", "#N/A");
    M102_CHECK(book, "REGEXEXTRACT(\"abc\",\"(\\d+)\",2)", "#N/A");
    M102_CHECK(book, "REGEXEXTRACT(\"abc\",\"b\",2)", "#VALUE!");                     // no groups to return
    M102_CHECK(book, "REGEXEXTRACT(\"abc\",\"b\",3)", "#VALUE!");
    M102_CHECK(book, "REGEXEXTRACT(\"abc\",\"b\",-1)", "#VALUE!");
    M102_CHECK(book, "REGEXEXTRACT(\"ABC\",\"b\",0,1)", "B");                        // case-insensitive
    M102_CHECK(book, "REGEXEXTRACT(\"ABC\",\"b\")", "#N/A");
    M102_CHECK(book, "REGEXEXTRACT(\"x\",\"[\")", "#VALUE!");
    M102_CHECK(book, "REGEXEXTRACT(\"one two\",\"\\w+\",1)", "one,two");
    M102_CHECK(book, "REGEXEXTRACT(\"only\",\"\\w+\",1)", "only");                    // one match: a plain value
}

void CalcTextM102Test::regexReplace()
{
    Workbook book = words();
    M102_CHECK(book, "REGEXREPLACE(\"a1b22\",\"\\d+\",\"#\")", "a#b#");
    M102_CHECK(book, "REGEXREPLACE(\"a1b22\",\"\\d+\",\"#\",0)", "a#b#");
    M102_CHECK(book, "REGEXREPLACE(\"a1b22\",\"\\d+\",\"#\",1)", "a#b22");            // the first only
    M102_CHECK(book, "REGEXREPLACE(\"a1b22\",\"\\d+\",\"#\",2)", "a1b#");
    M102_CHECK(book, "REGEXREPLACE(\"a1b22\",\"\\d+\",\"#\",-1)", "a1b#");            // the last
    M102_CHECK(book, "REGEXREPLACE(\"a1b22\",\"\\d+\",\"#\",-2)", "a#b22");
    M102_CHECK(book, "REGEXREPLACE(\"a1b22\",\"\\d+\",\"#\",3)", "a1b22");            // beyond the matches: unchanged
    M102_CHECK(book, "REGEXREPLACE(\"a1b22\",\"\\d+\",\"#\",-3)", "a1b22");
    M102_CHECK(book, "REGEXREPLACE(\"abc\",\"x\",\"y\")", "abc");
    QCOMPARE(text(book, "REGEXREPLACE(\"John Smith\",\"(\\w+) (\\w+)\",\"$2, $1\")"), QStringLiteral("Smith, John"));
    M102_CHECK(book, "REGEXREPLACE(\"ab\",\"(a)\",\"${1}x\")", "axb");
    M102_CHECK(book, "REGEXREPLACE(\"abc\",\"b\",\"[$0]\")", "a[b]c");
    M102_CHECK(book, "REGEXREPLACE(\"a\",\"a\",\"$$\")", "$");
    M102_CHECK(book, "REGEXREPLACE(\"a\",\"a\",\"$9\")", "$9");                      // no such group: as written
    M102_CHECK(book, "REGEXREPLACE(\"a\",\"a\",\"5$\")", "5$");
    M102_CHECK(book, "REGEXREPLACE(\"ab\",\"(?<x>a)\",\"${x}x\")", "axb");           // named group
    M102_CHECK(book, "REGEXREPLACE(\"abc\",\"x*\",\"-\")", "-a-b-c-");                // empty matches
    M102_CHECK(book, "REGEXREPLACE(\"Aa\",\"a\",\"x\",0,1)", "xx");
    M102_CHECK(book, "REGEXREPLACE(\"Aa\",\"a\",\"x\")", "Ax");
    M102_CHECK(book, "REGEXREPLACE(1234,\"3\",\"x\")", "12x4");
    M102_CHECK(book, "REGEXREPLACE(\"a  b   c\",\"\\s+\",\" \")", "a b c");
    M102_CHECK(book, "REGEXREPLACE(\"a\",\"(\",\"x\")", "#VALUE!");
    M102_CHECK(book, "REGEXREPLACE(\"a\",\"a\",\"x\",1.5)", "#VALUE!");               // occurrence is whole
    M102_CHECK(book, "REGEXREPLACE(\"a\",\"a\",1/0)", "#DIV/0!");
}

void CalcTextM102Test::regexOverArrays()
{
    Workbook book = words(); // E1:E3 = ant, bee, cat
    M102_CHECK(book, "REGEXTEST(E1:E3,\"a\")", "TRUE;FALSE;TRUE");
    M102_CHECK(book, "REGEXREPLACE(E1:E3,\"[aeiou]\",\"_\")", "_nt;b__;c_t");
    M102_CHECK(book, "REGEXEXTRACT(E1:E3,\"[ae]\")", "a;e;a");
    M102_CHECK(book, "SUM(--REGEXTEST(E1:E3,\"a\"))", "2");
    M102_CHECK(book, "MAP(E1:E3,LAMBDA(w,REGEXREPLACE(w,\"^(.)\",\"[$1]\")))", "[a]nt;[b]ee;[c]at");
}

void CalcTextM102Test::bytesWithoutADoubleByteLanguage()
{
    Workbook book = words();
    // No double-byte language: every B function is its character twin.
    M102_CHECK(book, "LENB(\"abc\")", "3");
    M102_CHECK(book, "LENB(\"日本語\")", "3");
    M102_CHECK(book, "LENB(\"\")", "0");
    M102_CHECK(book, "LENB(12345)", "5");
    M102_CHECK(book, "LEFTB(\"hello\",2)", "he");
    M102_CHECK(book, "LEFTB(\"日本語\",2)", "日本");
    M102_CHECK(book, "LEFTB(\"hello\")", "h");
    M102_CHECK(book, "RIGHTB(\"hello\",3)", "llo");
    M102_CHECK(book, "RIGHTB(\"hello\",9)", "hello");
    M102_CHECK(book, "MIDB(\"hello\",2,3)", "ell");
    M102_CHECK(book, "FINDB(\"l\",\"hello\")", "3");
    M102_CHECK(book, "FINDB(\"l\",\"hello\",4)", "4");
    M102_CHECK(book, "FINDB(\"L\",\"hello\")", "#VALUE!");                             // FIND is case-sensitive
    M102_CHECK(book, "SEARCHB(\"L\",\"hello\")", "3");
    M102_CHECK(book, "FINDB(\"l\",\"hello\",9)", "#VALUE!");
    M102_CHECK(book, "REPLACEB(\"hello\",2,3,\"J\")", "hJo");
    M102_CHECK(book, "LEFTB(\"abc\",-1)", "#VALUE!");
    M102_CHECK(book, "MIDB(\"abc\",0,1)", "#VALUE!");
    M102_CHECK(book, "LENB(1/0)", "#DIV/0!");
}

void CalcTextM102Test::bytesWithADoubleByteLanguage()
{
    QLocale::setDefault(QLocale(QLocale::Japanese, QLocale::Japan));
    Workbook book = words();
    M102_CHECK(book, "LENB(\"abc\")", "3");
    M102_CHECK(book, "LENB(\"日本語\")", "6");
    M102_CHECK(book, "LENB(\"aあb\")", "4");
    M102_CHECK(book, "LENB(\"ｱｲｳ\")", "3");                                           // half-width katakana: one byte each
    M102_CHECK(book, "LENB(\"ＡＢ\")", "4");                                          // full-width letters: two
    M102_CHECK(book, "LEN(\"日本語\")", "3");                                          // LEN still counts characters
    M102_CHECK(book, "LEFTB(\"日本語\",4)", "日本");
    QCOMPARE(text(book, "LEFTB(\"日本語\",3)"), QStringLiteral("日 "));                // a cut character is a space
    QCOMPARE(text(book, "LEFTB(\"日本語\",1)"), QStringLiteral(" "));
    M102_CHECK(book, "RIGHTB(\"日本語\",2)", "語");
    QCOMPARE(text(book, "RIGHTB(\"日本語\",3)"), QStringLiteral(" 語"));
    M102_CHECK(book, "MIDB(\"日本語\",3,2)", "本");
    M102_CHECK(book, "MIDB(\"a日本\",2,2)", "日");
    QCOMPARE(text(book, "MIDB(\"a日本\",3,2)"), QStringLiteral("  "));
    M102_CHECK(book, "FINDB(\"本\",\"日本語\")", "3");
    M102_CHECK(book, "FINDB(\"語\",\"日本語\",4)", "5");
    M102_CHECK(book, "SEARCHB(\"語\",\"日本語\")", "5");
    M102_CHECK(book, "FINDB(\"a\",\"日a\")", "3");
    M102_CHECK(book, "REPLACEB(\"日本語\",3,2,\"x\")", "日x語");
    M102_CHECK(book, "REPLACEB(\"日本語\",1,2,\"\")", "本語");
    M102_CHECK(book, "FINDB(\"語\",\"日本語\",7)", "#VALUE!");
    // The twins are the same in a Chinese or Korean edition.
    QLocale::setDefault(QLocale(QLocale::Korean, QLocale::SouthKorea));
    M102_CHECK(book, "LENB(\"한글\")", "4");
    QLocale::setDefault(QLocale(QLocale::Chinese, QLocale::China));
    M102_CHECK(book, "LENB(\"汉字\")", "4");
}

void CalcTextM102Test::fullAndHalfWidth()
{
    Workbook book = words();
    M102_CHECK(book, "ASC(\"ＡＢＣ１２３\")", "ABC123");
    M102_CHECK(book, "ASC(\"ABC\")", "ABC");
    M102_CHECK(book, "ASC(\"ａ　ｂ\")", "a b");                                      // the ideographic space too
    M102_CHECK(book, "ASC(\"！～\")", "!~");
    M102_CHECK(book, "ASC(\"カタカナ\")", "ｶﾀｶﾅ");
    M102_CHECK(book, "ASC(\"ガギグ\")", "ｶﾞｷﾞｸﾞ");                                   // a voiced mark follows its base
    M102_CHECK(book, "ASC(\"パ\")", "ﾊﾟ");
    M102_CHECK(book, "ASC(\"ヴ\")", "ｳﾞ");
    M102_CHECK(book, "ASC(\"ー、。「」・\")", "ｰ､｡｢｣･");
    M102_CHECK(book, "ASC(\"ｱ\")", "ｱ");                                              // already half-width
    M102_CHECK(book, "ASC(\"あ日本\")", "あ日本");                                    // hiragana and kanji have no half-width form
    M102_CHECK(book, "ASC(\"￥\")", "¥");
    M102_CHECK(book, "JIS(\"ABC123\")", "ＡＢＣ１２３");
    M102_CHECK(book, "JIS(\"a b\")", "ａ　ｂ");
    M102_CHECK(book, "JIS(\"ｶﾀｶﾅ\")", "カタカナ");
    M102_CHECK(book, "JIS(\"ｶﾞｷﾞ\")", "ガギ");                                        // the mark composes with its base
    M102_CHECK(book, "JIS(\"ﾊﾟ\")", "パ");
    M102_CHECK(book, "JIS(\"ｳﾞ\")", "ヴ");
    M102_CHECK(book, "JIS(\"ｰ､｡｢｣･\")", "ー、。「」・");
    M102_CHECK(book, "JIS(\"¥\")", "￥");
    M102_CHECK(book, "JIS(\"日本\")", "日本");
    M102_CHECK(book, "DBCS(\"Ab 1\")", "Ａｂ　１");                                  // DBCS is JIS
    M102_CHECK(book, "ASC(JIS(\"Excel 365!\"))", "Excel 365!");                      // they undo each other
    M102_CHECK(book, "JIS(1/0)", "#DIV/0!");
}

void CalcTextM102Test::bahtText()
{
    Workbook book = words();
    const auto baht = [&book](double value) { return toText(eval(book, QStringLiteral("BAHTTEXT(%1)").arg(value, 0, 'g', 15))); };
    QCOMPARE(baht(0), QStringLiteral("ศูนย์บาทถ้วน"));
    QCOMPARE(baht(1), QStringLiteral("หนึ่งบาทถ้วน"));
    QCOMPARE(baht(2), QStringLiteral("สองบาทถ้วน"));
    QCOMPARE(baht(10), QStringLiteral("สิบบาทถ้วน"));
    QCOMPARE(baht(11), QStringLiteral("สิบเอ็ดบาทถ้วน"));                              // เอ็ด after a tens digit
    QCOMPARE(baht(20), QStringLiteral("ยี่สิบบาทถ้วน"));
    QCOMPARE(baht(21), QStringLiteral("ยี่สิบเอ็ดบาทถ้วน"));
    QCOMPARE(baht(100000), QStringLiteral("หนึ่งแสนบาทถ้วน"));
    QCOMPARE(baht(1234.5), QStringLiteral("หนึ่งพันสองร้อยสามสิบสี่บาทห้าสิบสตางค์"));
    QCOMPARE(baht(0.5), QStringLiteral("ห้าสิบสตางค์"));                                // under one baht: satang alone
    QCOMPARE(baht(0.01), QStringLiteral("หนึ่งสตางค์"));
    QCOMPARE(baht(1000000), QStringLiteral("หนึ่งล้านบาทถ้วน"));
    QCOMPARE(baht(-5), QStringLiteral("ลบห้าบาทถ้วน"));
    QCOMPARE(baht(123456789.25),
             QStringLiteral("หนึ่งร้อยยี่สิบสามล้านสี่แสนห้าหมื่นหกพันเจ็ดร้อยแปดสิบเก้าบาทยี่สิบห้าสตางค์"));
    QCOMPARE(baht(12345678), QStringLiteral("สิบสองล้านสามแสนสี่หมื่นห้าพันหกร้อยเจ็ดสิบแปดบาทถ้วน"));
    // LibreOffice writes หนึ่ง for a 1 after a zero tens digit; the Thai rule
    // (and Excel) is เอ็ด whenever a higher digit stands before the 1.
    QCOMPARE(baht(101), QStringLiteral("หนึ่งร้อยเอ็ดบาทถ้วน"));
    QCOMPARE(baht(1000001), QStringLiteral("หนึ่งล้านเอ็ดบาทถ้วน"));
    QCOMPARE(baht(1001), QStringLiteral("หนึ่งพันเอ็ดบาทถ้วน"));
    QCOMPARE(baht(2000000), QStringLiteral("สองล้านบาทถ้วน"));
    QCOMPARE(baht(1000000000000.0), QStringLiteral("หนึ่งล้านล้านบาทถ้วน"));
    QCOMPARE(baht(0.999), QStringLiteral("หนึ่งบาทถ้วน"));                              // rounded to the satang
    M102_CHECK(book, "BAHTTEXT(\"x\")", "#VALUE!");
    M102_CHECK(book, "BAHTTEXT(1E+15)", "#VALUE!");                                   // past 15 digits
    M102_CHECK(book, "LEN(BAHTTEXT(999999999999999))>0", "TRUE");
    M102_CHECK(book, "BAHTTEXT(1/0)", "#DIV/0!");
    QCOMPARE(toText(eval(book, QStringLiteral("BAHTTEXT(\"12\")"))), QStringLiteral("สิบสองบาทถ้วน"));
}

QTEST_APPLESS_MAIN(CalcTextM102Test)
#include "tst_calc_text_m102.moc"
