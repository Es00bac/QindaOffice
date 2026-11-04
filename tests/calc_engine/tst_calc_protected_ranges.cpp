// SPDX-License-Identifier: GPL-3.0-or-later
#include "protected_range.h"
#include "cell_protection.h"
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
    void sparseLockedCellsRespectRowColumnAndPointPrecedence()
    {
        Workbook book;
        book.addSheet(QStringLiteral("Inputs"));
        SheetProtection protection; protection.enabled = true;
        book.sheetAt(0).setProtection(protection);
        CellStyle unlocked; unlocked.locked = false;
        const auto plain = book.addStyle(unlocked);
        const CellRange whole{{0, 0}, {Sheet::kMaxRows - 1, Sheet::kMaxCols - 1}};
        QCOMPARE(lockedCellInRange(book, 0, whole), (std::optional<CellAddr>{{0, 0}}));
        QVERIFY(!lockedCellInRange(book, 0, whole, {whole}));
        book.sheetAt(0).setColumnStyleId(0, plain);
        const CellRange column{{0, 0}, {Sheet::kMaxRows - 1, 0}};
        QVERIFY(!lockedCellInRange(book, 0, column));
        book.sheetAt(0).setRowStyleId(500000, 0); // explicit default row overrides unlocked column
        QCOMPARE(lockedCellInRange(book, 0, column), (std::optional<CellAddr>{{500000, 0}}));
        book.sheetAt(0).setStyleIdAt({500000, 0}, plain);
        QVERIFY(!lockedCellInRange(book, 0, column));
        book.sheetAt(0).setStyleIdAt({700000, 0}, 0); // empty, explicitly locked cell
        QCOMPARE(lockedCellInRange(book, 0, column), (std::optional<CellAddr>{{700000, 0}}));
        QVERIFY(!lockedCellInRange(book, 0, column, {{{700000, 0}, {700000, 0}}}));
        book.sheetAt(0).setRowStyleId(2, plain);
        QVERIFY(!lockedCellInRange(book, 0, {{2, 0}, {2, Sheet::kMaxCols - 1}}));
        book.sheetAt(0).setStyleIdAt({2, 9}, 0);
        QCOMPARE(lockedCellInRange(book, 0, {{2, 0}, {2, Sheet::kMaxCols - 1}}), (std::optional<CellAddr>{{2, 9}}));
        auto range = definition();
        book.sheetAt(0).setProtectedRanges({range});
        QCOMPARE(passwordlessEditAreas(book, 0), range.areas);
        book.sheetAt(0).setProtectedRanges({range, range});
        QVERIFY(passwordlessEditAreas(book, 0).isEmpty());
    }
    void sparseGuardMatchesPhysicalCellChecksOnMixedSmallRanges()
    {
        Workbook book; book.addSheet(QStringLiteral("Mixed"));
        SheetProtection p; p.enabled = true; book.sheetAt(0).setProtection(p);
        CellStyle unlocked; unlocked.locked = false; const int u = book.addStyle(unlocked);
        for (int row = 0; row < 24; ++row) if (row % 3 == 0) book.sheetAt(0).setRowStyleId(row, row % 2 ? 0 : u);
        for (int col = 0; col < 18; ++col) if (col % 2 == 0) book.sheetAt(0).setColumnStyleId(col, col % 3 ? u : 0);
        for (int row = 0; row < 24; ++row) for (int col = 0; col < 18; ++col)
            if ((row * 7 + col * 3) % 11 == 0) book.sheetAt(0).setStyleIdAt({row, col}, (row + col) % 2 ? u : 0);
        const QList<CellRange> exceptions{{{1, 1}, {10, 8}}, {{3, 6}, {17, 14}}};
        for (int row = 0; row < 24; ++row) for (int col = 0; col < 18; ++col) {
            const CellRange range{{row, col}, {qMin(23, row + 4), qMin(17, col + 5)}};
            std::optional<CellAddr> expected;
            for (int r = row; r <= range.bottomRight.row && !expected; ++r) for (int c = col; c <= range.bottomRight.col; ++c) {
                bool excepted = false; for (const auto &area : exceptions) excepted = excepted || area.contains({r, c});
                if (!excepted && book.isCellLocked(0, {r, c})) { expected = CellAddr{r, c}; break; }
            }
            QCOMPARE(lockedCellInRange(book, 0, range, exceptions), expected);
        }
    }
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
        auto replacement = range; replacement.identity = QUuid::createUuid();
        QVERIFY(protectedRangeAccessKey(replacement) != key); // a same-title replacement is a different live object
        QVERIFY(!setProtectedRangePassword(&range, QString(QChar(0xfeff))));
        QCOMPARE(protectedRangeAccessKey(range), key);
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
        const auto identity = book.sheetAt(0).protectedRanges().first().identity;
        applyStructureEdit(book, {StructureOp::InsertRows, 0, 2, 2});
        QCOMPARE(book.sheetAt(0).protectedRanges().first().identity, identity);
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
