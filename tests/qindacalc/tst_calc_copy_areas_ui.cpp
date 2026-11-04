// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_paste_support.h"
#include "qindacalc/src/calc_macros.h"
#include "qindacalc/src/calc_edit_access.h"
#include "xlsx_bridge.h"
#include "table_edit.h"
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
class PairProvider final: public Calc::UserFunctionProvider {
public:
    int calls=0;
    bool hasFunction(const QString &name) const override { return name.compare(QLatin1String("PAIR"),Qt::CaseInsensitive)==0; }
    bool isVolatile(const QString &) const override { return false; }
    Calc::Arg call(const QString &,const QVector<Calc::Arg> &,const Calc::EvalContext &) override {
        ++calls; return Calc::ArrayValue{1,2,{Calc::Value(1.0),Calc::Value(2.0)}};
    }
};
class CalcCopyAreasUiTest : public QObject {
    Q_OBJECT
private slots:
    void insertCutPreflightsWithoutCallingUdfs()
    {
        Scene scene; QVERIFY2(scene.ready(),qPrintable(scene.error));
        QVERIFY(scene.doc->editWorkbook(QStringLiteral("Fixture"),[](Calc::Workbook &book,qint32 *) {
            book.addSheet(QStringLiteral("Other")); book.setCellInput(0,{0,0},QStringLiteral("9")); return QString();
        },false));
        auto provider=std::make_shared<PairProvider>(); scene.doc->workbook()->setUserFunctions(provider);
        scene.doc->workbook()->setCellInput(1,{0,0},QStringLiteral("=PAIR()"));
        QVERIFY(scene.doc->workbook()->spillExtent(1,{0,0}).has_value());
        App::cutRangeToClipboard(scene.doc,{{0,0},{0,0}}); scene.doc->setActiveSheet(1);
        const auto before=scene.doc->undoStack()->index(), calls=provider->calls;
        const auto denied=App::pasteClipboardInto(scene.doc,{{0,1},{0,1}},{},Calc::CellShiftKind::InsertRight);
        QVERIFY(!denied.ok); QCOMPARE(scene.doc->undoStack()->index(),before); QCOMPARE(provider->calls,calls);
        QCOMPARE(scene.doc->workbook()->cellValue(0,0,0),Calc::Value(9.0)); QCOMPARE(scene.doc->workbook()->cellValue(1,0,1),Calc::Value(2.0));
        QVERIFY(App::clipboardIsCut());
        const auto moved=App::pasteClipboardInto(scene.doc,{{2,1},{2,1}},{},Calc::CellShiftKind::InsertRight);
        QVERIFY2(moved.ok,qPrintable(moved.refusal)); QCOMPARE(scene.doc->undoStack()->index(),before+1);
        QCOMPARE(scene.doc->workbook()->cellValue(1,2,1),Calc::Value(9.0)); QVERIFY(Calc::isBlank(scene.doc->workbook()->cellValue(0,0,0)));
        scene.doc->undoStack()->undo(); QCOMPARE(scene.doc->workbook()->cellValue(0,0,0),Calc::Value(9.0));
        QCOMPARE(scene.doc->workbook()->cellValue(1,0,1),Calc::Value(2.0));
        scene.doc->workbook()->setUserFunctions(nullptr);
    }
    void replacingCutDuringAuthorizationAborts_data()
    {
        QTest::addColumn<bool>("macroPaste"); QTest::newRow("desktop")<<false; QTest::newRow("vba")<<true;
    }
    void replacingCutDuringAuthorizationAborts()
    {
        QFETCH(bool,macroPaste); Scene scene; QVERIFY2(scene.ready(),qPrintable(scene.error));
        Calc::ProtectedRange definition; definition.name=QStringLiteral("Input"); definition.areas={{{0,0},{0,0}}};
        QVERIFY(Calc::setProtectedRangePassword(&definition,QStringLiteral("secret")));
        QVERIFY(scene.doc->editWorkbook(QStringLiteral("Fixture"),[&](Calc::Workbook &book,qint32 *) {
            book.addSheet(QStringLiteral("Other")); book.setCellInput(0,{0,0},QStringLiteral("7"));
            book.sheetAt(0).setProtectedRanges({definition}); Calc::SheetProtection protection; protection.enabled=true; book.sheetAt(0).setProtection(protection);
            book.vba.state=Calc::WorkbookVba::State::Editable;
            book.vba.modules={{QStringLiteral("Module1"),Calc::VbaModuleSource::Kind::Standard,
                QStringLiteral("Sub PasteCut()\nActiveSheet.Paste Destination:=Range(\"C1\")\nEnd Sub\n")}};
            return QString();
        },false));
        auto *macros=scene.host.macros(); macros->enableContent(false);
        int prompts=0; scene.doc->editAccess()->setPrompt([&](qint32 sheet,Calc::CellAddr,const QList<int> &) {
            ++prompts; QGuiApplication::clipboard()->setText(QStringLiteral("replacement"));
            return scene.doc->editAccess()->unlock(sheet,Calc::protectedRangeAccessKey(definition),QStringLiteral("secret")).isEmpty();
        });
        App::cutRangeToClipboard(scene.doc,{{0,0},{0,0}}); scene.doc->setActiveSheet(1);
        const auto steps=scene.doc->undoStack()->index();
        if(macroPaste) { QSignalSpy failures(macros,&App::CalcMacros::runFailed); QVERIFY(macros->runMacro(QStringLiteral("PasteCut")).isEmpty()); QCOMPARE(failures.count(),1); }
        else { QString why; QVERIFY(!pasteAt(scene,0,2,{},&why)); QVERIFY(why.contains(QLatin1String("changed"))); }
        QCOMPARE(prompts,1); QCOMPARE(scene.doc->undoStack()->index(),steps);
        QCOMPARE(scene.doc->workbook()->cellValue(0,0,0),Calc::Value(7.0)); QVERIFY(Calc::isBlank(scene.doc->workbook()->cellValue(1,0,2)));
        QCOMPARE(QGuiApplication::clipboard()->text(),QStringLiteral("replacement"));
    }
    void cutAcrossSheetsAndVbaConsumeOneCapability()
    {
        Scene scene(QSize(1280,800)); QVERIFY2(scene.ready(),qPrintable(scene.error));
        const auto program=QStringLiteral("Sub PasteCut()\nActiveSheet.Paste Destination:=Range(\"D5\")\nEnd Sub\n"
            "Sub NativeCut()\nRange(\"B9:B10\").Cut\nEnd Sub\n");
        QString threadId;
        QVERIFY(scene.doc->editWorkbook(QStringLiteral("Fixture"),[&](Calc::Workbook &book,qint32 *) {
            book.addSheet(QStringLiteral("Other"));
            book.vba.state=Calc::WorkbookVba::State::Editable;
            book.vba.modules={{QStringLiteral("Module1"),Calc::VbaModuleSource::Kind::Standard,program}};
            book.setCellInput(0,{0,0},QStringLiteral("7")); book.setCellInput(0,{1,0},QStringLiteral("=A1*2"));
            QString tableError;
            if(!Calc::createTable(book,0,{{0,0},{1,0}},&tableError)) return tableError;
            book.setCellInput(0,{0,5},QStringLiteral("=A2")); book.sheetAt(0).setCommentAt({0,0},{{},QStringLiteral("note")});
            Calc::CommentThreads threads;
            const auto why=Calc::addCommentThread(&threads,{1,0},Calc::makeCommentPerson(QStringLiteral("Alice")),QStringLiteral("Moved conversation"),&threadId);
            if(!why.isEmpty()) return why;
            book.sheetAt(0).setThreadedComments(threads);
            return QString();
        },false));
        auto *macros=scene.host.macros(); macros->enableContent(false); QSignalSpy failures(macros,&App::CalcMacros::runFailed);
        App::cutRangeToClipboard(scene.doc,{{0,0},{1,0}});
        scene.doc->setActiveSheet(1); const auto steps=scene.doc->undoStack()->index();
        QVERIFY(macros->runMacro(QStringLiteral("PasteCut")).isEmpty()); QCOMPARE(failures.count(),0);
        QCOMPARE(scene.doc->undoStack()->index(),steps+1); QVERIFY(!App::clipboardIsCut());
        auto *book=scene.doc->workbook(); QCOMPARE(book->cellValue(1,5,3),Calc::Value(14.0));
        QVERIFY(Calc::isBlank(book->cellValue(0,0,0))); QVERIFY(book->sheetAt(1).commentAt({4,3}));
        QCOMPARE(book->cellValue(0,0,5),Calc::Value(14.0));
        scene.doc->undoStack()->undo(); QCOMPARE(book->cellValue(0,1,0),Calc::Value(14.0)); QVERIFY(Calc::isBlank(book->cellValue(1,5,3)));
        scene.doc->undoStack()->redo(); QCOMPARE(book->cellValue(1,5,3),Calc::Value(14.0));
        scene.doc->setActiveSheet(1); App::cutRangeToClipboard(scene.doc,{{4,3},{5,3}});
        scene.doc->setActiveSheet(0); QVERIFY(pasteAt(scene,8,1)); QVERIFY(!App::clipboardIsCut());
        QCOMPARE(book->cellValue(0,9,1),Calc::Value(14.0)); QVERIFY(book->sheetAt(0).commentAt({8,1}));
        scene.host.grid()->setCursorCell({8,1}); grab(scene,QStringLiteral("M106-cross-sheet-cut-1280"));
        QTemporaryDir directory; QString error; Calc::Workbook loaded;
        const auto path=directory.filePath(QStringLiteral("moved.xlsx"));
        QVERIFY2(Calc::IO::writeXlsxFile(*book,path,&error),qPrintable(error));
        QVERIFY2(Calc::IO::readXlsxFile(path,&loaded,&error),qPrintable(error));
        QCOMPARE(loaded.cellValue(0,9,1),Calc::Value(14.0)); QVERIFY(loaded.sheetAt(0).commentAt({8,1}));
        QVERIFY(Calc::isBlank(loaded.cellValue(1,5,3)));
        QCOMPARE(loaded.sheetAt(0).threadedComments().comments.first().id,threadId);
        const Calc::CellMove importedMove{0,{{8,1},{9,1}},{2,1},1};
        QVERIFY2(Calc::cellMoveRefusal(loaded,importedMove).isEmpty(),qPrintable(Calc::cellMoveRefusal(loaded,importedMove)));
        Calc::applyCellMove(loaded,importedMove);
        const auto second=directory.filePath(QStringLiteral("moved-again.xlsx")); Calc::Workbook reopened;
        QVERIFY2(Calc::IO::writeXlsxFile(loaded,second,&error),qPrintable(error));
        QVERIFY2(Calc::IO::readXlsxFile(second,&reopened,&error),qPrintable(error));
        QCOMPARE(reopened.sheetAt(1).threadedComments().comments.first().id,threadId);
        QCOMPARE(reopened.cellValue(1,3,1),Calc::Value(14.0)); QVERIFY(reopened.sheetAt(0).threadedComments().comments.isEmpty());
        QVERIFY(reopened.sheetAt(0).tables().isEmpty()); QCOMPARE(reopened.sheetAt(1).tables().size(),1);
        QCOMPARE(reopened.sheetAt(1).tables().first().range,(Calc::CellRange{{2,1},{3,1}}));
        QCOMPARE(reopened.sheetAt(1).tables().first().name,QStringLiteral("Table1"));
        const auto beforeCut=scene.doc->undoStack()->index();
        QVERIFY(macros->runMacro(QStringLiteral("NativeCut")).isEmpty()); QCOMPARE(failures.count(),0);
        QVERIFY(App::clipboardIsCut()); QCOMPARE(scene.doc->undoStack()->index(),beforeCut);
        QCOMPARE(book->cellValue(0,9,1),Calc::Value(14.0));
        scene.doc->setActiveSheet(1); QVERIFY(pasteAt(scene,0,0)); QVERIFY(!App::clipboardIsCut());
        QCOMPARE(book->cellValue(1,1,0),Calc::Value(14.0)); QVERIFY(Calc::isBlank(book->cellValue(0,9,1)));
    }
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
