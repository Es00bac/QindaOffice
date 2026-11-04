// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_io_schema.h"
#include "ooxml_package.h"
#include "xlsx_bridge.h"
#include <QTemporaryDir>
#include <QXmlStreamReader>
#include <QtTest>
using namespace QindaOffice::Calc;
namespace Ooxml = QindaOffice::Ooxml;

class CalcIoSparseTest : public QObject
{
    Q_OBJECT
private slots:
    void edgeCellsAndFormattedRowsSerializeSparsely()
    {
        Workbook book;
        book.addSheet(QStringLiteral("Sparse"));
        book.setCellValue(0, {0, 0}, Value(1.0));
        book.setCellValue(0, {15, 4}, Value(2.0));
        book.setCellValue(0, {15, 1}, Value(3.0));
        book.setCellValue(0, {16, 2}, Value(4.0));
        book.setCellValue(0, {Sheet::kMaxRows - 1, Sheet::kMaxCols - 1}, Value(5.0));
        CellStyle bold;
        bold.bold = true;
        book.sheetAt(0).setStyleIdAt({32, 4}, book.addStyle(bold));
        book.sheetAt(0).setRowHeight(99, 32);
        book.sheetAt(0).setRowStyleId(99, book.addStyle(bold));
        QTemporaryDir dir;
        QString error;
        for (int cycle = 0; cycle < 2; ++cycle) {
            const auto path = dir.filePath(QStringLiteral("sparse-%1.xlsx").arg(cycle));
            QVERIFY2(IO::writeXlsxFile(book, path, &error), qPrintable(error));
            QQO_VERIFY_XLSX_SCHEMA(path);
            const auto package = Ooxml::Package::load(path, &error);
            QVERIFY2(package, qPrintable(error));
            QXmlStreamReader xml(package->data(QStringLiteral("xl/worksheets/sheet1.xml")));
            QList<int> rows;
            QHash<int, QString> spans;
            QStringList cells;
            while (!xml.atEnd()) {
                xml.readNext();
                if (!xml.isStartElement()) continue;
                if (xml.name() == QLatin1String("row")) {
                    const int row = xml.attributes().value(QLatin1String("r")).toInt();
                    rows.append(row);
                    spans.insert(row, xml.attributes().value(QLatin1String("spans")).toString());
                } else if (xml.name() == QLatin1String("c")) {
                    cells.append(xml.attributes().value(QLatin1String("r")).toString());
                }
            }
            QVERIFY2(!xml.hasError(), qPrintable(xml.errorString()));
            QCOMPARE(rows, (QList<int>{1, 16, 17, 33, 100, Sheet::kMaxRows}));
            QCOMPARE(cells, (QStringList{QStringLiteral("A1"), QStringLiteral("B16"), QStringLiteral("E16"),
                                        QStringLiteral("C17"), QStringLiteral("E33"), QStringLiteral("XFD1048576")}));
            QCOMPARE(spans.value(1), QStringLiteral("1:5"));
            QCOMPARE(spans.value(16), QStringLiteral("1:5"));
            QCOMPARE(spans.value(17), QStringLiteral("3:3"));
            QCOMPARE(spans.value(33), QStringLiteral("5:5"));
            QVERIFY(spans.value(100).isEmpty());
            QCOMPARE(spans.value(Sheet::kMaxRows), QStringLiteral("16384:16384"));
            Workbook back;
            QVERIFY2(IO::readXlsxFile(path, &back, &error), qPrintable(error));
            QCOMPARE(back.cellValue(0, Sheet::kMaxRows - 1, Sheet::kMaxCols - 1), Value(5.0));
            QCOMPARE(back.sheetAt(0).rowHeight(99), 32.0);
            QVERIFY(back.style(back.sheetAt(0).styleIdAt({99, 10}))->bold);
            QVERIFY(back.style(back.sheetAt(0).styleIdAt({32, 4}))->bold);
            book = std::move(back);
        }
    }
};
QTEST_GUILESS_MAIN(CalcIoSparseTest)
#include "tst_calc_io_sparse.moc"
