// SPDX-License-Identifier: GPL-3.0-or-later
// CalcEditing's Fill (calc_editing.h, M106, D-123): the fill handle's drag and
// double-click, the floating AutoFill Options button, the Fill menu (Down,
// Right, Up, Left, Series, Justify) and Options ▸ Edit Custom Lists.

#include "calc_editing.h"

#include "calc_custom_lists.h"
#include "calc_host.h"
#include "spreadsheet_document.h"
#include "spreadsheet_item.h"
#include "standard_actions.h"

#include "parser.h"
#include "sheet.h"

#include <QCoreApplication>
#include <QKeySequence>
#include <QScopeGuard>
#include <QUndoStack>

#include <functional>

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;
using Quick::ActionEntry;
using Quick::MenuNode;
namespace ActionId = Quick::ActionId;

namespace {

struct Option {
    const char *id;
    const char *label;
    const char *icon;
};

// AutoFill Options, in Excel's order (a nullptr id is a separator).
const Option kOptions[] = {
    {"copy", QT_TR_NOOP("&Copy Cells"), "copy"},
    {"series", QT_TR_NOOP("Fill &Series"), "list-ordered"},
    {"formatsOnly", QT_TR_NOOP("Fill &Formatting Only"), "paintbrush"},
    {"withoutFormats", QT_TR_NOOP("Fill &Without Formatting"), "eraser"},
    {nullptr, nullptr, nullptr},
    {"days", QT_TR_NOOP("Fill &Days"), "calendar"},
    {"weekdays", QT_TR_NOOP("Fill Wee&kdays"), "calendar-days"},
    {"months", QT_TR_NOOP("Fill &Months"), "calendar-range"},
    {"years", QT_TR_NOOP("Fill &Years"), "calendar-clock"},
    {nullptr, nullptr, nullptr},
    {"linearTrend", QT_TR_NOOP("&Linear Trend"), "trending-up"},
    {"growthTrend", QT_TR_NOOP("&Growth Trend"), "chart-line"},
    {nullptr, nullptr, nullptr},
    {"flashFill", QT_TR_NOOP("Flash Fi&ll"), "zap"},
};

QString optionAction(const char *id)
{
    return QString::fromLatin1(ActionId::kCalcFillOptionPrefix) + QString::fromLatin1(id);
}

// The request an Options choice stands for (flashFill is handled apart).
void shapeRequest(FillRequest *request, const QString &id)
{
    request->kind = FillKind::Auto;
    request->toggle = false;
    request->formatsOnly = false;
    request->withoutFormats = false;
    if (id == QLatin1String("copy")) {
        request->kind = FillKind::Copy;
    } else if (id == QLatin1String("series")) {
        request->kind = FillKind::Series;
    } else if (id == QLatin1String("formatsOnly")) {
        request->formatsOnly = true;
    } else if (id == QLatin1String("withoutFormats")) {
        request->withoutFormats = true;
    } else if (id == QLatin1String("days")) {
        request->kind = FillKind::Days;
    } else if (id == QLatin1String("weekdays")) {
        request->kind = FillKind::Weekdays;
    } else if (id == QLatin1String("months")) {
        request->kind = FillKind::Months;
    } else if (id == QLatin1String("years")) {
        request->kind = FillKind::Years;
    } else if (id == QLatin1String("linearTrend")) {
        request->kind = FillKind::LinearTrend;
    } else if (id == QLatin1String("growthTrend")) {
        request->kind = FillKind::GrowthTrend;
    }
}

} // namespace

QList<FillSource> CalcEditing::firstLineOf(const CellRange &source, bool vertical) const
{
    QList<FillSource> line;
    const Workbook &book = *m_host->m_document->workbook();
    const qint32 sheet = m_host->m_document->activeSheet();
    const qint32 n = vertical ? source.bottomRight.row - source.topLeft.row + 1 : source.bottomRight.col - source.topLeft.col + 1;
    for (qint32 i = 0; i < n; ++i) {
        const CellAddr at = vertical ? CellAddr{source.topLeft.row + i, source.topLeft.col} : CellAddr{source.topLeft.row, source.topLeft.col + i};
        FillSource item;
        if (const Cell *cell = book.sheetAt(sheet).cellAt(at)) {
            item.value = cell->value;
        }
        if (const qint32 id = book.sheetAt(sheet).styleIdAt(at); id != 0) {
            if (const CellStyle *style = book.style(id)) {
                item.formatCode = style->numberFormat;
            }
        }
        item.kind = numberKindOf(item.formatCode);
        line.append(item);
    }
    return line;
}

void CalcEditing::createFillActions(Quick::ActionModel *model)
{
    const auto make = [this, model](const char *id, const QString &text, const char *icon, const std::function<void()> &run) {
        ActionEntry *entry = model->add(QString::fromLatin1(id), text, {}, QString::fromLatin1(icon));
        connect(entry, &ActionEntry::triggered, this, [this, run] {
            if (!m_host->m_syncing) {
                run();
            }
        });
        return entry;
    };
    const auto fillTo = [this](FillDirection direction) {
        m_host->m_document->fillDirection(m_host->selection(), direction);
        m_host->refreshGrid();
    };
    make(ActionId::kCalcFillUp, tr("Fill &Up"), "arrow-up-to-line", [fillTo] { fillTo(FillDirection::Up); });
    make(ActionId::kCalcFillLeft, tr("Fill &Left"), "arrow-left", [fillTo] { fillTo(FillDirection::Left); });
    make(ActionId::kCalcFillSeries, tr("&Series…"), "list-ordered", [this] { emit seriesRequested(); });
    make(ActionId::kCalcFillJustify, tr("&Justify"), "align-justify", [this] {
        m_host->m_document->justifyCells(m_host->selection());
        m_host->refreshGrid();
    });
    make(ActionId::kCalcEditCustomLists, tr("Edit Custom &Lists…"), "list", [this] { emit customListsRequested(); });
    for (const Option &option : kOptions) {
        if (option.id == nullptr) {
            continue;
        }
        const QString id = QString::fromLatin1(option.id);
        ActionEntry *entry = model->add(optionAction(option.id), QCoreApplication::translate("CalcEditing", option.label), {},
                                        QString::fromLatin1(option.icon));
        entry->setCheckable(true);
        entry->setRadioGroup(QStringLiteral("calcFillOptions"));
        connect(entry, &ActionEntry::triggered, this, [this, id] {
            if (!m_host->m_syncing) {
                const QString why = refill(id);
                if (!why.isEmpty()) {
                    m_host->showStatusMessage(why, 8000);
                }
            }
        });
    }
    // The AutoFill Options button follows the undo stack with the Paste Options button's (watchUndo).
}

void CalcEditing::insertFillMenus(Quick::MenuTree *tree)
{
    const auto a = [](const char *id) { return MenuNode::action(QString::fromLatin1(id)); };
    const QString anchor = QString::fromLatin1(ActionId::kCalcFreezePanes);
    // AGENT-NOTE (D-123): only the two dialogs are in the exported menu tree (its item budget:
    // 1024 per tree); Fill Up, Fill Left and Justify are ribbon-only (Home ▸ Editing ▸ Fill).
    for (const char *id : {ActionId::kCalcFillAcrossSheets, ActionId::kCalcFillSeries}) {
        tree->insertInto(QStringLiteral("calcDataMenu"), anchor, a(id));
    }
    tree->insertInto(QStringLiteral("calcDataMenu"), anchor, MenuNode::separator());
    tree->appendTo(QStringLiteral("settingsMenu"), a(ActionId::kCalcEditCustomLists));
}

void CalcEditing::syncFill(Quick::ActionModel *model)
{
    const bool cells = !m_host->sheet().isChartSheet();
    for (const char *id : {ActionId::kCalcFillUp, ActionId::kCalcFillLeft, ActionId::kCalcFillSeries, ActionId::kCalcFillJustify}) {
        model->setEnabled(QString::fromLatin1(id), cells);
    }
    // The Options entries: which kinds the source can take, and the one in force.
    const bool live = m_lastFill.has_value() && m_lastFill->undoIndex == m_host->m_document->undoStack()->index();
    FillCapabilities caps;
    if (live) {
        const FillDirection d = m_lastFill->direction;
        const bool vertical = d == FillDirection::Down || d == FillDirection::Up;
        caps = fillCapabilities(firstLineOf(m_lastFill->request.source, vertical), CalcCustomLists::instance().lists());
    }
    for (const Option &option : kOptions) {
        if (option.id == nullptr) {
            continue;
        }
        const QString id = QString::fromLatin1(option.id);
        ActionEntry *entry = model->entry(optionAction(option.id));
        if (entry == nullptr) {
            continue;
        }
        bool enabled = live;
        if (id == QLatin1String("series")) {
            enabled = live && caps.series;
        } else if (id == QLatin1String("days") || id == QLatin1String("weekdays") || id == QLatin1String("months") || id == QLatin1String("years")) {
            enabled = live && caps.dates;
        } else if (id == QLatin1String("linearTrend") || id == QLatin1String("growthTrend")) {
            enabled = live && caps.trends;
        } else if (id == QLatin1String("flashFill")) {
            enabled = live && m_lastFill->direction == FillDirection::Down;
        }
        entry->setEnabled(enabled);
        entry->setChecked(live && m_lastFill->choice == id);
    }
}

QVariantList CalcEditing::fillOptionNodes() const
{
    QVariantList nodes;
    for (const Option &option : kOptions) {
        nodes.append(option.id == nullptr
                         ? QVariantMap{{QStringLiteral("kind"), QStringLiteral("separator")}}
                         : QVariantMap{{QStringLiteral("kind"), QStringLiteral("action")},
                                       {QStringLiteral("id"), optionAction(option.id)}});
    }
    return nodes;
}

QVariantMap CalcEditing::fillButton() const
{
    QVariantMap out;
    const bool live = m_lastFill.has_value() && m_lastFill->undoIndex == m_host->m_document->undoStack()->index();
    out.insert(QStringLiteral("visible"), live);
    if (live) {
        const CellRange &area = m_lastFill->area;
        out.insert(QStringLiteral("row0"), area.topLeft.row);
        out.insert(QStringLiteral("col0"), area.topLeft.col);
        out.insert(QStringLiteral("row1"), area.bottomRight.row);
        out.insert(QStringLiteral("col1"), area.bottomRight.col);
        out.insert(QStringLiteral("choice"), m_lastFill->choice);
    }
    return out;
}

void CalcEditing::rememberFill(const FillRequest &request, const FillOutcome &outcome, const QString &choice)
{
    m_lastFill = LastFill{request, outcome.filled, outcome.direction, choice, m_host->m_document->undoStack()->index()};
    emit floatingChanged();
    m_host->syncFromCursor();
}

void CalcEditing::dismissFillButton()
{
    m_lastFill.reset();
    emit floatingChanged();
    m_host->syncFromCursor();
}

void CalcEditing::autoFillDragged(const CellRange &source, const CellRange &extended, bool ctrl)
{
    FillRequest request;
    request.source = source;
    request.extended = extended;
    request.toggle = ctrl;
    const FillOutcome outcome = m_host->m_document->autoFill(request);
    if (!outcome.ok) {
        m_host->refreshGrid();
        return;
    }
    const bool vertical = outcome.direction == FillDirection::Down || outcome.direction == FillDirection::Up;
    const FillCapabilities caps = fillCapabilities(firstLineOf(source, vertical), CalcCustomLists::instance().lists());
    const bool series = caps.autoIsSeries != ctrl;
    if (SpreadsheetItem *grid = m_host->grid()) {
        grid->setCursorCell(outcome.filled.topLeft);
        grid->setCursorCell(outcome.filled.bottomRight, true);
    }
    m_host->refreshGrid();
    rememberFill(request, outcome, series ? QStringLiteral("series") : QStringLiteral("copy"));
}

void CalcEditing::autoFillDoubleClicked(const CellRange &source)
{
    const Sheet &sheet = m_host->sheet();
    const auto filled = [&sheet](qint32 row, qint32 col) {
        const Cell *cell = sheet.cellAt({row, col});
        return col >= 0 && cell != nullptr && !isBlank(cell->value);
    };
    // The data beside the source: its neighbour column, left then right, must
    // hold something at the source's last row; it runs down while it holds data.
    qint32 end = source.bottomRight.row;
    for (const qint32 col : {source.topLeft.col - 1, source.bottomRight.col + 1}) {
        if (col < 0 || !filled(source.bottomRight.row, col)) {
            continue;
        }
        qint32 row = source.bottomRight.row;
        while (row + 1 < Sheet::kMaxRows && filled(row + 1, col)) {
            ++row;
        }
        end = qMax(end, row);
    }
    if (end <= source.bottomRight.row) {
        return;
    }
    autoFillDragged(source, {source.topLeft, {end, source.bottomRight.col}}, false);
}

QString CalcEditing::refill(const QString &id)
{
    if (!m_lastFill.has_value()) {
        return {};
    }
    SpreadsheetDocument *doc = m_host->m_document;
    QUndoStack *stack = doc->undoStack();
    if (stack->index() != m_lastFill->undoIndex) {
        dismissFillButton();
        return {};
    }
    const LastFill last = *m_lastFill;
    m_replaying = true;
    const auto done = qScopeGuard([this] { m_replaying = false; });
    FillRequest request = last.request;
    if (id == QLatin1String("flashFill")) {
        // Flash Fill instead of the fill: the examples are the source, the cursor starts the column.
        stack->undo();
        m_lastFill.reset();
        if (SpreadsheetItem *grid = m_host->grid()) {
            grid->setCursorCell(CellAddr{last.request.source.bottomRight.row + 1, last.request.source.topLeft.col});
        }
        m_host->flashFillAtCursor();
        m_host->refreshGrid();
        emit floatingChanged();
        m_host->syncFromCursor();
        return {};
    }
    shapeRequest(&request, id);
    stack->undo();
    QString refused;
    const QMetaObject::Connection connection =
        connect(doc, &SpreadsheetDocument::editRefused, this, [&refused](const QString &why) { refused = why; });
    const FillOutcome outcome = doc->autoFill(request);
    disconnect(connection);
    if (!outcome.ok) {
        stack->redo();
        return outcome.refusal.isEmpty() ? refused : outcome.refusal;
    }
    m_host->refreshGrid();
    rememberFill(request, outcome, id);
    return {};
}

// ---- Edit ▸ Fill ▸ Series ---------------------------------------------------------

QVariantMap CalcEditing::seriesState() const
{
    const CellRange range = m_host->selection();
    const qint32 rows = range.bottomRight.row - range.topLeft.row + 1;
    const qint32 cols = range.bottomRight.col - range.topLeft.col + 1;
    QVariantMap out;
    out.insert(QStringLiteral("rows"), rows);
    out.insert(QStringLiteral("cols"), cols);
    out.insert(QStringLiteral("single"), range.cellCount() == 1);
    out.insert(QStringLiteral("byRows"), cols > rows);
    return out;
}

QString CalcEditing::applySeries(const QVariantMap &options)
{
    SeriesSpec spec;
    spec.type = SeriesSpec::Type(qBound(0, options.value(QStringLiteral("type")).toInt(), 3));
    static const FillKind units[] = {FillKind::Days, FillKind::Weekdays, FillKind::Months, FillKind::Years};
    spec.dateUnit = units[qBound(0, options.value(QStringLiteral("unit")).toInt(), 3)];
    spec.trend = options.value(QStringLiteral("trend")).toBool();
    bool ok = false;
    const QString step = options.value(QStringLiteral("step")).toString().trimmed();
    spec.step = step.isEmpty() ? 1.0 : step.toDouble(&ok);
    if (!step.isEmpty() && !ok) {
        return tr("The step value isn't a number.");
    }
    const QString stop = options.value(QStringLiteral("stop")).toString().trimmed();
    if (!stop.isEmpty()) {
        const double value = stop.toDouble(&ok);
        if (!ok) {
            return tr("The stop value isn't a number.");
        }
        spec.stop = value;
    }
    QString refused;
    SpreadsheetDocument *doc = m_host->m_document;
    const QMetaObject::Connection connection =
        connect(doc, &SpreadsheetDocument::editRefused, this, [&refused](const QString &why) { refused = why; });
    const FillOutcome outcome = doc->fillSeries(m_host->selection(), spec, options.value(QStringLiteral("byRows")).toBool());
    disconnect(connection);
    m_host->refreshGrid();
    if (!outcome.ok) {
        return outcome.refusal.isEmpty() ? refused : outcome.refusal;
    }
    if (SpreadsheetItem *grid = m_host->grid()) {
        grid->setCursorCell(outcome.filled.topLeft);
        grid->setCursorCell(outcome.filled.bottomRight, true);
    }
    return {};
}

// ---- custom lists -----------------------------------------------------------------

QVariantList CalcEditing::customLists() const
{
    QVariantList out;
    const CustomLists &lists = CalcCustomLists::instance().lists();
    for (qsizetype i = 0; i < lists.all().size(); ++i) {
        out.append(QVariantMap{{QStringLiteral("entries"), lists.all().at(i)}, {QStringLiteral("builtin"), i < lists.builtinCount()}});
    }
    return out;
}

QString CalcEditing::addCustomList(const QString &entries)
{
    const QStringList parsed = CustomLists::parseEntries(entries);
    if (parsed.size() < 2) {
        return tr("A list needs at least two entries.");
    }
    if (!CalcCustomLists::instance().add(parsed)) {
        return tr("That list already exists.");
    }
    return CalcCustomLists::instance().lastSaveFailed() ? tr("The list works, but could not be saved.") : QString();
}

QString CalcEditing::importCustomList(const QString &range)
{
    QString text = range.trimmed();
    if (text.startsWith(QLatin1Char('='))) {
        text = text.mid(1);
    }
    const ParseResult parsed = parseFormula(text);
    if (!parsed.root || parsed.root->kind != Node::Kind::Ref) {
        return tr("The reference isn't valid.");
    }
    const RangeRef ref = parsed.root->ref;
    qint32 sheet = m_host->m_document->activeSheet();
    if (!ref.sheet.isEmpty()) {
        sheet = m_host->m_document->workbook()->sheetIndex(unquotedSheetName(ref.sheet));
        if (sheet < 0) {
            return tr("The reference isn't valid.");
        }
    }
    // A row of cells is a list across; otherwise the first column down.
    QStringList entries;
    const CellRange r = ref.range;
    const bool across = r.topLeft.row == r.bottomRight.row;
    const qint32 n = across ? r.bottomRight.col - r.topLeft.col + 1 : r.bottomRight.row - r.topLeft.row + 1;
    for (qint32 i = 0; i < qMin<qint32>(n, 2000); ++i) {
        const CellAddr at = across ? CellAddr{r.topLeft.row, r.topLeft.col + i} : CellAddr{r.topLeft.row + i, r.topLeft.col};
        const QString item = m_host->m_document->displayTextAt(sheet, at).trimmed();
        if (!item.isEmpty()) {
            entries.append(item);
        }
    }
    if (entries.size() < 2) {
        return tr("A list needs at least two entries.");
    }
    if (!CalcCustomLists::instance().add(entries)) {
        return tr("That list already exists.");
    }
    return {};
}

QString CalcEditing::removeCustomList(int index)
{
    // `index` counts all lists, the four built-in ones first: those stay.
    const qsizetype builtin = CalcCustomLists::instance().lists().builtinCount();
    if (index < builtin) {
        return tr("The built-in lists cannot be deleted.");
    }
    return CalcCustomLists::instance().remove(index - builtin) ? QString() : tr("There is no such list.");
}

} // namespace QindaOffice::Apps::QindaCalc
