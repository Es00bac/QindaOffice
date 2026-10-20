// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>
#include <QStringList>

namespace QindaOffice::Core {
class RecoveryJournal;
class RecentFiles;
}

namespace QindaOffice::Quick {

class DocumentHost;

// The seam between a DocumentHost and its OfficeApplication (plan section
// 5.3's "app-facing seams" pattern): the host stays usable with a null
// implementation (tests, degraded runs) and the application keeps policy.
// All methods are GUI-thread only.
class AppServices {
public:
    virtual ~AppServices() = default;

    // May return nullptr (journal/recents disabled or app not wired).
    [[nodiscard]] virtual Core::RecoveryJournal *journal() = 0;
    [[nodiscard]] virtual Core::RecentFiles *recentFiles() = 0;

    // Canonical-path uniqueness across windows (ADR-0110).
    [[nodiscard]] virtual bool isPathOpenInAnotherWindow(const QString &canonicalPath,
                                                         const DocumentHost *self) const = 0;

    // Journal key provisioning: fresh untitled key per window; path keys are
    // deterministic (SHA-256 of the canonical path).
    [[nodiscard]] virtual QString allocateUntitledJournalKey() = 0;
    [[nodiscard]] virtual QString journalKeyForPath(const QString &canonicalPath) const = 0;

    // Called after every successful save (recents bookkeeping).
    virtual void documentSaved(const QString &canonicalPath) = 0;

    // D-114: every path something still needs, for the Google Drive cache's
    // pruning — the documents open in any window and the files with a
    // crash-recovery journal entry. Default: none known.
    [[nodiscard]] virtual QStringList protectedPaths() const { return {}; }

    // Restore-inventory policy (Settings menu toggle, default off).
    [[nodiscard]] virtual bool restorePreviousDocuments() const = 0;
    virtual void setRestorePreviousDocuments(bool enabled) = 0;
};

} // namespace QindaOffice::Quick
