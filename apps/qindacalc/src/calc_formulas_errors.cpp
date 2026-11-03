// SPDX-License-Identifier: GPL-3.0-or-later
// Error Checking (calc_formulas.h, M104, D-121): the walk through the active
// sheet's errors — what the green indicators say, the dialog's Previous /
// Next, Help, Show Calculation Steps, Ignore Error, Edit in Formula Bar and
// the fix each rule offers — and the Error Checking Rules options. The rules
// are calc_engine's error_check.h; Ignore Error is the sheet's
// <ignoredErrors>.

#include "calc_formulas.h"

#include "calc_host.h"
#include "spreadsheet_item.h"

#include <QRegularExpression>

#include <algorithm>

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;

namespace {

bool isFormulaAt(const Workbook &book, qint32 sheet, qint32 row, qint32 col)
{
    if (row < 0 || col < 0) {
        return false;
    }
    const Cell *cell = book.sheetAt(sheet).cellAt({row, col});
    return cell != nullptr && cell->ast != nullptr;
}

QVariantMap fix(const QString &id, const QString &label)
{
    return {{QStringLiteral("id"), id}, {QStringLiteral("label"), label}};
}

} // namespace

QVariantMap CalcFormulas::errorState() const
{
    if (m_errorIndex < 0 || m_errorIndex >= m_errors.size()) {
        return {{QStringLiteral("found"), false}, {QStringLiteral("complete"), true}, {QStringLiteral("count"), int(m_errors.size())}};
    }
    const Workbook *book = m_host->spreadsheetDocument()->workbook();
    const CellError &error = m_errors.at(m_errorIndex);
    const Value shown = book->cellValue(error.sheet, error.cell.row, error.cell.col);
    const Cell *cell = book->sheetAt(error.sheet).cellAt(error.cell);
    QVariantList fixes;
    switch (error.rule) {
    case ErrorRule::NumberAsText:
        fixes.append(fix(QStringLiteral("convert"), tr("Convert to Number")));
        break;
    case ErrorRule::TwoDigitYear: {
        const QString year = QRegularExpression(QStringLiteral("(\\d{2})\\s*$")).match(toText(shown)).captured(1);
        fixes.append(fix(QStringLiteral("to19"), tr("Convert XX to 19XX").replace(QStringLiteral("XX"), year)));
        fixes.append(fix(QStringLiteral("to20"), tr("Convert XX to 20XX").replace(QStringLiteral("XX"), year)));
        break;
    }
    case ErrorRule::InconsistentFormula: {
        const CellAddr at = error.cell;
        if (isFormulaAt(*book, error.sheet, at.row - 1, at.col)) {
            fixes.append(fix(QStringLiteral("copyAbove"), tr("Copy Formula from Above")));
        }
        if (isFormulaAt(*book, error.sheet, at.row, at.col - 1)) {
            fixes.append(fix(QStringLiteral("copyLeft"), tr("Copy Formula from Left")));
        }
        if (isFormulaAt(*book, error.sheet, at.row, at.col + 1)) {
            fixes.append(fix(QStringLiteral("copyRight"), tr("Copy Formula from Right")));
        }
        if (isFormulaAt(*book, error.sheet, at.row + 1, at.col)) {
            fixes.append(fix(QStringLiteral("copyBelow"), tr("Copy Formula from Below")));
        }
        break;
    }
    case ErrorRule::FormulaRange:
        fixes.append(fix(QStringLiteral("include"), tr("Update Formula to Include Cells")));
        break;
    case ErrorRule::UnlockedFormula:
        fixes.append(fix(QStringLiteral("lock"), tr("Lock Cell")));
        break;
    case ErrorRule::CalculatedColumn:
        fixes.append(fix(QStringLiteral("restore"), tr("Restore to Calculated Column Formula")));
        break;
    default:
        break;
    }
    const SpreadsheetDocument *document = m_host->spreadsheetDocument();
    return {{QStringLiteral("found"), true},
            {QStringLiteral("complete"), false},
            {QStringLiteral("index"), m_errorIndex},
            {QStringLiteral("count"), int(m_errors.size())},
            {QStringLiteral("cell"), addrText(error.cell, false, false)},
            {QStringLiteral("rule"), int(error.rule)},
            {QStringLiteral("ruleName"), errorRuleName(error.rule)},
            {QStringLiteral("title"), errorTitle(error.rule, shown)},
            {QStringLiteral("message"), errorMessage(error.rule, shown)},
            {QStringLiteral("help"), errorHelp(error.rule, shown)},
            {QStringLiteral("formula"), error.sheet == document->activeSheet() ? document->inputTextAt(error.cell) : QString()},
            {QStringLiteral("fixes"), fixes},
            {QStringLiteral("canShowSteps"), cell != nullptr && cell->ast != nullptr}};
}

void CalcFormulas::recheckErrors(bool keepIndex)
{
    const int keep = m_errorIndex;
    m_errors = checkSheet(*m_host->spreadsheetDocument()->workbook(), m_errorSheet, m_errorOptions);
    m_errorIndex = keepIndex ? qMin(keep, int(m_errors.size())) : 0;
}

QVariantMap CalcFormulas::errorCheckBegin()
{
    m_errorSheet = m_host->spreadsheetDocument()->activeSheet();
    recheckErrors(false);
    // Start at the first error at or after the active cell, as the dialog opens on what you are looking at.
    const CellKey here = cursorKey();
    for (int i = 0; i < m_errors.size(); ++i) {
        const CellAddr at = m_errors.at(i).cell;
        if (at.row > here.row() || (at.row == here.row() && at.col >= here.col())) {
            m_errorIndex = i;
            break;
        }
    }
    if (m_errorIndex < m_errors.size()) {
        goToCell(m_errorSheet, m_errors.at(m_errorIndex).cell);
    }
    return errorState();
}

QVariantMap CalcFormulas::errorCheckNext()
{
    if (m_errorIndex < m_errors.size()) {
        ++m_errorIndex;
    }
    if (m_errorIndex < m_errors.size()) {
        goToCell(m_errorSheet, m_errors.at(m_errorIndex).cell);
    }
    return errorState();
}

QVariantMap CalcFormulas::errorCheckPrevious()
{
    if (m_errorIndex > 0) {
        --m_errorIndex;
    }
    if (m_errorIndex < m_errors.size()) {
        goToCell(m_errorSheet, m_errors.at(m_errorIndex).cell);
    }
    return errorState();
}

QVariantMap CalcFormulas::errorCheckIgnore()
{
    if (m_errorIndex < 0 || m_errorIndex >= m_errors.size()) {
        return errorState();
    }
    const CellError error = m_errors.at(m_errorIndex);
    const quint16 bit = quint16(1u << int(error.rule));
    m_host->spreadsheetDocument()->editWorkbook(
        [&](Workbook &book) {
            Sheet &sheet = book.sheetAt(error.sheet);
            QList<IgnoredError> list = sheet.ignoredErrors();
            const CellRange cell{error.cell, error.cell};
            const auto same = std::find_if(list.begin(), list.end(), [bit](const IgnoredError &entry) { return entry.rules == bit; });
            if (same != list.end()) {
                same->ranges.append(cell);
            } else {
                list.append({{cell}, bit});
            }
            sheet.setIgnoredErrors(list);
            return true;
        },
        tr("Ignore Error"));
    recheckErrors(true);
    if (m_errorIndex < m_errors.size()) {
        goToCell(m_errorSheet, m_errors.at(m_errorIndex).cell);
    }
    m_host->refreshGrid();
    return errorState();
}

QVariantMap CalcFormulas::errorCheckFix(const QString &which)
{
    if (m_errorIndex < 0 || m_errorIndex >= m_errors.size()) {
        return errorState();
    }
    const CellError error = m_errors.at(m_errorIndex);
    const Workbook &book = *m_host->spreadsheetDocument()->workbook();
    QString input;
    if (which == QLatin1String("convert")) {
        input = convertToNumberInput(book, error.sheet, error.cell);
    } else if (which == QLatin1String("to19") || which == QLatin1String("to20")) {
        input = convertTwoDigitYearInput(book, error.sheet, error.cell, which == QLatin1String("to19") ? 19 : 20);
    } else if (which == QLatin1String("copyAbove")) {
        input = copyFormulaInput(book, error.sheet, error.cell, -1, 0);
    } else if (which == QLatin1String("copyLeft")) {
        input = copyFormulaInput(book, error.sheet, error.cell, 0, -1);
    } else if (which == QLatin1String("copyRight")) {
        input = copyFormulaInput(book, error.sheet, error.cell, 0, 1);
    } else if (which == QLatin1String("copyBelow")) {
        input = copyFormulaInput(book, error.sheet, error.cell, 1, 0);
    } else if (which == QLatin1String("include")) {
        input = includeAdjacentCellsInput(book, error.sheet, error.cell);
    } else if (which == QLatin1String("restore")) {
        input = calculatedColumnInput(book, error.sheet, error.cell);
    } else if (which == QLatin1String("lock")) {
        StylePatch patch;
        patch.locked = true;
        m_host->spreadsheetDocument()->restyleRange({error.cell, error.cell}, patch, tr("Lock Cell"));
    }
    if (!input.isEmpty()) {
        m_host->spreadsheetDocument()->applyInput(error.cell, input);
    }
    recheckErrors(true);
    if (m_errorIndex < m_errors.size()) {
        goToCell(m_errorSheet, m_errors.at(m_errorIndex).cell);
    }
    m_host->refreshGrid();
    return errorState();
}

void CalcFormulas::errorCheckEditInFormulaBar()
{
    if (m_errorIndex >= 0 && m_errorIndex < m_errors.size()) {
        goToCell(m_errorSheet, m_errors.at(m_errorIndex).cell);
    }
    emit focusFormulaBarRequested();
}

void CalcFormulas::errorCheckShowSteps()
{
    if (m_errorIndex >= 0 && m_errorIndex < m_errors.size()) {
        goToCell(m_errorSheet, m_errors.at(m_errorIndex).cell);
    }
    emit evaluateFormulaRequested();
}

QVariantList CalcFormulas::errorsAtCursor() const
{
    const Workbook *book = m_host->spreadsheetDocument()->workbook();
    const CellKey key = cursorKey();
    const Value shown = book->cellValue(key.sheet(), key.row(), key.col());
    QVariantList out;
    for (const ErrorRule rule : errorsAt(*book, key.sheet(), {key.row(), key.col()}, m_errorOptions)) {
        out.append(QVariantMap{{QStringLiteral("title"), errorTitle(rule, shown)}, {QStringLiteral("message"), errorMessage(rule, shown)}});
    }
    return out;
}

QVariantMap CalcFormulas::errorOptionsState() const
{
    QVariantList rules;
    for (int i = 0; i < kErrorRuleCount; ++i) {
        rules.append(QVariantMap{{QStringLiteral("rule"), i}, {QStringLiteral("name"), errorRuleName(ErrorRule(i))},
                                 {QStringLiteral("on"), m_errorOptions.isOn(ErrorRule(i))}});
    }
    qsizetype ignored = 0;
    const Workbook *book = m_host->spreadsheetDocument()->workbook();
    for (qint32 s = 0; s < book->sheetCount(); ++s) {
        ignored += book->sheetAt(s).ignoredErrors().size();
    }
    return {{QStringLiteral("background"), m_errorOptions.background}, {QStringLiteral("rules"), rules}, {QStringLiteral("ignored"), int(ignored)}};
}

void CalcFormulas::applyErrorOptions(const QVariantMap &state, bool resetIgnored)
{
    ErrorCheckOptions options = m_errorOptions;
    options.background = state.value(QStringLiteral("background"), true).toBool();
    for (const QVariant &entry : state.value(QStringLiteral("rules")).toList()) {
        const QVariantMap rule = entry.toMap();
        const int index = rule.value(QStringLiteral("rule")).toInt();
        if (index >= 0 && index < kErrorRuleCount) {
            options.set(ErrorRule(index), rule.value(QStringLiteral("on")).toBool());
        }
    }
    m_errorOptions = options;
    if (resetIgnored) {
        m_host->spreadsheetDocument()->editWorkbook(
            [](Workbook &book) {
                bool any = false;
                for (qint32 s = 0; s < book.sheetCount(); ++s) {
                    any = any || !book.sheetAt(s).ignoredErrors().isEmpty();
                    book.sheetAt(s).setIgnoredErrors({});
                }
                return any;
            },
            tr("Reset Ignored Errors"));
    }
    if (m_grid != nullptr) {
        m_grid->setErrorChecking(m_errorOptions);
    }
    m_host->refreshGrid();
}

} // namespace QindaOffice::Apps::QindaCalc
