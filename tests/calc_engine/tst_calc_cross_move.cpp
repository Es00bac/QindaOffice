// SPDX-License-Identifier: GPL-3.0-or-later
#include "structure_cells.h"
#include "structure.h"
#include "workbook.h"
#include <QtTest>
using namespace QindaOffice::Calc;
class CalcCrossMoveTest: public QObject {
    Q_OBJECT
private slots:
    void formulasLocalNamesAndLexicalBindingsKeepTheirSources()
    {
        Workbook b; b.addSheet(QStringLiteral("Source Data")); b.addSheet(QStringLiteral("Destination"));
        b.setCellInput(0,{0,0},QStringLiteral("10")); b.setCellInput(0,{0,7},QStringLiteral("3")); b.setCellInput(1,{0,7},QStringLiteral("100"));
        b.setDefinedNames({{QStringLiteral("Local"),0,QStringLiteral("$H$1"),{},false,{}},{QStringLiteral("Local"),1,QStringLiteral("$H$1"),{},false,{}},
            {QStringLiteral("LocalFn"),0,QStringLiteral("LAMBDA(n,n+Local)"),{},false,{}}});
        b.setCellInput(0,{1,1},QStringLiteral("=Local+A1"));
        b.setCellInput(0,{1,2},QStringLiteral("=LET(Local,5,Local+A1)"));
        b.setCellInput(0,{2,1},QStringLiteral("=LocalFn(2)"));
        b.setCellInput(0,{2,2},QStringLiteral("=LAMBDA(Local,Local+A1)(5)"));
        b.setCellInput(1,{0,0},QStringLiteral("='Source Data'!B2"));
        KeptRule kept; kept.ranges={{{0,25},{0,25}}};
        kept.xml=QStringLiteral("<conditionalFormatting sqref=\"Z1\"><cfRule type=\"expression\" priority=\"1\"><formula>'Source Data'!A1&gt;0</formula></cfRule></conditionalFormatting>");
        b.sheetAt(1).setKeptRules({kept});
        const auto before=b.rangeRevision(); const auto source=b.sheetAt(0).identity(), dest=b.sheetAt(1).identity();
        CellMove move{0,{{0,0},{2,2}},{4,2},1}; QVERIFY2(cellMoveRefusal(b,move).isEmpty(),qPrintable(cellMoveRefusal(b,move))); applyCellMove(b,move);
        QCOMPARE(b.cellValue(1,5,3),Value(13.0)); QCOMPARE(b.cellValue(1,5,4),Value(15.0));
        QCOMPARE(b.cellValue(1,6,3),Value(5.0)); QCOMPARE(b.cellValue(1,6,4),Value(15.0)); QCOMPARE(b.cellValue(1,0,0),Value(13.0));
        QVERIFY(b.sheetAt(1).cellAt({5,3})->formula.contains(QLatin1String("'Source Data'!Local")));
        QVERIFY(isBlank(b.cellValue(0,1,1)));
        QVERIFY(b.sheetAt(1).keptRules().first().xml.contains(QLatin1String("Destination!C5&gt;0")));
        const auto location=resolveRangeLocation(before,b.rangeRevision(),{source,{{{1,1},{1,1}}}});
        QVERIFY(location); QCOMPARE(location->sheet,dest); QCOMPARE(location->areas,(QList<CellRange>{{{5,3},{5,3}}}));
        b.setCellInput(0,{0,7},QStringLiteral("4")); QCOMPARE(b.cellValue(1,5,3),Value(14.0)); QCOMPARE(b.cellValue(1,6,3),Value(6.0));
        QVERIFY(renameSheet(b,0,QStringLiteral("Renamed's source"))); QCOMPARE(b.cellValue(1,5,3),Value(14.0));
        const auto text=b.sheetAt(1).cellAt({5,3})->formula; const auto parsed=parseFormula(text); QVERIFY(parsed.error.isEmpty());
        b.installFormula(1,{5,3},parsed.root,text,false); QCOMPARE(b.cellValue(1,5,3),Value(14.0));
    }
    void annotationsFormatsAndRulesMoveWithoutLosingIdentities()
    {
        Workbook b; auto &source=b.addSheet(QStringLiteral("Source")); auto &target=b.addSheet(QStringLiteral("Target"));
        CellStyle bold; bold.bold=true; const auto style=b.addStyle(bold); source.setRowStyleId(1,style);
        source.setCommentAt({1,1},{{},QStringLiteral("note")});
        CommentThreads threads; QString root; QVERIFY(addCommentThread(&threads,{1,1},makeCommentPerson(QStringLiteral("Alice")),QStringLiteral("thread"),&root).isEmpty());
        source.setThreadedComments(threads); source.addMerge({{1,1},{1,2}});
        ValidationRule validation; validation.range={{1,1},{2,2}}; validation.kind=ValidationRule::Kind::WholeNumber; validation.formula1=QStringLiteral("$H$1"); source.setValidations({validation});
        CondFormatRule rule; rule.range={{0,0},{3,3}}; rule.formula=QStringLiteral("A1>$H$1"); rule.op=CondFormatRule::Op::Expression; source.setCondFormats({rule});
        source.setHyperlinks({{{{1,1},{2,2}},{},QStringLiteral("H1"),{}, {}}});
        ProtectedRange editable; editable.name=QStringLiteral("Inputs"); editable.areas={{{1,1},{2,2}}}; source.setProtectedRanges({editable});
        source.setWatches({{1,1}});
        const CellMove move{0,{{1,1},{2,2}},{5,3},1}; QVERIFY2(cellMoveRefusal(b,move).isEmpty(),qPrintable(cellMoveRefusal(b,move))); applyCellMove(b,move);
        QVERIFY(!source.commentAt({1,1})); QVERIFY(target.commentAt({5,3})); QCOMPARE(target.commentAt({5,3})->text,QStringLiteral("note"));
        QCOMPARE(target.threadedComments().comments.first().id,root); QCOMPARE(target.threadedComments().comments.first().cell,(CellAddr{5,3}));
        QVERIFY(source.threadedComments().comments.isEmpty()); QCOMPARE(target.styleIdAt({5,3}),style); QCOMPARE(source.styleIdAt({1,1}),0);
        QCOMPARE(target.merges(),(QList<CellRange>{{{5,3},{5,4}}})); QVERIFY(source.merges().isEmpty());
        QVERIFY(source.validations().isEmpty()); QCOMPARE(target.validations().first().formula1,QStringLiteral("Source!$H$1"));
        QCOMPARE(target.condFormats().size(),1); QCOMPARE(target.condFormats().first().formula,QStringLiteral("D6>Source!$H$1"));
        QCOMPARE(target.hyperlinks().first().location,QStringLiteral("Source!H1"));
        QCOMPARE(target.protectedRanges().first().identity,editable.identity); QVERIFY(source.protectedRanges().isEmpty());
        QCOMPARE(target.watches(),(QList<CellAddr>{{5,3}})); QVERIFY(source.watches().isEmpty());
    }
    void creatingOrDeletingProtectedAnnotationsIsRefused()
    {
        Workbook b; b.addSheet(QStringLiteral("Source")); b.addSheet(QStringLiteral("Target"));
        b.sheetAt(0).setCommentAt({0,0},{{},QStringLiteral("protected note")});
        SheetProtection p; p.objects=true; b.sheetAt(1).setProtection(p);
        CellMove move{0,{{0,0},{0,0}},{0,0},1}; QVERIFY(!cellMoveRefusal(b,move).isEmpty());
        QVERIFY(cellMoveRefusal(b,move,false,true).isEmpty());
        b.sheetAt(0).setProtection(p); QVERIFY(!cellMoveRefusal(b,move,false,true).isEmpty());
        QVERIFY(cellMoveRefusal(b,move,true,true).isEmpty());
    }
    void dynamicSpillAnchorsMoveButChildrenDoNot()
    {
        Workbook b; b.addSheet(QStringLiteral("Source")); b.addSheet(QStringLiteral("Target"));
        b.setCellInput(0,{0,0},QStringLiteral("=SEQUENCE(2)")); QVERIFY(b.spillExtent(0,{0,0}));
        QVERIFY(!cellMoveRefusal(b,{0,{{1,0},{1,0}},{0,0},1}).isEmpty());
        const CellMove move{0,{{0,0},{0,0}},{2,2},1}; QVERIFY(cellMoveRefusal(b,move).isEmpty()); applyCellMove(b,move);
        QVERIFY(isBlank(b.cellValue(0,1,0))); QCOMPARE(b.cellValue(1,3,2),Value(2.0));
        QVERIFY(!cellMoveRefusal(b,{0,{{0,0},{0,0}},{3,2},1}).isEmpty());
    }
    void unrelatedSheetsAndUndoBranchesKeepTheirReferences()
    {
        Workbook b; b.addSheet(QStringLiteral("A")); b.addSheet(QStringLiteral("B")); const auto root=b.rangeRevision();
        const auto a=b.sheetAt(0).identity(), z=b.sheetAt(1).identity();
        applyStructureEdit(b,{StructureOp::InsertRows,1,0,2});
        QCOMPARE(resolveRangeLocation(root,b.rangeRevision(),{a,{{{0,0},{0,0}}}})->areas,(QList<CellRange>{{{0,0},{0,0}}}));
        const CellMove move{0,{{0,0},{0,0}},{2,1},1}; applyCellMove(b,move); const auto moved=b.rangeRevision();
        applyStructureEdit(b,{StructureOp::InsertColumns,1,0,1});
        auto here=resolveRangeLocation(root,b.rangeRevision(),{a,{{{0,0},{0,0}}}}); QVERIFY(here); QCOMPARE(here->sheet,z); QCOMPARE(here->areas,(QList<CellRange>{{{2,2},{2,2}}}));
        auto back=resolveRangeLocation(moved,root,{z,{{{2,1},{2,1}}}}); QVERIFY(back); QCOMPARE(back->sheet,a); QCOMPARE(back->areas,(QList<CellRange>{{{0,0},{0,0}}}));
    }
};
QTEST_GUILESS_MAIN(CalcCrossMoveTest)
#include "tst_calc_cross_move.moc"
