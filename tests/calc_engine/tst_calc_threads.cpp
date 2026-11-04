// SPDX-License-Identifier: GPL-3.0-or-later
#include "comment_threads.h"
#include "structure.h"
#include "structure_cells.h"
#include "workbook.h"
#include <QtTest>
using namespace QindaOffice::Calc;

class CalcThreadsTest : public QObject {
    Q_OBJECT
private slots:
    void conversationLifecycleAndRefusals()
    {
        CommentThreads state;
        const auto alice = makeCommentPerson(QStringLiteral("Alice"));
        const auto bob = makeCommentPerson(QStringLiteral("Bob"));
        QString root, reply;
        QCOMPARE(addCommentThread(&state, {2, 3}, alice, QStringLiteral("Check the total"), &root), QString());
        QCOMPARE(replyToComment(&state, root, bob, QStringLiteral("Verified"), &reply), QString());
        QCOMPARE(state.comments.size(), 2);
        QCOMPARE(commentRootId(state, reply), root);
        QVERIFY(state.comments.first().dateTime.endsWith(QLatin1Char('Z')));
        QCOMPARE(validateCommentThreads(state), QString());
        const auto originalTime = state.comments.last().dateTime;
        QCOMPARE(editThreadComment(&state, reply, QStringLiteral("Verified against receipts")), QString());
        QCOMPARE(state.comments.last().id, reply);
        QCOMPARE(state.comments.last().dateTime, originalTime);
        QCOMPARE(commentThreadTranscript(state, root), QStringLiteral("Alice: Check the total\nBob: Verified against receipts"));
        const auto before = state;
        QVERIFY(!addCommentThread(&state, {2, 3}, bob, QStringLiteral("Another thread")).isEmpty());
        QVERIFY(state == before);
        QCOMPARE(resolveCommentThread(&state, root, true), QString());
        const auto resolved = state;
        QVERIFY(!replyToComment(&state, root, bob, QStringLiteral("Extra")).isEmpty());
        QVERIFY(state == resolved);
        QCOMPARE(resolveCommentThread(&state, root, false), QString());
        QCOMPARE(replyToComment(&state, root, alice, QStringLiteral("Thanks")), QString());
        QCOMPARE(deleteCommentThread(&state, root), QString());
        QVERIFY(state.comments.isEmpty());
        QVERIFY(state.managed);
    }
    void deletingAReplyPreservesTheOtherMessages()
    {
        CommentThreads state;
        const auto person = makeCommentPerson(QStringLiteral("Owner"));
        QString root, reply, child;
        QCOMPARE(addCommentThread(&state, {0, 0}, person, QStringLiteral("Root"), &root), QString());
        QCOMPARE(replyToComment(&state, root, person, QStringLiteral("Reply"), &reply), QString());
        QCOMPARE(replyToComment(&state, root, person, QStringLiteral("Nested reply"), &child), QString());
        state.comments.last().parentId = reply;
        const auto before = state;
        QVERIFY(!deleteCommentReply(&state, root).isEmpty());
        QVERIFY(state == before);
        QCOMPARE(deleteCommentReply(&state, reply), QString());
        QCOMPARE(state.comments.size(), 2);
        QCOMPARE(commentById(state, child)->parentId, root);
        QCOMPARE(validateCommentThreads(state), QString());
    }
    void graphIntegrityAndRecoveryPayload()
    {
        CommentThreads state;
        const auto person = makeCommentPerson(QStringLiteral("Owner"));
        QString root, reply;
        QCOMPARE(addCommentThread(&state, {0, 0}, person, QStringLiteral("\t A & B\n_x0041_"), &root), QString());
        QCOMPARE(replyToComment(&state, root, person, QStringLiteral("Reply"), &reply), QString());
        state.comments[0].sourceXml = QByteArrayLiteral("<preserved xmlns='urn:test'>future</preserved>");
        state.sourceXml = QByteArrayLiteral("raw source");
        state.peopleXml = QByteArrayLiteral("raw people");
        state.sourcePart = QStringLiteral("xl/threadedComments/threadedComment1.xml");
        state.originalComments = state.comments;
        QVERIFY(commentThreadsFromJson(commentThreadsToJson(state)) == state);
        auto malformed = state;
        malformed.comments[0].parentId = reply;
        QVERIFY(!validateCommentThreads(malformed).isEmpty()); // cycle
        malformed = state;
        malformed.comments[1].personId = QStringLiteral("missing");
        QVERIFY(!validateCommentThreads(malformed).isEmpty());
        malformed = state;
        malformed.comments[1].cell = {1, 0};
        QVERIFY(!validateCommentThreads(malformed).isEmpty());
        malformed = state;
        malformed.comments[1].id = root.toLower();
        QVERIFY(!validateCommentThreads(malformed).isEmpty());
    }
    void structuralEditsMoveWholeThreadsAndCopiesGetNewIds()
    {
        Workbook book;
        book.addSheet(QStringLiteral("Sheet1"));
        CommentThreads state;
        const auto person = makeCommentPerson(QStringLiteral("Owner"));
        QString root;
        QCOMPARE(addCommentThread(&state, {2, 1}, person, QStringLiteral("A total"), &root), QString());
        QCOMPARE(replyToComment(&state, root, person, QStringLiteral("Confirmed")), QString());
        book.sheetAt(0).setThreadedComments(state);
        applyStructureEdit(book, {StructureOp::InsertRows, 0, 1, 2});
        const auto &moved = book.sheetAt(0).threadedComments();
        QCOMPARE(moved.comments.first().cell, (CellAddr{4, 1}));
        QCOMPARE(moved.comments.last().cell, (CellAddr{4, 1}));
        QCOMPARE(moved.comments.first().id, root);
        const CellMove move{0, {{4, 1}, {4, 1}}, {7, 5}};
        QVERIFY(cellMoveRefusal(book, move).isEmpty());
        applyCellMove(book, move);
        const auto copy = duplicateCommentThreads(book.sheetAt(0).threadedComments());
        QVERIFY(copy.comments.first().id != root);
        QCOMPARE(copy.comments.last().parentId, copy.comments.first().id);
        QCOMPARE(copy.comments.first().personId, person.id);
        QCOMPARE(validateCommentThreads(copy), QString());
        applyStructureEdit(book, {StructureOp::RemoveRows, 0, 7, 1});
        QVERIFY(book.sheetAt(0).threadedComments().comments.isEmpty());
    }
    void sortKeepsTheConversationAttachedToItsRecord()
    {
        Workbook book;
        book.addSheet(QStringLiteral("Sheet1"));
        book.setCellValue(0, {0, 0}, Value(20.0));
        book.setCellValue(0, {1, 0}, Value(10.0));
        CommentThreads state;
        QString root;
        const auto person = makeCommentPerson(QStringLiteral("Owner"));
        QCOMPARE(addCommentThread(&state, {0, 0}, person, QStringLiteral("Twenty"), &root), QString());
        QCOMPARE(replyToComment(&state, root, person, QStringLiteral("Checked")), QString());
        book.sheetAt(0).setThreadedComments(state);
        sortRange(book, 0, {{0, 0}, {1, 0}}, 0, true, false);
        QCOMPARE(book.sheetAt(0).threadedComments().comments.first().cell, (CellAddr{1, 0}));
        QCOMPARE(book.sheetAt(0).threadedComments().comments.last().cell, (CellAddr{1, 0}));
    }
};
QTEST_GUILESS_MAIN(CalcThreadsTest)
#include "tst_calc_threads.moc"
