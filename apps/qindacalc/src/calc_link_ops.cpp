// SPDX-License-Identifier: GPL-3.0-or-later
// SpreadsheetDocument's operations on links to other workbooks (M103, D-119):
// Update Values, Change Source and Break Link. Each is one undo step over the
// whole-workbook snapshot (calc_undo.h), which carries the links with their
// caches and statuses, so the crash-recovery journal carries them too.
//
// AGENT-NOTE: reading a source file is the caller's (CalcLinks): the document
// never touches the file system for a link, and no operation here runs
// without the user having asked for it.

#include "spreadsheet_document.h"

#include "calc_undo.h"

#include "external_links.h"
#include "sheet.h"

namespace QindaOffice::Apps::QindaCalc {

int SpreadsheetDocument::updateExternalLinks(const QList<qint32> &indexes, const LinkSource &read, QStringList *problems)
{
    const WorkbookSnapshot before = takeSnapshot(m_workbook, m_activeSheet);
    int updated = 0;
    for (const qint32 index : indexes) {
        if (index < 0 || index >= m_workbook.externalLinks.size()
            || m_workbook.externalLinks.at(index).kind != CalcEng::ExternalLink::Kind::Workbook) {
            continue;
        }
        CalcEng::Workbook source;
        QString error;
        if (read(index, &source, &error)) {
            CalcEng::refreshExternalLink(m_workbook, index, source);
            ++updated;
        } else {
            CalcEng::markExternalLinkMissing(m_workbook, index);
            if (problems != nullptr && !error.isEmpty()) {
                problems->append(error);
            }
        }
    }
    if (updated > 0) {
        pushUndo(before, tr("Update links"));
        setDirty(true);
    }
    emit contentChanged(); // the statuses changed either way
    return updated;
}

bool SpreadsheetDocument::changeExternalSource(qint32 index, const QString &target, const LinkSource &read, QString *problem)
{
    if (index < 0 || index >= m_workbook.externalLinks.size()
        || m_workbook.externalLinks.at(index).kind != CalcEng::ExternalLink::Kind::Workbook || target.isEmpty()) {
        return false;
    }
    const WorkbookSnapshot before = takeSnapshot(m_workbook, m_activeSheet);
    CalcEng::setExternalLinkTarget(m_workbook, index, target);
    CalcEng::Workbook source;
    QString error;
    if (read(index, &source, &error)) {
        CalcEng::refreshExternalLink(m_workbook, index, source);
    } else {
        CalcEng::markExternalLinkMissing(m_workbook, index);
        if (problem != nullptr) {
            *problem = error;
        }
    }
    pushUndo(before, tr("Change link source"));
    setDirty(true);
    emit contentChanged();
    return true;
}

bool SpreadsheetDocument::breakExternalLink(qint32 index)
{
    if (index < 0 || index >= m_workbook.externalLinks.size()
        || m_workbook.externalLinks.at(index).kind != CalcEng::ExternalLink::Kind::Workbook) {
        return false;
    }
    // Formulas become values: a protected sheet that uses the link refuses,
    // as every other edit of its cells does.
    for (qint32 s = 0; s < m_workbook.sheetCount(); ++s) {
        if (!m_workbook.sheetAt(s).protection().isProtected()) {
            continue;
        }
        for (const CalcEng::Cell &cell : m_workbook.sheetAt(s).cells()) {
            if (cell.ast && CalcEng::usesExternalLink(m_workbook, cell.ast, index + 1, s)) {
                emit editRefused(tr("Unprotect “%1” first: Break Link turns its formulas into values.").arg(m_workbook.sheetName(s)));
                return false;
            }
        }
    }
    const WorkbookSnapshot before = takeSnapshot(m_workbook, m_activeSheet);
    if (!CalcEng::breakExternalLink(m_workbook, index)) {
        return false;
    }
    pushUndo(before, tr("Break link"));
    setDirty(true);
    emit contentChanged();
    return true;
}

} // namespace QindaOffice::Apps::QindaCalc
