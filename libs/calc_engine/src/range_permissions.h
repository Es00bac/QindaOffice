// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QList>
#include <QSet>
#include <QString>
#include <optional>
namespace QindaOffice::Calc {
// Detached Windows identity supplied by a trusted host, never by a workbook.
// Enabled SIDs include the user; deny-only SIDs cannot satisfy an allow ACE.
struct RangeIdentity {
    QSet<QString> enabled, denyOnly;
    QList<QSet<QString>> restricted; // each restricting set must independently pass
    bool operator==(const RangeIdentity &) const = default;
};
enum class RangePermissionResult { NoDescriptor, Allowed, Denied, Unsupported };
struct RangePermission {
    QString sid;
    bool deny = false;
    bool operator==(const RangePermission &) const = default;
};
struct RangePermissionList {
    QList<RangePermission> entries;
    QString problem;
    bool unrestricted = false; // omitted or explicitly null DACL; empty D: denies
};
// Canonical numeric SID, or empty for invalid/unresolved input. Only aliases
// with an absolute, domain-independent SID are expanded. No identity lookup.
[[nodiscard]] QString rangePermissionSid(const QString &);
// Excel's editable-range permission is access bit 1 (SDDL CC). Access checks
// follow source ACE order, including deny-only and restricting SID sets.
// Unsupported conditional/object-specific rules never grant access.
[[nodiscard]] RangePermissionResult rangePermissionAccess(const QString &sddl, const RangeIdentity &);
// The editor handles ordinary explicit CC allow/deny lists. Other Windows
// rules remain byte-for-byte metadata; a specific unsupported edit is refused.
[[nodiscard]] RangePermissionList rangePermissionList(const QString &sddl);
// Set allow (false), deny (true), or remove (nullopt) for a principal. Leaves
// the descriptor untouched on error; keeps owner/group/SACL and DACL flags.
// New lists use canonical deny-before-allow order.
[[nodiscard]] QString setRangePermission(QString *sddl, const QString &sid, std::optional<bool> deny);
} // namespace QindaOffice::Calc
