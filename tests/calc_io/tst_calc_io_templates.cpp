// SPDX-License-Identifier: GPL-3.0-or-later
#include "xlsx_bridge.h"
#include "xlsx_theme.h"
#include "calc_io_schema.h"
#include <QTemporaryDir>
#include <QtTest>
#include <algorithm>
using namespace QindaOffice;
namespace {
Calc::Workbook sample(bool macros)
{
    Calc::Workbook book; book.addSheet(QStringLiteral("Sheet1"));
    book.setCellInput(0, {0, 0}, QStringLiteral("21"));
    book.setCellInput(0, {1, 0}, QStringLiteral("=A1*2"));
    book.source.title = QStringLiteral("Reusable estimate");
    book.source.codeName = QStringLiteral("ThisWorkbook");
    auto source = book.sheetAt(0).source(); source.codeName = QStringLiteral("Sheet1"); book.sheetAt(0).setSource(source);
    if (macros) {
        book.vba.state = Calc::WorkbookVba::State::Editable; book.vba.edited = true;
        book.vba.modules = {
            {QStringLiteral("ThisWorkbook"), Calc::VbaModuleSource::Kind::Document, QStringLiteral("Attribute VB_Name = \"ThisWorkbook\"\n")},
            {QStringLiteral("Sheet1"), Calc::VbaModuleSource::Kind::Document, QStringLiteral("Attribute VB_Name = \"Sheet1\"\n")},
            {QStringLiteral("Module1"), Calc::VbaModuleSource::Kind::Standard,
             QStringLiteral("Attribute VB_Name = \"Module1\"\nFunction Twice(x)\nTwice = x * 2\nEnd Function\n")}};
    }
    return book;
}
}
class CalcIoTemplatesTest : public QObject {
    Q_OBJECT
private slots:
    void nativeContentTypesAndData_data()
    {
        QTest::addColumn<QString>("extension"); QTest::addColumn<QString>("contentType"); QTest::addColumn<bool>("macros");
        QTest::newRow("xltx") << QStringLiteral("xltx") << QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.template.main+xml") << false;
        QTest::newRow("xltm") << QStringLiteral("xltm") << QStringLiteral("application/vnd.ms-excel.template.macroEnabled.main+xml") << true;
        QTest::newRow("uppercase-template") << QStringLiteral("XLTM") << QStringLiteral("application/vnd.ms-excel.template.macroEnabled.main+xml") << true;
        QTest::newRow("xlsx-unchanged") << QStringLiteral("xlsx") << QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml") << false;
        QTest::newRow("xlsm-unchanged") << QStringLiteral("xlsm") << QStringLiteral("application/vnd.ms-excel.sheet.macroEnabled.main+xml") << true;
    }
    void nativeContentTypesAndData()
    {
        QFETCH(QString, extension); QFETCH(QString, contentType); QFETCH(bool, macros);
        auto book = sample(macros); QString error;
        QVERIFY2(Calc::IO::setDocumentTheme(book, Calc::IO::defaultThemeXml(), {}, &error), qPrintable(error));
        QTemporaryDir directory; const auto path = directory.filePath(QStringLiteral("estimate.") + extension);
        QStringList warnings; QVERIFY2(Calc::IO::writeXlsxFile(book, path, &error, &warnings), qPrintable(error));
        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join(QLatin1Char('\n')))); QQO_VERIFY_XLSX_SCHEMA(path);
        const auto package = Ooxml::Package::load(path, &error); QVERIFY2(package, qPrintable(error));
        QCOMPARE(package->contentType(QStringLiteral("xl/workbook.xml")), contentType);
        QCOMPARE(package->contains(QStringLiteral("xl/vbaProject.bin")), macros);
        Calc::Workbook opened; QVERIFY2(Calc::IO::readXlsxFile(path, &opened, &error), qPrintable(error));
        QCOMPARE(opened.cellValue(0, 1, 0), Calc::Value(42.0));
        QCOMPARE(opened.source.title, book.source.title); QCOMPARE(opened.source.themeXml, book.source.themeXml);
        QCOMPARE(opened.vba.present(), macros);
        if (macros) {
            QCOMPARE(opened.vba.modules.size(), 3);
            QVERIFY(std::any_of(opened.vba.modules.cbegin(), opened.vba.modules.cend(), [](const auto &module) { return module.code.contains(QStringLiteral("Function Twice")); }));
        }
    }
    void untouchedTemplateProjectSurvivesSecondSave()
    {
        auto book = sample(true); QTemporaryDir directory; QString error;
        const auto first = directory.filePath(QStringLiteral("first.xltm")), second = directory.filePath(QStringLiteral("second.xltm"));
        QVERIFY2(Calc::IO::writeXlsxFile(book, first, &error), qPrintable(error)); QQO_VERIFY_XLSX_SCHEMA(first);
        Calc::Workbook opened; QVERIFY2(Calc::IO::readXlsxFile(first, &opened, &error), qPrintable(error));
        QVERIFY2(Calc::IO::writeXlsxFile(opened, second, &error), qPrintable(error)); QQO_VERIFY_XLSX_SCHEMA(second);
        const auto before = Ooxml::Package::load(first), after = Ooxml::Package::load(second);
        QVERIFY(before && after); QVERIFY(!before->data(QStringLiteral("xl/vbaProject.bin")).isEmpty());
        QCOMPARE(after->data(QStringLiteral("xl/vbaProject.bin")), before->data(QStringLiteral("xl/vbaProject.bin")));
    }
    void macroFreeTemplateDropsProjectAndReportsIt()
    {
        auto book = sample(true); const auto original = book.vba; QTemporaryDir directory; QString error; QStringList warnings;
        const auto path = directory.filePath(QStringLiteral("without-macros.xltx"));
        QVERIFY2(Calc::IO::writeXlsxFile(book, path, &error, &warnings), qPrintable(error)); QQO_VERIFY_XLSX_SCHEMA(path);
        QVERIFY(warnings.join(QLatin1Char(' ')).contains(QStringLiteral("macros"), Qt::CaseInsensitive));
        const auto package = Ooxml::Package::load(path); QVERIFY(package);
        QVERIFY(!package->contains(QStringLiteral("xl/vbaProject.bin")));
        QCOMPARE(package->contentType(QStringLiteral("xl/workbook.xml")), QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.template.main+xml"));
        QCOMPARE(book.vba, original);
    }
};
QTEST_GUILESS_MAIN(CalcIoTemplatesTest)
#include "tst_calc_io_templates.moc"
