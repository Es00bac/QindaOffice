// SPDX-License-Identifier: GPL-3.0-or-later
// Calculation (calc_formulas.h, M104, D-121): the mode and its commands, the
// formula options (iteration, precision as displayed, recalculation before
// save), the circular-reference warning, what the document's changes touch
// here, and the range-picking session.

#include "calc_formulas.h"

#include "calc_host.h"
#include "spreadsheet_item.h"

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;

bool CalcFormulas::calculationPending() const
{
    return m_host->spreadsheetDocument()->workbook()->needsCalculation();
}

int CalcFormulas::calcMode() const
{
    return int(m_host->spreadsheetDocument()->workbook()->calcSettings().mode);
}

void CalcFormulas::setMode(CalcSettings::Mode mode)
{
    m_host->spreadsheetDocument()->editWorkbook(
        [mode](Workbook &book) {
            CalcSettings settings = book.calcSettings();
            if (settings.mode == mode) {
                return false;
            }
            settings.mode = mode;
            book.setCalcSettings(settings);
            return true;
        },
        tr("Calculation Options"));
    m_host->refreshGrid();
}

QVariantMap CalcFormulas::calcOptionsState() const
{
    const CalcSettings settings = m_host->spreadsheetDocument()->workbook()->calcSettings();
    return {{QStringLiteral("mode"), int(settings.mode)},
            {QStringLiteral("calcOnSave"), settings.calcOnSave},
            {QStringLiteral("iterate"), settings.iterate},
            {QStringLiteral("iterateCount"), settings.iterateCount},
            {QStringLiteral("iterateDelta"), settings.iterateDelta},
            {QStringLiteral("precisionAsDisplayed"), !settings.fullPrecision}};
}

QString CalcFormulas::applyCalcOptions(const QVariantMap &state)
{
    CalcSettings settings = m_host->spreadsheetDocument()->workbook()->calcSettings();
    const int count = state.value(QStringLiteral("iterateCount"), settings.iterateCount).toInt();
    const double delta = state.value(QStringLiteral("iterateDelta"), settings.iterateDelta).toDouble();
    if (count < 1 || count > 32767) {
        return tr("Maximum Iterations must be a whole number from 1 to 32767.");
    }
    if (!(delta >= 0)) {
        return tr("Maximum Change must be a number that is not negative.");
    }
    const int mode = state.value(QStringLiteral("mode"), int(settings.mode)).toInt();
    settings.mode = mode == 2 ? CalcSettings::Mode::Manual : (mode == 1 ? CalcSettings::Mode::AutomaticExceptTables : CalcSettings::Mode::Automatic);
    settings.calcOnSave = state.value(QStringLiteral("calcOnSave"), settings.calcOnSave).toBool();
    settings.iterate = state.value(QStringLiteral("iterate"), settings.iterate).toBool();
    settings.iterateCount = count;
    settings.iterateDelta = delta;
    const bool precision = state.value(QStringLiteral("precisionAsDisplayed"), !settings.fullPrecision).toBool();
    const bool precisionChanged = precision == settings.fullPrecision; // fullPrecision is its inverse
    m_host->spreadsheetDocument()->editWorkbook(
        [&](Workbook &book) {
            const CalcSettings before = book.calcSettings();
            // The precision switch rounds the constants (and leaves fullPrecision as it sets it).
            CalcSettings next = settings;
            next.fullPrecision = before.fullPrecision;
            book.setCalcSettings(next);
            if (precisionChanged) {
                book.setPrecisionAsDisplayed(precision);
            }
            if (before.iterate != next.iterate || before.iterateCount != next.iterateCount || before.iterateDelta != next.iterateDelta) {
                book.recalcAll(); // what a cycle becomes depends on them
            }
            return !(book.calcSettings() == before) || precisionChanged;
        },
        tr("Calculation Options"));
    m_host->refreshGrid();
    return {};
}

void CalcFormulas::afterContentChanged()
{
    refreshArrows();
    emit watchesChanged();
    emit namesChanged();
    emit calculationChanged();
    const Workbook *book = m_host->spreadsheetDocument()->workbook();
    // Excel's warning, once per workbook session, when a cycle appears while
    // iterative calculation is off.
    if (!m_circularWarned && !book->calcSettings().iterate && !book->circularReferences().isEmpty()) {
        m_circularWarned = true;
        emit circularWarningRequested();
    }
    m_host->updateSelectionStatus();
    m_host->syncFromCursor();
}

void CalcFormulas::resetSession()
{
    m_traces.clear();
    m_eval.reset();
    m_errors.clear();
    m_errorIndex = 0;
    // The warning for a cycle the file brought was shown while it loaded.
    m_circularWarned = !m_host->spreadsheetDocument()->workbook()->circularReferences().isEmpty();
    refreshArrows();
    emit calculationChanged();
    emit watchesChanged();
    emit namesChanged();
}

void CalcFormulas::beginPick(const QString &label, bool absolute)
{
    const SpreadsheetDocument *document = m_host->spreadsheetDocument();
    m_picking = true;
    m_pickLabel = label;
    m_pickAbsolute = absolute;
    m_pickSheet = document->activeSheet();
    m_pickCell = m_grid != nullptr ? m_grid->cursorCell() : CellAddr{0, 0};
    RangeRef ref;
    ref.range = m_grid != nullptr ? m_grid->selectionRange() : CellRange{m_pickCell, m_pickCell};
    ref.absRow0 = ref.absCol0 = ref.absRow1 = ref.absCol1 = absolute;
    if (absolute) {
        ref.sheet = quotedSheetName(m_host->spreadsheetDocument()->workbook()->sheetName(m_pickSheet));
    }
    m_pickText = rangeRefText(ref);
    emit pickChanged();
}

QString CalcFormulas::endPick()
{
    const QString text = m_pickText;
    m_picking = false;
    // Back to the sheet the dialog came from, as Excel returns you to the formula's sheet.
    if (m_host->spreadsheetDocument()->activeSheet() != m_pickSheet) {
        goToCell(m_pickSheet, m_pickCell);
    }
    emit pickChanged();
    return text;
}

} // namespace QindaOffice::Apps::QindaCalc
