// SPDX-License-Identifier: GPL-3.0-or-later
#include "calc_view_tools.h"
#include "calc_host.h"
#include "calc_options.h"
#include "standard_actions.h"
#include <QLocale>
#include <algorithm>
#include <limits>
namespace QindaOffice::Apps::QindaCalc {
using namespace Calc;
namespace ActionId = Quick::ActionId;
namespace {
struct Statistic { const char *key; const char *id; const char *label; };
const Statistic statistics[] = {
    {"average", ActionId::kCalcStatusAverage, QT_TR_NOOP("Average")},
    {"count", ActionId::kCalcStatusCount, QT_TR_NOOP("Count")},
    {"numbers", ActionId::kCalcStatusNumbers, QT_TR_NOOP("Numerical Count")},
    {"minimum", ActionId::kCalcStatusMinimum, QT_TR_NOOP("Minimum")},
    {"maximum", ActionId::kCalcStatusMaximum, QT_TR_NOOP("Maximum")},
    {"sum", ActionId::kCalcStatusSum, QT_TR_NOOP("Sum")}};
}
CalcViewTools::CalcViewTools(CalcHost *host) : QObject(host), m_host(host)
{
    connect(&CalcOptions::instance(), &CalcOptions::changed, this, [this] {
        sync(); emit changed(); m_host->updateSelectionStatus();
    });
    connect(&CalcOptions::instance(), &CalcOptions::saveFailed, this, [this](const QString &error) {
        m_host->showStatusMessage(tr("Could not save Calc options: %1").arg(error), 8000);
    });
}
bool CalcViewTools::formulaBar() const { return CalcOptions::instance().formulaBar(); }
void CalcViewTools::createActions()
{
    auto *model = m_host->actions();
    auto *options = model->add(QString::fromLatin1(ActionId::kCalcOptions), tr("Calc Options…"), {}, QStringLiteral("settings"));
    connect(options, &Quick::ActionEntry::triggered, this, &CalcViewTools::optionsRequested);
    const auto display = [this, model](const char *id, const QString &label, const QString &icon,
                                      bool Sheet::Display::*member) {
        auto *action = model->add(QString::fromLatin1(id), label, {}, icon);
        action->setCheckable(true);
        connect(action, &Quick::ActionEntry::toggled, this, [this, member, label](bool on) {
            if (m_syncing || m_host->sheet().display().*member == on) return;
            auto *doc = m_host->spreadsheetDocument();
            const auto before = doc->snapshotNow();
            auto &sheet = doc->workbook()->sheetAt(doc->activeSheet());
            auto value = sheet.display(); value.*member = on; sheet.setDisplay(value);
            doc->commitSnapshotStep(*before, label);
        });
    };
    display(ActionId::kCalcViewGridlines, tr("Gridlines"), QStringLiteral("grid-3x3"), &Sheet::Display::gridLines);
    display(ActionId::kCalcViewHeadings, tr("Headings"), QStringLiteral("table-2"), &Sheet::Display::headings);
    display(ActionId::kCalcViewRuler, tr("Ruler"), QStringLiteral("ruler"), &Sheet::Display::ruler);
    display(ActionId::kCalcViewWhiteSpace, tr("White Space"), QStringLiteral("between-horizontal-start"), &Sheet::Display::whiteSpace);
    const auto windowOption = [this, model](const char *id, const QString &label, bool WorkbookViewState::*member) {
        auto *action = model->add(QString::fromLatin1(id), label, {}, QStringLiteral("panel-bottom")); action->setCheckable(true);
        connect(action, &Quick::ActionEntry::toggled, this, [this, member, label](bool value) {
            auto *doc = m_host->spreadsheetDocument();
            if (m_syncing || doc->workbook()->source.view.*member == value) return;
            const auto before = doc->snapshotNow(); doc->workbook()->source.view.*member = value;
            doc->commitSnapshotStep(*before, label); emit changed();
        });
    };
    windowOption(ActionId::kCalcViewHorizontalScroll, tr("Horizontal Scroll Bar"), &WorkbookViewState::horizontalScroll);
    windowOption(ActionId::kCalcViewVerticalScroll, tr("Vertical Scroll Bar"), &WorkbookViewState::verticalScroll);
    windowOption(ActionId::kCalcViewSheetTabs, tr("Sheet Tabs"), &WorkbookViewState::sheetTabs);
    display(ActionId::kCalcViewZeros, tr("Zero Values"), QStringLiteral("binary"), &Sheet::Display::zeros);
    auto *formula = model->add(QString::fromLatin1(ActionId::kCalcViewFormulaBar), tr("Formula Bar"), {}, QStringLiteral("function-square"));
    formula->setCheckable(true);
    connect(formula, &Quick::ActionEntry::toggled, this, [this](bool on) {
        if (!m_syncing) CalcOptions::instance().setFormulaBar(on);
    });
    auto *zoom = model->add(QString::fromLatin1(ActionId::kCalcZoomSelection), tr("Zoom to Selection"), {}, QStringLiteral("scan"));
    connect(zoom, &Quick::ActionEntry::triggered, this, [this] {
        if (m_host->grid()) m_host->grid()->zoomToSelection();
    });
    for (const auto &stat : statistics) {
        auto *action = model->add(QString::fromLatin1(stat.id), tr(stat.label), {}, QStringLiteral("sigma"));
        action->setCheckable(true);
        connect(action, &Quick::ActionEntry::toggled, this, [this, key = QString::fromLatin1(stat.key)](bool on) {
            if (m_syncing) return;
            auto list = CalcOptions::instance().statistics();
            list.removeAll(key); if (on) list.append(key);
            CalcOptions::instance().setStatistics(list);
        });
    }
}
void CalcViewTools::insertMenus()
{
    using Quick::MenuNode;
    m_host->menuTree()->insertInto(QStringLiteral("fileMenu"), QString::fromLatin1(ActionId::kFileCloseWindow), MenuNode::action(QString::fromLatin1(ActionId::kCalcOptions)));
    QList<MenuNode> status;
    for (const auto &stat : statistics) status.append(MenuNode::action(QString::fromLatin1(stat.id)));
    auto *tree = m_host->menuTree();
    const QString anchor = QString::fromLatin1(ActionId::kViewZoomIn);
    for (const char *id : {ActionId::kCalcViewGridlines, ActionId::kCalcViewHeadings,
                           ActionId::kCalcViewFormulaBar, ActionId::kCalcViewZeros, ActionId::kCalcViewRuler, ActionId::kCalcViewWhiteSpace,
                           ActionId::kCalcViewHorizontalScroll, ActionId::kCalcViewVerticalScroll, ActionId::kCalcViewSheetTabs,
                           ActionId::kCalcZoomSelection})
        tree->insertInto(QStringLiteral("viewMenu"), anchor, MenuNode::action(QString::fromLatin1(id)));
    tree->insertInto(QStringLiteral("viewMenu"), anchor,
        MenuNode::submenu(QStringLiteral("calcStatusStatisticsMenu"), tr("Status Bar Statistics"), status));
}
void CalcViewTools::sync()
{
    m_syncing = true;
    auto *model = m_host->actions();
    const bool worksheet = !m_host->sheet().isChartSheet();
    for (const char *id : {ActionId::kCalcViewGridlines, ActionId::kCalcViewHeadings,
                           ActionId::kCalcViewZeros, ActionId::kCalcZoomSelection})
        model->setEnabled(QString::fromLatin1(id), worksheet);
    const auto &d = m_host->sheet().display();
    model->setChecked(QString::fromLatin1(ActionId::kCalcViewGridlines), d.gridLines);
    model->setChecked(QString::fromLatin1(ActionId::kCalcViewHeadings), d.headings);
    model->setChecked(QString::fromLatin1(ActionId::kCalcViewZeros), d.zeros);
    model->setChecked(QString::fromLatin1(ActionId::kCalcViewRuler), d.ruler);
    model->setChecked(QString::fromLatin1(ActionId::kCalcViewWhiteSpace), d.whiteSpace);
    const bool pageLayout = worksheet && d.mode == SheetViewMode::PageLayout;
    model->setEnabled(QString::fromLatin1(ActionId::kCalcViewRuler), pageLayout);
    model->setEnabled(QString::fromLatin1(ActionId::kCalcViewWhiteSpace), pageLayout);
    model->setChecked(QString::fromLatin1(ActionId::kCalcViewHorizontalScroll), horizontalScroll());
    model->setChecked(QString::fromLatin1(ActionId::kCalcViewVerticalScroll), verticalScroll());
    model->setChecked(QString::fromLatin1(ActionId::kCalcViewSheetTabs), sheetTabs());
    model->setChecked(QString::fromLatin1(ActionId::kCalcViewFormulaBar), formulaBar());
    const auto selected = CalcOptions::instance().statistics();
    for (const auto &stat : statistics) model->setChecked(QString::fromLatin1(stat.id), selected.contains(QString::fromLatin1(stat.key)));
    m_syncing = false;
    emit changed();
}
QVariantMap CalcViewTools::selectionStatistics() const
{
    const auto *grid = m_host->grid();
    if (grid == nullptr) return {};
    const auto areas = grid->selectionAreas();
    qint64 count = 0, numbers = 0;
    double sum = 0, correction = 0;
    double minimum = std::numeric_limits<double>::infinity(), maximum = -minimum;
    const auto &sheet = m_host->sheet();
    const auto filtered = sheet.filteredOutRows();
    const auto &cells = sheet.cells();
    const auto include = [&](const CellAddr &addr, const Cell &cell) {
        if (filtered.contains(addr.row)) return;
        const auto &value = cell.value;
        if (isBlank(value)) return;
        ++count;
        if (!isNumber(value)) return;
        const double number = toNumber(value).value_or(0);
        const double adjusted = number - correction;
        const double next = sum + adjusted;
        correction = (next - sum) - adjusted; sum = next;
        ++numbers; minimum = qMin(minimum, number); maximum = qMax(maximum, number);
    };
    qint64 addresses = 0;
    for (const auto &area : areas) addresses += area.cellCount();
    // Walk whichever is smaller: selected addresses or the sparse cell map.
    // A single-cell cursor in a huge workbook remains constant-time, while
    // selecting a million empty rows does not walk a million addresses.
    if (addresses < cells.size()) {
        QSet<quint64> visited;
        for (const auto &area : areas) for (qint32 row = area.topLeft.row; row <= area.bottomRight.row; ++row)
            for (qint32 col = area.topLeft.col; col <= area.bottomRight.col; ++col) {
                const quint64 key = quint64(quint32(row)) | (quint64(quint32(col)) << 32);
                if (visited.contains(key)) continue;
                visited.insert(key);
                if (const auto *cell = sheet.cellAt({row, col})) include({row, col}, *cell);
            }
    } else for (auto it = cells.cbegin(); it != cells.cend(); ++it) {
        const CellAddr addr{qint32(it.key() & 0xffffffffu), qint32(it.key() >> 32)};
        if (std::any_of(areas.cbegin(), areas.cend(), [&addr](const CellRange &area) { return area.contains(addr); }))
            include(addr, it.value());
    }
    QVariantMap result{{QStringLiteral("count"), count}, {QStringLiteral("numbers"), numbers}};
    if (numbers > 0) {
        result.insert(QStringLiteral("sum"), sum); result.insert(QStringLiteral("average"), sum / double(numbers));
        result.insert(QStringLiteral("minimum"), minimum); result.insert(QStringLiteral("maximum"), maximum);
    }
    return result;
}
QString CalcViewTools::statisticsText() const
{
    const auto values = selectionStatistics();
    const auto selected = CalcOptions::instance().statistics();
    QString text;
    for (const auto &stat : statistics) {
        const QString key = QString::fromLatin1(stat.key);
        if (!selected.contains(key) || !values.contains(key)) continue;
        if ((key == u"count" || key == u"numbers") && values.value(key).toLongLong() == 0) continue;
        text += QStringLiteral("   %1: %2").arg(tr(stat.label), QLocale().toString(values.value(key).toDouble(), 'g', 12));
    }
    return text;
}
}
