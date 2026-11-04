// SPDX-License-Identifier: GPL-3.0-or-later
#include "xlsx_bridge.h"
#include "xlsx_protected_ranges.h"
#include "calc_io_schema.h"
#include "excel_package.h"
#include "structure.h"
#include <QFile>
#include <QTemporaryDir>
#include <QtTest>
using namespace QindaOffice::Calc;
using namespace QindaOffice::Test;
class CalcIoProtectedRangesTest : public QObject {
    Q_OBJECT
private slots:
    void excel2010ExtensionBecomesStandardDefinitionsWithoutDuplicates()
    {
        ExcelWorkbook fixture;
        ExcelSheet sheet(QStringLiteral("Inputs"));
        sheet.afterData = QByteArrayLiteral(
            "<extLst><ext uri=\"{FC87AEE6-9EDD-4A0A-B7FB-166176984837}\">"
            "<z:protectedRanges xmlns:z=\"http://schemas.microsoft.com/office/spreadsheetml/2009/9/main\" xmlns:y=\"http://schemas.microsoft.com/office/excel/2006/main\">"
            "<z:protectedRange name=\"Team input\" password=\"83AF\" securityDescriptor=\"D:(A;;CC;;;S-1-5-21-1)\"><y:sqref>A2:B4 E8</y:sqref></z:protectedRange>"
            "</z:protectedRanges></ext></extLst>");
        fixture.sheets = {sheet};
        QTemporaryDir dir;
        const auto source = dir.filePath(QStringLiteral("extended.xlsx"));
        QFile file(source);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(fixture.build()); file.close();
        Workbook book;
        QString error;
        QVERIFY2(IO::readXlsxFile(source, &book, &error), qPrintable(error));
        QCOMPARE(book.sheetAt(0).protectedRanges().size(), 1);
        QVERIFY(protectedRangePasswordMatches(book.sheetAt(0).protectedRanges().first(), QStringLiteral("password")));
        const auto saved = dir.filePath(QStringLiteral("standard.xlsx"));
        QVERIFY2(IO::writeXlsxFile(book, saved, &error), qPrintable(error));
        QQO_VERIFY_XLSX_SCHEMA(saved);
        Workbook back;
        QVERIFY2(IO::readXlsxFile(saved, &back, &error), qPrintable(error));
        QCOMPARE(back.sheetAt(0).protectedRanges().size(), 1);
        const auto &result = back.sheetAt(0).protectedRanges().first();
        QCOMPARE(result.areas, book.sheetAt(0).protectedRanges().first().areas);
        QCOMPARE(result.securityDescriptor, book.sheetAt(0).protectedRanges().first().securityDescriptor);
        QVERIFY(protectedRangePasswordMatches(result, QStringLiteral("password")));
        QVERIFY(!result.sourceXml.contains("2009/9/main"));
    }
    void excelDefinitionsSurviveSaveAndEdits()
    {
        ExcelWorkbook fixture;
        ExcelSheet sheet(QStringLiteral("Inputs"));
        sheet.afterData = QByteArrayLiteral(
            "<sheetProtection sheet=\"1\"/><protectedRanges>"
            "<protectedRange name=\"Regional inputs\" sqref=\"A2:B4 E8\" password=\"83AF\" securityDescriptor=\"D:(A;;CC;;;S-1-5-21-1)\">"
            "<securityDescriptor>Retain the secondary ACL</securityDescriptor></protectedRange>"
            "<protectedRange name=\"Open input\" sqref=\"C2\" password=\"0000\"/>"
            "</protectedRanges>");
        fixture.sheets = {sheet};
        QTemporaryDir dir;
        const auto source = dir.filePath(QStringLiteral("ranges.xlsx"));
        QFile file(source);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(fixture.build()); file.close();
        Workbook book;
        QString error;
        QVERIFY2(IO::readXlsxFile(source, &book, &error), qPrintable(error));
        const auto ranges = book.sheetAt(0).protectedRanges();
        QCOMPARE(ranges.size(), 2);
        QVERIFY(protectedRangePasswordMatches(ranges.first(), QStringLiteral("password")));
        QVERIFY(!ranges.last().hasPassword());
        QCOMPARE(ranges.first().areas, (QList<CellRange>{{{1, 0}, {3, 1}}, {{7, 4}, {7, 4}}}));
        applyStructureEdit(book, {StructureOp::InsertRows, 0, 2, 2});
        auto edited = book.sheetAt(0).protectedRanges();
        edited.first().name = QStringLiteral("Edited inputs");
        setProtectedRangePassword(&edited.first(), QStringLiteral("New password"));
        book.sheetAt(0).setProtectedRanges(edited);
        const auto saved = dir.filePath(QStringLiteral("saved.xlsx"));
        QVERIFY2(IO::writeXlsxFile(book, saved, &error), qPrintable(error));
        QQO_VERIFY_XLSX_SCHEMA(saved);
        Workbook back;
        QVERIFY2(IO::readXlsxFile(saved, &back, &error), qPrintable(error));
        const auto result = back.sheetAt(0).protectedRanges();
        QCOMPARE(result.size(), 2);
        QCOMPARE(result.first().name, QStringLiteral("Edited inputs"));
        QCOMPARE(result.first().areas, edited.first().areas);
        QCOMPARE(result.first().securityDescriptor, ranges.first().securityDescriptor);
        QVERIFY(result.first().sourceXml.contains("Retain the secondary ACL"));
        QVERIFY(protectedRangePasswordMatches(result.first(), QStringLiteral("New password")));
        QVERIFY(!protectedRangePasswordMatches(result.first(), QStringLiteral("password")));
        // Unprotecting a sheet does not remove its reusable definitions.
        back.sheetAt(0).setProtection({});
        const auto unprotected = dir.filePath(QStringLiteral("unprotected.xlsx"));
        QVERIFY2(IO::writeXlsxFile(back, unprotected, &error), qPrintable(error));
        QQO_VERIFY_XLSX_SCHEMA(unprotected);
        Workbook again;
        QVERIFY2(IO::readXlsxFile(unprotected, &again, &error), qPrintable(error));
        QCOMPARE(again.sheetAt(0).protectedRanges().size(), 2);
        QVERIFY(!again.sheetAt(0).protection().enabled);
        again.sheetAt(0).setProtectedRanges({});
        QVERIFY2(IO::writeXlsxFile(again, saved, &error), qPrintable(error));
        QQO_VERIFY_XLSX_SCHEMA(saved);
        Workbook removed;
        QVERIFY2(IO::readXlsxFile(saved, &removed, &error), qPrintable(error));
        QVERIFY(removed.sheetAt(0).protectedRanges().isEmpty());
    }
    void extendedAndUnknownReferencesAreReadHonestly()
    {
        Sheet sheet(QStringLiteral("Inputs"));
        IO::readProtectedRanges(QByteArrayLiteral(
            "<worksheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" xmlns:z=\"http://schemas.microsoft.com/office/spreadsheetml/2009/9/main\" xmlns:y=\"http://schemas.microsoft.com/office/excel/2006/main\">"
            "<extLst><ext uri=\"{FC87AEE6-9EDD-4A0A-B7FB-166176984837}\"><z:protectedRanges>"
            "<z:protectedRange name=\"Extended\" algorithmName=\"SHA-512\" hashValue=\"AQID\" saltValue=\"BAUG\" spinCount=\"0\"><y:sqref>A1:B2\tD4</y:sqref></z:protectedRange>"
            "<z:protectedRange name=\"Unknown\" password=\"0\"><y:sqref>A1 Broken!</y:sqref></z:protectedRange>"
            "</z:protectedRanges></ext></extLst></worksheet>"), &sheet);
        QCOMPARE(sheet.protectedRanges().size(), 2);
        QVERIFY(sheet.protectedRanges().first().contains({1, 1}));
        QVERIFY(sheet.protectedRanges().first().contains({3, 3}));
        QVERIFY(!sheet.protectedRanges().last().referencesKnown);
        QVERIFY(!sheet.protectedRanges().last().contains({0, 0}));
        const auto xml = IO::protectedRangesXml(sheet);
        QVERIFY(!xml.contains("2009/9/main"));
        QVERIFY(!xml.contains("http://schemas.microsoft.com/office/excel/2006/main"));
        Sheet restored(QStringLiteral("Restored"));
        IO::readProtectedRanges(xml, &restored);
        QCOMPARE(restored.protectedRanges().first().areas, sheet.protectedRanges().first().areas);
        QVERIFY(!restored.protectedRanges().last().referencesKnown);
        QCOMPARE(restored.protectedRanges().last().unreadReference, QStringLiteral("A1 Broken!"));
    }
};
QTEST_GUILESS_MAIN(CalcIoProtectedRangesTest)
#include "tst_calc_io_protected_ranges.moc"
