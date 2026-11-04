// SPDX-License-Identifier: GPL-3.0-or-later
#include "protected_range.h"
#include "protection.h"
#include "structure.h"
#include "structure_cells.h"
#include "workbook.h"
#include <QtTest>
using namespace QindaOffice::Calc;
namespace {
ProtectedRange definition()
{
    ProtectedRange range;
    range.name = QStringLiteral("Regional inputs");
    range.areas = {{{1, 0}, {3, 1}}, {{7, 4}, {7, 4}}};
    range.securityDescriptor = QStringLiteral("D:(A;;CC;;;S-1-5-21-1)");
    return range;
}
}
class CalcProtectedRangesTest : public QObject {
    Q_OBJECT
private slots:
    void passwordVerifiersAndMalformedLocks()
    {
        auto range = definition();
        QVERIFY(!range.hasPassword());
        QVERIFY(protectedRangePasswordMatches(range, QStringLiteral("Anything")));
        range.legacyHash = QStringLiteral("0000");
        QVERIFY(!range.hasPassword());
        range.legacyHash = QStringLiteral("83AF"); // Excel's documented "password" XOR verifier
        QVERIFY(range.hasPassword());
        QVERIFY(protectedRangePasswordMatches(range, QStringLiteral("password")));
        QVERIFY(!protectedRangePasswordMatches(range, QStringLiteral("Password")));
        range.legacyHash.clear();
        range.algorithmName = QStringLiteral("SHA-512");
        range.saltValue = QStringLiteral("AAECAwQFBgcICQoLDA0ODw==");
        range.spinCount = 100000;
        // Independently calculated vector, shared with the sheet-protection
        // interoperability gate (Python hashlib, MS-OFFCRYPTO iteration order).
        range.hashValue = QStringLiteral("M5SOVnbQG4SHyBnRVAYzAx8mPtxyyzMuWxcMv7tkyFO3MBXX9OJjklwPglNHdoHVkKPm4MPfUblqHmAsXfF5HA==");
        QVERIFY(protectedRangePasswordMatches(range, QStringLiteral("secret")));
        QVERIFY(protectedRangePasswordMatches(range, QString(QChar(0xfeff)) + QStringLiteral("secret")));
        QVERIFY(!protectedRangePasswordMatches(range, QStringLiteral("Secret")));
        const auto direct = range.hashValue;
        // Independent hashlib vector for ISO hashing the single Unicode
        // character 0x83af (the older verifier of "password").
        range.hashValue = QStringLiteral("+8DkKJJldAK+93cj0vN2xMFTO8xYBbo4h03xxcnzwbdq5tu7SNt/sJQ1GM9wYlNnBqQ6Bz4iXHoYreq10NAZUw==");
        QVERIFY(protectedRangePasswordMatches(range, QStringLiteral("password")));
        QVERIFY(!protectedRangePasswordMatches(range, QStringLiteral("Password")));
        range.hashValue = direct;
        const auto key = protectedRangeAccessKey(range);
        setProtectedRangePassword(&range, QStringLiteral("secret"));
        QVERIFY(protectedRangeAccessKey(range) != key); // new salt invalidates old grants
        QVERIFY(protectedRangePasswordMatches(range, QStringLiteral("secret")));
        range.spinCount = 10000001;
        QVERIFY(!protectedRangePasswordMatches(range, QStringLiteral("secret")));
        range.spinCount = -1;
        QVERIFY(!protectedRangePasswordMatches(range, QStringLiteral("secret")));
        range.spinCount = 0;
        range.hashValue = QStringLiteral("not base64!");
        QVERIFY(!protectedRangePasswordMatches(range, QStringLiteral("secret")));
        range.hashValue.clear();
        QVERIFY(range.hasPassword());
        QVERIFY(!protectedRangePasswordMatches(range, QString()));
        setProtectedRangePassword(&range, {});
        QVERIFY(!range.hasPassword());
    }
    void definitionsAndRecoveryHaveNoSessionAccess()
    {
        auto range = definition();
        QVERIFY(protectedRangeNameProblem(range.name).isEmpty());
        QVERIFY(protectedRangeNameProblem(QString::fromUtf8("Équipe 2?")).isEmpty());
        QVERIFY(!protectedRangeNameProblem(QStringLiteral("2Team")).isEmpty());
        QVERIFY(!protectedRangeNameProblem(QStringLiteral("Team!A1")).isEmpty());
        QVERIFY(!protectedRangeNameProblem(QString(256, QLatin1Char('A'))).isEmpty());
        setProtectedRangePassword(&range, QStringLiteral("Private password"));
        range.sourceXml = QByteArrayLiteral("<future>opaque ACL</future>");
        const auto json = protectedRangesToJson({range});
        QVERIFY(!QJsonDocument(json).toJson().contains("Private password"));
        QVERIFY(protectedRangesFromJson(json) == QList<ProtectedRange>{range});
        QVERIFY(range.contains({2, 1}));
        QVERIFY(range.contains({7, 4}));
        QVERIFY(!range.contains({7, 3}));
        const auto key = protectedRangeAccessKey(range);
        range.referencesKnown = false;
        QVERIFY(!range.contains({2, 1}));
        QVERIFY(key != protectedRangeAccessKey(range));
        QVERIFY(protectedRangesFromJson({}).isEmpty()); // journals from before M111
    }
    void definitionsFollowBandsAndSplitBlockMoves()
    {
        Workbook book;
        book.addSheet(QStringLiteral("Inputs"));
        book.sheetAt(0).setProtectedRanges({definition()});
        applyStructureEdit(book, {StructureOp::InsertRows, 0, 2, 2});
        QCOMPARE(book.sheetAt(0).protectedRanges().first().areas, (QList<CellRange>{{{1, 0}, {5, 1}}, {{9, 4}, {9, 4}}}));
        applyStructureEdit(book, {StructureOp::RemoveColumns, 0, 0, 2});
        QCOMPARE(book.sheetAt(0).protectedRanges().first().areas, (QList<CellRange>{{{9, 2}, {9, 2}}}));
        applyStructureEdit(book, {StructureOp::RemoveRows, 0, 9, 1});
        QVERIFY(book.sheetAt(0).protectedRanges().isEmpty());
        book.sheetAt(0).setProtectedRanges({definition()});
        const CellMove move{0, {{1, 0}, {3, 0}}, {12, 5}};
        QVERIFY(cellMoveRefusal(book, move).isEmpty());
        applyCellMove(book, move);
        const auto &range = book.sheetAt(0).protectedRanges().first();
        QVERIFY(!range.contains({2, 0}));
        QVERIFY(range.contains({2, 1}));
        QVERIFY(range.contains({13, 5}));
        QVERIFY(range.contains({7, 4}));
        QCOMPARE(range.securityDescriptor, definition().securityDescriptor);
    }
};
QTEST_GUILESS_MAIN(CalcProtectedRangesTest)
#include "tst_calc_protected_ranges.moc"
