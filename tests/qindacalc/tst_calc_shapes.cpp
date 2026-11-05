// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_test_support.h"
#include "drawing_doc.h"
#include "drawing_geometry.h"
#include "ooxml_namespaces.h"
#include "calc_io/calc_io_schema.h"
#include "xlsx_bridge.h"
#include <QUndoStack>
using namespace CalcTest;
namespace Calc = QindaOffice::Calc;
namespace Drawing = QindaOffice::Drawing;
namespace Ooxml = QindaOffice::Ooxml;
class CalcShapesTest : public QObject {
    Q_OBJECT
private slots:
    void nativeTextUndoAndRecovery()
    {
        SpreadsheetDocument doc; QString error;
        const auto id = doc.insertShape(QStringLiteral("rect"), true, 3, 2, &error);
        QVERIFY2(!id.isNull(), qPrintable(error)); QCOMPARE(doc.undoStack()->count(), 1);
        QVERIFY(doc.updateShape(id, {{QStringLiteral("text"), QStringLiteral("First second")},
                                    {QStringLiteral("description"), QStringLiteral("A two-part label")}}, &error));
        QVERIFY(doc.updateShape(id, {{QStringLiteral("rangeStart"), 6}, {QStringLiteral("rangeEnd"), 12},
                                    {QStringLiteral("bold"), true}, {QStringLiteral("fontSchemeColor"), QStringLiteral("accent2")}}, &error));
        const auto native = doc.workbook()->shapes.first().part;
        QCOMPARE(Drawing::Doc(native).plainText(), QStringLiteral("First second"));
        const auto saved = doc.recoverySnapshot(); const int count = doc.undoStack()->count();
        QVERIFY(!doc.updateShape(id, {{QStringLiteral("text"), QStringLiteral("Must not apply")}, {QStringLiteral("fontSize"), -1}}, &error));
        QVERIFY(!error.isEmpty()); QCOMPARE(doc.recoverySnapshot(), saved); QCOMPARE(doc.undoStack()->count(), count);
        QVERIFY(!doc.updateShape(id, {{QStringLiteral("description"), QString(QChar(1))}}, &error));
        QCOMPARE(doc.recoverySnapshot(), saved); QCOMPARE(doc.undoStack()->count(), count);
        doc.undoStack()->undo(); QVERIFY(doc.workbook()->shapes.first().part != native);
        doc.undoStack()->redo(); QCOMPARE(doc.workbook()->shapes.first().id, id);
        SpreadsheetDocument recovered; QVERIFY2(recovered.loadRecovery(doc.recoverySnapshot(), &error), qPrintable(error));
        QCOMPARE(recovered.workbook()->shapes.first().id, id);
        QCOMPARE(recovered.workbook()->shapes.first().info.description, QStringLiteral("A two-part label"));
        QCOMPARE(Ooxml::serializeDocument(*recovered.workbook()->shapes.first().part->tree), Ooxml::serializeDocument(*native->tree));
        QTemporaryDir dir; const auto path = dir.filePath(QStringLiteral("native.xlsx"));
        QVERIFY2(Calc::IO::writeXlsxFile(*doc.workbook(), path, &error), qPrintable(error)); QQO_VERIFY_XLSX_SCHEMA(path);
        QVERIFY(doc.deleteShape(id, &error)); QVERIFY(doc.workbook()->shapes.isEmpty());
        doc.undoStack()->undo(); QCOMPARE(doc.workbook()->shapes.first().id, id);
    }
    void placementAndProtectionRefuseAtomically()
    {
        SpreadsheetDocument doc; QString error; const auto id = doc.insertShape(QStringLiteral("rect"), false, 2, 2, &error);
        QVERIFY(!id.isNull()); const auto before = doc.recoverySnapshot(); const auto count = doc.undoStack()->count();
        QVERIFY(!doc.updateShape(id, {{QStringLiteral("x"), -100}}, &error)); QCOMPARE(doc.recoverySnapshot(), before);
        QCOMPARE(doc.undoStack()->count(), count);
        auto shape = doc.workbook()->shapes.first(); auto part = std::make_shared<Drawing::Part>(*shape.part);
        part->tree = shape.part->tree->clone();
        const QString xdr = part->tree->ns;
        part->tree->child(xdr, u"nvSpPr")->child(xdr, u"cNvSpPr")->appendElement(QString::fromUtf16(Ooxml::Ns::A), QStringLiteral("spLocks"))
            .setAttribute({}, QStringLiteral("noMove"), QStringLiteral("1"));
        doc.workbook()->shapes[0].part = part;
        const auto locked = doc.recoverySnapshot();
        QVERIFY(!doc.updateShape(id, {{QStringLiteral("x"), 100}}, &error)); QCOMPARE(doc.recoverySnapshot(), locked);
        auto protection = doc.workbook()->sheetAt(0).protection(); protection.enabled = true; protection.objects = true;
        doc.workbook()->sheetAt(0).setProtection(protection);
        QVERIFY(!doc.deleteShape(id, &error)); QVERIFY(!doc.updateShape(id, {{QStringLiteral("fillColor"), QStringLiteral("red")}}, &error));
        QVERIFY(doc.insertShape(QStringLiteral("ellipse"), false, 2, 2, &error).isNull());
        doc.workbook()->shapes[0].locked = false;
        QVERIFY(doc.updateShape(id, {{QStringLiteral("fillColor"), QStringLiteral("red")}}, &error));
        QCOMPARE(Drawing::Doc(doc.workbook()->shapes[0].part).read().fill.plain, QColor(Qt::red));
    }
    void duplicateSheetMovesLaterObjectsAndCopiesIdentities()
    {
        SpreadsheetDocument doc; auto &book = *doc.workbook(); QString error;
        const auto source = doc.insertShape(QStringLiteral("rect"), false, 1, 1, &error);
        book.addSheet(QStringLiteral("Later")); doc.setActiveSheet(1);
        const auto later = doc.insertShape(QStringLiteral("ellipse"), false, 2, 2, &error);
        doc.duplicateSheet(0, QStringLiteral("Copy")); QCOMPARE(book.sheetCount(), 3); QCOMPARE(book.shapes.size(), 3);
        QCOMPARE(book.shapes[doc.shapeIndex(source)].sheet, 0); QCOMPARE(book.shapes[doc.shapeIndex(later)].sheet, 2);
        QUuid copied;
        for (const auto &shape : book.shapes) if (shape.sheet == 1) copied = shape.id;
        QVERIFY(!copied.isNull()); QVERIFY(copied != source); QVERIFY(copied != later);
        doc.undoStack()->undo(); QCOMPARE(book.sheetCount(), 2); QCOMPARE(book.shapes.size(), 2);
        QCOMPARE(book.shapes[doc.shapeIndex(later)].sheet, 1);
    }
    void inlineTextAutoFitAndUndoShareOneStep()
    {
        SpreadsheetDocument doc; QString error;
        const auto id = doc.insertShape(QStringLiteral("rect"), true, 0, 0, &error); QVERIFY(!id.isNull());
        QVERIFY(doc.updateShape(id, {{QStringLiteral("autoFit"), 2}, {QStringLiteral("width"), 100}, {QStringLiteral("height"), 40}}, &error));
        const auto before = doc.workbook()->shapes.first(); const int steps = doc.undoStack()->count();
        Drawing::Doc edited(before.part);
        QVERIFY(edited.apply({{QStringLiteral("text"), QStringLiteral("One\nTwo\nThree\nFour\nFive\nSix")}}, nullptr, &error));
        QVERIFY2(doc.replaceShapePart(before, edited.part(), &error), qPrintable(error));
        QVERIFY(doc.workbook()->shapes.first().heightPx > before.heightPx);
        QCOMPARE(doc.undoStack()->count(), steps + 1);
        doc.undoStack()->undo(); QCOMPARE(doc.workbook()->shapes.first(), before);
        doc.undoStack()->redo(); QCOMPARE(Drawing::Doc(doc.workbook()->shapes.first().part).plainText(), edited.plainText());
    }
};
CALC_TEST_MAIN(CalcShapesTest)
#include "tst_calc_shapes.moc"
