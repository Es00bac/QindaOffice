// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "protected_range.h"
#include <QObject>
#include <QSet>
namespace QindaOffice::Apps::QindaCalc {
class SpreadsheetDocument;
class CalcWindowsIdentity;
// GUI-thread, document-owned session state. Not part of the workbook, history
// or journal. Its host may supply a modal prompt; tests/headless callers can
// authenticate explicitly without installing a prompt.
class CalcEditAccess final : public QObject {
    Q_OBJECT
public:
    explicit CalcEditAccess(SpreadsheetDocument *document);
    using Prompt = std::function<bool(qint32 sheet, QindaOffice::Calc::CellAddr cell, const QList<int> &candidates)>;
    void setPrompt(Prompt prompt) { m_prompt = std::move(prompt); }
    [[nodiscard]] bool canEdit(qint32 sheet, const QindaOffice::Calc::CellRange &) const;
    // May run the host's modal prompt. A document change during that prompt
    // refuses the pending command, so callers can discard borrowed references.
    [[nodiscard]] QString authorize(qint32 sheet, const QindaOffice::Calc::CellRange &);
    [[nodiscard]] bool isUnlocked(qint32 sheet, int definition) const;
    [[nodiscard]] bool identityAllows(qint32 sheet, int definition) const;
    [[nodiscard]] CalcWindowsIdentity *windowsIdentity() const { return m_identity; }
    [[nodiscard]] QString unlock(qint32 sheet, const QByteArray &definitionKey, const QString &password);
    void relock();
    void invalidateSheet(qint32 sheet); // called before a protection cycle, including VBA's batched changes
    void reset(); // successful load/recovery creates a fresh session
    [[nodiscard]] quint64 revision() const { return m_revision; }
signals:
    void changed();
private:
    friend class CalcEditRanges;
    // Trusted controller completion only: the copied definition with this
    // exact key has passed password verification on a worker thread.
    [[nodiscard]] QString grantVerified(qint32 sheet, const QByteArray &definitionKey);
    [[nodiscard]] QList<QindaOffice::Calc::CellRange> areas(qint32 sheet, bool allPasswords = false) const;
    [[nodiscard]] QByteArray grantKey(qint32 sheet, int definition) const;
    void documentChanged();
    SpreadsheetDocument *m_document;
    CalcWindowsIdentity *m_identity;
    QSet<QByteArray> m_grants;
    Prompt m_prompt;
    quint64 m_revision = 0;
    bool m_prompting = false;
};
} // namespace QindaOffice::Apps::QindaCalc
