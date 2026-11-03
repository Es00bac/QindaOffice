// SPDX-License-Identifier: GPL-3.0-or-later
// Formula Auditing's session state (calc_formulas.h, M104, D-121): the
// traces and the arrows the grid draws for them, Show Formulas, Evaluate
// Formula's session, the circular references and the Watch Window.

#include "calc_formulas.h"

#include "calc_audit_view.h"
#include "calc_host.h"
#include "spreadsheet_item.h"

#include "defined_names.h"

#include <algorithm>

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;

namespace {

constexpr int kMaxWatches = 2000;

QString cellLabel(const Workbook &book, qint32 sheet, const CellAddr &addr, qint32 relativeTo)
{
    const QString cell = addrText(addr, false, false); // Excel's status bar: "Circular References: B2"
    return sheet == relativeTo ? cell : quotedSheetName(book.sheetName(sheet)) + QLatin1Char('!') + cell;
}

} // namespace

void CalcFormulas::goToCell(qint32 sheet, const CellAddr &addr)
{
    SpreadsheetDocument *document = m_host->spreadsheetDocument();
    if (sheet != document->activeSheet()) {
        const qint32 view = m_host->viewSheetIndex(sheet);
        if (view >= 0) {
            m_host->setActiveSheet(int(view));
        }
    }
    if (m_grid != nullptr) {
        m_grid->setCursorCell(addr);
    }
}

// ---- arrows ----------------------------------------------------------------------

void CalcFormulas::traceFrom(bool precedents)
{
    const Workbook *book = m_host->spreadsheetDocument()->workbook();
    const CellKey root = cursorKey();
    const auto same = [&](const Trace &trace) { return trace.root == root && trace.precedents == precedents && !trace.error; };
    const auto existing = std::find_if(m_traces.begin(), m_traces.end(), same);
    if (existing == m_traces.end()) {
        const QList<AuditArrow> first = precedents ? tracePrecedents(*book, root, 1) : traceDependents(*book, root, 1);
        if (first.isEmpty()) {
            m_host->showStatusMessage(precedents
                                          ? tr("Trace Precedents needs the active cell to hold a formula that refers to other cells.")
                                          : tr("Trace Dependents needs the active cell to be referred to by a formula on a worksheet."),
                                      8000);
            return;
        }
        m_traces.append({root, precedents, 1, false, traceRootFormula(root)});
    } else {
        // The next level, when there is one (Excel beeps at the end).
        const int depth = precedents ? precedentDepth(*book, root) : dependentDepth(*book, root);
        if (existing->level >= depth) {
            m_host->showStatusMessage(tr("There are no more levels to trace."), 5000);
            return;
        }
        ++existing->level;
    }
    refreshArrows();
    m_host->syncFromCursor();
}

void CalcFormulas::traceErrorChain()
{
    const Workbook *book = m_host->spreadsheetDocument()->workbook();
    const CellKey root = cursorKey();
    if (CalcEng::traceError(*book, root, nullptr).isEmpty()) {
        m_host->showStatusMessage(tr("The active cell shows no error that comes from other cells."), 8000);
        return;
    }
    if (std::none_of(m_traces.cbegin(), m_traces.cend(), [&](const Trace &t) { return t.root == root && t.error; })) {
        m_traces.append({root, true, 1, true, traceRootFormula(root)});
    }
    refreshArrows();
    m_host->syncFromCursor();
}

QString CalcFormulas::traceRootFormula(const CellKey &root) const
{
    const Workbook *book = m_host->spreadsheetDocument()->workbook();
    if (root.sheet() < 0 || root.sheet() >= book->sheetCount()) {
        return {};
    }
    const Cell *cell = book->sheetAt(root.sheet()).cellAt({root.row(), root.col()});
    return cell != nullptr && cell->ast ? cell->formula : QString();
}

void CalcFormulas::removeArrows(int which)
{
    m_traces.erase(std::remove_if(m_traces.begin(), m_traces.end(),
                                  [which](const Trace &t) { return which == 0 || (which == 1) == t.precedents; }),
                   m_traces.end());
    refreshArrows();
    m_host->syncFromCursor();
}

void CalcFormulas::refreshArrows()
{
    if (m_grid == nullptr) {
        return;
    }
    const Workbook *book = m_host->spreadsheetDocument()->workbook();
    const qint32 active = m_host->spreadsheetDocument()->activeSheet();
    QList<AuditArrowView> views;
    for (const Trace &trace : std::as_const(m_traces)) {
        const QList<AuditArrow> arrows = trace.error ? CalcEng::traceError(*book, trace.root, nullptr)
            : trace.precedents ? tracePrecedents(*book, trace.root, trace.level)
                               : traceDependents(*book, trace.root, trace.level);
        for (const AuditArrow &arrow : arrows) {
            AuditArrowView view;
            view.error = arrow.error;
            view.head = {arrow.to.row(), arrow.to.col()};
            view.tail = arrow.from;
            if (!arrow.otherSheet) {
                if (arrow.to.sheet() != active) {
                    continue;
                }
            } else if (trace.precedents) {
                if (arrow.to.sheet() != active) {
                    continue;
                }
                view.tailOffSheet = true;
            } else {
                if (arrow.fromSheet != active) {
                    continue;
                }
                view.headOffSheet = true;
            }
            if (!views.contains(view)) {
                views.append(view);
            }
        }
    }
    m_grid->setAuditArrows(views);
}

void CalcFormulas::toggleShowFormulas(bool on)
{
    const qint32 active = m_host->spreadsheetDocument()->activeSheet();
    m_host->spreadsheetDocument()->editWorkbook(
        [&](Workbook &book) {
            if (book.sheetAt(active).showFormulas() == on) {
                return false;
            }
            book.sheetAt(active).setShowFormulas(on);
            return true;
        },
        on ? tr("Show Formulas") : tr("Hide Formulas"));
    m_host->refreshGrid();
}

// ---- Evaluate Formula --------------------------------------------------------------

QVariantMap CalcFormulas::evaluateView() const
{
    if (!m_eval) {
        return {{QStringLiteral("active"), false}};
    }
    const EvalSteps::View view = m_eval->view();
    QString html = view.text.toHtmlEscaped();
    if (view.underlineStart >= 0) {
        html = view.text.left(view.underlineStart).toHtmlEscaped() + QStringLiteral("<u>")
            + view.text.mid(view.underlineStart, view.underlineLength).toHtmlEscaped() + QStringLiteral("</u>")
            + view.text.mid(view.underlineStart + view.underlineLength).toHtmlEscaped();
    }
    return {{QStringLiteral("active"), true},
            {QStringLiteral("text"), view.text},
            {QStringLiteral("html"), html},
            {QStringLiteral("underlineStart"), view.underlineStart},
            {QStringLiteral("underlineLength"), view.underlineLength},
            {QStringLiteral("finished"), view.finished},
            {QStringLiteral("canStepIn"), view.canStepIn},
            {QStringLiteral("canStepOut"), view.canStepOut},
            {QStringLiteral("where"), view.where},
            {QStringLiteral("depth"), view.depth},
            {QStringLiteral("result"), view.result}};
}

QVariantMap CalcFormulas::evaluateBegin()
{
    const CellKey key = cursorKey();
    m_eval = EvalSteps::forCell(*m_host->spreadsheetDocument()->workbook(), key.sheet(), {key.row(), key.col()});
    return evaluateView();
}

QVariantMap CalcFormulas::evaluateStep()
{
    if (m_eval) {
        m_eval->evaluate();
    }
    return evaluateView();
}

QVariantMap CalcFormulas::evaluateStepIn()
{
    if (m_eval) {
        m_eval->stepIn();
    }
    return evaluateView();
}

QVariantMap CalcFormulas::evaluateStepOut()
{
    if (m_eval) {
        m_eval->stepOut();
    }
    return evaluateView();
}

QVariantMap CalcFormulas::evaluateRestart()
{
    if (m_eval) {
        m_eval->restart();
    }
    return evaluateView();
}

void CalcFormulas::evaluateEnd()
{
    m_eval.reset();
}

// ---- circular references -----------------------------------------------------------

QVariantList CalcFormulas::circularCells() const
{
    const Workbook *book = m_host->spreadsheetDocument()->workbook();
    const qint32 active = m_host->spreadsheetDocument()->activeSheet();
    QVariantList out;
    int cycle = 0;
    for (const QList<CellKey> &cells : book->circularReferences()) {
        for (const CellKey &key : cells) {
            out.append(QVariantMap{{QStringLiteral("label"), cellLabel(*book, key.sheet(), {key.row(), key.col()}, active)},
                                   {QStringLiteral("sheet"), key.sheet()},
                                   {QStringLiteral("row"), key.row()},
                                   {QStringLiteral("col"), key.col()},
                                   {QStringLiteral("cycle"), cycle}});
        }
        ++cycle;
    }
    return out;
}

QString CalcFormulas::circularText() const
{
    // Excel names the circular cell in the status bar only while iteration is off: with it on the cycle is intended.
    if (m_host->spreadsheetDocument()->workbook()->calcSettings().iterate) {
        return {};
    }
    const QVariantList cells = circularCells();
    return cells.isEmpty() ? QString() : tr("Circular References: %1").arg(cells.first().toMap().value(QStringLiteral("label")).toString());
}

void CalcFormulas::goToCircular(int index)
{
    const QVariantList cells = circularCells();
    if (index >= 0 && index < cells.size()) {
        const QVariantMap cell = cells.at(index).toMap();
        goToCell(cell.value(QStringLiteral("sheet")).toInt(), {cell.value(QStringLiteral("row")).toInt(), cell.value(QStringLiteral("col")).toInt()});
    }
}

// ---- Watch Window ------------------------------------------------------------------

QVariantList CalcFormulas::watches() const
{
    const SpreadsheetDocument *document = m_host->spreadsheetDocument();
    const Workbook *book = document->workbook();
    const QList<NameEntry> names = listNames(*book, document->activeSheet(), {0, 0});
    QVariantList out;
    for (qint32 s = 0; s < book->sheetCount(); ++s) {
        for (const CellAddr &addr : book->sheetAt(s).watches()) {
            RangeRef ref;
            ref.sheet = quotedSheetName(book->sheetName(s));
            ref.range = {addr, addr};
            ref.absRow0 = ref.absCol0 = ref.absRow1 = ref.absCol1 = true;
            const QString target = QLatin1Char('=') + rangeRefText(ref);
            QString name;
            for (const NameEntry &entry : names) {
                if (!entry.isTable && entry.refersTo.compare(target, Qt::CaseInsensitive) == 0) {
                    name = entry.name;
                    break;
                }
            }
            const Cell *cell = book->sheetAt(s).cellAt(addr);
            out.append(QVariantMap{{QStringLiteral("book"), m_host->title()},
                                   {QStringLiteral("sheet"), book->sheetName(s)},
                                   {QStringLiteral("name"), name},
                                   {QStringLiteral("cell"), addrText(addr, true, true)},
                                   {QStringLiteral("value"), document->displayTextAt(s, addr)},
                                   {QStringLiteral("formula"), cell != nullptr && cell->ast ? QLatin1Char('=') + cell->formula : QString()},
                                   {QStringLiteral("sheetIndex"), s},
                                   {QStringLiteral("row"), addr.row},
                                   {QStringLiteral("col"), addr.col}});
        }
    }
    return out;
}

QString CalcFormulas::watchDefault() const
{
    const Workbook *book = m_host->spreadsheetDocument()->workbook();
    RangeRef ref;
    ref.range = m_grid != nullptr ? m_grid->selectionRange() : CellRange{{0, 0}, {0, 0}};
    ref.absRow0 = ref.absCol0 = ref.absRow1 = ref.absCol1 = true;
    ref.sheet = quotedSheetName(book->sheetName(m_host->spreadsheetDocument()->activeSheet()));
    return QLatin1Char('=') + rangeRefText(ref);
}

QString CalcFormulas::addWatch(const QString &refText)
{
    const Workbook *book = m_host->spreadsheetDocument()->workbook();
    QString text = refText.trimmed();
    if (text.startsWith(QLatin1Char('='))) {
        text = text.mid(1);
    }
    const ParseResult parsed = parseFormula(text);
    const qint32 active = m_host->spreadsheetDocument()->activeSheet();
    std::optional<RangeRef> target;
    if (parsed.error.isEmpty() && parsed.root && parsed.root->kind == Node::Kind::Ref) {
        target = parsed.root->ref;
    } else if (parsed.error.isEmpty() && parsed.root && parsed.root->kind == Node::Kind::Name) {
        target = nameRangeTarget(*book, parsed.root->text, active, {0, 0});
    }
    qint32 sheet = active;
    if (target && !target->sheet.isEmpty()) {
        sheet = book->sheetIndex(unquotedSheetName(target->sheet));
    }
    if (!target || sheet < 0 || !target->range.isValid() || target->wholeRows || target->wholeCols) {
        return tr("The reference isn't valid.");
    }
    const CellRange range = target->range;
    const bool done = m_host->spreadsheetDocument()->editWorkbook(
        [&](Workbook &wb) {
            QList<CellAddr> list = wb.sheetAt(sheet).watches();
            const qsizetype before = list.size();
            for (qint32 r = range.topLeft.row; r <= range.bottomRight.row && list.size() < kMaxWatches; ++r) {
                for (qint32 c = range.topLeft.col; c <= range.bottomRight.col && list.size() < kMaxWatches; ++c) {
                    if (!list.contains({r, c})) {
                        list.append({r, c});
                    }
                }
            }
            wb.sheetAt(sheet).setWatches(list);
            return list.size() != before;
        },
        tr("Add Watch"));
    emit watchesChanged();
    return done ? QString() : tr("Those cells are already being watched.");
}

void CalcFormulas::deleteWatch(int index)
{
    const QVariantList all = watches();
    if (index < 0 || index >= all.size()) {
        return;
    }
    const QVariantMap row = all.at(index).toMap();
    const qint32 sheet = row.value(QStringLiteral("sheetIndex")).toInt();
    const CellAddr addr{row.value(QStringLiteral("row")).toInt(), row.value(QStringLiteral("col")).toInt()};
    m_host->spreadsheetDocument()->editWorkbook(
        [&](Workbook &wb) {
            QList<CellAddr> list = wb.sheetAt(sheet).watches();
            const bool removed = list.removeOne(addr);
            wb.sheetAt(sheet).setWatches(list);
            return removed;
        },
        tr("Delete Watch"));
    emit watchesChanged();
}

void CalcFormulas::goToWatch(int index)
{
    const QVariantList all = watches();
    if (index >= 0 && index < all.size()) {
        const QVariantMap row = all.at(index).toMap();
        goToCell(row.value(QStringLiteral("sheetIndex")).toInt(), {row.value(QStringLiteral("row")).toInt(), row.value(QStringLiteral("col")).toInt()});
    }
}

} // namespace QindaOffice::Apps::QindaCalc
