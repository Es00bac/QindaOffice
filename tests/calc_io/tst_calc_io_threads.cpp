// SPDX-License-Identifier: GPL-3.0-or-later
#include "xlsx_bridge.h"
#include "calc_io_schema.h"
#include "excel_package.h"
#include "carry_fixtures.h"
#include "comment_threads.h"
#include "structure.h"
#include <QFile>
#include <QTemporaryDir>
#include <QtTest>
#include <algorithm>
using namespace QindaOffice::Calc;
using namespace QindaOffice::Test;
using QindaOffice::Ooxml::Package;
namespace {
const QString kNs = QStringLiteral("http://schemas.microsoft.com/office/spreadsheetml/2018/threadedcomments");
const QString kThreadRel = QStringLiteral("http://schemas.microsoft.com/office/2017/10/relationships/threadedComment");
const QString kPersonRel = QStringLiteral("http://schemas.microsoft.com/office/2017/10/relationships/person");
QString firstTarget(const Package &package, const QString &owner, const QString &type)
{
    const auto rel = package.firstOfType(owner, type);
    return rel ? package.targetPart(owner, *rel) : QString();
}
}
QString nativeSchemaErrors(const QString &path)
{
    if (!schemaValidationAvailable()) return {};
    QFile source(QString::fromLocal8Bit(QQO_CALC_THREADS_SCHEMA));
    if (!source.open(QIODevice::ReadOnly)) return QStringLiteral("Cannot read the comment schema.");
    QByteArray schema = source.readAll();
    const auto local = [](const char *name) { return QDir(ooxmlSchemaDir()).filePath(QString::fromLatin1(name)).toHtmlEscaped().toUtf8(); };
    schema.replace("@SML@", local("sml.xsd"));
    schema.replace("@SHARED@", local("shared-commonSimpleTypes.xsd"));
    QTemporaryFile file;
    if (!file.open()) return QStringLiteral("Cannot write the comment schema.");
    file.write(schema);
    file.flush();
    const auto package = Package::load(path);
    if (!package) return QStringLiteral("Cannot read saved comments.");
    for (const auto &part : package->partNames()) {
        const auto root = part.endsWith(QLatin1String(".xml")) ? package->xml(part) : nullptr;
        if (!root || root->ns != kNs) continue;
        const auto error = validateXmlPart(package->data(part), file.fileName());
        if (!error.isEmpty()) return part + QStringLiteral(": ") + error;
    }
    return {};
}
#define VERIFY_NATIVE_SCHEMA(path) do { const auto errors = nativeSchemaErrors(path); QVERIFY2(errors.isEmpty(), qPrintable(errors)); } while (false)

class CalcIoThreadsTest : public QObject {
    Q_OBJECT
private slots:
    void createReplyResolveSaveReadAndDelete()
    {
        QTemporaryDir dir;
        Workbook book;
        book.addSheet(QStringLiteral("Sheet1"));
        CommentThreads threads;
        const auto owner = makeCommentPerson(QStringLiteral("Owner"));
        const auto reviewer = makeCommentPerson(QStringLiteral("Reviewer _x0041_"));
        QString root;
        QCOMPARE(addCommentThread(&threads, {3, 2}, owner, QStringLiteral("A & B\n_x0041_"), &root), QString());
        QCOMPARE(replyToComment(&threads, root, reviewer, QStringLiteral("Verified")), QString());
        QCOMPARE(resolveCommentThread(&threads, root, true), QString());
        book.sheetAt(0).setThreadedComments(threads);
        const QString path = dir.filePath(QStringLiteral("threads.xlsx"));
        QString error;
        QVERIFY2(IO::writeXlsxFile(book, path, &error), qPrintable(error));
        QQO_VERIFY_XLSX_SCHEMA(path);
        VERIFY_NATIVE_SCHEMA(path);
        const QString grabs = qEnvironmentVariable("QQO_GRAB_DIR");
        if (!grabs.isEmpty()) {
            QDir().mkpath(grabs);
            const QString example = QDir(grabs).filePath(QStringLiteral("M111-native-comments.xlsx"));
            QFile::remove(example);
            QVERIFY(QFile::copy(path, example));
        }
        const auto package = Package::load(path, &error);
        QVERIFY(package);
        const QString tc = firstTarget(*package, QStringLiteral("xl/worksheets/sheet1.xml"), kThreadRel);
        QVERIFY(!tc.isEmpty());
        const auto xml = package->xml(tc);
        QVERIFY(xml && xml->is(kNs, u"ThreadedComments"));
        QCOMPARE(xml->elements(kNs, u"threadedComment").size(), 2);
        QCOMPARE(xml->elements(kNs, u"threadedComment").first()->attr(u"done"), QStringLiteral("1"));
        const QString authors = firstTarget(*package, package->mainPart(), kPersonRel);
        QVERIFY(!authors.isEmpty());
        QCOMPARE(package->xml(authors)->elements(kNs, u"person").size(), 2);
        Workbook back;
        QVERIFY2(IO::readXlsxFile(path, &back, &error), qPrintable(error));
        const auto &read = back.sheetAt(0).threadedComments();
        QCOMPARE(read.comments.size(), 2);
        QCOMPARE(read.comments.first().id, root);
        QCOMPARE(read.comments.first().text, threads.comments.first().text);
        QVERIFY(read.comments.first().done);
        QCOMPARE(read.comments.last().parentId, root);
        QCOMPARE(read.people.last().displayName, QStringLiteral("Reviewer _x0041_"));
        auto removed = read;
        QCOMPARE(deleteCommentThread(&removed, root), QString());
        back.sheetAt(0).setThreadedComments(removed);
        QVERIFY2(IO::writeXlsxFile(back, path, &error), qPrintable(error));
        QQO_VERIFY_XLSX_SCHEMA(path);
        VERIFY_NATIVE_SCHEMA(path);
        const auto deleted = Package::load(path);
        QVERIFY(deleted);
        QVERIFY(firstTarget(*deleted, QStringLiteral("xl/worksheets/sheet1.xml"), kThreadRel).isEmpty());
    }
    void malformedReadOnlyThreadsKeepTheirPartsAndAuthors()
    {
        QTemporaryDir dir;
        auto fixture = sheetPartsBook();
        QByteArray original;
        for (auto &part : fixture.parts) {
            if (part.contentType != QStringLiteral("application/vnd.ms-excel.threadedcomments+xml")) continue;
            // A well-formed XML part whose reply refers to an unknown person.
            const auto at = part.data.lastIndexOf("personId=");
            QVERIFY(at >= 0);
            const auto start = part.data.indexOf('"', at);
            const auto end = part.data.indexOf('"', start + 1);
            part.data.replace(start + 1, end - start - 1, "{99999999-9999-4999-8999-999999999999}");
            original = part.data;
        }
        const QString source = dir.filePath(QStringLiteral("readonly.xlsx"));
        QFile file(source);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(fixture.build());
        file.close();
        Workbook book;
        QString error;
        QStringList warnings;
        QVERIFY2(IO::readXlsxFile(source, &book, &error, &warnings), qPrintable(error));
        const int review = book.sheetIndex(QStringLiteral("Review"));
        QVERIFY(review >= 0);
        QVERIFY(!book.sheetAt(review).threadedComments().managed);
        QVERIFY(!warnings.isEmpty());
        book.addSheet(QStringLiteral("New comments"));
        CommentThreads native;
        QCOMPARE(addCommentThread(&native, {0, 0}, makeCommentPerson(QStringLiteral("New person")), QStringLiteral("Native text")), QString());
        book.sheetAt(book.sheetCount() - 1).setThreadedComments(native);
        const QString path = dir.filePath(QStringLiteral("combined.xlsx"));
        QVERIFY2(IO::writeXlsxFile(book, path, &error), qPrintable(error));
        QQO_VERIFY_XLSX_SCHEMA(path);
        VERIFY_NATIVE_SCHEMA(path);
        const auto package = Package::load(path);
        QVERIFY(package);
        const auto opaquePart = firstTarget(*package, QStringLiteral("xl/worksheets/sheet%1.xml").arg(review + 1), kThreadRel);
        QCOMPARE(package->data(opaquePart), original);
        const auto authors = package->xml(firstTarget(*package, package->mainPart(), kPersonRel));
        QVERIFY(authors);
        const auto people = authors->elements(kNs, u"person");
        QVERIFY(std::any_of(people.cbegin(), people.cend(), [](const auto *p) { return p->attr(u"displayName") == QLatin1String("Owner"); }));
        QVERIFY(std::any_of(people.cbegin(), people.cend(), [](const auto *p) { return p->attr(u"displayName") == QLatin1String("New person"); }));
    }
    void importsExcelThreadsAndPreservesUntouchedBytes()
    {
        QTemporaryDir dir;
        auto fixture = sheetPartsBook();
        for (auto &part : fixture.parts) {
            if (part.contentType != QStringLiteral("application/vnd.ms-excel.threadedcomments+xml")) continue;
            const auto at = part.data.indexOf("</threadedComment>");
            QVERIFY(at >= 0);
            part.data.insert(at, QByteArrayLiteral("<extLst><ext uri=\"urn:qinda-review-test\"><kept xmlns=\"urn:qinda-review-test\" value=\"yes\"/></ext></extLst>"));
            part.data.replace("ref=\"A1\" dT=\"2026-10-01T11", "dT=\"2026-10-01T11"); // optional reply anchor
        }
        const QString source = dir.filePath(QStringLiteral("excel.xlsx"));
        QFile file(source);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(fixture.build());
        file.close();
        Workbook book;
        QString error;
        QVERIFY2(IO::readXlsxFile(source, &book, &error), qPrintable(error));
        const int index = book.sheetIndex(QStringLiteral("Review"));
        QVERIFY(index >= 0);
        const auto initial = book.sheetAt(index).threadedComments();
        QVERIFY(initial.managed);
        QCOMPARE(initial.comments.size(), 2);
        QCOMPARE(initial.people.first().displayName, QStringLiteral("Owner"));
        const QString output = dir.filePath(QStringLiteral("saved.xlsx"));
        QVERIFY2(IO::writeXlsxFile(book, output, &error), qPrintable(error));
        QQO_VERIFY_XLSX_SCHEMA(output);
        VERIFY_NATIVE_SCHEMA(output);
        const auto package = Package::load(output);
        QVERIFY(package);
        const QString part = firstTarget(*package, QStringLiteral("xl/worksheets/sheet%1.xml").arg(index + 1), kThreadRel);
        QCOMPARE(package->data(part), initial.sourceXml);
        const auto person = firstTarget(*package, package->mainPart(), kPersonRel);
        QCOMPARE(package->data(person), initial.peopleXml);
        // Editing and moving a loaded thread patches its IDs/anchors, not a note placeholder.
        auto edited = initial;
        QCOMPARE(editThreadComment(&edited, edited.comments.last().id, QStringLiteral("Checked again")), QString());
        QCOMPARE(replyToComment(&edited, edited.comments.first().id, makeCommentPerson(QStringLiteral("New Reviewer")), QStringLiteral("A new reply")), QString());
        book.sheetAt(index).setThreadedComments(edited);
        applyStructureEdit(book, {StructureOp::InsertRows, index, 0, 2});
        QVERIFY2(IO::writeXlsxFile(book, output, &error), qPrintable(error));
        QQO_VERIFY_XLSX_SCHEMA(output);
        VERIFY_NATIVE_SCHEMA(output);
        const auto changedPackage = Package::load(output);
        QVERIFY(changedPackage);
        const auto changedPart = firstTarget(*changedPackage, QStringLiteral("xl/worksheets/sheet%1.xml").arg(index + 1), kThreadRel);
        const auto changedXml = changedPackage->xml(changedPart);
        QVERIFY(changedXml && changedXml->descendant(u"urn:qinda-review-test", u"kept") != nullptr);
        Workbook roundTrip;
        QVERIFY2(IO::readXlsxFile(output, &roundTrip, &error), qPrintable(error));
        const auto &after = roundTrip.sheetAt(index).threadedComments();
        QCOMPARE(after.comments.first().cell, (CellAddr{2, 0}));
        QCOMPARE(after.comments.last().cell, (CellAddr{2, 0}));
        QCOMPARE(after.comments.first().id, initial.comments.first().id);
        QCOMPARE(after.comments.at(1).text, QStringLiteral("Checked again"));
        QCOMPARE(after.comments.last().text, QStringLiteral("A new reply"));
        QCOMPARE(after.comments.first().dateTime, initial.comments.first().dateTime);
    }
};
QTEST_MAIN(CalcIoThreadsTest)
#include "tst_calc_io_threads.moc"
