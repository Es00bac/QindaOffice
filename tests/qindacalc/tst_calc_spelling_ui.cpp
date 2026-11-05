// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_m78_support.h"
#include "qindacalc/src/calc_spelling.h"
#include "qindacalc/src/calc_proof_text.h"
#include "qindacalc/src/calc_options.h"
#include "drawing_doc.h"
#include "drawing_text_edit.h"
#include <QScopeGuard>
#include "chart_data.h"
#include "chart_read.h"
#include "ooxml_namespaces.h"
#include <QUndoStack>
#include <algorithm>
using namespace CalcTest;
using namespace CalcTest::M78;
namespace Calc = QindaOffice::Calc;
namespace App = QindaOffice::Apps::QindaCalc;
namespace {
App::ProofText cellSource(const Calc::Workbook &book, int sheet, Calc::CellAddr at)
{
    return {App::ProofKind::Cell, sheet, at, {}, -1, {}, std::get<QString>(book.sheetAt(sheet).cellAt(at)->value), Calc::addrText(at)};
}
bool english(Scene &scene)
{
    const auto languages = scene.host.spelling()->languages();
    const bool found = std::any_of(languages.cbegin(), languages.cend(), [](const auto &v) { return v.toMap().value(QStringLiteral("id")).toString() == QLatin1String("en_US"); });
    if (found) { scene.host.spelling()->setLanguage(QStringLiteral("en_US")); scene.host.spelling()->setOptions(true, true); }
    return found;
}
QString word(Scene &scene) { return scene.host.spelling()->state().value(QStringLiteral("word")).toString(); }
QString run(Scene &scene, const char *id, const QString &replacement = {}) { return scene.host.spelling()->runCommand(QString::fromLatin1(id), replacement); }
}
class CalcSpellingUiTest : public QObject {
    Q_OBJECT
private slots:
    void nativeShapeCorrectionsPreserveRunsBodyAndAssets()
    {
        Calc::Workbook book; book.addSheet(QStringLiteral("Sheet1"));
        auto drawing = QindaOffice::Drawing::Doc::create(QStringLiteral("rect"), true);
        auto original = std::make_shared<QindaOffice::Drawing::Part>(*drawing.part()); original->tree = original->tree->clone();
        auto *body = original->tree->child(original->tree->ns, u"txBody"); QVERIFY(body);
        QindaOffice::Drawing::Edit::replaceText(*body, QStringLiteral("mispeling middle mispeling"));
        QindaOffice::Drawing::Edit::formatText(*body, {{QStringLiteral("italic"), true}}, 10, 16);
        body->child(QindaOffice::Ooxml::Ns::A, u"bodyPr")->setAttribute({}, QStringLiteral("vert"), QStringLiteral("vert270"));
        original->assets.insert(QStringLiteral("rIdKeep"), {QStringLiteral("image"), QStringLiteral("image/png"), QByteArrayLiteral("untouched"), {}, false});
        Calc::ShapeSpec shape; shape.sheet = 0; shape.widthPx = 200; shape.heightPx = 80; shape.part = original; book.shapes.append(shape);
        const auto before = QindaOffice::Ooxml::serializeDocument(*original->tree);
        const auto texts = App::collectProofTexts(book, {0}, {}, false);
        const auto found = std::find_if(texts.cbegin(), texts.cend(), [](const auto &entry) { return entry.kind == App::ProofKind::Shape; });
        QVERIFY(found != texts.cend()); QCOMPARE(found->id, shape.id.toString());
        QVERIFY(App::applyProofChanges(book, {{*found, {{0, 9, QStringLiteral("misspelling")}, {17, 9, QStringLiteral("misspelling")}}}}).isEmpty());
        const auto &edited = book.shapes.first();
        QCOMPARE(QindaOffice::Drawing::Doc(edited.part).plainText(), QStringLiteral("misspelling middle misspelling"));
        QCOMPARE(QindaOffice::Ooxml::serializeDocument(*original->tree), before); QCOMPARE(edited.part->assets, original->assets);
        QCOMPARE(edited.part->tree->child(edited.part->tree->ns, u"txBody")->child(QindaOffice::Ooxml::Ns::A, u"bodyPr")->attr(u"vert"), QStringLiteral("vert270"));
        const auto look = QindaOffice::Drawing::Doc(edited.part).read();
        QVERIFY(std::any_of(look.text.first().runs.cbegin(), look.text.first().runs.cend(), [](const auto &run) { return run.text.contains(QStringLiteral("middle")) && run.italic; }));
        // Sheet-object protection is checked before publishing any native part.
        const auto nextTexts = App::collectProofTexts(book, {0}, {}, false);
        const auto next = std::find_if(nextTexts.cbegin(), nextTexts.cend(), [](const auto &entry) { return entry.kind == App::ProofKind::Shape; });
        auto protection = book.sheetAt(0).protection(); protection.enabled = true; protection.objects = true; book.sheetAt(0).setProtection(protection);
        const auto part = book.shapes.first().part;
        QVERIFY(!App::applyProofChanges(book, {{*next, {{0, 11, QStringLiteral("changed")}}}}).isEmpty());
        QCOMPARE(book.shapes.first().part, part);
    }
    void nativeShapeDraftChangeAllIsOneRichUndo()
    {
        Scene scene; QVERIFY2(scene.ready(), qPrintable(scene.error)); QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        if (!english(scene)) QSKIP("The English dictionary is not installed.");
        auto *shapes = scene.host.shapeTools(); QVERIFY(shapes->insert(QStringLiteral("rect"), true).isEmpty()); QVERIFY(shapes->beginText());
        const QString original = QStringLiteral("mispeling middle mispeling"); shapes->editText(original);
        QVERIFY(shapes->formatText({{QStringLiteral("italic"), true}}, 10, 16).isEmpty());
        const auto originalHtml = shapes->editorHtml(); const int depth = shapes->textUndoDepth();
        scene.host.spelling()->beginDraft(original, 0, 0, QStringLiteral("shape"));
        QCOMPARE(word(scene), QStringLiteral("mispeling"));
        QVERIFY(run(scene, ActionId::kCalcSpellChangeAll, QStringLiteral("misspelling")).isEmpty());
        QCOMPARE(shapes->textUndoDepth(), depth + 1);
        QCOMPARE(shapes->textStyle().value(QStringLiteral("text")).toString(), QStringLiteral("misspelling middle misspelling"));
        shapes->textSelection(12, 18); QVERIFY(shapes->textStyle().value(QStringLiteral("italic")).toBool());
        QVERIFY(run(scene, ActionId::kCalcSpellUndo).isEmpty()); QCOMPARE(shapes->textUndoDepth(), depth); QCOMPARE(shapes->editorHtml(), originalHtml);
        QVERIFY(run(scene, ActionId::kCalcSpellChangeAll, QStringLiteral("misspelling")).isEmpty()); QCOMPARE(shapes->textUndoDepth(), depth + 1);
        auto *dialog = popup(scene, "spellingDialog"); QVERIFY(dialog); QVERIFY(QMetaObject::invokeMethod(dialog, "close"));
        QTRY_VERIFY(!dialog->property("opened").toBool());
        auto *editor = scene.item(QStringLiteral("calcShapeTextEditor")); QVERIFY(editor); editor->forceActiveFocus(); QTRY_VERIFY(editor->hasActiveFocus());
        QTest::keyClick(scene.window, Qt::Key_Z, Qt::ControlModifier);
        QCOMPARE(shapes->textUndoDepth(), depth); QCOMPARE(shapes->editorHtml(), originalHtml);
        QVERIFY(!shapes->replaceTextRanges(QStringLiteral("stale"), {}).isEmpty()); QCOMPARE(shapes->textUndoDepth(), depth);
        QVERIFY(!shapes->replaceTextRanges(original, {QVariantMap{{QStringLiteral("start"), 0}, {QStringLiteral("length"), 9}, {QStringLiteral("text"), QStringLiteral("first")}},
            QVariantMap{{QStringLiteral("start"), 3}, {QStringLiteral("length"), 2}, {QStringLiteral("text"), QStringLiteral("overlap")}}}).isEmpty());
        QCOMPARE(shapes->editorHtml(), originalHtml); QCOMPARE(shapes->textUndoDepth(), depth);
    }
    void repeatedWordsDictionaryAndAutoCorrectAreShared()
    {
        const auto originalOptions = App::CalcOptions::instance().snapshot();
        const auto restore = qScopeGuard([&] { static_cast<void>(App::CalcOptions::instance().apply(originalOptions)); });
        Scene first, second; QVERIFY2(first.ready(), qPrintable(first.error)); QVERIFY2(second.ready(), qPrintable(second.error));
        if (!english(first)) QSKIP("The English dictionary is not installed.");
        first.doc->applyInput({0, 0}, QStringLiteral("word word word")); first.host.spelling()->begin(QStringLiteral("sheet"));
        QCOMPARE(word(first), QStringLiteral("word")); QVERIFY(first.host.spelling()->state().value(QStringLiteral("repeated")).toBool());
        QVERIFY(run(first, ActionId::kCalcSpellChangeAll).isEmpty()); QCOMPARE(first.doc->inputTextAt({0, 0}), QStringLiteral("word"));
        QVERIFY(run(first, ActionId::kCalcSpellUndo).isEmpty()); QCOMPARE(first.doc->inputTextAt({0, 0}), QStringLiteral("word word word"));
        QVERIFY(App::CalcOptions::instance().apply({{QStringLiteral("proofRepeated"), false}}).isEmpty()); QVERIFY(word(first).isEmpty());
        first.doc->applyInput({0, 0}, QStringLiteral("zqndaax")); second.doc->applyInput({0, 0}, QStringLiteral("zqndaax"));
        first.host.spelling()->begin(QStringLiteral("sheet")); second.host.spelling()->begin(QStringLiteral("sheet"));
        QCOMPARE(word(first), QStringLiteral("zqndaax")); QCOMPARE(word(second), QStringLiteral("zqndaax"));
        QVERIFY(run(first, ActionId::kCalcSpellAddWord).isEmpty()); QVERIFY(word(first).isEmpty()); QVERIFY(word(second).isEmpty());
        auto dictionaries = App::CalcOptions::instance().snapshot().value(QStringLiteral("personalWords")).toMap();
        auto words = dictionaries.value(QStringLiteral("en_US")).toStringList(); words.removeAll(QStringLiteral("zqndaax")); dictionaries[QStringLiteral("en_US")] = words;
        QVERIFY(App::CalcOptions::instance().apply({{QStringLiteral("personalWords"), dictionaries}}).isEmpty());
        QCOMPARE(word(first), QStringLiteral("zqndaax")); QCOMPARE(word(second), QStringLiteral("zqndaax"));
        QVERIFY(run(first, ActionId::kCalcSpellAutoCorrect, QStringLiteral("office")).isEmpty());
        QCOMPARE(first.doc->inputTextAt({0, 0}), QStringLiteral("office"));
        QCOMPARE(App::CalcOptions::instance().correctedInput(QStringLiteral("zqndaax")), QStringLiteral("office"));
    }
    void unicodeWordsExcludeHeaderFieldsAndInternetAddresses()
    {
        const QString text = QStringLiteral("&L&\"Mispeling Font,Bold\"&KFF0000Teh &P+2 &Rfootr && café https://mispeling.example/a me@mispeling.example");
        QStringList words;
        for (const auto &span : App::proofWords(text, true)) words.append(text.mid(span.start, span.length));
        QCOMPARE(words, QStringList({QStringLiteral("Teh"), QStringLiteral("footr"), QStringLiteral("café")}));
        const QString unicode = QString::fromUtf8("école cafe\xcc\x81 don't l’amour");
        words.clear();
        for (const auto &span : App::proofWords(unicode)) words.append(unicode.mid(span.start, span.length));
        QCOMPARE(words.size(), 4);
        QCOMPARE(words.at(2), QStringLiteral("don't"));
        QCOMPARE(words.at(3), QStringLiteral("l’amour"));
    }
    void correctionsPreserveRichRunsAndRemainLiteralText()
    {
        Calc::Workbook book;
        book.addSheet(QStringLiteral("Sheet1"));
        book.setCellInput(0, {0, 0}, QStringLiteral("mispeling tail END"));
        auto rich = std::make_shared<Calc::RichText>();
        Calc::RunFont bold, italic;
        bold.bold = true;
        italic.italic = true;
        rich->runs = {{QStringLiteral("mis"), bold}, {QStringLiteral("peling tail"), italic}, {QStringLiteral(" END"), {}}};
        rich->phonetic = {{0, 9, QStringLiteral("old guide")}, {10, 14, QStringLiteral("tail guide")}};
        QVERIFY(book.setRichText(0, {0, 0}, rich));
        auto source = cellSource(book, 0, {0, 0});
        QCOMPARE(App::applyProofChanges(book, {{source, {{0, 9, QStringLiteral("misspelling")}}}}), QString());
        const auto *cell = book.sheetAt(0).cellAt({0, 0});
        QCOMPARE(std::get<QString>(cell->value), QStringLiteral("misspelling tail END"));
        QVERIFY(cell->rich != nullptr);
        QCOMPARE(cell->rich->runs.at(0).text, QStringLiteral("misspelling"));
        QCOMPARE(cell->rich->runs.at(0).font, bold);
        QCOMPARE(cell->rich->runs.at(1).text, QStringLiteral(" tail"));
        QCOMPARE(cell->rich->runs.at(1).font, italic);
        QCOMPARE(cell->rich->phonetic.size(), 1);
        QCOMPARE(cell->rich->phonetic.first().start, 12);
        source = cellSource(book, 0, {0, 0});
        QCOMPARE(App::applyProofChanges(book, {{source, {{0, int(source.text.size()), QStringLiteral("=SUM(1,2)")}}}}), QString());
        QVERIFY(!book.sheetAt(0).cellAt({0, 0})->hasFormula());
        QCOMPARE(std::get<QString>(book.cellValue(0, 0, 0)), QStringLiteral("=SUM(1,2)"));
    }
    void selectionCollectsOnlyLiteralCellsAndHeaderEditsKeepCodes()
    {
        Calc::Workbook book;
        book.addSheet(QStringLiteral("Sheet1"));
        book.setCellInput(0, {0, 0}, QStringLiteral("mispeling"));
        book.setCellInput(0, {0, 1}, QStringLiteral("=\"mispeling\""));
        book.setCellInput(0, {1, 0}, QStringLiteral("outside"));
        book.sheetAt(0).setCommentAt({0, 0}, {QStringLiteral("Owner"), QStringLiteral("mispeling note")});
        auto setup = book.sheetAt(0).pageSetup();
        setup.oddHeader = QStringLiteral("&L&\"Mispeling Font,Bold\"&KFF0000Teh&P+2&Rfootr");
        book.sheetAt(0).setPageSetup(setup);
        const auto selected = App::collectProofTexts(book, {0}, {{{0, 0}, {0, 1}}}, true);
        QCOMPARE(selected.size(), 1);
        QCOMPARE(selected.first().text, QStringLiteral("mispeling"));
        book.setCellInput(0, {3, 0}, QStringLiteral("=HSTACK(\"mispeling\",\"mispeling\")"));
        QVERIFY(book.sheetAt(0).cellAt({3, 1}) && book.sheetAt(0).cellAt({3, 1})->isSpilled());
        const auto all = App::collectProofTexts(book, {0}, {}, false);
        QVERIFY(std::none_of(all.cbegin(), all.cend(), [](const auto &t) { return t.kind == App::ProofKind::Cell && t.cell == Calc::CellAddr{3, 1}; }));
        const auto header = std::find_if(all.cbegin(), all.cend(), [](const auto &t) { return t.kind == App::ProofKind::HeaderFooter && t.part == 0; });
        QVERIFY(header != all.cend());
        const auto spans = App::proofWords(header->text, true);
        QCOMPARE(spans.size(), 2);
        QCOMPARE(App::applyProofChanges(book, {{*header, {{spans.at(0).start, spans.at(0).length, QStringLiteral("The")},
            {spans.at(1).start, spans.at(1).length, QStringLiteral("footer")}}}}), QString());
        QCOMPARE(book.sheetAt(0).pageSetup().oddHeader, QStringLiteral("&L&\"Mispeling Font,Bold\"&KFF0000The&P+2&Rfooter"));
    }
    void chartParagraphCorrectionsKeepThePublishedTreeImmutable()
    {
        Calc::Workbook book;
        book.addSheet(QStringLiteral("Sheet1"));
        book.setCellInput(0, {0, 0}, QStringLiteral("Item"));
        book.setCellInput(0, {0, 1}, QStringLiteral("Sales"));
        book.setCellInput(0, {1, 0}, QStringLiteral("North"));
        book.setCellInput(0, {1, 1}, QStringLiteral("10"));
        auto chart = Calc::makeChart(book, QStringLiteral("column.clustered"), 0, {{0, 0}, {1, 1}}, {true, true, true}, QStringLiteral("mispeling title"), 3, 3);
        book.charts.append(chart);
        const auto original = chart.part->tree;
        const auto originalXml = QindaOffice::Ooxml::serializeDocument(*original);
        const auto sources = App::collectProofTexts(book, {0}, {}, false);
        const auto title = std::find_if(sources.cbegin(), sources.cend(), [](const auto &t) { return t.kind == App::ProofKind::ChartParagraph && t.text == QLatin1String("mispeling title"); });
        QVERIFY(title != sources.cend());
        QCOMPARE(App::applyProofChanges(book, {{*title, {{0, 9, QStringLiteral("misspelling")}}}}), QString());
        QCOMPARE(QindaOffice::Ooxml::serializeDocument(*original), originalXml);
        QVERIFY(book.charts.first().part->edited);
        QCOMPARE(QindaOffice::Chart::readModel(*book.charts.first().part->tree).title.text, QStringLiteral("misspelling title"));
    }
    void changeAllUndoAndUnrelatedEditsAreSafe()
    {
        Scene scene;
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY2(english(scene), "en_US Sonnet dictionary must be installed for the proofing gate");
        type(scene, 0, 0, QStringLiteral("mispeling mispeling"));
        type(scene, 0, 1, QStringLiteral("=\"mispeling\""));
        scene.doc->setComment({0, 0}, {QStringLiteral("Owner"), QStringLiteral("mispeling")});
        Calc::CommentThreads threads;
        QCOMPARE(Calc::addCommentThread(&threads, {1, 0}, Calc::makeCommentPerson(QStringLiteral("Owner")), QStringLiteral("mispeling")), QString());
        scene.doc->workbook()->sheetAt(0).setThreadedComments(threads);
        auto setup = scene.doc->workbook()->sheetAt(0).pageSetup();
        setup.oddFooter = QStringLiteral("&Cmispeling&P");
        scene.doc->workbook()->sheetAt(0).setPageSetup(setup);
        scene.doc->insertSheet(QStringLiteral("Other"));
        scene.host.setActiveSheet(1);
        type(scene, 0, 0, QStringLiteral("mispeling"));
        const int before = scene.doc->undoStack()->index();
        scene.host.spelling()->begin(QStringLiteral("workbook"));
        QCOMPARE(word(scene), QStringLiteral("mispeling"));
        QCOMPARE(run(scene, ActionId::kCalcSpellChangeAll, QStringLiteral("misspelling")), QString());
        QCOMPARE(scene.doc->undoStack()->index(), before + 1);
        QCOMPARE(cell(scene, 0, 0, 0), Calc::Value(QStringLiteral("misspelling misspelling")));
        QCOMPARE(cell(scene, 0, 0, 1), Calc::Value(QStringLiteral("mispeling"))); // formula result left alone
        QCOMPARE(scene.doc->workbook()->sheetAt(0).commentAt({0, 0})->text, QStringLiteral("misspelling"));
        QCOMPARE(scene.doc->workbook()->sheetAt(0).threadedComments().comments.first().text, QStringLiteral("misspelling"));
        QCOMPARE(scene.doc->workbook()->sheetAt(0).pageSetup().oddFooter, QStringLiteral("&Cmisspelling&P"));
        QCOMPARE(cell(scene, 1, 0, 0), Calc::Value(QStringLiteral("misspelling")));
        // Correcting the spelling reveals the legitimate duplicate-word
        // finding; ignoring it does not add a document Undo step.
        QVERIFY(scene.host.spelling()->state().value(QStringLiteral("repeated")).toBool());
        QCOMPARE(word(scene), QStringLiteral("misspelling"));
        QVERIFY(run(scene, ActionId::kCalcSpellIgnoreAll).isEmpty());
        QVERIFY(scene.host.spelling()->state().value(QStringLiteral("finished")).toBool());
        QCOMPARE(run(scene, ActionId::kCalcSpellUndo), QString());
        QCOMPARE(scene.doc->undoStack()->index(), before);
        QCOMPARE(word(scene), QStringLiteral("mispeling"));
        QCOMPARE(cell(scene, 0, 0, 0), Calc::Value(QStringLiteral("mispeling mispeling")));
        type(scene, 3, 3, QStringLiteral("external edit"));
        QVERIFY(!scene.host.spelling()->state().value(QStringLiteral("hasIssue")).toBool());
        QVERIFY(!scene.host.spelling()->state().value(QStringLiteral("error")).toString().isEmpty());
        const int after = scene.doc->undoStack()->index();
        QVERIFY(!run(scene, ActionId::kCalcSpellChange, QStringLiteral("wrong")).isEmpty());
        QCOMPARE(scene.doc->undoStack()->index(), after);
    }
    void multipleCellSelectionInAGroupChecksOnlyThoseCells()
    {
        Scene scene;
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(english(scene));
        for (int s = 0; s < 3; ++s) {
            if (s) scene.doc->insertSheet(QStringLiteral("Sheet%1").arg(s + 1));
            scene.host.setActiveSheet(s);
            type(scene, 0, 0, QStringLiteral("mispeling"));
            type(scene, 1, 0, QStringLiteral("mispeling"));
            type(scene, 4, 0, QStringLiteral("mispeling"));
        }
        scene.host.setActiveSheet(0);
        scene.doc->setComment({0, 0}, {QStringLiteral("Owner"), QStringLiteral("mispeling")});
        scene.doc->setSheetGroup({0, 2});
        scene.grid->setSelectionAreas({{{0, 0}, {1, 0}}});
        const int before = scene.doc->undoStack()->index();
        scene.host.spelling()->begin();
        QCOMPARE(scene.host.spelling()->state().value(QStringLiteral("scope")).toString(), QStringLiteral("selection"));
        QCOMPARE(run(scene, ActionId::kCalcSpellChangeAll, QStringLiteral("misspelling")), QString());
        QCOMPARE(scene.doc->undoStack()->index(), before + 1);
        for (const int s : {0, 2}) {
            QCOMPARE(cell(scene, s, 0, 0), Calc::Value(QStringLiteral("misspelling")));
            QCOMPARE(cell(scene, s, 1, 0), Calc::Value(QStringLiteral("misspelling")));
            QCOMPARE(cell(scene, s, 4, 0), Calc::Value(QStringLiteral("mispeling")));
        }
        QCOMPARE(cell(scene, 1, 0, 0), Calc::Value(QStringLiteral("mispeling")));
        QCOMPARE(scene.doc->workbook()->sheetAt(0).commentAt({0, 0})->text, QStringLiteral("mispeling"));
    }
    void laterProtectionOrValidationRefusesTheEntireBatch()
    {
        Scene scene;
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(english(scene));
        type(scene, 0, 0, QStringLiteral("mispeling"));
        scene.doc->insertSheet(QStringLiteral("Other"));
        scene.host.setActiveSheet(1);
        type(scene, 0, 0, QStringLiteral("mispeling"));
        auto protection = scene.doc->workbook()->sheetAt(1).protection();
        protection.enabled = true;
        scene.doc->workbook()->sheetAt(1).setProtection(protection);
        const int before = scene.doc->undoStack()->index();
        scene.host.spelling()->begin(QStringLiteral("workbook"));
        QVERIFY(!run(scene, ActionId::kCalcSpellChangeAll, QStringLiteral("misspelling")).isEmpty());
        QCOMPARE(cell(scene, 0, 0, 0), Calc::Value(QStringLiteral("mispeling")));
        QCOMPARE(cell(scene, 1, 0, 0), Calc::Value(QStringLiteral("mispeling")));
        QCOMPARE(scene.doc->undoStack()->index(), before);
        protection.enabled = false;
        scene.doc->workbook()->sheetAt(1).setProtection(protection);
        Calc::ValidationRule rule;
        rule.kind = Calc::ValidationRule::Kind::TextLength;
        rule.op = Calc::ValidationRule::Operator::LessThanOrEqual;
        rule.min = 9;
        rule.range = {{0, 0}, {0, 0}};
        scene.doc->workbook()->sheetAt(1).setValidations({rule});
        scene.host.spelling()->begin(QStringLiteral("workbook"));
        const auto error = run(scene, ActionId::kCalcSpellChangeAll, QStringLiteral("misspelling"));
        QVERIFY(error.contains(QStringLiteral("validation")));
        QCOMPARE(cell(scene, 0, 0, 0), Calc::Value(QStringLiteral("mispeling")));
        QCOMPARE(cell(scene, 1, 0, 0), Calc::Value(QStringLiteral("mispeling")));
        QCOMPARE(scene.doc->undoStack()->index(), before);
    }
    void ignoreChoicesAndPersonalDictionary()
    {
        Scene scene;
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(english(scene));
        const QString custom = QStringLiteral("qindaproofingcustomword");
        type(scene, 0, 0, QStringLiteral("mispeling mispeling ") + custom);
        scene.host.spelling()->begin(QStringLiteral("sheet"));
        QCOMPARE(word(scene), QStringLiteral("mispeling"));
        QCOMPARE(run(scene, ActionId::kCalcSpellIgnoreOnce), QString());
        QCOMPARE(word(scene), QStringLiteral("mispeling"));
        QCOMPARE(scene.host.spelling()->state().value(QStringLiteral("from")).toInt(), 10);
        QCOMPARE(run(scene, ActionId::kCalcSpellIgnoreAll), QString());
        QCOMPARE(word(scene), custom);
        QCOMPARE(run(scene, ActionId::kCalcSpellAddWord), QString());
        QVERIFY(scene.host.spelling()->state().value(QStringLiteral("finished")).toBool());
        Scene second;
        QVERIFY2(second.ready(), qPrintable(second.error));
        QVERIFY(english(second));
        type(second, 0, 0, custom);
        second.host.spelling()->begin(QStringLiteral("sheet"));
        QVERIFY(second.host.spelling()->state().value(QStringLiteral("finished")).toBool());
    }
    void proofingOptionsIncludeWordsWithLeadingNumbers()
    {
        Scene scene;
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(english(scene));
        type(scene, 0, 0, QStringLiteral("123mispeling MISPELING"));
        scene.host.spelling()->begin(QStringLiteral("sheet"));
        QVERIFY(scene.host.spelling()->state().value(QStringLiteral("finished")).toBool());
        scene.host.spelling()->setOptions(false, false);
        QCOMPARE(word(scene), QStringLiteral("123mispeling"));
        QCOMPARE(run(scene, ActionId::kCalcSpellIgnoreAll), QString());
        QCOMPARE(word(scene), QStringLiteral("MISPELING"));
        scene.host.spelling()->setOptions(true, true);
    }
    void selectedFormulaDraftAndCellDraftStayUncommitted()
    {
        Scene scene;
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        QVERIFY(english(scene));
        type(scene, 0, 0, QStringLiteral("mispeling"));
        auto *formula = scene.item(QStringLiteral("formulaField"));
        QVERIFY(formula);
        formula->forceActiveFocus();
        formula->setProperty("text", QStringLiteral("=\"mispeling\""));
        QVERIFY(QMetaObject::invokeMethod(formula, "select", Q_ARG(int, 2), Q_ARG(int, 11)));
        const int before = scene.doc->undoStack()->index();
        QTest::keyClick(scene.window, Qt::Key_F7);
        QVERIFY(dialogOpened(scene, "spellingDialog"));
        QVERIFY(scene.host.spelling()->draftActive());
        QCOMPARE(word(scene), QStringLiteral("mispeling"));
        QCOMPARE(run(scene, ActionId::kCalcSpellChange, QStringLiteral("misspelling")), QString());
        QCOMPARE(formula->property("text").toString(), QStringLiteral("=\"misspelling\""));
        QCOMPARE(scene.doc->undoStack()->index(), before);
        QVERIFY(answer(scene, "spellingDialog", true));
        QTRY_VERIFY(formula->hasActiveFocus());
        QTest::keyClick(scene.window, Qt::Key_Escape);
        scene.grid->startEditor();
        auto *editor = scene.item(QStringLiteral("cellEditor"));
        QVERIFY(editor);
        QTRY_VERIFY(editor->hasActiveFocus());
        QTest::keyClick(scene.window, Qt::Key_F7);
        QVERIFY(dialogOpened(scene, "spellingDialog"));
        QVERIFY(scene.grid->isEditing());
        QCOMPARE(run(scene, ActionId::kCalcSpellChange, QStringLiteral("misspelling")), QString());
        QCOMPARE(editor->property("text").toString(), QStringLiteral("misspelling"));
        QCOMPARE(scene.doc->undoStack()->index(), before);
        QVERIFY(answer(scene, "spellingDialog", true));
        QTRY_VERIFY(editor->hasActiveFocus());
        QTest::keyClick(scene.window, Qt::Key_Escape);
        QCOMPARE(cell(scene, 0, 0, 0), Calc::Value(QStringLiteral("mispeling")));
    }
    void spellingDialog_data()
    {
        QTest::addColumn<int>("width");
        QTest::addColumn<QString>("preset");
        QTest::newRow("dark-wide") << 1280 << QStringLiteral("sloom-dark");
        QTest::newRow("dark-narrow") << 520 << QStringLiteral("sloom-dark");
        QTest::newRow("light-wide") << 1280 << QStringLiteral("sloom-light");
        QTest::newRow("light-narrow") << 520 << QStringLiteral("sloom-light");
    }
    void spellingDialog()
    {
        QFETCH(int, width);
        QFETCH(QString, preset);
        Scene scene(QSize(width, 800));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        QVERIFY(english(scene));
        auto *theme = scene.engine.singletonInstance<QObject *>(QStringLiteral("QindaTK"), QStringLiteral("Theme"));
        bool applied = false;
        QVERIFY(QMetaObject::invokeMethod(theme, "applyPreset", Q_RETURN_ARG(bool, applied), Q_ARG(QString, preset)));
        QVERIFY(applied);
        type(scene, 0, 0, QStringLiteral("This sentence has a mispeling in the worksheet."));
        scene.grid->forceActiveFocus();
        QTest::keyClick(scene.window, Qt::Key_F7);
        QVERIFY(dialogOpened(scene, "spellingDialog"));
        QCOMPARE(word(scene), QStringLiteral("mispeling"));
        grab(scene, QStringLiteral("M111-spelling-%1-%2").arg(preset).arg(width));
        QVERIFY(setText(scene, "spellingReplacement", QStringLiteral("misspelling")));
        auto *button = scene.item(QStringLiteral("spellChange"));
        QVERIFY(button && button->isVisible() && button->isEnabled());
        if (width == 1280) {
            scene.item(QStringLiteral("spellingReplacement"))->forceActiveFocus();
            QTest::keyClick(scene.window, Qt::Key_Return);
        } else QTest::mouseClick(scene.window, Qt::LeftButton, Qt::NoModifier, button->mapToScene(QPointF(button->width()/2, button->height()/2)).toPoint());
        QTRY_VERIFY(scene.host.spelling()->state().value(QStringLiteral("finished")).toBool());
        QCOMPARE(cell(scene, 0, 0, 0), Calc::Value(QStringLiteral("This sentence has a misspelling in the worksheet.")));
        grab(scene, QStringLiteral("M111-spelling-complete-%1-%2").arg(preset).arg(width));
    }
};
CALC_TEST_MAIN(CalcSpellingUiTest)
#include "tst_calc_spelling_ui.moc"
