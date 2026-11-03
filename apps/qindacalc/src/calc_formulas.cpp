// SPDX-License-Identifier: GPL-3.0-or-later
// The Formulas tab's controller: its actions, the Formulas menu, what is
// enabled where the cursor is, the status text (calc_formulas.h, M104, D-121).

#include "calc_formulas.h"

#include "calc_host.h"
#include "spreadsheet_item.h"

#include "action_model.h"
#include "function_catalogue.h"
#include "menu_tree.h"
#include "standard_actions.h"

#include <QKeySequence>

#include <algorithm>

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;
using Quick::ActionEntry;
using Quick::MenuNode;
namespace ActionId = Quick::ActionId;

namespace {

// calcFunction_T_DIST_2T for T.DIST.2T: dots are not an id's business.
QString functionActionId(const QString &name)
{
    QString safe = name;
    safe.replace(QLatin1Char('.'), QLatin1Char('_'));
    return QStringLiteral("calcFunction_") + safe;
}

// Formulas ▸ Function Library ▸ <category> opens Insert Function on that category. The id
// spells the category without spaces and "&": calcFunctionCategory_LookupReference.
struct CategoryAction {
    const char *id;
    const char *category;
};
const CategoryAction kCategoryActions[] = {
    {"calcFunctionCategory_Financial", "Financial"},
    {"calcFunctionCategory_Logical", "Logical"},
    {"calcFunctionCategory_Text", "Text"},
    {"calcFunctionCategory_DateTime", "Date & Time"},
    {"calcFunctionCategory_LookupReference", "Lookup & Reference"},
    {"calcFunctionCategory_MathTrig", "Math & Trig"},
    {"calcFunctionCategory_Statistical", "Statistical"},
    {"calcFunctionCategory_Engineering", "Engineering"},
    {"calcFunctionCategory_Database", "Database"},
    {"calcFunctionCategory_Information", "Information"},
    {"calcFunctionCategory_Compatibility", "Compatibility"},
    {"calcFunctionCategory_Web", "Web"},
};

} // namespace

CalcFormulas::CalcFormulas(CalcHost *host)
    : QObject(host)
    , m_host(host)
{
    // The document's changes: arrows follow the formulas, watches follow the
    // values, the status bar says Calculate.
    connect(m_host->spreadsheetDocument(), &SpreadsheetDocument::contentChanged, this, [this] { afterContentChanged(); });
    connect(m_host, &CalcHost::sheetsChanged, this, [this] {
        refreshArrows(); // the arrows belong to the sheet on show
        updatePickText(); // so does the selection a pick reads
    });
    connect(m_host->spreadsheetDocument(), &SpreadsheetDocument::structureChanged, this, [this] {
        // AGENT-NOTE: every edit is announced as a structure change (WorkbookUndoCommand's first
        // redo, noteSnapshotApplied), so this cannot mean "cells moved". A trace is dropped when
        // the cell it was drawn for no longer holds the formula it had — edited, moved by an
        // insert or delete, or its sheet gone — as Excel's arrows go when the formula or the layout
        // changes; the others are drawn again from the model, which is never out of step with them.
        m_traces.erase(std::remove_if(m_traces.begin(), m_traces.end(),
                                      [this](const Trace &trace) { return traceRootFormula(trace.root) != trace.rootFormula; }),
                       m_traces.end());
        afterContentChanged();
    });
}

CalcFormulas::~CalcFormulas() = default;

void CalcFormulas::gridAttached(SpreadsheetItem *grid)
{
    m_grid = grid;
    // Range picking: the grid's selection feeds the pick bar while a dialog is collapsed.
    connect(grid, &SpreadsheetItem::selectionChanged, this, [this](const CellRange &) { updatePickText(); });
    refreshArrows();
}

void CalcFormulas::updatePickText()
{
    if (!m_picking || m_grid == nullptr) {
        return;
    }
    const CellRange range = m_grid->selectionRange();
    if (!range.isValid()) {
        return;
    }
    RangeRef ref;
    ref.range = range;
    ref.absRow0 = ref.absCol0 = ref.absRow1 = ref.absCol1 = m_pickAbsolute;
    // A name's or a watch's reference always names its sheet (=Sheet1!$B$1), as Excel's boxes do; an
    // argument's only when the pick left the formula's sheet.
    const qint32 active = m_host->spreadsheetDocument()->activeSheet();
    if (m_pickAbsolute || active != m_pickSheet) {
        ref.sheet = quotedSheetName(m_host->spreadsheetDocument()->workbook()->sheetName(active));
    }
    const QString text = rangeRefText(ref);
    if (text != m_pickText) {
        m_pickText = text;
        emit pickChanged();
    }
}

void CalcFormulas::createActions(Quick::ActionModel *model)
{
    const auto make = [model](const char *id, const QString &text, const QKeySequence &shortcut, const char *icon) {
        return model->add(QString::fromLatin1(id), text, shortcut, icon != nullptr ? QString::fromLatin1(icon) : QString());
    };
    const auto ask = [this](const char *id, const QString &text, const QKeySequence &shortcut, const char *icon,
                            void (CalcFormulas::*signal)()) {
        ActionEntry *entry = m_host->actions()->add(QString::fromLatin1(id), text, shortcut, QString::fromLatin1(icon));
        connect(entry, &ActionEntry::triggered, this, [this, signal] {
            if (!m_host->m_syncing) {
                (this->*signal)();
            }
        });
        return entry;
    };
    // ---- Function Library ----
    ask(ActionId::kCalcInsertFunction, tr("&Insert Function…"), QKeySequence(QStringLiteral("Shift+F3")), "braces",
        &CalcFormulas::insertFunctionRequested);
    struct Sum {
        const char *id;
        QString text;
        const char *function;
        const char *icon;
    };
    const Sum sums[] = {{ActionId::kCalcAutoSumAverage, tr("&Average"), "AVERAGE", "chart-column"},
                        {ActionId::kCalcAutoSumCount, tr("&Count Numbers"), "COUNT", "hash"},
                        {ActionId::kCalcAutoSumMax, tr("&Max"), "MAX", "arrow-up-to-line"},
                        {ActionId::kCalcAutoSumMin, tr("M&in"), "MIN", "arrow-down-to-line"}};
    for (const Sum &sum : sums) {
        const QString function = QString::fromLatin1(sum.function);
        connect(make(sum.id, sum.text, {}, sum.icon), &ActionEntry::triggered, this, [this, function] { autoSumWith(function); });
    }
    // More Functions… is always the Insert Function dialog (an empty category), whatever call the cell holds.
    connect(make(ActionId::kCalcAutoSumMore, tr("&More Functions…"), {}, "braces"), &ActionEntry::triggered, this, [this] {
        if (!m_host->m_syncing) {
            emit insertFunctionCategoryRequested(QString());
        }
    });
    createFunctionActions(model);
    for (const CategoryAction &entry : kCategoryActions) {
        const QString category = QString::fromLatin1(entry.category);
        QString shown = category;
        shown.replace(QLatin1Char('&'), QStringLiteral("&&")); // a literal ampersand in a menu text
        ActionEntry *action = model->add(QString::fromLatin1(entry.id), tr("%1 Functions…").arg(shown));
        connect(action, &ActionEntry::triggered, this, [this, category] {
            if (!m_host->m_syncing) {
                emit insertFunctionCategoryRequested(category);
            }
        });
    }
    // ---- Defined Names ----
    ask(ActionId::kCalcNameManager, tr("&Name Manager…"), QKeySequence(QStringLiteral("Ctrl+F3")), "tag",
        &CalcFormulas::nameManagerRequested);
    ask(ActionId::kCalcDefineName, tr("&Define Name…"), {}, "tag", &CalcFormulas::defineNameRequested);
    ask(ActionId::kCalcPasteNames, tr("&Paste Names…"), QKeySequence(Qt::Key_F3), "clipboard-paste", &CalcFormulas::pasteNamesRequested);
    ask(ActionId::kCalcCreateNames, tr("Create from &Selection…"), QKeySequence(QStringLiteral("Ctrl+Shift+F3")), "tag",
        &CalcFormulas::createNamesRequested);
    // ---- Formula Auditing ----
    connect(make(ActionId::kCalcTracePrecedents, tr("Trace &Precedents"), {}, "corner-down-right"), &ActionEntry::triggered, this,
            [this] { traceFrom(true); });
    connect(make(ActionId::kCalcTraceDependents, tr("Trace &Dependents"), {}, "corner-up-left"), &ActionEntry::triggered, this,
            [this] { traceFrom(false); });
    connect(make(ActionId::kCalcRemoveArrows, tr("Remove &Arrows"), {}, "eraser"), &ActionEntry::triggered, this,
            [this] { removeArrows(0); });
    connect(make(ActionId::kCalcRemovePrecedentArrows, tr("Remove P&recedent Arrows"), {}, "eraser"), &ActionEntry::triggered, this,
            [this] { removeArrows(1); });
    connect(make(ActionId::kCalcRemoveDependentArrows, tr("Remove D&ependent Arrows"), {}, "eraser"), &ActionEntry::triggered, this,
            [this] { removeArrows(2); });
    ActionEntry *show = make(ActionId::kCalcShowFormulas, tr("Show &Formulas"), QKeySequence(QStringLiteral("Ctrl+`")), "sigma");
    show->setCheckable(true);
    connect(show, &ActionEntry::toggled, this, [this](bool on) {
        if (!m_host->m_syncing) {
            toggleShowFormulas(on);
        }
    });
    ask(ActionId::kCalcErrorChecking, tr("&Error Checking…"), {}, "circle-alert", &CalcFormulas::errorCheckingRequested);
    connect(make(ActionId::kCalcTraceError, tr("Trace E&rror"), {}, "bug"), &ActionEntry::triggered, this, [this] { traceErrorChain(); });
    ask(ActionId::kCalcCircularReferences, tr("&Circular References…"), {}, "refresh-ccw", &CalcFormulas::circularListRequested);
    ask(ActionId::kCalcEvaluateFormula, tr("E&valuate Formula…"), {}, "list-checks", &CalcFormulas::evaluateFormulaRequested);
    ask(ActionId::kCalcWatchWindow, tr("&Watch Window"), {}, "eye", &CalcFormulas::watchWindowRequested);
    // ---- Calculation ----
    const struct {
        const char *id;
        QString text;
        CalcSettings::Mode mode;
    } modes[] = {{ActionId::kCalcCalcAutomatic, tr("&Automatic"), CalcSettings::Mode::Automatic},
                 {ActionId::kCalcCalcExceptTables, tr("Automatic &Except for Data Tables"), CalcSettings::Mode::AutomaticExceptTables},
                 {ActionId::kCalcCalcManual, tr("&Manual"), CalcSettings::Mode::Manual}};
    for (const auto &mode : modes) {
        ActionEntry *entry = make(mode.id, mode.text, {}, "calculator");
        entry->setCheckable(true);
        entry->setRadioGroup(QStringLiteral("calcMode"));
        const CalcSettings::Mode chosen = mode.mode;
        connect(entry, &ActionEntry::toggled, this, [this, chosen](bool on) {
            if (on && !m_host->m_syncing) {
                setMode(chosen);
            }
        });
    }
    connect(make(ActionId::kCalcCalculateNow, tr("Calculate &Now"), QKeySequence(Qt::Key_F9), "calculator"), &ActionEntry::triggered, this,
            [this] {
                m_host->spreadsheetDocument()->calculateNow();
                m_host->refreshGrid();
            });
    connect(make(ActionId::kCalcCalculateSheet, tr("Calculate &Sheet"), QKeySequence(QStringLiteral("Shift+F9")), "calculator"),
            &ActionEntry::triggered, this, [this] {
                m_host->spreadsheetDocument()->calculateSheet(m_host->spreadsheetDocument()->activeSheet());
                m_host->refreshGrid();
            });
    ask(ActionId::kCalcFormulaOptions, tr("&Formula Options…"), {}, "settings-2", &CalcFormulas::formulaOptionsRequested);
    // AGENT-NOTE: F3 is Paste Names here, as in Excel, where Find Next is
    // Shift+F4 (QKeySequence::FindNext would also claim F3 and make both
    // inert).
    if (ActionEntry *next = model->entry(QString::fromLatin1(ActionId::kEditFindNext))) {
        next->setShortcut(QKeySequence(QStringLiteral("Shift+F4")));
    }
    if (ActionEntry *previous = model->entry(QString::fromLatin1(ActionId::kEditFindPrevious))) {
        previous->setShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+F4")));
    }
}

void CalcFormulas::createFunctionActions(Quick::ActionModel *model)
{
    for (const QString &name : catalogueNames()) {
        ActionEntry *entry = model->add(functionActionId(name), name);
        connect(entry, &ActionEntry::triggered, this, [this, name] {
            if (!m_host->m_syncing) {
                emit functionArgumentsRequested(name);
            }
        });
    }
}

void CalcFormulas::insertMenus(Quick::MenuTree *tree)
{
    const auto a = [](const char *id) { return MenuNode::action(QString::fromLatin1(id)); };
    // AGENT-GUARD: the desktop's validator (global_menu menu_validation.cpp) takes at most 1,024
    // items in a whole menu tree and each id once, tree-wide. The 505 function commands
    // (calcFunction_<NAME>) are therefore in the ribbon's category drop-downs, not in the
    // panel's menu (nor, being built from it, Search Commands): the panel reaches every function
    // through Insert Function, which the Function Library submenu opens on a category. AutoSum's Sum is the Data menu's
    // existing item (an id may appear once), so it is not repeated in AutoSum's submenu.
    QList<MenuNode> library;
    for (const CategoryAction &entry : kCategoryActions) {
        library.append(a(entry.id));
    }
    tree->insertMenuBefore(
        QStringLiteral("calcDataMenu"),
        MenuNode::submenu(
            QStringLiteral("calcFormulasMenu"), tr("F&ormulas"),
            {a(ActionId::kCalcInsertFunction),
             MenuNode::submenu(QStringLiteral("calcAutoSumMenu"), tr("Auto&Sum"),
                               {a(ActionId::kCalcAutoSumAverage), a(ActionId::kCalcAutoSumCount), a(ActionId::kCalcAutoSumMax),
                                a(ActionId::kCalcAutoSumMin), MenuNode::separator(), a(ActionId::kCalcAutoSumMore)}),
             MenuNode::submenu(QStringLiteral("calcFunctionLibraryMenu"), tr("&Function Library"), library),
             MenuNode::separator(), a(ActionId::kCalcNameManager), a(ActionId::kCalcDefineName), a(ActionId::kCalcPasteNames),
             a(ActionId::kCalcCreateNames), MenuNode::separator(), a(ActionId::kCalcTracePrecedents),
             a(ActionId::kCalcTraceDependents),
             MenuNode::submenu(QStringLiteral("calcRemoveArrowsMenu"), tr("Remove &Arrows"),
                               {a(ActionId::kCalcRemoveArrows), a(ActionId::kCalcRemovePrecedentArrows),
                                a(ActionId::kCalcRemoveDependentArrows)}),
             a(ActionId::kCalcShowFormulas),
             MenuNode::submenu(QStringLiteral("calcErrorCheckMenu"), tr("Error Chec&king"),
                               {a(ActionId::kCalcErrorChecking), a(ActionId::kCalcTraceError), a(ActionId::kCalcCircularReferences)}),
             a(ActionId::kCalcEvaluateFormula), a(ActionId::kCalcWatchWindow), MenuNode::separator(),
             MenuNode::submenu(QStringLiteral("calcCalcOptionsMenu"), tr("Calculation &Options"),
                               {a(ActionId::kCalcCalcAutomatic), a(ActionId::kCalcCalcExceptTables), a(ActionId::kCalcCalcManual)}),
             a(ActionId::kCalcCalculateNow), a(ActionId::kCalcCalculateSheet), a(ActionId::kCalcFormulaOptions)}));
}

CellKey CalcFormulas::cursorKey() const
{
    const CellAddr at = m_grid != nullptr ? m_grid->cursorCell() : CellAddr{0, 0};
    return CellKey(m_host->spreadsheetDocument()->activeSheet(), at.row, at.col);
}

QString CalcFormulas::activeSheetName() const
{
    return m_host->spreadsheetDocument()->workbook()->sheetName(m_host->spreadsheetDocument()->activeSheet());
}

void CalcFormulas::sync(Quick::ActionModel *model)
{
    const Workbook *book = m_host->spreadsheetDocument()->workbook();
    const qint32 active = m_host->spreadsheetDocument()->activeSheet();
    const bool worksheet = active >= 0 && active < book->sheetCount() && !book->sheetAt(active).isChartSheet();
    const CellKey key = cursorKey();
    const Cell *cell = worksheet ? book->sheetAt(active).cellAt({key.row(), key.col()}) : nullptr;
    const bool formula = cell != nullptr && cell->ast != nullptr;
    const bool shownError = cell != nullptr && isErr(cell->value);
    bool precedentArrows = false;
    bool dependentArrows = false;
    for (const Trace &trace : std::as_const(m_traces)) {
        (trace.precedents ? precedentArrows : dependentArrows) = true;
    }
    const auto set = [model](const char *id, bool enabled) { model->setEnabled(QString::fromLatin1(id), enabled); };
    set(ActionId::kCalcInsertFunction, worksheet);
    for (const char *id : {ActionId::kCalcAutoSumAverage, ActionId::kCalcAutoSumCount, ActionId::kCalcAutoSumMax, ActionId::kCalcAutoSumMin,
                           ActionId::kCalcAutoSumMore, ActionId::kCalcDefineName, ActionId::kCalcCreateNames, ActionId::kCalcErrorChecking,
                           ActionId::kCalcWatchWindow, ActionId::kCalcShowFormulas, ActionId::kCalcTracePrecedents,
                           ActionId::kCalcTraceDependents}) {
        set(id, worksheet);
    }
    set(ActionId::kCalcEvaluateFormula, formula);
    set(ActionId::kCalcTraceError, shownError);
    set(ActionId::kCalcCircularReferences, !book->circularReferences().isEmpty());
    set(ActionId::kCalcRemoveArrows, precedentArrows || dependentArrows);
    set(ActionId::kCalcRemovePrecedentArrows, precedentArrows);
    set(ActionId::kCalcRemoveDependentArrows, dependentArrows);
    model->setChecked(QString::fromLatin1(ActionId::kCalcShowFormulas), worksheet && book->sheetAt(active).showFormulas());
    const CalcSettings::Mode mode = book->calcSettings().mode;
    model->setChecked(QString::fromLatin1(ActionId::kCalcCalcAutomatic), mode == CalcSettings::Mode::Automatic);
    model->setChecked(QString::fromLatin1(ActionId::kCalcCalcExceptTables), mode == CalcSettings::Mode::AutomaticExceptTables);
    model->setChecked(QString::fromLatin1(ActionId::kCalcCalcManual), mode == CalcSettings::Mode::Manual);
}

QString CalcFormulas::statusText() const
{
    QStringList parts;
    if (calculationPending()) {
        parts.append(tr("Calculate"));
    }
    if (const QString circular = circularText(); !circular.isEmpty()) {
        parts.append(circular);
    }
    return parts.join(QStringLiteral("   "));
}

} // namespace QindaOffice::Apps::QindaCalc
