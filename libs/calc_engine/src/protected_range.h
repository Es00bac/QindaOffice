// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "value.h"
#include <QByteArray>
#include <QJsonArray>
#include <QUuid>
#include <functional>

namespace QindaOffice::Calc {
// Persistent Allow Edit Ranges definition. Passwords are verifiers, never
// plaintext. No successful authentication or session grant belongs here:
// copying, undoing, saving or recovering a workbook must not grant access.
struct ProtectedRange {
    // AGENT-CONTRACT (calc_engine / calc_vba, D-128): this identity survives
    // renames, structure edits and native undo/recovery. It is neither an
    // OOXML attribute nor an authentication grant.
    QUuid identity = QUuid::createUuid();
    QString name;
    QList<CellRange> areas;
    QString algorithmName, hashValue, saltValue;
    qint32 spinCount = 0;
    QString legacyHash;
    QString securityDescriptor;
    QByteArray sourceXml; // unmodelled attributes and securityDescriptor children
    QString unreadReference; // preserve an unrecognised sqref without granting it
    bool referencesKnown = true;
    bool operator==(const ProtectedRange &) const = default;
    [[nodiscard]] bool hasPassword() const;
    [[nodiscard]] bool contains(CellAddr cell) const;
};
// Value operations: thread-independent; no workbook writes or identity lookup.
[[nodiscard]] QString protectedRangeNameProblem(const QString &name);
[[nodiscard]] bool protectedRangePasswordMatches(const ProtectedRange &, const QString &password);
// Empty password removes the verifier. New verifiers use SHA-512, a fresh
// 16-byte salt and 100,000 rounds, as for sheet protection.
// False leaves the definition unchanged for >255 chars or a lone stripped BOM.
bool setProtectedRangePassword(ProtectedRange *, const QString &password);
// An opaque session-cache key; changes to a definition invalidate its grant.
[[nodiscard]] QByteArray protectedRangeAccessKey(const ProtectedRange &);
[[nodiscard]] QJsonArray protectedRangesToJson(const QList<ProtectedRange> &);
[[nodiscard]] QList<ProtectedRange> protectedRangesFromJson(const QJsonArray &);
// Structural edits may split areas. A definition is removed when its last
// known area disappears; unreadable source references remain opaque/denied.
[[nodiscard]] QList<ProtectedRange> mapProtectedRanges(const QList<ProtectedRange> &,
    const std::function<QList<CellRange>(const CellRange &)> &map);
} // namespace QindaOffice::Calc
