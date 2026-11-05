// SPDX-License-Identifier: GPL-3.0-or-later
// CalcEditing's selecting and clearing (calc_editing.h, M106, D-123): Go To
// (F5, Ctrl+G: names and previous references, a reference or several typed),
// Go To Special and the quick selects of Find & Select, Add to Selection
// (Shift+F8), and the Clear menu. A selection of several areas is the grid's
// (spreadsheet_item_areas.cpp); a command acts on every area.

#include "calc_editing.h"

#include "calc_host.h"
#include "spreadsheet_document.h"
#include "spreadsheet_item.h"
#include "standard_actions.h"

#include "goto_special.h"
#include "parser.h"
#include "sheet.h"

#include <QKeySequence>

#include <functional>

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;
using Quick::ActionEntry;
using Quick::MenuNode;
namespace ActionId = Quick::ActionId;

namespace {
// Go To's second key. An ActionEntry holds one shortcut, so F5 is an entry of its own — the same
// command, in no menu and on no ribbon.
constexpr char kGoToF5[] = "calcGoToF5Action";
} // namespace

QList<CellRange> CalcEditing::areas() const
{
    SpreadsheetItem *grid = m_host->grid();
    return grid != nullptr ? grid->selectionAreas() : QList<CellRange>{m_host->selection()};
}

void CalcEditing::createSelectActions(Quick::ActionModel *model)
{
    const auto make = [this, model](const char *id, const QString &text, const QKeySequence &shortcut, const char *icon,
                                    const std::function<void()> &run) {
        ActionEntry *entry = model->add(QString::fromLatin1(id), text, shortcut, QString::fromLatin1(icon));
        connect(entry, &ActionEntry::triggered, this, [this, run] {
            if (!m_host->m_syncing) {
                run();
            }
        });
        return entry;
    };
    // AGENT-NOTE (D-123, D-121): the platform's Find Next key can be Ctrl+G, which is Excel's Go
    // To, and F3 / Shift+F3 are Excel's Paste Names / Insert Function (M104); a shortcut two
    // commands share fires neither, so Find Next / Previous take Excel's Shift+F4 / Ctrl+Shift+F4
    // (the Formulas tab sets the same keys; this repeats them because it runs later).
    if (ActionEntry *next = model->entry(QString::fromLatin1(ActionId::kEditFindNext))) {
        next->setShortcut(QKeySequence(QStringLiteral("Shift+F4")));
    }
    if (ActionEntry *previous = model->entry(QString::fromLatin1(ActionId::kEditFindPrevious))) {
        previous->setShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+F4")));
    }
    ActionEntry *goTo = make(ActionId::kCalcGoTo, tr("&Go To…"), QKeySequence(QStringLiteral("Ctrl+G")), "corner-down-right",
                             [this] { emit goToRequested(); });
    Q_UNUSED(goTo);
    // F5 is Go To's second key: its own entry (not in any menu), the same command.
    make(kGoToF5, tr("Go To (F5)"), QKeySequence(Qt::Key_F5), "corner-down-right", [this] { emit goToRequested(); });
    make(ActionId::kCalcGoToSpecial, tr("Go To &Special…"), {}, "text-select", [this] { emit goToSpecialRequested(); });
    const auto quick = [this](SelectKind kind) {
        return [this, kind] {
            QVariantMap options;
            options.insert(QStringLiteral("kind"), int(kind));
            const QString why = applyGoToSpecial(options);
            if (!why.isEmpty()) {
                m_host->showStatusMessage(why, 6000);
            }
        };
    };
    make(ActionId::kCalcSelectFormulas, tr("&Formulas"), {}, "sigma", quick(SelectKind::Formulas));
    make(ActionId::kCalcSelectConstants, tr("C&onstants"), {}, "hash", quick(SelectKind::Constants));
    make(ActionId::kCalcSelectNotes, tr("&Notes"), {}, "message-square", quick(SelectKind::Notes));
    make(ActionId::kCalcSelectConditionalFormats, tr("Conditional F&ormatting"), {}, "paint-bucket", quick(SelectKind::ConditionalFormats));
    make(ActionId::kCalcSelectValidation, tr("Data &Validation"), {}, "list-checks", quick(SelectKind::DataValidation));
    ActionEntry *addMode = model->add(QString::fromLatin1(ActionId::kCalcSelectionAddMode), tr("&Add to Selection"),
                                      QKeySequence(QStringLiteral("Shift+F8")), QStringLiteral("mouse-pointer-2"));
    addMode->setCheckable(true);
    connect(addMode, &ActionEntry::toggled, this, [this](bool on) {
        if (!m_host->m_syncing && m_host->grid() != nullptr) {
            m_host->grid()->setAddMode(on);
        }
    });
    // The Clear menu (Contents is the shared Delete command, calc_host_structure.cpp).
    const auto clear = [this](ClearWhat what) {
        return [this, what] {
            if (m_host->grid() && !m_host->grid()->selectedSelector().isNull()) return;
            m_host->m_document->clearAreas(areas(), what);
            m_host->refreshGrid();
        };
    };
    make(ActionId::kCalcClearAll, tr("Clear &All"), {}, "eraser", clear(ClearWhat::All));
    make(ActionId::kCalcClearFormats, tr("Clear &Formats"), {}, "paintbrush", clear(ClearWhat::Formats));
    make(ActionId::kCalcClearNotes, tr("Clear Co&mments and Notes"), {}, "message-square-x", clear(ClearWhat::Notes));
    make(ActionId::kCalcClearHyperlinks, tr("Clear &Hyperlinks"), {}, "unlink", clear(ClearWhat::Hyperlinks));
    make(ActionId::kCalcRemoveHyperlinks, tr("&Remove Hyperlinks"), {}, "unlink", clear(ClearWhat::RemoveHyperlinks));
}

void CalcEditing::insertSelectMenus(Quick::MenuTree *tree)
{
    // AGENT-NOTE (D-123): the exported menu tree has an item budget (the desktop validator allows
    // 1024 per tree, each id once), so only the commands that open a dialog are in it: Edit ▸
    // Go To… and Go To Special…. The quick selects, Add to Selection and the Clear commands live
    // on the ribbon (Home ▸ Editing) and in the grid's menu only.
    const auto a = [](const char *id) { return MenuNode::action(QString::fromLatin1(id)); };
    const QString anchor = QString::fromLatin1(ActionId::kEditFind);
    tree->insertInto(QStringLiteral("editMenu"), anchor, a(ActionId::kCalcGoTo));
    tree->insertInto(QStringLiteral("editMenu"), anchor, a(ActionId::kCalcGoToSpecial));
}

void CalcEditing::syncSelect(Quick::ActionModel *model)
{
    const bool cells = !m_host->sheet().isChartSheet() && (!m_host->grid() || m_host->grid()->selectedSelector().isNull());
    for (const char *id : {ActionId::kCalcGoTo, kGoToF5, ActionId::kCalcGoToSpecial, ActionId::kCalcSelectFormulas, ActionId::kCalcSelectConstants,
                           ActionId::kCalcSelectNotes, ActionId::kCalcSelectConditionalFormats, ActionId::kCalcSelectValidation,
                           ActionId::kCalcSelectionAddMode, ActionId::kCalcClearAll, ActionId::kCalcClearFormats,
                           ActionId::kCalcClearNotes, ActionId::kCalcClearHyperlinks, ActionId::kCalcRemoveHyperlinks}) {
        model->setEnabled(QString::fromLatin1(id), cells);
    }
    model->setChecked(QString::fromLatin1(ActionId::kCalcSelectionAddMode), m_host->grid() != nullptr && m_host->grid()->addMode());
}

// ---- Go To ----------------------------------------------------------------------

QVariantMap CalcEditing::goToState() const
{
    QVariantMap out;
    QStringList names;
    const Workbook &book = *m_host->m_document->workbook();
    for (const auto &[name, target] : book.namedRanges().asKeyValueRange()) {
        Q_UNUSED(target);
        names.append(name);
    }
    names.sort(Qt::CaseInsensitive);
    out.insert(QStringLiteral("names"), names);
    out.insert(QStringLiteral("recent"), m_recentGoTo);
    return out;
}

QString CalcEditing::goTo(const QString &reference)
{
    const QString text = reference.trimmed();
    if (text.isEmpty()) {
        return tr("Reference isn't valid.");
    }
    SpreadsheetDocument *doc = m_host->m_document;
    QList<CellRange> areas;
    qint32 sheet = -1;
    for (const QString &part : text.split(QLatin1Char(','), Qt::SkipEmptyParts)) {
        QString piece = part.trimmed();
        if (piece.startsWith(QLatin1Char('='))) {
            piece = piece.mid(1);
        }
        std::optional<RangeRef> target;
        const ParseResult parsed = parseFormula(piece);
        if (parsed.root && parsed.root->kind == Node::Kind::Ref) {
            target = parsed.root->ref;
        } else if (parsed.root && parsed.root->kind == Node::Kind::Name) {
            target = doc->workbook()->namedRange(parsed.root->text);
        }
        if (!target.has_value() || !target->range.isValid()) {
            return tr("Reference isn't valid.");
        }
        qint32 s = doc->activeSheet();
        if (!target->sheet.isEmpty()) {
            s = doc->workbook()->sheetIndex(unquotedSheetName(target->sheet));
            if (s < 0) {
                return tr("Reference isn't valid.");
            }
        }
        if (sheet >= 0 && s != sheet) {
            return tr("Reference isn't valid.");
        }
        sheet = s;
        areas.append(target->range);
    }
    if (areas.isEmpty()) {
        return tr("Reference isn't valid.");
    }
    if (sheet >= 0 && sheet != doc->activeSheet()) {
        const int view = m_host->viewSheetIndex(sheet);
        if (view < 0) {
            return tr("Reference isn't valid."); // a hidden sheet
        }
        m_host->setActiveSheet(view);
    }
    if (SpreadsheetItem *grid = m_host->grid()) {
        grid->setSelectionAreas(areas);
    }
    m_recentGoTo.removeAll(text);
    m_recentGoTo.prepend(text);
    while (m_recentGoTo.size() > 4) {
        m_recentGoTo.removeLast();
    }
    m_host->refreshGrid();
    return {};
}

QVariantMap CalcEditing::goToSpecialState() const
{
    SpreadsheetItem *grid = m_host->grid();
    QVariantMap out;
    out.insert(QStringLiteral("range"), grid != nullptr ? grid->areasText() : QString());
    out.insert(QStringLiteral("single"), grid == nullptr || (grid->selectionAreas().size() == 1 && grid->selectionRange().cellCount() == 1));
    return out;
}

QString CalcEditing::applyGoToSpecial(const QVariantMap &options)
{
    SpreadsheetItem *grid = m_host->grid();
    if (grid == nullptr) {
        return {};
    }
    GoToSpecial spec;
    spec.kind = SelectKind(qBound(0, options.value(QStringLiteral("kind")).toInt(), int(SelectKind::DataValidation)));
    spec.numbers = options.value(QStringLiteral("numbers"), true).toBool();
    spec.text = options.value(QStringLiteral("text"), true).toBool();
    spec.logicals = options.value(QStringLiteral("logicals"), true).toBool();
    spec.errors = options.value(QStringLiteral("errors"), true).toBool();
    spec.allLevels = options.value(QStringLiteral("allLevels")).toBool();
    spec.same = options.value(QStringLiteral("same")).toBool();
    SpreadsheetDocument *doc = m_host->m_document;
    const GoToResult result = goToSpecial(*doc->workbook(), doc->activeSheet(), grid->selectionAreas(), grid->cursorCell(), spec);
    if (!result.ok) {
        return result.message;
    }
    grid->setSelectionAreas(result.areas);
    m_host->refreshGrid();
    m_host->showStatusMessage(result.truncated ? tr("%1 cells found (the first %2 areas are selected)").arg(result.cellCount).arg(result.areas.size())
                                               : tr("%n cell(s) found", nullptr, int(result.cellCount)),
                              6000);
    return {};
}

} // namespace QindaOffice::Apps::QindaCalc
