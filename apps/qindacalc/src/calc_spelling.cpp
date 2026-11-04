// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_spelling.h"
#include "calc_host.h"
#include "standard_actions.h"
#include <sonnet/speller.h>
#include <QScopedValueRollback>
#include <QSettings>
#include <QUndoStack>
#include <algorithm>

namespace QindaOffice::Apps::QindaCalc {
namespace ActionId = Quick::ActionId;
using namespace QindaOffice::Calc;
CalcSpelling::CalcSpelling(CalcHost *host) : QObject(host), m_host(host), m_speller(std::make_unique<Sonnet::Speller>())
{
    QSettings settings;
    const QString language = settings.value(QStringLiteral("calc/proofing/language"), m_speller->language()).toString();
    if (m_speller->availableLanguages().contains(language)) m_speller->setLanguage(language);
    const auto words = settings.value(QStringLiteral("calc/proofing/words/") + m_speller->language()).toStringList();
    m_personal = QSet<QString>(words.cbegin(), words.cend());
    m_ignoreUppercase = settings.value(QStringLiteral("calc/proofing/ignoreUppercase"), true).toBool();
    m_ignoreNumbers = settings.value(QStringLiteral("calc/proofing/ignoreNumbers"), true).toBool();
    m_speller->setAttribute(Sonnet::Speller::CheckUppercase, true); // our option is applied explicitly
    m_speller->setAttribute(Sonnet::Speller::AutoDetectLanguage, false);
    connect(host->spreadsheetDocument(), &SpreadsheetDocument::contentChanged, this, [this] {
        if (m_applying || !m_running) return;
        m_running = false;
        m_word.clear();
        m_error = tr("The workbook changed. Restart spelling to check its current text.");
        m_history.clear();
        notify();
    });
}
CalcSpelling::~CalcSpelling() = default;
QVariantList CalcSpelling::languages() const
{
    QVariantList out;
    const auto dictionaries = m_speller->availableDictionaries();
    for (auto it = dictionaries.cbegin(); it != dictionaries.cend(); ++it)
        out.append(QVariantMap{{QStringLiteral("label"), it.key()}, {QStringLiteral("id"), it.value()}});
    return out;
}
bool CalcSpelling::hasIssue() const { return m_running && !m_word.isEmpty() && m_index < m_texts.size(); }
QVariantMap CalcSpelling::state() const
{
    QVariantMap out{{QStringLiteral("word"), m_word}, {QStringLiteral("error"), m_error},
        {QStringLiteral("language"), m_speller->language()}, {QStringLiteral("scope"), m_scope},
        {QStringLiteral("ignoreUppercase"), m_ignoreUppercase}, {QStringLiteral("ignoreNumbers"), m_ignoreNumbers},
        {QStringLiteral("hasIssue"), hasIssue()}, {QStringLiteral("finished"), m_running && !hasIssue() && m_error.isEmpty()},
        {QStringLiteral("draft"), draftActive()}};
    out.insert(QStringLiteral("canUndo"), !m_history.isEmpty() && (draftActive() || m_history.last().undoIndex == m_host->spreadsheetDocument()->undoStack()->index()));
    if (hasIssue()) {
        const auto &target = m_texts.at(m_index);
        out.insert(QStringLiteral("location"), target.label);
        out.insert(QStringLiteral("context"), proofVisibleText(target));
        out.insert(QStringLiteral("from"), m_offset);
        out.insert(QStringLiteral("to"), m_offset + m_length);
        out.insert(QStringLiteral("suggestions"), m_speller->suggest(m_word));
    }
    return out;
}
bool CalcSpelling::skipped(const QString &word) const
{
    if (m_ignored.contains(word.toCaseFolded()) || m_personal.contains(word.toCaseFolded())) return true;
    if (m_ignoreUppercase && word == word.toUpper() && word != word.toLower()) return true;
    return m_ignoreNumbers && std::any_of(word.cbegin(), word.cend(), [](QChar c) { return c.isDigit(); });
}
void CalcSpelling::notify()
{
    const bool issue = hasIssue();
    for (const auto *id : {ActionId::kCalcSpellIgnoreOnce, ActionId::kCalcSpellIgnoreAll, ActionId::kCalcSpellAddWord,
                           ActionId::kCalcSpellChange, ActionId::kCalcSpellChangeAll})
        m_host->actions()->setEnabled(QString::fromLatin1(id), issue);
    const bool undo = !m_history.isEmpty() && (draftActive() || m_history.last().undoIndex == m_host->spreadsheetDocument()->undoStack()->index());
    m_host->actions()->setEnabled(QString::fromLatin1(ActionId::kCalcSpellUndo), undo);
    m_host->actions()->setEnabled(QString::fromLatin1(ActionId::kCalcSpellRestart), !draftActive());
    emit changed();
}
void CalcSpelling::advance()
{
    m_word.clear();
    m_length = 0;
    if (!m_running) { notify(); return; }
    if (!m_speller->isValid()) {
        m_error = tr("No dictionary is available for this language. Choose an installed dictionary, or install one through Portage.");
        notify();
        return;
    }
    while (m_index < m_texts.size()) {
        const auto &target = m_texts.at(m_index);
        for (const auto &span : proofWords(target.text, target.kind == ProofKind::HeaderFooter)) {
            if (span.start < m_offset || (draftActive() && (span.start < m_draftStart || span.start + span.length > m_draftEnd))) continue;
            const QString word = target.text.mid(span.start, span.length);
            if (skipped(word) || !m_speller->isMisspelled(word)) continue;
            m_word = word;
            m_offset = span.start;
            m_length = span.length;
            if (!draftActive()) {
                m_host->setActiveSheet(target.sheet);
                if (target.cell.isValid() && m_host->grid()) m_host->grid()->setCursorCell(target.cell);
            }
            notify();
            return;
        }
        ++m_index;
        m_offset = 0;
    }
    m_host->showStatusMessage(tr("Spell check complete."));
    notify();
}
void CalcSpelling::begin(const QString &scope)
{
    finish();
    auto *doc = m_host->spreadsheetDocument();
    const auto areas = m_host->grid() ? m_host->grid()->selectionAreas() : QList<CellRange>{};
    const bool selected = areas.size() > 1 || (!areas.isEmpty() && areas.first().cellCount() > 1);
    m_scope = scope == QLatin1String("auto") ? (selected ? QStringLiteral("selection") : doc->isGrouped() ? QStringLiteral("group") : QStringLiteral("sheet")) : scope;
    QList<qint32> sheets;
    if (m_scope == QLatin1String("workbook")) for (int s = 0; s < doc->workbook()->sheetCount(); ++s) sheets.append(s);
    else if (m_scope == QLatin1String("group") || (m_scope == QLatin1String("selection") && doc->isGrouped())) sheets = doc->groupedSheets();
    else sheets.append(doc->activeSheet());
    m_texts = collectProofTexts(*doc->workbook(), sheets, areas, m_scope == QLatin1String("selection"));
    m_index = m_offset = 0;
    m_running = true;
    m_ignored.clear();
    m_error.clear();
    advance();
    if (hasIssue() || !m_error.isEmpty()) emit dialogRequested();
}
void CalcSpelling::beginDraft(const QString &text, int from, int to, const QString &source)
{
    finish();
    m_scope = QStringLiteral("draft");
    m_draftSource = source;
    m_draftStart = qBound(0, qMin(from, to), int(text.size()));
    m_draftEnd = qBound(0, qMax(from, to), int(text.size()));
    if (m_draftStart == m_draftEnd) { m_draftStart = 0; m_draftEnd = int(text.size()); }
    m_texts = {{ProofKind::Draft, 0, {}, {}, -1, {}, text, tr("Editor selection")}};
    m_index = m_offset = 0;
    m_running = true;
    m_error.clear();
    m_ignored.clear();
    if (text.startsWith(QLatin1Char('=')) && from == to) {
        m_running = false;
        m_error = tr("Select the words in the formula that you want to check.");
        notify();
    } else advance();
    if (hasIssue() || !m_error.isEmpty()) emit dialogRequested(); else finish();
}
void CalcSpelling::finish()
{
    const QString source = m_draftSource;
    m_draftSource.clear();
    m_running = false;
    m_word.clear();
    m_history.clear();
    notify();
    if (!source.isEmpty()) emit draftFinished(source);
}
void CalcSpelling::setLanguage(const QString &code)
{
    if (!m_speller->availableLanguages().contains(code)) { m_error = tr("This spelling dictionary is not installed."); notify(); return; }
    m_speller->setLanguage(code);
    m_speller->setAttribute(Sonnet::Speller::CheckUppercase, true);
    m_speller->setAttribute(Sonnet::Speller::AutoDetectLanguage, false);
    QSettings settings;
    settings.setValue(QStringLiteral("calc/proofing/language"), code);
    const auto words = settings.value(QStringLiteral("calc/proofing/words/") + code).toStringList();
    m_personal = QSet<QString>(words.cbegin(), words.cend());
    m_index = m_offset = 0;
    m_ignored.clear();
    if (m_running) m_error.clear();
    advance();
}
void CalcSpelling::setOptions(bool ignoreUppercase, bool ignoreNumbers)
{
    m_ignoreUppercase = ignoreUppercase;
    m_ignoreNumbers = ignoreNumbers;
    QSettings settings;
    settings.setValue(QStringLiteral("calc/proofing/ignoreUppercase"), ignoreUppercase);
    settings.setValue(QStringLiteral("calc/proofing/ignoreNumbers"), ignoreNumbers);
    m_index = m_offset = 0;
    if (m_running) m_error.clear();
    advance();
}
void CalcSpelling::ignore(bool all)
{
    if (!hasIssue()) return;
    if (all) m_ignored.insert(m_word.toCaseFolded());
    m_offset += m_length;
    m_error.clear();
    advance();
}
void CalcSpelling::addWord()
{
    if (!hasIssue()) return;
    // Keep Calc's language-scoped additions in its user settings. Some Sonnet
    // backends hard-code ~/.hunspell_<lang>; calling addToPersonal there would
    // escape the application's/test's XDG configuration boundary.
    QSettings settings;
    const QString key = QStringLiteral("calc/proofing/words/") + m_speller->language();
    auto words = settings.value(key).toStringList();
    words.append(m_word.toCaseFolded());
    words.removeDuplicates();
    words.sort();
    settings.setValue(key, words);
    settings.sync();
    if (settings.status() != QSettings::NoError) { m_error = tr("The dictionary could not save this word."); notify(); return; }
    m_personal.insert(m_word.toCaseFolded());
    ignore(true);
}
QString CalcSpelling::runCommand(const QString &id, const QString &replacement)
{
    if (id != QLatin1String(ActionId::kCalcSpellIgnoreOnce) && id != QLatin1String(ActionId::kCalcSpellIgnoreAll)
        && id != QLatin1String(ActionId::kCalcSpellAddWord) && id != QLatin1String(ActionId::kCalcSpellChange)
        && id != QLatin1String(ActionId::kCalcSpellChangeAll) && id != QLatin1String(ActionId::kCalcSpellUndo) && id != QLatin1String(ActionId::kCalcSpellRestart)) return tr("Unknown spelling command.");
    const auto *entry = m_host->actions()->entry(id);
    if (!entry || !entry->isEnabled()) {
        if (m_error.isEmpty()) m_error = tr("This spelling command is not available.");
        notify();
        return m_error;
    }
    m_proposed = replacement;
    m_error.clear();
    m_host->actions()->trigger(id);
    return m_error;
}
void CalcSpelling::createActions(Quick::ActionModel *model)
{
    const auto add = [&](const char *id, const QString &label, const std::function<void()> &run) {
        auto *entry = model->add(QString::fromLatin1(id), label, {}, QStringLiteral("spell-check"));
        connect(entry, &Quick::ActionEntry::triggered, this, run);
        return entry;
    };
    add(ActionId::kCalcSpelling, tr("&Spelling…"), [this] { emit beginRequested(); })->setShortcut(QKeySequence(Qt::Key_F7));
    add(ActionId::kCalcSpellIgnoreOnce, tr("Ignore Once"), [this] { ignore(false); });
    add(ActionId::kCalcSpellIgnoreAll, tr("Ignore All"), [this] { ignore(true); });
    add(ActionId::kCalcSpellAddWord, tr("Add to Dictionary"), [this] { addWord(); });
    add(ActionId::kCalcSpellChange, tr("Change"), [this] { change(false); });
    add(ActionId::kCalcSpellChangeAll, tr("Change All"), [this] { change(true); });
    add(ActionId::kCalcSpellUndo, tr("Undo Last"), [this] { undoLast(); });
    add(ActionId::kCalcSpellRestart, tr("Restart Spelling"), [this] { const QString scope = m_scope; begin(scope); });
    notify();
}
void CalcSpelling::insertMenus(Quick::MenuTree *tree)
{
    tree->appendTo(QStringLiteral("calcReviewMenu"), Quick::MenuNode::separator());
    tree->appendTo(QStringLiteral("calcReviewMenu"), Quick::MenuNode::action(QString::fromLatin1(ActionId::kCalcSpelling)));
}
} // namespace QindaOffice::Apps::QindaCalc
