// SPDX-License-Identifier: GPL-3.0-or-later
#include "cell_paste.h"
#include <QtTest>
using namespace QindaOffice::Calc;
using namespace QindaOffice::CalcTransfer;
class Watch final : public UserFunctionProvider
{
  public:
    QList<bool> seen;
    std::function<bool()> complete;
    bool hasFunction(const QString &name) const override { return name == QLatin1String("WATCH"); }
    bool isVolatile(const QString &) const override { return false; }
    Arg call(const QString &, const QVector<Arg> &, const EvalContext &) override
    {
        seen.append(complete());
        return Value(42.0);
    }
};
class PreparedPasteTest : public QObject
{
    Q_OBJECT
  private slots:
    void disjointPreparationsRetainEachOthersThreads()
    {
        Workbook book;
        auto &s = book.addSheet(QStringLiteral("Sheet1"));
        book.setCellValue(0, {0, 0}, Value(7.0));
        book.setCellValue(0, {1, 0}, Value(8.0));
        auto threads = s.threadedComments();
        const auto person = makeCommentPerson(QStringLiteral("Author"));
        QString first, outside;
        QVERIFY(addCommentThread(&threads, {0, 0}, person, QStringLiteral("Source one"), &first).isEmpty());
        QVERIFY(replyToComment(&threads, first, person, QStringLiteral("Reply")).isEmpty());
        QVERIFY(addCommentThread(&threads, {1, 0}, person, QStringLiteral("Source two")).isEmpty());
        QVERIFY(addCommentThread(&threads, {1, 1}, person, QStringLiteral("Replace one")).isEmpty());
        QVERIFY(addCommentThread(&threads, {3, 1}, person, QStringLiteral("Replace two")).isEmpty());
        QVERIFY(addCommentThread(&threads, {8, 8}, person, QStringLiteral("Keep"), &outside).isEmpty());
        s.setThreadedComments(threads);
        const auto clip = captureClip(book, 0, {{0, 0}, {1, 0}});
        const auto part = subClip(clip, 0, 0, 1, 1);
        QString error;
        const auto a = preparePaste(book, 0, {{1, 1}, {1, 1}}, clip, {}, QString(), false, &error);
        QVERIFY2(a.has_value(), qPrintable(error));
        const auto b = preparePaste(book, 0, {{3, 1}, {3, 1}}, part, {}, QString(), false, &error);
        QVERIFY2(b.has_value(), qPrintable(error));
        QCOMPARE(s.threadedComments(), threads);
        QVERIFY(isBlank(book.cellValue(0, 1, 1)));
        book.beginBatch();
        applyPreparedPaste(book, *a);
        applyPreparedPaste(book, *b);
        book.endBatch();
        const auto &after = s.threadedComments();
        QVERIFY2(validateCommentThreads(after).isEmpty(), qPrintable(validateCommentThreads(after)));
        QCOMPARE(after.comments.size(), 9);
        QCOMPARE(commentThreadAt(after, {8, 8})->id, outside);
        QVERIFY(commentThreadAt(after, {1, 1})->id != first);
        QVERIFY(commentThreadAt(after, {3, 1})->id != commentThreadAt(after, {1, 1})->id);
        QCOMPARE(commentThreadAt(after, {2, 1})->text, QStringLiteral("Source two"));
        QCOMPARE(book.cellValue(0, 3, 1), Value(7.0));
    }
    void allRefusalsPrecedeMutationAndUdfCalls()
    {
        Workbook book;
        book.addSheet(QStringLiteral("One"));
        book.addSheet(QStringLiteral("Two"));
        book.setCellValue(0, {0, 0}, Value(7.0));
        auto watch = std::make_shared<Watch>();
        watch->complete = [&] {
            return book.cellValue(0, 2, 0) == Value(7.0) && book.cellValue(1, 2, 0) == Value(7.0);
        };
        book.setUserFunctions(watch);
        book.setCellInput(0, {4, 0}, QStringLiteral("=WATCH(A3,Two!A3)"));
        watch->seen.clear();
        const auto clip = captureClip(book, 0, {{0, 0}, {0, 0}});
        const auto revision = book.rangeRevision();
        const auto styles = book.styleCount();
        QString error;
        const auto a = preparePaste(book, 0, {{2, 0}, {2, 0}}, clip, {}, QString(), false, &error);
        QVERIFY(a);
        book.sheetAt(1).addMerge({{2, 0}, {2, 1}});
        QVERIFY(!preparePaste(book, 1, {{2, 0}, {2, 0}}, clip, {}, QString(), false, &error));
        QVERIFY(!error.isEmpty());
        QCOMPARE(book.rangeRevision(), revision);
        QCOMPARE(book.styleCount(), styles);
        QVERIFY(watch->seen.isEmpty());
        QVERIFY(isBlank(book.cellValue(0, 2, 0)));
        book.sheetAt(1).removeMergeAt({2, 0});
        const auto b = preparePaste(book, 1, {{2, 0}, {2, 0}}, clip, {}, QString(), false, &error);
        QVERIFY(b);
        book.beginBatch();
        applyPreparedPaste(book, *a);
        applyPreparedPaste(book, *b);
        QVERIFY(watch->seen.isEmpty());
        book.endBatch();
        QCOMPARE(watch->seen, (QList<bool>{true}));
    }
    void erasingPasteRespectsManualCalculation()
    {
        Workbook book;
        book.addSheet(QStringLiteral("Sheet1"));
        book.setCellValue(0, {0, 1}, Value(2.0));
        book.setCellInput(0, {0, 2}, QStringLiteral("=B1*3"));
        auto settings = book.calcSettings();
        settings.mode = CalcSettings::Mode::Manual;
        book.setCalcSettings(settings);
        const auto empty = captureClip(book, 0, {{0, 0}, {0, 0}});
        const auto result = pasteClipInto(book, 0, {{0, 1}, {0, 1}}, empty, {}, QString());
        QVERIFY(result.ok);
        QVERIFY(isBlank(book.cellValue(0, 0, 1)));
        QCOMPARE(book.cellValue(0, 0, 2), Value(6.0));
        QVERIFY(book.needsCalculation());
        book.calculateNow();
        QCOMPARE(book.cellValue(0, 0, 2), Value(0.0));
    }
};
QTEST_GUILESS_MAIN(PreparedPasteTest)
#include "tst_calc_prepared_paste.moc"
