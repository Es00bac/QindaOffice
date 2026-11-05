// SPDX-License-Identifier: GPL-3.0-or-later
#include "xlsx_background.h"
#include "xlsx_bridge.h"
#include "calc_io_schema.h"
#include "ooxml_namespaces.h"
#include <QBuffer>
#include <QImage>
#include <QTemporaryDir>
#include <QtTest>
using namespace QindaOffice;
namespace {
Calc::SheetBackground background()
{
    Calc::SheetBackground result;
    QImage image(3, 5, QImage::Format_RGB32); image.fill(QColor(QStringLiteral("#158b46")));
    QBuffer buffer(&result.data); buffer.open(QIODevice::WriteOnly); image.save(&buffer, "PNG");
    result.mediaType = QStringLiteral("image/png"); result.extension = QStringLiteral("png"); return result;
}
}
class CalcIoBackgroundTest : public QObject {
    Q_OBJECT
private slots:
    void nativeRoundTripAndDeletion()
    {
        Calc::Workbook book; book.addSheet(QStringLiteral("Sheet1")); book.addSheet(QStringLiteral("Second"));
        const auto value = background(); book.sheetAt(0).setBackground(value); book.sheetAt(1).setBackground(value);
        QTemporaryDir directory; const auto path = directory.filePath(QStringLiteral("background.xlsx")); QString error;
        QVERIFY2(Calc::IO::writeXlsxFile(book, path, &error), qPrintable(error)); QQO_VERIFY_XLSX_SCHEMA(path);
        Calc::Workbook opened; QVERIFY2(Calc::IO::readXlsxFile(path, &opened, &error), qPrintable(error));
        QCOMPARE(opened.sheetAt(0).background(), value); QCOMPARE(opened.sheetAt(1).background(), value);
        QVERIFY(!opened.source.carried.isEmpty());
        opened.sheetAt(0).setBackground({});
        QVERIFY2(Calc::IO::writeXlsxFile(opened, path, &error), qPrintable(error)); QQO_VERIFY_XLSX_SCHEMA(path);
        const auto package = Ooxml::Package::load(path); QVERIFY(package);
        const auto root = package->xml(QStringLiteral("xl/worksheets/sheet1.xml")); QVERIFY(root);
        QVERIFY(!root->child(root->ns, u"picture"));
        Calc::Workbook again; QVERIFY2(Calc::IO::readXlsxFile(path, &again, &error), qPrintable(error));
        QVERIFY(again.sheetAt(0).background().data.isEmpty()); QCOMPARE(again.sheetAt(1).background(), value);
    }
    void legacyRecoveryHydratesSourceButHonorsNativeDeletion()
    {
        Calc::Workbook book; book.addSheet(QStringLiteral("Sheet1")); const auto value = background(); book.sheetAt(0).setBackground(value);
        QTemporaryDir directory; const auto path = directory.filePath(QStringLiteral("legacy.xlsx")); QString error;
        QVERIFY2(Calc::IO::writeXlsxFile(book, path, &error), qPrintable(error));
        Calc::Workbook opened; QVERIFY2(Calc::IO::readXlsxFile(path, &opened, &error), qPrintable(error));
        opened.sheetAt(0).setBackground({{}, {}, {}, false});
        Calc::IO::rehydrateSheetBackgrounds(opened); QCOMPARE(opened.sheetAt(0).background(), value);
        opened.sheetAt(0).setBackground({}); Calc::IO::rehydrateSheetBackgrounds(opened);
        QVERIFY(opened.sheetAt(0).background().data.isEmpty());
    }
    void oldBlankJournalHasNoUnresolvedBackground()
    {
        Calc::Workbook book; book.addSheet(QStringLiteral("Sheet1"));
        book.sheetAt(0).setBackground({{}, {}, {}, false});
        Calc::IO::rehydrateSheetBackgrounds(book);
        QCOMPARE(book.sheetAt(0).background(), Calc::SheetBackground{});
    }
    void malformedFilenameCannotEscapeMediaPart()
    {
        Calc::Workbook book; book.addSheet(QStringLiteral("Sheet1")); auto value = background(); value.extension = QStringLiteral("../../evil.png");
        book.sheetAt(0).setBackground(value); QTemporaryDir directory; QString error;
        QVERIFY(!Calc::IO::writeXlsxFile(book, directory.filePath(QStringLiteral("invalid.xlsx")), &error));
        QVERIFY(error.contains(QStringLiteral("extension")));
    }
};
QTEST_GUILESS_MAIN(CalcIoBackgroundTest)
#include "tst_calc_io_background.moc"
