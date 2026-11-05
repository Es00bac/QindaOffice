// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_spelling.h"
#include "calc_host.h"
#include "calc_options.h"
#include "standard_actions.h"
#include <sonnet/speller.h>
#include <QScopedValueRollback>
#include <QUndoStack>
#include <algorithm>

namespace QindaOffice::Apps::QindaCalc {
namespace ActionId = Quick::ActionId;
using namespace QindaOffice::Calc;
CalcSpelling::CalcSpelling(CalcHost *host) : QObject(host), m_host(host), m_speller(std::make_unique<Sonnet::Speller>())
{
    reloadOptions(false);
    connect(&CalcOptions::instance(), &CalcOptions::changed, this, [this] { if (!m_changingOptions) reloadOptions(); });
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
bool CalcSpelling::canUndoSpelling() const
{
    if (m_history.isEmpty()) return false;
    if (m_draftSource == u"shape") {
        const auto *shapes = m_host->shapeTools();
        return shapes->textEditing() && shapes->current() == m_draftShape
            && shapes->textUndoDepth() == m_history.last().shapeUndoDepth
            && shapes->textStyle().value(QStringLiteral("text")).toString() == m_texts.first().text;
    }
    return draftActive() || m_history.last().undoIndex == m_host->spreadsheetDocument()->undoStack()->index();
}
QVariantMap CalcSpelling::state() const
{
    QVariantMap out{{QStringLiteral("word"), m_word}, {QStringLiteral("error"), m_error},
        {QStringLiteral("language"), m_speller->language()}, {QStringLiteral("scope"), m_scope},
        {QStringLiteral("ignoreUppercase"), m_ignoreUppercase}, {QStringLiteral("ignoreNumbers"), m_ignoreNumbers},
        {QStringLiteral("repeated"), m_repeatedIssue}, {QStringLiteral("ignoreAddresses"), m_ignoreAddresses},
        {QStringLiteral("hasIssue"), hasIssue()}, {QStringLiteral("finished"), m_running && !hasIssue() && m_error.isEmpty()},
        {QStringLiteral("draft"), draftActive()}};
    out.insert(QStringLiteral("canUndo"), canUndoSpelling());
    if (hasIssue()) {
        const auto &target = m_texts.at(m_index);
        out.insert(QStringLiteral("location"), target.label);
        out.insert(QStringLiteral("context"), proofVisibleText(target));
        out.insert(QStringLiteral("from"), m_offset);
        out.insert(QStringLiteral("to"), m_offset + m_length);
        out.insert(QStringLiteral("suggestions"), m_repeatedIssue ? QStringList{} : m_speller->suggest(m_word));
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
    m_host->actions()->setEnabled(QString::fromLatin1(ActionId::kCalcSpellAddWord), issue && !m_repeatedIssue);
    m_host->actions()->setEnabled(QString::fromLatin1(ActionId::kCalcSpellAutoCorrect), issue && !m_repeatedIssue);
    const bool undo = canUndoSpelling();
    m_host->actions()->setEnabled(QString::fromLatin1(ActionId::kCalcSpellUndo), undo);
    m_host->actions()->setEnabled(QString::fromLatin1(ActionId::kCalcSpellRestart), !draftActive());
    emit changed();
}
void CalcSpelling::advance()
{
    m_word.clear(); m_repeatedIssue = false;
    m_length = 0;
    if (!m_running) { notify(); return; }
    if (!m_speller->isValid()) {
        m_error = tr("No dictionary is available for this language. Choose an installed dictionary, or install one through Portage.");
        notify();
        return;
    }
    while (m_index < m_texts.size()) {
        const auto &target = m_texts.at(m_index);
        QSet<int> repeated;
        if (m_repeatedWords) for (const auto &span : proofRepeatedWords(target.text, target.kind == ProofKind::HeaderFooter, m_ignoreAddresses)) repeated.insert(span.start);
        for (const auto &span : proofWords(target.text, target.kind == ProofKind::HeaderFooter, m_ignoreAddresses)) {
            if (span.start < m_offset || (draftActive() && (span.start < m_draftStart || span.start + span.length > m_draftEnd))) continue;
            const QString word = target.text.mid(span.start, span.length);
            if (skipped(word) || (!repeated.contains(span.start) && !m_speller->isMisspelled(word))) continue;
            m_repeatedIssue = repeated.contains(span.start);
            m_word = word;
            m_offset = span.start;
            m_length = span.length;
            if (!draftActive()) {
                m_host->setActiveSheet(target.sheet);
                if (target.cell.isValid() && m_host->grid()) m_host->grid()->setCursorCell(target.cell);
                if (target.kind == ProofKind::Shape && m_host->grid()) m_host->grid()->selectShape(QUuid(target.id));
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
    m_draftShape = source == u"shape" ? m_host->shapeTools()->current() : QUuid{};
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
    m_draftSource.clear(); m_draftShape = {};
    m_running = false;
    m_word.clear();
    m_history.clear();
    notify();
    if (!source.isEmpty()) emit draftFinished(source);
}
void CalcSpelling::reloadOptions(bool restart)
{
    const auto values = CalcOptions::instance().snapshot(); QVariantMap relevant;
    for (const auto &key : {QStringLiteral("proofLanguage"), QStringLiteral("proofUppercase"), QStringLiteral("proofNumbers"),
                           QStringLiteral("proofAddresses"), QStringLiteral("proofRepeated"), QStringLiteral("personalWords")})
        relevant.insert(key, values.value(key));
    if (relevant == m_proofOptions) return;
    m_proofOptions = relevant;
    const auto language = relevant.value(QStringLiteral("proofLanguage")).toString();
    if (m_speller->availableLanguages().contains(language)) m_speller->setLanguage(language);
    m_speller->setAttribute(Sonnet::Speller::CheckUppercase, true);
    m_speller->setAttribute(Sonnet::Speller::AutoDetectLanguage, false);
    const auto words = relevant.value(QStringLiteral("personalWords")).toMap().value(m_speller->language()).toStringList();
    m_personal = QSet<QString>(words.cbegin(), words.cend());
    m_ignoreUppercase = relevant.value(QStringLiteral("proofUppercase")).toBool();
    m_ignoreNumbers = relevant.value(QStringLiteral("proofNumbers")).toBool();
    m_ignoreAddresses = relevant.value(QStringLiteral("proofAddresses")).toBool();
    m_repeatedWords = relevant.value(QStringLiteral("proofRepeated")).toBool();
    if (restart && m_running) { m_index = m_offset = 0; m_ignored.clear(); m_history.clear(); m_error.clear(); advance(); }
    else emit changed();
}
void CalcSpelling::setLanguage(const QString &code)
{
    if (!m_speller->availableLanguages().contains(code)) { m_error = tr("This spelling dictionary is not installed."); notify(); return; }
    const auto error = CalcOptions::instance().apply({{QStringLiteral("proofLanguage"), code}});
    if (!error.isEmpty()) { m_error = error; notify(); }
}
void CalcSpelling::setOptions(bool ignoreUppercase, bool ignoreNumbers)
{
    const auto error = CalcOptions::instance().apply({{QStringLiteral("proofUppercase"), ignoreUppercase}, {QStringLiteral("proofNumbers"), ignoreNumbers}});
    if (!error.isEmpty()) { m_error = error; notify(); }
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
    if (!hasIssue() || m_repeatedIssue) return;
    auto dictionaries = CalcOptions::instance().snapshot().value(QStringLiteral("personalWords")).toMap();
    auto words = dictionaries.value(m_speller->language()).toStringList(); words.append(m_word.toCaseFolded());
    dictionaries[m_speller->language()] = words;
    QString error;
    { QScopedValueRollback guard(m_changingOptions, true); error = CalcOptions::instance().apply({{QStringLiteral("personalWords"), dictionaries}}); }
    if (!error.isEmpty()) { m_error = error; notify(); return; }
    reloadOptions(false); ignore(true);
}
void CalcSpelling::addAutoCorrect()
{
    if (!hasIssue() || m_repeatedIssue || m_proposed.isEmpty()) { m_error = tr("Enter the correction to remember."); notify(); return; }
    auto entries = CalcOptions::instance().snapshot().value(QStringLiteral("replacements")).toList();
    entries.removeIf([&](const QVariant &entry) { return entry.toMap().value(QStringLiteral("from")).toString().compare(m_word, Qt::CaseInsensitive) == 0; });
    entries.append(QVariantMap{{QStringLiteral("from"), m_word.toLower()}, {QStringLiteral("to"), m_proposed}});
    const auto error = CalcOptions::instance().apply({{QStringLiteral("replacements"), entries}, {QStringLiteral("autoReplace"), true}});
    if (!error.isEmpty()) { m_error = error; notify(); return; }
    change(false);
}
QString CalcSpelling::runCommand(const QString &id, const QString &replacement)
{
    if (id != QLatin1String(ActionId::kCalcSpellIgnoreOnce) && id != QLatin1String(ActionId::kCalcSpellIgnoreAll)
        && id != QLatin1String(ActionId::kCalcSpellAddWord) && id != QLatin1String(ActionId::kCalcSpellChange)
        && id != QLatin1String(ActionId::kCalcSpellAutoCorrect) && id != QLatin1String(ActionId::kCalcSpellChangeAll) && id != QLatin1String(ActionId::kCalcSpellUndo) && id != QLatin1String(ActionId::kCalcSpellRestart)) return tr("Unknown spelling command.");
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
    add(ActionId::kCalcSpellAutoCorrect, tr("AutoCorrect"), [this] { addAutoCorrect(); });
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
