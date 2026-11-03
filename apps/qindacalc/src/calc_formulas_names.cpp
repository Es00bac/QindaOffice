// SPDX-License-Identifier: GPL-3.0-or-later
// Defined Names (calc_formulas.h, M104, D-121): Name Manager's rows, New /
// Edit / Delete Name, Create from Selection, Paste Names / Use in Formula and
// Paste List. The rules and the edits are calc_engine's defined_names.h; each
// change here is one undo step through the document.

#include "calc_formulas.h"

#include "calc_host.h"
#include "spreadsheet_item.h"

#include "defined_names.h"

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;

namespace {

QVariantMap mapOf(const NameEntry &entry)
{
    return {{QStringLiteral("name"), entry.name},         {QStringLiteral("scope"), entry.scope},
            {QStringLiteral("scopeName"), entry.scopeName}, {QStringLiteral("refersTo"), entry.refersTo},
            {QStringLiteral("value"), entry.value},       {QStringLiteral("comment"), entry.comment},
            {QStringLiteral("isTable"), entry.isTable},   {QStringLiteral("hasError"), entry.hasError}};
}

NameEntry entryOf(const QVariantMap &map)
{
    NameEntry entry;
    entry.name = map.value(QStringLiteral("name")).toString().trimmed();
    entry.scope = map.value(QStringLiteral("scope"), -1).toInt();
    entry.refersTo = map.value(QStringLiteral("refersTo")).toString();
    entry.comment = map.value(QStringLiteral("comment")).toString();
    return entry;
}

} // namespace

QVariantList CalcFormulas::nameEntries() const
{
    const SpreadsheetDocument *document = m_host->spreadsheetDocument();
    const CellKey key = cursorKey();
    QVariantList out;
    for (const NameEntry &entry : listNames(*document->workbook(), document->activeSheet(), {key.row(), key.col()})) {
        out.append(mapOf(entry));
    }
    return out;
}

QVariantList CalcFormulas::nameChoices() const
{
    const SpreadsheetDocument *document = m_host->spreadsheetDocument();
    const CellKey key = cursorKey();
    QVariantList out;
    for (const NameEntry &entry : listNames(*document->workbook(), document->activeSheet(), {key.row(), key.col()})) {
        if (!entry.isTable && (entry.scope < 0 || entry.scope == document->activeSheet())) {
            out.append(QVariantMap{{QStringLiteral("name"), entry.name}, {QStringLiteral("refersTo"), entry.refersTo}});
        }
    }
    return out;
}

QVariantMap CalcFormulas::newNameState() const
{
    const Workbook *book = m_host->spreadsheetDocument()->workbook();
    const qint32 active = m_host->spreadsheetDocument()->activeSheet();
    QVariantList scopes{QVariantMap{{QStringLiteral("label"), tr("Workbook")}, {QStringLiteral("index"), -1}}};
    for (qint32 s = 0; s < book->sheetCount(); ++s) {
        if (!book->sheetAt(s).isHidden() && !book->sheetAt(s).isChartSheet()) {
            scopes.append(QVariantMap{{QStringLiteral("label"), book->sheetName(s)}, {QStringLiteral("index"), s}});
        }
    }
    RangeRef ref;
    ref.sheet = quotedSheetName(book->sheetName(active));
    ref.range = m_grid != nullptr ? m_grid->selectionRange() : CellRange{{0, 0}, {0, 0}};
    ref.absRow0 = ref.absCol0 = ref.absRow1 = ref.absCol1 = true;
    return {{QStringLiteral("name"), QString()},
            {QStringLiteral("scope"), -1},
            {QStringLiteral("scopes"), scopes},
            {QStringLiteral("refersTo"), QLatin1Char('=') + rangeRefText(ref)},
            {QStringLiteral("comment"), QString()}};
}

QString CalcFormulas::saveName(const QString &oldName, int oldScope, const QVariantMap &entry)
{
    const NameEntry wanted = entryOf(entry);
    const CellKey key = cursorKey();
    const CellAddr at{key.row(), key.col()};
    QString error;
    const bool adding = oldScope == -2;
    const bool done = m_host->spreadsheetDocument()->editWorkbook(
        [&](Workbook &book) {
            return adding ? addName(book, wanted, at, &error) : editName(book, oldName, oldScope, wanted, at, &error);
        },
        adding ? tr("Define Name") : tr("Edit Name"));
    if (!done) {
        return error;
    }
    emit namesChanged();
    m_host->refreshGrid();
    return {};
}

bool CalcFormulas::deleteNameEntry(const QString &name, int scope)
{
    const bool done = m_host->spreadsheetDocument()->editWorkbook(
        [&](Workbook &book) { return deleteName(book, name, scope); }, tr("Delete Name"));
    if (done) {
        emit namesChanged();
        m_host->refreshGrid();
    }
    return done;
}

QVariantMap CalcFormulas::createNamesPreview(bool top, bool left, bool bottom, bool right) const
{
    const Workbook *book = m_host->spreadsheetDocument()->workbook();
    const qint32 sheet = m_host->spreadsheetDocument()->activeSheet();
    QStringList skipped;
    const CellRange selection = m_grid != nullptr ? m_grid->selectionRange() : CellRange{};
    const QList<NameEntry> names = namesFromSelection(*book, sheet, selection, {top, left, bottom, right}, &skipped);
    QVariantList list;
    QStringList replaces;
    for (const NameEntry &entry : names) {
        list.append(QVariantMap{{QStringLiteral("name"), entry.name}, {QStringLiteral("refersTo"), entry.refersTo}});
        if (!nameProblem(*book, entry.name, -1).isEmpty() && nameProblem(*book, entry.name, -1, entry.name, -1).isEmpty()) {
            replaces.append(entry.name); // it exists in the workbook scope: this would replace it
        }
    }
    return {{QStringLiteral("names"), list}, {QStringLiteral("replaces"), replaces}, {QStringLiteral("skipped"), skipped}};
}

QString CalcFormulas::createNames(bool top, bool left, bool bottom, bool right)
{
    const qint32 sheet = m_host->spreadsheetDocument()->activeSheet();
    const CellRange selection = m_grid != nullptr ? m_grid->selectionRange() : CellRange{};
    const CellKey key = cursorKey();
    const CellAddr at{key.row(), key.col()};
    int made = 0;
    const bool done = m_host->spreadsheetDocument()->editWorkbook(
        [&](Workbook &book) {
            const QList<NameEntry> names = namesFromSelection(book, sheet, selection, {top, left, bottom, right});
            for (const NameEntry &entry : names) {
                QString error;
                const bool exists = !nameProblem(book, entry.name, -1).isEmpty()
                    && nameProblem(book, entry.name, -1, entry.name, -1).isEmpty();
                // A name that exists in this scope is replaced, as Excel's prompt answered Yes does.
                if (exists ? editName(book, entry.name, -1, entry, at, &error) : addName(book, entry, at, &error)) {
                    ++made;
                }
            }
            return made > 0;
        },
        tr("Create Names from Selection"));
    if (!done) {
        return tr("No names could be made from the selection: check the labels and the sides chosen.");
    }
    emit namesChanged();
    m_host->refreshGrid();
    return {};
}

QVariantMap CalcFormulas::pasteName(const QString &text, int caret, const QString &name) const
{
    if (text.startsWith(QLatin1Char('='))) {
        const int at = qBound(1, caret, int(text.size()));
        return {{QStringLiteral("text"), text.left(at) + name + text.mid(at)}, {QStringLiteral("caret"), at + int(name.size())}};
    }
    return {{QStringLiteral("text"), QLatin1Char('=') + name}, {QStringLiteral("caret"), int(name.size()) + 1}};
}

void CalcFormulas::pasteNameList()
{
    const qint32 sheet = m_host->spreadsheetDocument()->activeSheet();
    const CellKey key = cursorKey();
    const auto rows = pasteListRows(*m_host->spreadsheetDocument()->workbook(), sheet, {key.row(), key.col()});
    QList<QPair<CellAddr, QString>> edits;
    qint32 row = key.row();
    for (const auto &[name, refersTo] : rows) {
        edits.append({CellAddr{row, key.col()}, name});
        edits.append({CellAddr{row, key.col() + 1}, QLatin1Char('\'') + refersTo}); // text, not a formula
        ++row;
    }
    m_host->spreadsheetDocument()->applyInputs(edits, tr("Paste Name List"));
    m_host->refreshGrid();
}

QString CalcFormulas::nameTargetText(const QString &name) const
{
    const CellKey key = cursorKey();
    const auto target = nameRangeTarget(*m_host->spreadsheetDocument()->workbook(), name, key.sheet(), {key.row(), key.col()});
    return target ? rangeRefText(*target) : QString();
}

} // namespace QindaOffice::Apps::QindaCalc
