// SPDX-License-Identifier: GPL-3.0-or-later
// SpreadsheetDocument's cell edits: typed input, batches of input, clear,
// paste and restyling (split from spreadsheet_document.cpp in M66 to keep
// both files inside the line budget). Every one asks the protection guards
// first (calc_feature_ops.cpp, D-075): a locked cell of a protected sheet
// refuses the edit and the window says why.

#include "spreadsheet_document.h"

#include "calc_undo.h"
#include "calc_edit_plan.h"

#include "eval.h"
#include "sheet.h"
#include "table_edit.h"

namespace QindaOffice::Apps::QindaCalc {

void SpreadsheetDocument::applyInput(const CalcEng::CellAddr &addr, const QString &input)
{
    WorkbookEditPlan plan;
    const auto sheets = editingSheets();
    for (const auto index : sheets) {
        plan.access.append({index, {addr, addr}});
        plan.checks.append([index, addr](const CalcEng::Workbook &book) { return cellWriteRefusal(book, index, {addr, addr}); });
        plan.writes.append([index, addr, input](CalcEng::Workbook &book) {
            const auto *cell = book.sheetAt(index).cellAt(addr);
            if (cell && cell->rich && !cell->hasFormula() && CalcEng::isText(cell->value)
                && std::get<QString>(cell->value) == input) return false;
            CalcEng::setTableAwareInput(book, index, addr, input);
            return true;
        });
    }
    struct Question { QString title, message; bool warning; };
    std::optional<Question> question;
    plan.validate = [&, this] {
        for (const auto index : sheets) {
            const auto *cell = m_workbook.sheetAt(index).cellAt(addr);
            if (cell && cell->rich && !cell->hasFormula() && CalcEng::isText(cell->value)
                && std::get<QString>(cell->value) == input) continue;
            const auto *found = m_workbook.sheetAt(index).validationAt(addr);
            if (!found || !found->showError || input.isEmpty()) continue;
            const auto rule = *found; // evaluation may call a native UDF; hold no borrowed rule
            auto value = CalcEng::Workbook::inputValue(input);
            if (input.startsWith(QLatin1Char('=')) && input.size() > 1) {
                const auto parsed = CalcEng::parseFormula(input.mid(1));
                if (!parsed.error.isEmpty() || !parsed.root) value = CalcEng::Value(CalcEng::Err::Name);
                else { CalcEng::EvalContext context{&m_workbook, index, addr}; context.mode = CalcEng::ArrayMode::Dynamic; value = CalcEng::evalNode(parsed.root, context); }
            }
            if (CalcEng::validationAcceptsValue(rule, addr, value, m_workbook, index)) continue;
            if (rule.style == CalcEng::ValidationRule::Style::Stop) {
                emit inputRejected(addr, CalcEng::validationDescription(rule));
                return false;
            }
            if (!question) question = Question{rule.errorTitle,
                rule.message.isEmpty() ? tr("The value you entered is not valid: this cell takes %1.").arg(CalcEng::validationDescription(rule)) : rule.message,
                rule.style == CalcEng::ValidationRule::Style::Warning};
        }
        return true;
    };
    if (commitEditPlan(plan, tr("Set cell")) && question)
        emit inputQuestioned(addr, question->title, question->message, question->warning);
}

CalcEng::Value SpreadsheetDocument::inputValueAt(const CalcEng::CellAddr &addr, const QString &input) const
{
    if (!input.startsWith(QLatin1Char('=')) || input.size() < 2) {
        return CalcEng::Workbook::inputValue(input);
    }
    // A formula is judged by its result where it would sit.
    const CalcEng::ParseResult parsed = CalcEng::parseFormula(input.mid(1));
    if (!parsed.error.isEmpty() || !parsed.root) {
        return CalcEng::Value(CalcEng::Err::Name);
    }
    CalcEng::EvalContext ctx{&m_workbook, m_activeSheet, addr};
    ctx.mode = CalcEng::ArrayMode::Dynamic;
    return CalcEng::evalNode(parsed.root, ctx);
}

void SpreadsheetDocument::applyInputs(const QList<QPair<CalcEng::CellAddr, QString>> &edits,
                                     const QString &undoText)
{
    if (edits.isEmpty()) return;
    WorkbookEditPlan plan;
    for (const auto index : editingSheets()) {
        for (const auto &[addr, input] : edits) {
            Q_UNUSED(input);
            plan.access.append({index, {addr, addr}});
            plan.checks.append([index, addr](const CalcEng::Workbook &book) { return cellWriteRefusal(book, index, {addr, addr}); });
        }
        plan.writes.append([index, edits](CalcEng::Workbook &book) {
            for (const auto &[addr, input] : edits) CalcEng::setTableAwareInput(book, index, addr, input);
            return true;
        });
    }
    commitEditPlan(plan, undoText);
}

void SpreadsheetDocument::clearCells(const CalcEng::CellRange &range)
{
    // M106 (D-123): everything goes (Cut's clear of its source); the Clear menu and the Delete key
    // have their own, kinder, kinds (calc_clear_ops.cpp).
    clearAreas({range}, ClearWhat::All);
}

void SpreadsheetDocument::pasteCells(const CalcEng::CellAddr &at, const QStringList &rows)
{
    if (rows.isEmpty() || !at.isValid()) {
        return;
    }
    qint32 width = 0;
    for (const QString &line : rows) {
        width = qMax(width, qint32(line.count(QLatin1Char('\t'))) + 1);
    }
    if (refuseCellEdit({at, {at.row + qint32(rows.size()) - 1, at.col + width - 1}})) {
        return;
    }
    const WorkbookSnapshot before = takeSnapshot(m_workbook, m_activeSheet);
    CalcEng::Sheet &sheet = m_workbook.sheetAt(m_activeSheet);
    QSet<CalcEng::CellKey> cleared;
    qint32 row = at.row;
    for (const QString &line : rows) {
        qint32 col = at.col;
        const QStringList cells = line.split(QLatin1Char('\t'));
        for (const QString &input : cells) {
            if (!input.isEmpty()) {
                // setCellInput parses formulas ('=' prefix), numbers,
                // booleans and dates, falling back to text; a paste below a
                // table grows it, as typing does (M69).
                CalcEng::setTableAwareInput(m_workbook, m_activeSheet, {row, col}, input);
            } else if (sheet.clearCell({row, col})) {
                // An empty source cell clears the target (Excel semantics):
                // paste over existing data must be idempotent with the copy.
                const CalcEng::CellKey key(m_activeSheet, row, col);
                m_workbook.dependencies().updateCell(key, {});
                cleared.insert(key);
            }
            ++col;
        }
        ++row;
    }
    if (!cleared.isEmpty()) {
        m_workbook.recalc(cleared);
        CalcEng::syncTableHeaders(m_workbook, m_activeSheet);
    }
    pushUndo(before, tr("Paste"));
    setDirty(true);
    emit contentChanged();
}

void SpreadsheetDocument::restyleRange(const CalcEng::CellRange &range,
                                       const StylePatch &patch, const QString &undoText, CalcEng::LineKind kind)
{
    if (!range.isValid()) {
        return;
    }
    restyleAreas({range}, patch, undoText, kind);
}

void SpreadsheetDocument::restyleCells(const CalcEng::CellRange &range, const StylePatch &patch, CalcEng::LineKind kind)
{
    // M107 (D-124): every kind of selection goes through the engine's one routine, so a
    // selection of whole rows or columns formats their default formats (style_edit.h).
    CalcEng::editStyles(m_workbook, m_activeSheet, range, kind,
                        [&patch](CalcEng::CellStyle *style, qint32, qint32) { applyStylePatch(style, patch); });
}

void applyStylePatch(CalcEng::CellStyle *target, const StylePatch &patch)
{
    CalcEng::CellStyle &style = *target;
    if (patch.bold) {
        style.bold = *patch.bold;
    }
    if (patch.italic) {
        style.italic = *patch.italic;
    }
    if (patch.underline) {
        style.underline = *patch.underline;
    }
    if (patch.script) {
        style.script = *patch.script;
    }
    if (patch.strikeout) {
        style.strikeout = *patch.strikeout;
    }
    if (patch.alignment) {
        style.alignment = *patch.alignment;
    }
    if (patch.vAlign) {
        style.vAlign = *patch.vAlign;
    }
    if (patch.numberFormat) {
        style.numberFormat = *patch.numberFormat;
    }
    if (patch.fontFamily) {
        style.fontFamily = *patch.fontFamily;
    }
    if (patch.fontSize) {
        style.fontSize = *patch.fontSize;
    }
    if (patch.fg) {
        style.fg = *patch.fg;
    }
    if (patch.bg) {
        // A solid fill of the colour (or none): the patterns and the
        // gradient the cell had go with it.
        style.bg = *patch.bg;
        style.pattern = CalcEng::FillPattern::Solid;
        style.patternBg.reset();
        style.gradient.reset();
    }
    if (patch.wrap) {
        style.wrap = *patch.wrap;
        if (*patch.wrap) {
            style.shrinkToFit = false; // Excel keeps the two apart
        }
    }
    if (patch.indent) {
        style.indent = qBound(0, *patch.indent, 250);
    }
    if (patch.indentStep) {
        style.indent = qBound(0, style.indent + *patch.indentStep, 250);
    }
    if ((patch.indent || patch.indentStep) && style.indent > 0 && style.alignment != CalcEng::kAlignLeft
        && style.alignment != CalcEng::kAlignRight && style.alignment != CalcEng::kAlignDistributed) {
        // An indent needs an alignment it applies to: Excel switches a
        // General (or centred) cell to Left.
        style.alignment = CalcEng::kAlignLeft;
    }
    if (patch.rotation) {
        style.rotation = *patch.rotation;
    }
    if (patch.shrinkToFit) {
        style.shrinkToFit = *patch.shrinkToFit;
        if (*patch.shrinkToFit) {
            style.wrap = false;
        }
    }
    if (patch.locked) {
        style.locked = *patch.locked;
    }
    if (patch.hiddenFormula) {
        style.hiddenFormula = *patch.hiddenFormula;
    }
}

void SpreadsheetDocument::editFormats(const CalcEng::CellRange &range, CalcEng::LineKind kind,
                                      const CalcEng::StyleEditFn &edit, const QString &undoText, bool touchesProtection)
{
    if (!range.isValid()) {
        return;
    }
    const CalcEng::SheetProtection &protection = m_workbook.sheetAt(m_activeSheet).protection();
    if (refuseOnProtectedSheet(touchesProtection, tr("lock or unlock cells"))
        || refuseOnProtectedSheet(protection.formatCells, tr("format cells"))) {
        return;
    }
    const WorkbookSnapshot before = takeSnapshot(m_workbook, m_activeSheet);
    CalcEng::editStyles(m_workbook, m_activeSheet, range, kind, edit);
    pushUndo(before, undoText);
    setDirty(true);
    emit contentChanged();
}

} // namespace QindaOffice::Apps::QindaCalc
