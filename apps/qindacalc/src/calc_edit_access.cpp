// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_edit_access.h"
#include "spreadsheet_document.h"
#include "cell_protection.h"
#include "calc_windows_identity.h"
#include <QCryptographicHash>
#include <QDataStream>
#include <QIODevice>
#include <QScopedValueRollback>
namespace QindaOffice::Apps::QindaCalc {
using namespace QindaOffice::Calc;
CalcEditAccess::CalcEditAccess(SpreadsheetDocument *document) : QObject(document), m_document(document), m_identity(new CalcWindowsIdentity(this))
{
    connect(document, &SpreadsheetDocument::contentChanged, this, &CalcEditAccess::documentChanged);
    connect(m_identity, &CalcWindowsIdentity::changed, this, &CalcEditAccess::changed);
}
QByteArray CalcEditAccess::grantKey(qint32 s, int i) const
{
    const auto &sheet = m_document->workbook()->sheetAt(s);
    QByteArray bytes;
    QDataStream stream(&bytes, QIODevice::WriteOnly);
    const auto &p = sheet.protection();
    stream << sheet.name() << sheet.source().part << p.enabled << p.algorithmName << p.hashValue << p.saltValue << p.spinCount << p.legacyHash
        << protectedRangeAccessKey(sheet.protectedRanges().at(i));
    return QCryptographicHash::hash(bytes, QCryptographicHash::Sha256);
}
bool CalcEditAccess::isUnlocked(qint32 s, int i) const
{
    const auto &book = *m_document->workbook();
    if (s < 0 || s >= book.sheetCount()) return false;
    const auto &sheet = book.sheetAt(s);
    if (!sheet.protectedRangesInitialized() || !sheet.protection().enabled || i < 0 || i >= sheet.protectedRanges().size()) return false;
    const auto &range = sheet.protectedRanges().at(i);
    if (!range.referencesKnown || range.name.isEmpty()) return false;
    int names = 0;
    for (const auto &other : sheet.protectedRanges()) if (other.name.compare(range.name, Qt::CaseInsensitive) == 0) ++names;
    return names == 1 && (!range.hasPassword() || m_grants.contains(grantKey(s, i)) || identityAllows(s, i));
}
bool CalcEditAccess::identityAllows(qint32 s, int i) const
{
    const auto &book = *m_document->workbook();
    if (!m_identity->valid() || s < 0 || s >= book.sheetCount() || i < 0 || i >= book.sheetAt(s).protectedRanges().size()) return false;
    return rangePermissionAccess(book.sheetAt(s).protectedRanges().at(i).securityDescriptor, m_identity->identity()) == RangePermissionResult::Allowed;
}
QList<CellRange> CalcEditAccess::areas(qint32 s, bool allPasswords) const
{
    const auto &book = *m_document->workbook();
    auto out = passwordlessEditAreas(book, s);
    if (s < 0 || s >= book.sheetCount()) return out;
    const auto &sheet = book.sheetAt(s);
    if (!sheet.protectedRangesInitialized()) return out;
    for (int i = 0; i < sheet.protectedRanges().size(); ++i) {
        const auto &range = sheet.protectedRanges().at(i);
        if (!range.referencesKnown || !range.hasPassword() || range.name.isEmpty()) continue;
        int names = 0;
        for (const auto &other : sheet.protectedRanges()) if (other.name.compare(range.name, Qt::CaseInsensitive) == 0) ++names;
        if (names == 1 && (allPasswords || isUnlocked(s, i))) out += range.areas;
    }
    return out;
}
bool CalcEditAccess::canEdit(qint32 s, const CellRange &range) const
{
    return !lockedCellInRange(*m_document->workbook(), s, range, areas(s));
}
QString CalcEditAccess::authorize(qint32 s, const CellRange &range)
{
    if (canEdit(s, range)) return {};
    const auto version = m_revision;
    auto identityVersion = m_identity->revision();
    const int active = m_document->activeSheet();
    const auto &book = *m_document->workbook();
    bool hasPermissions = false;
    if (s >= 0 && s < book.sheetCount() && book.sheetAt(s).protectedRangesInitialized())
        for (const auto &definition : book.sheetAt(s).protectedRanges()) hasPermissions = hasPermissions || !definition.securityDescriptor.isEmpty();
    if (hasPermissions && !m_identity->fresh() && !lockedCellInRange(book, s, range, areas(s, true))) {
        const bool hadIdentity = m_identity->hasPreviousIdentity();
        m_identity->refresh(true);
        if (version != m_revision || active != m_document->activeSheet()) return tr("The workbook changed while Windows permissions were checked. Try the edit again.");
        if (hadIdentity && identityVersion != m_identity->revision()) return tr("Your Windows account permissions changed. Try the edit again.");
        identityVersion = m_identity->revision();
        if (canEdit(s, range)) return {};
    }
    if (m_prompt && !m_prompting && !lockedCellInRange(*m_document->workbook(), s, range, areas(s, true))) {
        QScopedValueRollback<bool> prompting(m_prompting, true);
        while (const auto cell = lockedCellInRange(*m_document->workbook(), s, range, areas(s))) {
            QList<int> candidates;
            const auto &definitions = m_document->workbook()->sheetAt(s).protectedRanges();
            for (int i = 0; i < definitions.size(); ++i) if (definitions.at(i).contains(*cell) && definitions.at(i).hasPassword() && !isUnlocked(s, i)) {
                int names = 0;
                for (const auto &other : definitions) if (other.name.compare(definitions.at(i).name, Qt::CaseInsensitive) == 0) ++names;
                if (names == 1 && !definitions.at(i).name.isEmpty()) candidates.append(i);
            }
            // No references or workbook objects may be used across the prompt.
            const bool accepted = !candidates.isEmpty() && m_prompt(s, *cell, candidates);
            // An earlier cell in the same batch may have depended on this
            // identity. Recheck an expired token before accepting the prompt;
            // a changed/failed token refuses the pending command as a whole.
            if (accepted && hasPermissions && identityVersion && !m_identity->fresh()) m_identity->refresh(true);
            if (version != m_revision || active != m_document->activeSheet()) return tr("The workbook changed while a range was being unlocked. Try the edit again.");
            if (identityVersion != m_identity->revision()) return tr("Your Windows account permissions changed. Try the edit again.");
            if (!accepted) return tr("The edit was cancelled; the protected cells were not changed.");
            if (lockedCellInRange(*m_document->workbook(), s, {*cell, *cell}, areas(s))) return tr("The requested range was not unlocked.");
        }
        return {};
    }
    return tr("The cell you are trying to change is on a protected sheet. Unlock its range or use Review ▸ Unprotect Sheet.");
}
QString CalcEditAccess::unlock(qint32 s, const QByteArray &key, const QString &password)
{
    const auto &book = *m_document->workbook();
    if (s < 0 || s >= book.sheetCount()) return tr("The sheet no longer exists.");
    const auto &sheet = book.sheetAt(s);
    if (!sheet.protectedRangesInitialized() || !sheet.protection().enabled) return tr("This sheet's range protection changed.");
    for (int i = 0; i < sheet.protectedRanges().size(); ++i) {
        const auto &range = sheet.protectedRanges().at(i);
        if (protectedRangeAccessKey(range) != key) continue;
        int names = 0;
        for (const auto &other : sheet.protectedRanges()) if (other.name.compare(range.name, Qt::CaseInsensitive) == 0) ++names;
        if (!range.referencesKnown || range.name.isEmpty() || names != 1) return tr("This range's title or cell references are ambiguous.");
        if (!protectedRangePasswordMatches(range, password)) return tr("The password is incorrect or this verifier cannot be checked.");
        return grantVerified(s, key);
    }
    return tr("The range definition changed. Refresh the dialog.");
}
QString CalcEditAccess::grantVerified(qint32 s, const QByteArray &key)
{
    const auto &book = *m_document->workbook();
    if (s < 0 || s >= book.sheetCount()) return tr("The sheet no longer exists.");
    const auto &sheet = book.sheetAt(s);
    if (!sheet.protectedRangesInitialized() || !sheet.protection().enabled) return tr("The range's protection changed.");
    for (int i = 0; i < sheet.protectedRanges().size(); ++i) {
        const auto &range = sheet.protectedRanges().at(i);
        if (protectedRangeAccessKey(range) != key) continue;
        int names = 0;
        for (const auto &other : sheet.protectedRanges()) if (other.name.compare(range.name, Qt::CaseInsensitive) == 0) ++names;
        if (!range.referencesKnown || range.name.isEmpty() || names != 1) return tr("This range's title or cell references are ambiguous.");
        m_grants.insert(grantKey(s, i)); emit changed(); return {};
    }
    return tr("The range definition changed. Refresh the dialog.");
}
void CalcEditAccess::documentChanged()
{
    ++m_revision;
    QSet<QByteArray> live;
    const auto &book = *m_document->workbook();
    for (int s = 0; s < book.sheetCount(); ++s) if (book.sheetAt(s).protection().enabled && book.sheetAt(s).protectedRangesInitialized())
        for (int i = 0; i < book.sheetAt(s).protectedRanges().size(); ++i) if (isUnlocked(s, i)) live.insert(grantKey(s, i));
    m_grants.intersect(live); // deletion/edit/unprotect removes grants; Undo cannot resurrect them
    emit changed();
}
void CalcEditAccess::relock() { ++m_revision; m_grants.clear(); emit changed(); }
void CalcEditAccess::invalidateSheet(qint32 s)
{
    const auto &book = *m_document->workbook();
    if (s >= 0 && s < book.sheetCount()) for (int i = 0; i < book.sheetAt(s).protectedRanges().size(); ++i) m_grants.remove(grantKey(s, i));
    ++m_revision; emit changed();
}
void CalcEditAccess::reset() { m_identity->reset(); relock(); }
} // namespace QindaOffice::Apps::QindaCalc
