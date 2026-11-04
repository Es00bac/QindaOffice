// SPDX-License-Identifier: GPL-3.0-or-later
// Format Cells' commands (calc_format_cells.h, M107, D-124): Ctrl+1 and the
// launchers of the Font, Alignment and Number groups, the Number group's
// Accounting Number Format (with Excel's currency choices), Percent Style,
// Comma Style, Increase and Decrease Decimal, and the Font group's Increase
// and Decrease Font Size.

#include "calc_format_cells.h"

#include "calc_format_painter.h"
#include "calc_host.h"
#include "number_format_catalog.h"
#include "standard_actions.h"

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;
using Quick::ActionEntry;
using Quick::MenuNode;

namespace {

// Excel's Accounting Number Format menu: the currency symbols it offers (indexes into
// currencySymbols()) — $, £, €, ¥ and Swiss francs.
const int kAccountingSymbols[] = {1, 6, 4, 8, 11};

} // namespace

CalcFormatCells::CalcFormatCells(CalcHost *host)
    : QObject(host)
    , m_host(host)
    , m_cellStyles(new CalcCellStyles(host))
    , m_tableStyles(new CalcTableStyles(host))
    , m_painter(new CalcFormatPainter(host))
{
}

void CalcFormatCells::createActions(Quick::ActionModel *model)
{
    const auto make = [model](const char *id, const QString &text, const QKeySequence &shortcut = {}, const char *icon = nullptr) {
        return model->add(QString::fromLatin1(id), text, shortcut, icon != nullptr ? QString::fromLatin1(icon) : QString());
    };
    const struct {
        const char *id;
        QString text;
        const char *tab;
        QKeySequence shortcut;
        const char *icon;
    } openers[] = {{"calcFormatCellsAction", tr("Format &Cells…"), "number", QKeySequence(QStringLiteral("Ctrl+1")), "square-pen"},
                   {"calcFormatCellsFontAction", tr("Format Cells: &Font…"), "font", {}, "corner-down-right"},
                   {"calcFormatCellsAlignmentAction", tr("Format Cells: &Alignment…"), "alignment", {}, "corner-down-right"},
                   {"calcFormatCellsNumberAction", tr("Format Cells: &Number…"), "number", {}, "corner-down-right"},
                   {"calcFormatCellsBorderAction", tr("Format Cells: &Border…"), "border", {}, nullptr},
                   {"calcFormatCellsFillAction", tr("Format Cells: Fi&ll…"), "fill", {}, nullptr},
                   {"calcFormatCellsProtectionAction", tr("Format Cells: &Protection…"), "protection", {}, nullptr},
                   {"calcMoreNumberFormatsAction", tr("&More Number Formats…"), "number", {}, nullptr}};
    for (const auto &opener : openers) {
        connect(make(opener.id, opener.text, opener.shortcut, opener.icon), &ActionEntry::triggered, this,
                [this, tab = QString::fromLatin1(opener.tab)] { emit openRequested(tab); });
    }
    connect(make("calcAccountingFormatAction", tr("&Accounting Number Format"), {}, "circle-dollar-sign"), &ActionEntry::triggered, this,
            [this] { accountingFormat(kAccountingSymbols[0]); });
    for (const int symbol : kAccountingSymbols) {
        connect(make(("calcAccountingSymbol_" + std::to_string(symbol)).c_str(), CalcEng::currencySymbols().at(symbol).label), &ActionEntry::triggered,
                this, [this, symbol] { accountingFormat(symbol); });
    }
    connect(make("calcPercentStyleAction", tr("&Percent Style"), {}, "percent"), &ActionEntry::triggered, this, [this] { percentStyle(); });
    connect(make("calcCommaStyleAction", tr("&Comma Style"), {}, "text-quote"), &ActionEntry::triggered, this, [this] { commaStyle(); });
    connect(make("calcIncreaseDecimalAction", tr("&Increase Decimal"), {}, "chevrons-right"), &ActionEntry::triggered, this,
            [this] { changeDecimals(1); });
    connect(make("calcDecreaseDecimalAction", tr("&Decrease Decimal"), {}, "chevrons-left"), &ActionEntry::triggered, this,
            [this] { changeDecimals(-1); });
    connect(make("calcIncreaseFontSizeAction", tr("Increase Font &Size"), {}, "chevrons-up"), &ActionEntry::triggered, this,
            [this] { changeFontSize(1); });
    connect(make("calcDecreaseFontSizeAction", tr("Decrease Font Si&ze"), {}, "chevrons-down"), &ActionEntry::triggered, this,
            [this] { changeFontSize(-1); });
}

void CalcFormatCells::insertMenus(Quick::MenuTree *tree)
{
    // AGENT-GUARD (manager note, M107): the desktop's menu validator allows 1,024 items per exported
    // tree, each id once — one entry per dialog here. The Number and Font groups' commands (Accounting,
    // Percent, Comma, Increase / Decrease Decimal and Font Size) are ribbon-only, as in Excel; they are
    // ActionModel entries, so the command search and the agent reach them by id.
    tree->appendTo(QStringLiteral("calcFormatMenu"), MenuNode::action(QStringLiteral("calcFormatCellsAction")));
}

} // namespace QindaOffice::Apps::QindaCalc
