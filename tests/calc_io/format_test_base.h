// SPDX-License-Identifier: GPL-3.0-or-later
// The shared ground of the M99 (D-115) calc_io format gates: the Excel-shaped
// package built by hand (format_fixture.h) written to a temporary directory,
// opened through calc_io, and the colour checks both test files use.
// tst_calc_io_format reads, saves and compares it; tst_calc_io_format_made
// writes a workbook made in the model and has LibreOffice draw it.
#pragma once

#include "xlsx_bridge.h"

#include "calc_io_schema.h"
#include "excel_inspect.h"
#include "excel_package.h"
#include "format_fixture.h"

#include "theme_colors.h"
#include "workbook.h"

#include <QFile>
#include <QTemporaryDir>

#include <QtTest>

namespace QindaOffice::Test {

namespace Ooxml = QindaOffice::Ooxml;
using namespace QindaOffice::Calc;

inline Rgb hex(quint32 value)
{
    return Rgb{quint8((value >> 16) & 0xff), quint8((value >> 8) & 0xff), quint8(value & 0xff)};
}

// A theme colour made in the model resolves against the theme a save writes
// for a workbook with none (QXlsx's stock one, which the engine knows).
inline StyleColor stockTheme(int slot, double tint)
{
    return StyleColor::theme(slot, tint, themeColor(themePalette({}), slot, tint, Rgb{0, 0, 0}));
}

// A test class derives from this (no Q_OBJECT here: the slots are the
// derived class's); initTestCase() calls initFixture() and stops when it failed.
class FormatTestBase : public QObject {
protected:
    QTemporaryDir m_dir;
    Format::Built m_built;
    QByteArray m_theme;
    QString path(const QString &name) const { return m_dir.filePath(name); }
    QByteArray fixturePackage() const;
    bool openFixture(Workbook *wb, QString *error = nullptr);
    void initFixture();
    const CellStyle *rowStyle(const Workbook &wb, int row, qint32 sheet = 0) const
    {
        const CellStyle *style = wb.style(wb.sheetAt(sheet).styleIdAt({row - 1, 0}));
        return style;
    }
    static void verifyColor(const std::optional<StyleColor> &actual, StyleColor::Kind kind, int index, double tint, Rgb rgb,
                            const char *what);
    static void verifyCycleColor(const std::optional<StyleColor> &actual, int n, const char *what);
};

inline void FormatTestBase::verifyColor(const std::optional<StyleColor> &actual, StyleColor::Kind kind, int index, double tint,
                                   Rgb rgb, const char *what)
{
    QVERIFY2(actual.has_value(), what);
    QVERIFY2(actual->kind == kind, what);
    QCOMPARE(int(actual->index), index);
    QCOMPARE(actual->tint, tint);
    QVERIFY2(actual->r == rgb.r && actual->g == rgb.g && actual->b == rgb.b,
             qPrintable(QStringLiteral("%1: painted %2,%3,%4 expected %5,%6,%7")
                            .arg(QLatin1String(what)).arg(actual->r).arg(actual->g).arg(actual->b).arg(rgb.r).arg(rgb.g).arg(rgb.b)));
}

// The four colours the fixture cycles through (format_fixture.h colorAttr).
inline void FormatTestBase::verifyCycleColor(const std::optional<StyleColor> &actual, int n, const char *what)
{
    switch (n % 4) {
    case 0:
        verifyColor(actual, StyleColor::Kind::Rgb, 0, 0.0, hex((0x100000 + n * 0x0A0B0C) & 0xFFFFFF), what);
        break;
    case 1:
        verifyColor(actual, StyleColor::Kind::Theme, 4, 0.0, hex(0x112233), what);
        break;
    case 2:
        verifyColor(actual, StyleColor::Kind::Theme, 5, -0.249977111117893, tinted(hex(0x445566), -0.249977111117893), what);
        break;
    default:
        verifyColor(actual, StyleColor::Kind::Indexed, 10, 0.0, hex(0x123456), what); // the file's own palette
        break;
    }
}

inline QByteArray FormatTestBase::fixturePackage() const
{
    ExcelWorkbook book;
    book.themeXml = m_theme;
    book.stylesXml = m_built.styles;
    ExcelSheet sheet(QStringLiteral("Formats"));
    QByteArray rows;
    for (int r = 1; r <= m_built.rows.last; ++r) {
        rows += "<row r=\"" + QByteArray::number(r) + "\"><c r=\"A" + QByteArray::number(r) + "\" s=\"" + QByteArray::number(r)
            + "\"><v>" + QByteArray::number(r) + "</v></c></row>";
    }
    // Text rows beyond: shared strings with runs and guides, an inline rich string, a styled blank.
    const int base = m_built.rows.last;
    rows += "<row r=\"" + QByteArray::number(base + 1) + "\"><c r=\"A" + QByteArray::number(base + 1) + "\" t=\"s\"><v>0</v></c></row>";
    rows += "<row r=\"" + QByteArray::number(base + 2) + "\"><c r=\"A" + QByteArray::number(base + 2) + "\" t=\"s\"><v>1</v></c></row>";
    rows += "<row r=\"" + QByteArray::number(base + 3) + "\"><c r=\"A" + QByteArray::number(base + 3) + "\" t=\"s\"><v>2</v></c></row>";
    rows += "<row r=\"" + QByteArray::number(base + 4) + "\"><c r=\"A" + QByteArray::number(base + 4) + "\" t=\"s\"><v>3</v></c></row>";
    rows += "<row r=\"" + QByteArray::number(base + 5) + "\"><c r=\"A" + QByteArray::number(base + 5)
        + "\" t=\"inlineStr\"><is><r><rPr><i/><sz val=\"12\"/></rPr><t>Ital</t></r><r><t>ic</t></r></is></c></row>";
    rows += "<row r=\"" + QByteArray::number(base + 6) + "\"><c r=\"A" + QByteArray::number(base + 6) + "\" t=\"s\"><v>4</v></c></row>";
    sheet.sheetData = rows;
    sheet.beforeData = QByteArrayLiteral("<sheetPr><tabColor rgb=\"FFFF0000\"/></sheetPr>");
    book.sheets.append(sheet);
    ExcelSheet second(QStringLiteral("Themed"));
    second.beforeData = QByteArrayLiteral("<sheetPr><tabColor theme=\"4\" tint=\"0.39997558519241921\"/></sheetPr>");
    second.sheetData = QByteArrayLiteral("<row r=\"1\"><c r=\"A1\"><v>1</v></c></row>");
    book.sheets.append(second);
    ExcelSheet third(QStringLiteral("Indexed"));
    third.beforeData = QByteArrayLiteral("<sheetPr><tabColor indexed=\"12\"/></sheetPr>");
    third.sheetData = QByteArrayLiteral("<row r=\"1\"><c r=\"A1\"><v>1</v></c></row>");
    book.sheets.append(third);
    book.sheets.append(ExcelSheet(QStringLiteral("Plain"), QByteArrayLiteral("<row r=\"1\"><c r=\"A1\"><v>1</v></c></row>")));
    book.sharedStrings = {
        // 0: bold red run, then plain
        "<r><rPr><b/><sz val=\"11\"/><color rgb=\"FFFF0000\"/><rFont val=\"Calibri\"/><family val=\"2\"/></rPr><t>Bold red</t></r>"
        "<r><rPr><sz val=\"11\"/><color theme=\"1\"/><rFont val=\"Calibri\"/><family val=\"2\"/><scheme val=\"minor\"/></rPr>"
        "<t xml:space=\"preserve\"> and plain</t></r>",
        // 1: double underline, superscript, italic strike, half-point size
        "<r><rPr><u val=\"double\"/><sz val=\"10.5\"/><rFont val=\"Arial\"/></rPr><t>x</t></r>"
        "<r><rPr><vertAlign val=\"superscript\"/><sz val=\"11\"/><rFont val=\"Arial\"/></rPr><t>2</t></r>"
        "<r><rPr><i/><strike/><vertAlign val=\"subscript\"/><color theme=\"4\" tint=\"-0.249977111117893\"/>"
        "<sz val=\"11\"/><rFont val=\"Arial\"/></rPr><t>i</t></r>",
        // 2: plain text with phonetic guides
        "<t>漢字</t><rPh sb=\"0\" eb=\"1\"><t>かん</t></rPh><rPh sb=\"1\" eb=\"2\"><t>じ</t></rPh>"
        "<phoneticPr fontId=\"8\" type=\"Hiragana\" alignment=\"left\"/>",
        // 3: a plain string
        "<t>plain</t>",
        // 4: runs and a guide
        "<r><rPr><b/><sz val=\"11\"/><rFont val=\"Calibri\"/></rPr><t>東京</t></r><r><rPr><sz val=\"11\"/><rFont val=\"Calibri\"/></rPr>"
        "<t> city</t></r><rPh sb=\"0\" eb=\"2\"><t>とうきょう</t></rPh><phoneticPr fontId=\"8\" type=\"fullwidthKatakana\"/>",
    };
    book.coreXml.clear();
    return book.build();
}

inline bool FormatTestBase::openFixture(Workbook *wb, QString *error)
{
    const QString file = path(QStringLiteral("fixture.xlsx"));
    QFile out(file);
    if (!out.open(QIODevice::WriteOnly)) {
        return false;
    }
    out.write(fixturePackage());
    out.close();
    return IO::readXlsxFile(file, wb, error);
}

inline void FormatTestBase::initFixture()
{
    QVERIFY(m_dir.isValid());
    // QXlsx's own theme, recoloured: valid against the schema, with known accents.
    Workbook plain;
    plain.addSheet(QStringLiteral("Plain"));
    QString error;
    QVERIFY2(IO::writeXlsxFile(plain, path(QStringLiteral("stock.xlsx")), &error), qPrintable(error));
    const std::shared_ptr<const Ooxml::Package> stock = Ooxml::Package::load(path(QStringLiteral("stock.xlsx")), &error);
    QVERIFY2(stock != nullptr, qPrintable(error));
    m_theme = Format::recolouredTheme(stock->data(QStringLiteral("xl/theme/theme1.xml")));
    QVERIFY(m_theme.contains("112233"));
    m_built = Format::buildStyles();
    QVERIFY(m_built.rows.last > 60);
}

} // namespace QindaOffice::Test
