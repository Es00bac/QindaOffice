// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_m78_support.h"
#include "qindacalc/src/calc_review.h"
#include "qindacalc/src/calc_undo.h"
#include "qindacalc/src/calc_recovery.h"
#include "calc_io/carry_fixtures.h"
#include "xlsx_bridge.h"
#include "structure.h"
#include "qindacalc/src/calc_paste.h"
#include <QJsonObject>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QUndoStack>
using namespace CalcTest;
using namespace CalcTest::M78;
namespace Calc = QindaOffice::Calc;
namespace App = QindaOffice::Apps::QindaCalc;
namespace {
QString post(Scene &scene, const QString &parent, const QString &text, const QString &author = QStringLiteral("Owner"))
{
    const auto result = scene.host.review()->post(parent, text, author);
    if (!result.value(QStringLiteral("error")).toString().isEmpty()) return {};
    return result.value(QStringLiteral("id")).toString();
}
const Calc::CommentThreads &state(Scene &scene, int sheet = 0) { return scene.doc->workbook()->sheetAt(sheet).threadedComments(); }
void click(Scene &scene, const char *name)
{
    auto *item = scene.item(QString::fromLatin1(name));
    QVERIFY(item != nullptr && item->isVisible() && item->isEnabled());
    QTest::mouseClick(scene.window, Qt::LeftButton, Qt::NoModifier,
                      item->mapToScene(QPointF(item->width() / 2, item->height() / 2)).toPoint());
}
}
class CalcReviewUiTest : public QObject {
    Q_OBJECT
private slots:
    void commentNavigationSkipsHiddenTabsAndKeepsHiddenConversationsPinned()
    {
        Scene scene;
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        auto &book = *scene.doc->workbook();
        book.addSheet(QStringLiteral("Hidden"));
        book.sheetAt(1).setHidden(true);
        book.addSheet(QStringLiteral("Target"));
        QString hiddenId, targetId;
        const auto author = Calc::makeCommentPerson(QStringLiteral("Reviewer"));
        for (int s : {1, 2}) {
            auto comments = book.sheetAt(s).threadedComments();
            QString id;
            QCOMPARE(Calc::addCommentThread(&comments, {3, 1}, author, QStringLiteral("Check this cell"), &id), QString());
            book.sheetAt(s).setThreadedComments(comments);
            if (s == 1) hiddenId = id; else targetId = id;
        }
        scene.host.review()->showThread(targetId);
        QCOMPARE(scene.doc->activeSheet(), 2);
        QCOMPARE(scene.grid->cursorRow(), 3);
        QCOMPARE(scene.grid->cursorCol(), 1);
        scene.host.review()->showThread(hiddenId);
        QCOMPARE(scene.doc->activeSheet(), 2);
        QVERIFY(scene.host.review()->threadState(hiddenId).value(QStringLiteral("location")).toString().contains(QStringLiteral("hidden")));
    }
    void conversationUndoRecoveryAndProtection()
    {
        Scene scene;
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        scene.grid->setCursorCell(2, 1);
        const int before = scene.doc->undoStack()->index();
        const auto root = post(scene, {}, QStringLiteral("Check this total"));
        QVERIFY(!root.isEmpty());
        QCOMPARE(scene.doc->undoStack()->index(), before + 1);
        scene.doc->insertSheet(QStringLiteral("Other"));
        scene.host.setActiveSheet(1);
        QVERIFY(!post(scene, root, QStringLiteral("Checked"), QStringLiteral("Reviewer")).isEmpty());
        QCOMPARE(state(scene).comments.size(), 2); // replies remain addressed to the original sheet
        QCOMPARE(state(scene, 1).comments.size(), 0);
        QCOMPARE(scene.host.review()->resolve(root, true), QString());
        QVERIFY(state(scene).comments.first().done);
        const int closedIndex = scene.doc->undoStack()->index();
        QVERIFY(post(scene, root, QStringLiteral("Must reopen")).isEmpty());
        QCOMPARE(scene.doc->undoStack()->index(), closedIndex);
        scene.doc->undoStack()->undo();
        QVERIFY(!state(scene).comments.first().done);
        QCOMPARE(scene.host.review()->editMessage(state(scene).comments.last().id, QStringLiteral("Checked again")), QString());
        QCOMPARE(state(scene).comments.last().text, QStringLiteral("Checked again"));
        const QString reply = state(scene).comments.last().id;
        QCOMPARE(scene.host.review()->runDeleteReply(reply), QString());
        QCOMPARE(state(scene).comments.size(), 1);
        scene.doc->undoStack()->undo();
        QCOMPARE(state(scene).comments.last().id, reply);
        const QByteArray payload = scene.doc->recoverySnapshot();
        App::SpreadsheetDocument recovered;
        QString error;
        QVERIFY2(recovered.loadRecovery(payload, &error), qPrintable(error));
        QVERIFY(recovered.workbook()->sheetAt(0).threadedComments() == state(scene));
        auto protection = scene.doc->workbook()->sheetAt(0).protection();
        protection.enabled = true;
        protection.objects = true;
        scene.doc->workbook()->sheetAt(0).setProtection(protection);
        const int protectedIndex = scene.doc->undoStack()->index();
        QVERIFY(!scene.host.review()->resolve(root, true).isEmpty());
        QVERIFY(!scene.host.review()->removeThread(root).isEmpty());
        QVERIFY(!scene.host.review()->runCommentCommand(QString::fromLatin1(ActionId::kCalcDeleteThread), root).isEmpty());
        QVERIFY(!scene.host.review()->runDeleteReply(state(scene).comments.last().id).isEmpty());
        QCOMPARE(scene.doc->undoStack()->index(), protectedIndex);
        scene.host.setActiveSheet(0);
        Calc::CellStyle unlocked;
        unlocked.locked = false;
        scene.doc->workbook()->sheetAt(0).setStyleIdAt({2, 1}, scene.doc->workbook()->addStyle(unlocked));
        scene.doc->clearAreas({{{2, 1}, {2, 1}}}, App::ClearWhat::Notes);
        QCOMPARE(scene.doc->undoStack()->index(), protectedIndex);
        QCOMPARE(state(scene).comments.size(), 2);
        protection.enabled = false;
        scene.doc->workbook()->sheetAt(0).setProtection(protection);
        scene.doc->clearAreas({{{2, 1}, {2, 1}}}, App::ClearWhat::Notes);
        QCOMPARE(state(scene).comments.size(), 2); // object-only protection remains in force
        QVERIFY(scene.doc->unprotectSheet(QString()));
        scene.doc->clearAreas({{{2, 1}, {2, 1}}}, App::ClearWhat::Notes);
        QVERIFY(state(scene).comments.isEmpty());
        scene.doc->undoStack()->undo();
        QCOMPARE(state(scene).comments.first().id, root);
        QCOMPARE(state(scene).comments.size(), 2);
    }
    void malformedReadOnlyCommentsRefuseSheetDuplication()
    {
        Scene scene;
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        Calc::CommentThreads opaque;
        opaque.sourcePart = QStringLiteral("xl/threadedComments/broken.xml");
        opaque.sourceXml = QByteArrayLiteral("<unmodelled/>");
        scene.doc->workbook()->sheetAt(0).setThreadedComments(opaque);
        const int before = scene.doc->undoStack()->index();
        QSignalSpy refused(scene.doc, &App::SpreadsheetDocument::editRefused);
        scene.doc->duplicateSheet(0, QStringLiteral("Copy"));
        QCOMPARE(scene.doc->workbook()->sheetCount(), 1);
        QCOMPARE(scene.doc->undoStack()->index(), before);
        QCOMPARE(refused.size(), 1);
        QVERIFY(state(scene) == opaque);
    }
    void noteConversionIsOneStepAcrossTheWorkbook()
    {
        Scene scene;
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        scene.doc->setComment({0, 0}, {QStringLiteral("Alice"), QStringLiteral("First note")});
        scene.doc->insertSheet(QStringLiteral("Other"));
        scene.host.setActiveSheet(1);
        scene.doc->setComment({1, 1}, {QStringLiteral("Bob"), QStringLiteral("Second note")});
        const int before = scene.doc->undoStack()->index();
        QCOMPARE(scene.host.review()->convertNotes(), QString());
        QCOMPARE(scene.doc->undoStack()->index(), before + 1);
        QCOMPARE(state(scene).comments.first().text, QStringLiteral("First note"));
        QCOMPARE(state(scene).people.first().displayName, QStringLiteral("Alice"));
        QCOMPARE(state(scene, 1).comments.first().text, QStringLiteral("Second note"));
        QVERIFY(scene.doc->workbook()->sheetAt(0).comments().isEmpty());
        QVERIFY(scene.doc->workbook()->sheetAt(1).comments().isEmpty());
        scene.doc->undoStack()->undo();
        QVERIFY(state(scene).comments.isEmpty());
        QVERIFY(state(scene, 1).comments.isEmpty());
        QCOMPARE(scene.doc->workbook()->sheetAt(0).commentAt({0, 0})->text, QStringLiteral("First note"));
        QCOMPARE(scene.doc->workbook()->sheetAt(1).commentAt({1, 1})->text, QStringLiteral("Second note"));
        scene.doc->undoStack()->redo();
        const auto root = state(scene).comments.first().id;
        QCOMPARE(scene.host.review()->removeThread(root), QString());
        QVERIFY(state(scene).comments.isEmpty());
        scene.doc->undoStack()->undo();
        QCOMPARE(state(scene).comments.first().id, root);
    }
    void newCommentKeyboardPostingAndStaleDialogIds()
    {
        Scene scene;
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        trigger(scene, ActionId::kCalcNewComment);
        QVERIFY(dialogOpened(scene, "threadCommentsDialog"));
        QObject *dialog = popup(scene, "threadCommentsDialog");
        QVERIFY(setText(scene, "threadCommentAuthor", QStringLiteral("Planner")));
        QVERIFY(setText(scene, "threadCommentText", QStringLiteral("A new discussion")));
        scene.item(QStringLiteral("threadCommentText"))->forceActiveFocus();
        QTest::keyClick(scene.window, Qt::Key_Return, Qt::ControlModifier);
        QTRY_COMPARE(state(scene).comments.size(), 1);
        QVERIFY(dialogOpened(scene, "threadCommentsDialog"));
        const auto id = state(scene).comments.first().id;
        QCOMPARE(dialog->property("rootId").toString(), id);
        QCOMPARE(state(scene).people.first().displayName, QStringLiteral("Planner"));
        scene.doc->undoStack()->undo();
        QTRY_VERIFY(dialog->property("state").toMap().value(QStringLiteral("missing")).toBool());
        QVERIFY(!dialog->property("primaryEnabled").toBool());
        const int before = scene.doc->undoStack()->index();
        QVERIFY(post(scene, id, QStringLiteral("Stale reply")).isEmpty());
        QCOMPARE(scene.doc->undoStack()->index(), before);
        scene.doc->undoStack()->redo();
        QCOMPARE(state(scene).comments.first().id, id);
        QTRY_VERIFY(!dialog->property("state").toMap().value(QStringLiteral("missing")).toBool());
        QVERIFY(answer(scene, "threadCommentsDialog", false));
        scene.doc->duplicateSheet(0, QStringLiteral("Copy"));
        QCOMPARE(scene.doc->workbook()->sheetCount(), 2);
        QVERIFY(state(scene, 1).comments.first().id != id);
        QCOMPARE(state(scene, 1).comments.first().personId, state(scene).comments.first().personId);
    }

    void recoveryFromBeforeNativeCommentsKeepsConversations()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("old-recovery-source.xlsx"));
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(QindaOffice::Test::sheetPartsBook().build());
        file.close();
        Calc::Workbook book;
        QString error;
        QVERIFY2(Calc::IO::readXlsxFile(path, &book, &error), qPrintable(error));
        const int sheet = book.sheetIndex(QStringLiteral("Review"));
        QVERIFY(sheet >= 0);
        Calc::applyStructureEdit(book, {Calc::StructureOp::InsertRows, sheet, 0, 2});
        const auto oldPayload = [&](const App::WorkbookSnapshot &snapshot) {
            auto json = QJsonDocument::fromJson(App::snapshotToJson(snapshot)).object();
            auto sheets = json.value(QStringLiteral("sheets")).toArray();
            for (int i = 0; i < sheets.size(); ++i) {
                auto entry = sheets.at(i).toObject();
                entry.remove(QStringLiteral("threads"));
                sheets[i] = entry;
            }
            json.insert(QStringLiteral("sheets"), sheets);
            return QJsonDocument(json).toJson(QJsonDocument::Compact);
        };
        App::SpreadsheetDocument recovered;
        QVERIFY2(recovered.loadRecovery(oldPayload(App::takeSnapshot(book, sheet)), &error), qPrintable(error));
        const auto &threads = recovered.workbook()->sheetAt(sheet).threadedComments();
        QCOMPARE(threads.comments.size(), 2);
        QCOMPARE(threads.comments.first().cell, (Calc::CellAddr{2, 0}));
        QCOMPARE(threads.comments.last().text, QStringLiteral("Fixed"));
        // An old-version note edit intentionally downgraded the conversation.
        auto downgraded = App::takeSnapshot(book, sheet);
        downgraded.sheets[sheet].comments[Calc::CellAddr{2, 0}.key()].text = QStringLiteral("Edited as a note");
        App::SpreadsheetDocument note;
        QVERIFY2(note.loadRecovery(oldPayload(downgraded), &error), qPrintable(error));
        QVERIFY(note.workbook()->sheetAt(sheet).threadedComments().comments.isEmpty());
        QCOMPARE(note.workbook()->sheetAt(sheet).commentAt({2, 0})->text, QStringLiteral("Edited as a note"));
        // A new journal already contains edits and moved anchors: no stale cache hydration.
        auto edited = book.sheetAt(sheet).threadedComments();
        QCOMPARE(Calc::editThreadComment(&edited, edited.comments.first().id, QStringLiteral("New native text")), QString());
        book.sheetAt(sheet).setThreadedComments(edited);
        App::SpreadsheetDocument native;
        QVERIFY2(native.loadRecovery(App::snapshotToJson(App::takeSnapshot(book, sheet)), &error), qPrintable(error));
        QCOMPARE(native.workbook()->sheetAt(sheet).threadedComments().comments.first().text, QStringLiteral("New native text"));
        QCOMPARE(native.workbook()->sheetAt(sheet).threadedComments().comments.first().cell, (Calc::CellAddr{2, 0}));
    }

    void richClipboardCopiesConversationsWithFreshIdentities()
    {
        Scene scene;
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        scene.grid->setCursorCell(1, 1);
        const auto root = post(scene, {}, QStringLiteral("The source discussion"));
        QVERIFY(!root.isEmpty());
        QVERIFY(!post(scene, root, QStringLiteral("A retained reply"), QStringLiteral("Reviewer")).isEmpty());
        const auto copied = App::captureClip(*scene.doc, {{0, 0}, {1, 1}});
        const auto clip = App::clipFromJson(App::clipToJson(copied));
        QVERIFY(!clip.isEmpty());
        QCOMPARE(clip.threads.comments.size(), 2);
        QVERIFY(clip.threads.sourcePart.isEmpty());
        const auto tile = App::subClip(clip, 1, 1, 1, 1);
        QCOMPARE(tile.threads.comments.first().cell, (Calc::CellAddr{0, 0}));
        scene.doc->setComment({4, 2}, {QStringLiteral("Old"), QStringLiteral("Replace this note")});
        App::PasteOptions notes;
        notes.what = App::PasteWhat::CommentsAndNotes;
        const auto before = App::takeSnapshot(*scene.doc->workbook(), 0);
        QVERIFY(scene.doc->pasteClip(tile, {{4, 2}, {5, 3}}, notes).ok);
        QCOMPARE(state(scene).comments.size(), 10); // source plus four independent conversations
        QSet<QString> identities;
        for (const auto &message : state(scene).comments) {
            QVERIFY(!identities.contains(message.id));
            identities.insert(message.id);
        }
        const auto *placed = Calc::commentThreadAt(state(scene), {4, 2});
        QVERIFY(placed != nullptr && placed->id != root);
        QVERIFY(scene.doc->workbook()->sheetAt(0).commentAt({4, 2}) == nullptr);
        QCOMPARE(Calc::commentThreadTranscript(state(scene), placed->id), QStringLiteral("Owner: The source discussion\nReviewer: A retained reply"));
        scene.doc->undoStack()->undo();
        QCOMPARE(App::snapshotToJson(App::takeSnapshot(*scene.doc->workbook(), 0)), App::snapshotToJson(before));
        App::PasteOptions transpose;
        transpose.transpose = true;
        transpose.skipBlanks = true;
        QVERIFY(scene.doc->pasteClip(clip, {{7, 3}, {7, 3}}, transpose).ok);
        QVERIFY(Calc::commentThreadAt(state(scene), {8, 4}) != nullptr);
        // Values-only leaves an existing conversation untouched.
        const auto preserved = state(scene);
        App::PasteOptions values;
        values.what = App::PasteWhat::Values;
        QVERIFY(scene.doc->pasteClip(App::clipFromText(QStringLiteral("9")), {{8, 4}, {8, 4}}, values).ok);
        QVERIFY(state(scene) == preserved);
        scene.doc->insertSheet(QStringLiteral("Other"));
        scene.host.setActiveSheet(1);
        QVERIFY(scene.doc->pasteClip(tile, {{0, 0}, {0, 0}}, notes).ok);
        QVERIFY(state(scene, 1).comments.first().id != root);
        auto protection = scene.doc->workbook()->sheetAt(1).protection();
        protection.enabled = protection.objects = true;
        scene.doc->workbook()->sheetAt(1).setProtection(protection);
        const auto protectedSnapshot = App::takeSnapshot(*scene.doc->workbook(), 1);
        QVERIFY(!scene.doc->pasteClip(tile, {{0, 2}, {0, 2}}, notes).ok);
        QCOMPARE(App::snapshotToJson(App::takeSnapshot(*scene.doc->workbook(), 1)), App::snapshotToJson(protectedSnapshot));
        auto json = QJsonDocument::fromJson(App::clipToJson(tile)).object();
        auto bad = tile.threads;
        bad.comments.last().parentId = bad.comments.last().id;
        json.insert(QStringLiteral("threads"), Calc::commentThreadsToJson(bad));
        QVERIFY(App::clipFromJson(QJsonDocument(json).toJson()).isEmpty());
    }

    void commentsDialog_data()
    {
        QTest::addColumn<int>("width");
        QTest::addColumn<QString>("preset");
        QTest::newRow("dark-wide") << 1280 << QStringLiteral("sloom-dark");
        QTest::newRow("dark-narrow") << 520 << QStringLiteral("sloom-dark");
        QTest::newRow("light-wide") << 1280 << QStringLiteral("sloom-light");
        QTest::newRow("light-narrow") << 520 << QStringLiteral("sloom-light");
    }
    void commentsDialog()
    {
        QTest::failOnWarning(QRegularExpression(QStringLiteral(".*ReferenceError.*")));
        QFETCH(int, width);
        QFETCH(QString, preset);
        Scene scene(QSize(width, 800));
        QVERIFY2(scene.ready(), qPrintable(scene.error));
        QVERIFY(QTest::qWaitForWindowExposed(scene.window));
        auto *theme = scene.engine.singletonInstance<QObject *>(QStringLiteral("QindaTK"), QStringLiteral("Theme"));
        bool applied = false;
        QVERIFY(QMetaObject::invokeMethod(theme, "applyPreset", Q_RETURN_ARG(bool, applied), Q_ARG(QString, preset)));
        QVERIFY(applied);
        type(scene, 0, 0, QStringLiteral("Total"));
        type(scene, 0, 1, QStringLiteral("42"));
        scene.grid->setCursorCell(0, 1);
        const QString root = post(scene, {}, QStringLiteral("Check the total against the receipts."));
        QVERIFY(!root.isEmpty());
        QVERIFY(!post(scene, root, QStringLiteral("The receipts add up to 42."), QStringLiteral("Reviewer")).isEmpty());
        auto *ribbon = scene.item(QStringLiteral("officeRibbon"));
        ribbon->setProperty("currentTabId", QStringLiteral("review"));
        QTest::qWait(150);
        for (const char *id : {ActionId::kCalcNewComment, ActionId::kCalcShowComments, ActionId::kCalcPreviousComment,
                               ActionId::kCalcNextComment, ActionId::kCalcConvertNotes, ActionId::kCalcResolveComment,
                               ActionId::kCalcReopenComment, ActionId::kCalcDeleteThread}) {
            auto *button = scene.item(QStringLiteral("ribbonAction_") + QString::fromLatin1(id));
            QVERIFY(button != nullptr && button->isVisible());
            const auto bounds = button->mapRectToItem(ribbon, QRectF(0, 0, button->width(), button->height()));
            QVERIFY(bounds.left() >= 0 && bounds.right() <= ribbon->width() + 1);
            QVERIFY(bounds.top() >= 0 && bounds.bottom() <= ribbon->height() + 1);
        }
        grab(scene, QStringLiteral("M111-review-%1-%2").arg(preset).arg(width));
        trigger(scene, ActionId::kCalcShowComments);
        QVERIFY(dialogOpened(scene, "threadCommentsDialog"));
        QObject *dialog = popup(scene, "threadCommentsDialog");
        QCOMPARE(dialog->property("rootId").toString(), root);
        QCOMPARE(dialog->property("state").toMap().value(QStringLiteral("messages")).toList().size(), 2);
        QVERIFY(setText(scene, "threadCommentText", QStringLiteral("Confirmed, thank you.")));
        QVERIFY(dialog->property("primaryEnabled").toBool());
        QMetaObject::invokeMethod(dialog, "accept");
        QTRY_COMPARE(state(scene).comments.size(), 3);
        QVERIFY(dialogOpened(scene, "threadCommentsDialog"));
        grab(scene, QStringLiteral("M111-comments-%1-%2").arg(preset).arg(width));
        const auto lastReply = state(scene).comments.last().id;
        const QByteArray deleteName = (QStringLiteral("deleteThreadReply_") + lastReply).toUtf8();
        click(scene, deleteName.constData());
        QTRY_COMPARE(state(scene).comments.size(), 2);
        scene.doc->undoStack()->undo();
        QTRY_COMPARE(state(scene).comments.size(), 3);
        click(scene, "resolveThreadButton");
        QTRY_VERIFY(state(scene).comments.first().done);
        QVERIFY(!dialog->property("primaryEnabled").toBool());
        grab(scene, QStringLiteral("M111-resolved-%1-%2").arg(preset).arg(width));
        click(scene, "resolveThreadButton");
        QTRY_VERIFY(!state(scene).comments.first().done);
        click(scene, "deleteThreadButton");
        QTRY_VERIFY(state(scene).comments.isEmpty());
        QVERIFY(dialogClosed(scene, "threadCommentsDialog"));
        scene.doc->undoStack()->undo();
        QCOMPARE(state(scene).comments.size(), 3);
        QCOMPARE(state(scene).comments.first().id, root);
    }
};
CALC_TEST_MAIN(CalcReviewUiTest)
#include "tst_calc_review_ui.moc"
