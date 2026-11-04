// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_paste_support.h"
#include "qindacalc/src/calc_macros.h"
#include <QClipboard>
#include <QGuiApplication>
#include <QMimeData>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSignalSpy>
#include <QUndoStack>
using namespace CalcTest;
using namespace CalcTest::M78;
using namespace CalcTest::M106Paste;
class CalcCopyAreasUiTest : public QObject {
    Q_OBJECT
private slots:
    void actionCopyCollapsesAndCarriesRulesAndSourceAddresses()
    {
        Scene scene(QSize(1280,900)); QVERIFY2(scene.ready(),qPrintable(scene.error));
        type(scene,0,0,QStringLiteral("1")); type(scene,0,2,QStringLiteral("2"));
        type(scene,2,0,QStringLiteral("3")); type(scene,2,2,QStringLiteral("=A3+$A$1"));
        type(scene,1,1,QStringLiteral("99")); setStyle(scene,2,2,fancy());
        scene.doc->setComment({2,2},{QStringLiteral("me"),QStringLiteral("Copied note")});
        Calc::ValidationRule rule; rule.kind=Calc::ValidationRule::Kind::Custom; rule.range={{2,2},{2,2}}; rule.formula1=QStringLiteral("C3>0"); scene.doc->setValidations({rule});
        Calc::CondFormatRule cf; cf.op=Calc::CondFormatRule::Op::Expression; cf.range=rule.range; cf.formula=QStringLiteral("C3>2"); scene.doc->setCondFormats({cf});
        scene.host.grid()->setSelectionAreas({{{0,0},{0,0}},{{0,2},{0,2}},{{2,0},{2,0}},{{2,2},{2,2}}});
        trigger(scene,ActionId::kEditCopy);
        const auto clip=App::clipboardBlock(); QCOMPARE(clip.rows,2); QCOMPARE(clip.cols,2);
        QCOMPARE(clip.sourceRows,(QList<qint32>{0,2})); QCOMPARE(clip.sourceCols,(QList<qint32>{0,2}));
        QCOMPARE(QGuiApplication::clipboard()->text(),QStringLiteral("1\t2\n3\t4.00"));
        QVERIFY(QGuiApplication::clipboard()->mimeData()->hasHtml());
        const auto before=scene.doc->undoStack()->count(); QVERIFY(pasteAt(scene,4,5));
        QCOMPARE(scene.doc->undoStack()->count(),before+1); QCOMPARE(input(scene,5,6),QStringLiteral("=E6+$A$1"));
        const auto &sheet=scene.doc->workbook()->sheetAt(0);
        QVERIFY(sheet.commentAt({5,6})); QCOMPARE(sheet.commentAt({5,6})->text,QStringLiteral("Copied note"));
        QCOMPARE(sheet.validationAt({5,6})->formula1,QStringLiteral("G6>0")); QCOMPARE(sheet.condFormats().last().formula,QStringLiteral("G6>2"));
        QVERIFY(styleAt(scene,5,6)->bold); QCOMPARE(shown(scene,1,1),QStringLiteral("99"));
        App::PasteOptions link; link.link=true; QVERIFY(pasteAt(scene,8,5,link));
        QCOMPARE(input(scene,9,6),QStringLiteral("=Sheet1!$C$3"));
        scene.doc->undoStack()->undo(); scene.doc->undoStack()->undo(); QVERIFY(Calc::isBlank(scene.doc->workbook()->cellValue(0,5,6)));
        QVERIFY(pasteAt(scene,4,5));
        scene.host.grid()->setCursorCell({4,5}); grab(scene,QStringLiteral("M106-multi-area-copy-1280"));
    }
    void malformedMappingsRefuseAndOlderClipsStillRead()
    {
        Scene scene; QVERIFY2(scene.ready(),qPrintable(scene.error)); type(scene,0,0,QStringLiteral("1")); type(scene,2,0,QStringLiteral("2"));
        QVERIFY(App::copyAreasToClipboard(scene.doc,{{{0,0},{0,0}},{{2,0},{2,0}}}));
        auto root=QJsonDocument::fromJson(App::clipToJson(App::clipboardBlock())).object();
        root.insert(QStringLiteral("sourceRows"),QJsonArray{2,0}); QVERIFY(App::clipFromJson(QJsonDocument(root).toJson()).isEmpty());
        root.insert(QStringLiteral("sourceRows"),QJsonArray{0}); QVERIFY(App::clipFromJson(QJsonDocument(root).toJson()).isEmpty());
        const auto single=App::captureClip(*scene.doc,{{0,0},{0,0}});
        root=QJsonDocument::fromJson(App::clipToJson(single)).object(); root.insert(QStringLiteral("v"),4);
        QVERIFY(!App::clipFromJson(QJsonDocument(root).toJson()).isEmpty());
        root.insert(QStringLiteral("v"),3); QVERIFY(!App::clipFromJson(QJsonDocument(root).toJson()).isEmpty());
    }
    void macrosShareTheSystemClipboardAndOneUndoStep()
    {
        Scene scene; QVERIFY2(scene.ready(),qPrintable(scene.error));
        const auto program=QStringLiteral("Sub CopyMacro()\nRange(\"A1,A3\").Copy\nEnd Sub\n"
            "Sub PasteMacro()\nRange(\"F1\").PasteSpecial Paste:=xlPasteValues, Transpose:=True\nEnd Sub\n");
        QVERIFY(scene.doc->editWorkbook(QStringLiteral("Fixture"),[&](Calc::Workbook &book,qint32 *) {
            book.vba.state=Calc::WorkbookVba::State::Editable; book.vba.modules={{QStringLiteral("Module1"),Calc::VbaModuleSource::Kind::Standard,program}}; return QString();
        },false));
        type(scene,0,0,QStringLiteral("3")); type(scene,2,0,QStringLiteral("7"));
        auto *macros=scene.host.macros(); macros->enableContent(false); QSignalSpy failures(macros,&App::CalcMacros::runFailed);
        const auto before=scene.doc->undoStack()->count(); QVERIFY(macros->runMacro(QStringLiteral("CopyMacro")).isEmpty());
        QCOMPARE(failures.count(),0); QCOMPARE(QGuiApplication::clipboard()->text(),QStringLiteral("3\n7")); QCOMPARE(scene.doc->undoStack()->count(),before);
        QVERIFY(pasteAt(scene,0,2)); QCOMPARE(shown(scene,1,2),QStringLiteral("7"));
        QGuiApplication::clipboard()->setText(QStringLiteral("11\n13"));
        const auto steps=scene.doc->undoStack()->count(); QVERIFY(macros->runMacro(QStringLiteral("PasteMacro")).isEmpty());
        QCOMPARE(failures.count(),0); QCOMPARE(shown(scene,0,5),QStringLiteral("11")); QCOMPARE(shown(scene,0,6),QStringLiteral("13"));
        QCOMPARE(scene.doc->undoStack()->count(),steps+1); scene.doc->undoStack()->undo(); QVERIFY(Calc::isBlank(scene.doc->workbook()->cellValue(0,0,5)));
    }
};
CALC_TEST_MAIN(CalcCopyAreasUiTest)
#include "tst_calc_copy_areas_ui.moc"
