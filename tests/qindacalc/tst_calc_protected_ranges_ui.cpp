// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_test_support.h"
#include "qindacalc/src/calc_recovery.h"
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QUndoStack>
using namespace CalcTest;
namespace Calc = QindaOffice::Calc;
namespace App = QindaOffice::Apps::QindaCalc;
namespace {
QByteArray oldPayload(const App::SpreadsheetDocument &doc)
{
    auto root = QJsonDocument::fromJson(App::snapshotToJson(App::takeSnapshot(*doc.workbook(), doc.activeSheet()))).object();
    auto sheets = root.value(QStringLiteral("sheets")).toArray();
    for (int i = 0; i < sheets.size(); ++i) {
        auto sheet = sheets.at(i).toObject();
        sheet.remove(QStringLiteral("protectedRanges"));
        sheet.remove(QStringLiteral("protectedRangesInitialized"));
        sheets[i] = sheet;
    }
    root.insert(QStringLiteral("sheets"), sheets);
    return QJsonDocument(root).toJson(QJsonDocument::Compact);
}
void install(App::SpreadsheetDocument &doc)
{
    Calc::ProtectedRange range;
    range.name = QStringLiteral("Regional inputs");
    range.areas = {{{1, 0}, {3, 1}}, {{7, 4}, {7, 4}}};
    Calc::setProtectedRangePassword(&range, QStringLiteral("secret"));
    doc.editWorkbook(QStringLiteral("Define edit ranges"), [&](Calc::Workbook &book, qint32 *) {
        book.sheetAt(0).setProtectedRanges({range}); return QString();
    }, false);
}
}
class CalcProtectedRangesUiTest : public QObject {
    Q_OBJECT
private slots:
    void definitionsUndoAndRecoverWithoutPlaintext()
    {
        App::SpreadsheetDocument doc;
        install(doc);
        const auto definition = doc.workbook()->sheetAt(0).protectedRanges().first();
        doc.undoStack()->undo();
        QVERIFY(doc.workbook()->sheetAt(0).protectedRanges().isEmpty());
        doc.undoStack()->redo();
        QVERIFY(doc.workbook()->sheetAt(0).protectedRanges().first() == definition);
        QVERIFY(!App::snapshotToJson(App::takeSnapshot(*doc.workbook(), 0)).contains("secret"));
        App::SpreadsheetDocument recovered;
        QString error;
        QVERIFY2(recovered.loadRecovery(doc.recoverySnapshot(), &error), qPrintable(error));
        QVERIFY(recovered.workbook()->sheetAt(0).protectedRanges().first() == definition);
        QVERIFY(recovered.workbook()->sheetAt(0).protectedRangesInitialized());
    }
    void oldRecoveryHydratesOnceAndKnownDeletionWins()
    {
        QTemporaryDir dir;
        const auto path = dir.filePath(QStringLiteral("inputs.xlsx"));
        App::SpreadsheetDocument original;
        install(original);
        QString error;
        QVERIFY2(original.save(path, &error), qPrintable(error));
        App::SpreadsheetDocument loaded;
        QVERIFY2(loaded.load(path, &error), qPrintable(error));
        loaded.insertRows(2, 2);
        const auto areas = loaded.workbook()->sheetAt(0).protectedRanges().first().areas;
        App::SpreadsheetDocument recovered;
        QVERIFY2(recovered.loadRecovery(oldPayload(loaded), &error), qPrintable(error));
        QCOMPARE(recovered.workbook()->sheetAt(0).protectedRanges().first().areas, areas);
        App::SpreadsheetDocument again;
        QVERIFY2(again.loadRecovery(recovered.recoverySnapshot(), &error), qPrintable(error));
        QCOMPARE(again.workbook()->sheetAt(0).protectedRanges().first().areas, areas);
        recovered.editWorkbook(QStringLiteral("Remove definition"), [](Calc::Workbook &book, qint32 *) {
            book.sheetAt(0).setProtectedRanges({}); return QString();
        }, false);
        QVERIFY2(again.loadRecovery(recovered.recoverySnapshot(), &error), qPrintable(error));
        QVERIFY(again.workbook()->sheetAt(0).protectedRanges().isEmpty());
        QVERIFY(again.workbook()->sheetAt(0).protectedRangesInitialized());
    }
    void copiedSheetsHaveIndependentDefinitions()
    {
        App::SpreadsheetDocument doc;
        install(doc);
        const auto original = doc.workbook()->sheetAt(0).protectedRanges();
        doc.duplicateSheet(0, QStringLiteral("Copy"));
        QCOMPARE(doc.workbook()->sheetCount(), 2);
        QVERIFY(doc.workbook()->sheetAt(1).protectedRanges() == original);
        doc.editWorkbook(QStringLiteral("Change copied definition"), [](Calc::Workbook &book, qint32 *) {
            auto ranges = book.sheetAt(1).protectedRanges();
            ranges.first().areas = {{{10, 0}, {12, 1}}};
            book.sheetAt(1).setProtectedRanges(ranges); return QString();
        }, false);
        QVERIFY(doc.workbook()->sheetAt(0).protectedRanges() == original);
        QVERIFY(doc.workbook()->sheetAt(1).protectedRanges() != original);
        doc.undoStack()->undo();
        QVERIFY(doc.workbook()->sheetAt(1).protectedRanges() == original);
        doc.undoStack()->undo();
        QCOMPARE(doc.workbook()->sheetCount(), 1);
        QVERIFY(doc.workbook()->sheetAt(0).protectedRanges() == original);
    }
    void missingOldSourcePreventsSilentLossOnSave()
    {
        QTemporaryDir dir;
        const auto path = dir.filePath(QStringLiteral("inputs.xlsx"));
        App::SpreadsheetDocument doc;
        install(doc);
        QString error;
        QVERIFY2(doc.save(path, &error), qPrintable(error));
        App::SpreadsheetDocument loaded;
        QVERIFY2(loaded.load(path, &error), qPrintable(error));
        loaded.editWorkbook(QStringLiteral("Damage source fixture"), [](Calc::Workbook &book, qint32 *) {
            book.source.carried = QByteArrayLiteral("Unreadable source"); return QString();
        }, false);
        App::SpreadsheetDocument recovered;
        QVERIFY2(recovered.loadRecovery(oldPayload(loaded), &error), qPrintable(error));
        QVERIFY(!recovered.workbook()->sheetAt(0).protectedRangesInitialized());
        QVERIFY(!recovered.openWarnings().isEmpty());
        recovered.insertRows(0, 1);
        QVERIFY(!recovered.workbook()->sheetAt(0).protectedRangesInitialized());
        recovered.duplicateSheet(0, QStringLiteral("Must not copy"));
        QCOMPARE(recovered.workbook()->sheetCount(), 1);
        const auto destination = dir.filePath(QStringLiteral("keep.xlsx"));
        QFile file(destination);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("Unchanged destination"); file.close();
        QVERIFY(!recovered.save(destination, &error));
        QVERIFY(!error.isEmpty());
        QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(file.readAll(), QByteArrayLiteral("Unchanged destination"));
    }
};
CALC_TEST_MAIN(CalcProtectedRangesUiTest)
#include "tst_calc_protected_ranges_ui.moc"
