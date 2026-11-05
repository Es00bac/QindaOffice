// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_spelling.h"
#include "calc_host.h"
#include "calc_edit_access.h"
#include <QScopedValueRollback>
#include <QUndoStack>

namespace QindaOffice::Apps::QindaCalc {
namespace {
QString sameCase(const QString &word, QString replacement)
{
    if (replacement != replacement.toLower()) return replacement;
    if (word == word.toUpper()) return replacement.toUpper();
    if (!word.isEmpty() && word.left(1) == word.left(1).toUpper() && word.mid(1) == word.mid(1).toLower()
        && !replacement.isEmpty()) replacement[0] = replacement.at(0).toUpper();
    return replacement;
}
}
void CalcSpelling::change(bool all)
{
    if (!hasIssue()) return;
    if (m_proposed.trimmed().isEmpty() && !m_repeatedIssue) { m_error = tr("Enter replacement text."); notify(); return; }
    if (m_proposed == m_word) { ignore(false); return; }
    const History before{m_texts, m_index, m_offset, -1};
    QList<ProofChange> changes;
    QList<int> indices;
    int afterOffset = m_offset;
    int draftDelta = 0;
    for (int i = 0; i < m_texts.size(); ++i) {
        if (!all && i != m_index) continue;
        ProofChange change{m_texts.at(i), {}};
        const auto spans = m_repeatedIssue ? proofRepeatedWords(change.source.text, change.source.kind == ProofKind::HeaderFooter, m_ignoreAddresses)
            : proofWords(change.source.text, change.source.kind == ProofKind::HeaderFooter, m_ignoreAddresses);
        for (const auto &span : spans) {
            if (!all && span.start != m_offset) continue;
            if (draftActive() && (span.start < m_draftStart || span.start + span.length > m_draftEnd)) continue;
            const QString word = change.source.text.mid(span.start, span.length);
            if ((all && word.compare(m_word, Qt::CaseInsensitive) != 0) || (!all && word != m_word)) continue;
            const QString replacement = all ? sameCase(word, m_proposed) : m_proposed;
            if (replacement == word) continue;
            const int start = m_repeatedIssue && replacement.isEmpty() ? span.removalStart : span.start;
            const int length = span.start + span.length - start;
            change.replacements.append({start, length, replacement});
            const int delta = int(replacement.size()) - length;
            if (draftActive()) draftDelta += delta;
            if (i == m_index && span.start <= m_offset) afterOffset += delta;
        }
        if (!change.replacements.isEmpty()) { changes.append(change); indices.append(i); }
    }
    if (changes.isEmpty()) { ignore(false); return; }
    QScopedValueRollback<bool> applying(m_applying, true);
    if (m_draftSource == u"shape") {
        auto *shapes = m_host->shapeTools();
        if (!shapes->textEditing() || shapes->current() != m_draftShape) { m_error = tr("The shape editor changed. Restart spelling."); notify(); return; }
        QVariantList edits;
        for (const auto &edit : changes.first().replacements) edits.append(QVariantMap{
            {QStringLiteral("start"), edit.start}, {QStringLiteral("length"), edit.length}, {QStringLiteral("text"), edit.text}});
        m_error = shapes->replaceTextRanges(changes.first().source.text, edits);
        if (!m_error.isEmpty()) { notify(); return; }
    } else if (!draftActive()) {
        QString error;
        auto *access = m_host->spreadsheetDocument()->editAccess();
        for (const auto &change : changes) if (change.source.kind == ProofKind::Cell) {
            error = access->authorize(change.source.sheet, {change.source.cell, change.source.cell});
            if (!error.isEmpty()) { m_error = error; notify(); return; }
        }
        if (!m_host->spreadsheetDocument()->editWorkbook(all ? tr("Spelling: Change All") : tr("Spelling: Change"),
            [&](QindaOffice::Calc::Workbook &book, qint32 *) { return applyProofChanges(book, changes,
                [access](qint32 sheet, QindaOffice::Calc::CellAddr at) { return access->canEdit(sheet, {at, at}); }); }, false, &error)) {
            m_error = error;
            notify();
            return;
        }
    }
    for (int i = 0; i < changes.size(); ++i) m_texts[indices.at(i)].text = replacedProofText(changes.at(i).source.text, changes.at(i).replacements);
    auto history = before;
    history.undoIndex = m_host->spreadsheetDocument()->undoStack()->index();
    if (m_draftSource == u"shape") history.shapeUndoDepth = m_host->shapeTools()->textUndoDepth();
    m_history.append(history);
    m_offset = afterOffset + m_length;
    m_draftEnd += draftDelta;
    if (draftActive()) emit draftUpdated(m_draftSource, m_texts.first().text);
    if (!draftActive() && m_host->grid()) m_host->grid()->refreshAll();
    m_error.clear();
    advance();
}
void CalcSpelling::undoLast()
{
    if (m_history.isEmpty()) return;
    if (!canUndoSpelling()) {
        m_error = tr("The undo history changed. Restart spelling.");
        notify();
        return;
    }
    QScopedValueRollback<bool> applying(m_applying, true);
    const auto before = m_history.takeLast();
    if (!draftActive()) m_host->spreadsheetDocument()->undoStack()->undo();
    else {
        if (m_draftSource == u"shape") m_host->shapeTools()->undoText();
        m_draftEnd += int(before.texts.first().text.size() - m_texts.first().text.size());
    }
    m_texts = before.texts;
    m_index = before.index;
    m_offset = before.offset;
    m_running = true;
    m_error.clear();
    if (draftActive()) emit draftUpdated(m_draftSource, m_texts.first().text);
    if (!draftActive() && m_host->grid()) m_host->grid()->refreshAll();
    advance();
}
} // namespace QindaOffice::Apps::QindaCalc
