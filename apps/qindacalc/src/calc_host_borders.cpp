// SPDX-License-Identifier: GPL-3.0-or-later
// CalcHost's Borders commands (M99, D-115): Excel's list — Bottom, Top, Left,
// Right, No Border, All Borders, Outside Borders, Thick Outside Borders,
// Bottom Double, Thick Bottom, Top and Bottom, Top and Thick Bottom, Top and
// Double Bottom — and the Line Style and Line Color submenus that choose the
// line those commands draw (all of Excel's thirteen styles and a palette of
// colours, Automatic first). The chosen line is the window's state, like
// Excel's, not the document's: it is what the next command uses.

#include "calc_host.h"

#include "standard_actions.h"

#include "sheet.h"

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;
using Quick::ActionEntry;
using Quick::MenuNode;
namespace ActionId = Quick::ActionId;

namespace {

struct StyleEntry {
    BorderStyle style;
    const char *id;
    const char *label;
};

// Excel's Line Style list, in its order.
const StyleEntry kLineStyles[] = {
    {BorderStyle::Thin, "calcBorderStyle_thin", QT_TR_NOOP("&Thin")},
    {BorderStyle::Hair, "calcBorderStyle_hair", QT_TR_NOOP("&Hair")},
    {BorderStyle::Dotted, "calcBorderStyle_dotted", QT_TR_NOOP("Do&tted")},
    {BorderStyle::DashDotDot, "calcBorderStyle_dashDotDot", QT_TR_NOOP("Dash-Dot-Dot")},
    {BorderStyle::DashDot, "calcBorderStyle_dashDot", QT_TR_NOOP("Dash-&Dot")},
    {BorderStyle::Dashed, "calcBorderStyle_dashed", QT_TR_NOOP("&Dashed")},
    {BorderStyle::Medium, "calcBorderStyle_medium", QT_TR_NOOP("&Medium")},
    {BorderStyle::MediumDashDotDot, "calcBorderStyle_mediumDashDotDot", QT_TR_NOOP("Medium Dash-Dot-Dot")},
    {BorderStyle::MediumDashDot, "calcBorderStyle_mediumDashDot", QT_TR_NOOP("Medium Dash-Dot")},
    {BorderStyle::MediumDashed, "calcBorderStyle_mediumDashed", QT_TR_NOOP("Medium Dashed")},
    {BorderStyle::Thick, "calcBorderStyle_thick", QT_TR_NOOP("T&hick")},
    {BorderStyle::Double, "calcBorderStyle_double", QT_TR_NOOP("Dou&ble")},
    {BorderStyle::SlantDashDot, "calcBorderStyle_slantDashDot", QT_TR_NOOP("Slanted Dash-Dot")},
};

struct ColorEntry {
    const char *id;
    const char *label;
    quint32 rgb; // 0xRRGGBB; the Automatic entry has none
    bool automatic;
};

// Automatic (the ink), then black, grey and Excel's ten standard colours.
const ColorEntry kLineColors[] = {
    {"calcBorderColor_auto", QT_TR_NOOP("&Automatic"), 0, true},
    {"calcBorderColor_black", QT_TR_NOOP("&Black"), 0x000000, false},
    {"calcBorderColor_gray", QT_TR_NOOP("&Gray"), 0x7F7F7F, false},
    {"calcBorderColor_darkRed", QT_TR_NOOP("Dark Red"), 0xC00000, false},
    {"calcBorderColor_red", QT_TR_NOOP("&Red"), 0xFF0000, false},
    {"calcBorderColor_orange", QT_TR_NOOP("&Orange"), 0xFFC000, false},
    {"calcBorderColor_yellow", QT_TR_NOOP("&Yellow"), 0xFFFF00, false},
    {"calcBorderColor_lightGreen", QT_TR_NOOP("Light Green"), 0x92D050, false},
    {"calcBorderColor_green", QT_TR_NOOP("Gr&een"), 0x00B050, false},
    {"calcBorderColor_lightBlue", QT_TR_NOOP("Light Blue"), 0x00B0F0, false},
    {"calcBorderColor_blue", QT_TR_NOOP("Bl&ue"), 0x0070C0, false},
    {"calcBorderColor_darkBlue", QT_TR_NOOP("Dark Blue"), 0x002060, false},
    {"calcBorderColor_purple", QT_TR_NOOP("&Purple"), 0x7030A0, false},
};

Rgb rgbOf(quint32 value)
{
    return Rgb{quint8((value >> 16) & 0xff), quint8((value >> 8) & 0xff), quint8(value & 0xff)};
}

} // namespace

BorderEdge CalcHost::borderLine(std::optional<BorderStyle> style) const
{
    BorderEdge edge;
    edge.style = style.value_or(m_borderStyle);
    edge.color = m_borderColor;
    return edge;
}

void CalcHost::runBorders(const BorderPlan &plan, const QString &undoText)
{
    m_document->applyBordersAreas(m_editing->areas(), plan, undoText); // every area (M106)
    refreshGrid();
}

void CalcHost::createBorderActions()
{
    Quick::ActionModel *model = actions();
    const auto make = [this, model](const char *id, const QString &text, auto plan, const QString &undoText) {
        ActionEntry *entry = model->add(QString::fromLatin1(id), text);
        connect(entry, &ActionEntry::triggered, this, [this, plan, undoText] { runBorders(plan(), undoText); });
        return entry;
    };
    // The three that were there first keep their ids and meaning: All
    // Borders, Outside Borders, No Border — now with the chosen line.
    const auto outline = [this](const BorderEdge &line) {
        BorderPlan plan;
        plan.left = plan.right = plan.top = plan.bottom = line;
        return plan;
    };
    connect(model->add(QString::fromLatin1(ActionId::kCalcBordersAll), tr("&All Borders"), {}, QStringLiteral("grid-2x2")),
            &ActionEntry::triggered, this, [this, outline] {
                BorderPlan plan = outline(borderLine());
                plan.insideVertical = plan.insideHorizontal = borderLine();
                runBorders(plan, tr("All borders"));
            });
    connect(model->add(QString::fromLatin1(ActionId::kCalcBordersOutline), tr("&Outside Borders")), &ActionEntry::triggered,
            this, [this, outline] { runBorders(outline(borderLine()), tr("Outside borders")); });
    connect(model->add(QString::fromLatin1(ActionId::kCalcBordersNone), tr("&No Border")), &ActionEntry::triggered, this, [this] {
        BorderPlan plan;
        plan.clearAll = true;
        runBorders(plan, tr("Clear borders"));
    });
    make("calcBorderThickOutsideAction", tr("T&hick Outside Borders"),
         [this, outline] { return outline(borderLine(BorderStyle::Thick)); }, tr("Thick outside borders"));
    const auto plan = [](std::optional<BorderEdge> top, std::optional<BorderEdge> bottom, std::optional<BorderEdge> left = {},
                         std::optional<BorderEdge> right = {}) {
        BorderPlan out;
        out.top = top;
        out.bottom = bottom;
        out.left = left;
        out.right = right;
        return out;
    };
    make("calcBorderBottomAction", tr("&Bottom Border"), [this, plan] { return plan({}, borderLine()); }, tr("Bottom border"));
    make("calcBorderTopAction", tr("&Top Border"), [this, plan] { return plan(borderLine(), {}); }, tr("Top border"));
    make("calcBorderLeftAction", tr("&Left Border"), [this, plan] { return plan({}, {}, borderLine()); }, tr("Left border"));
    make("calcBorderRightAction", tr("&Right Border"), [this, plan] { return plan({}, {}, {}, borderLine()); },
         tr("Right border"));
    make("calcBorderBottomDoubleAction", tr("Bottom &Double Border"),
         [this, plan] { return plan({}, borderLine(BorderStyle::Double)); }, tr("Bottom double border"));
    make("calcBorderBottomThickAction", tr("T&hick Bottom Border"),
         [this, plan] { return plan({}, borderLine(BorderStyle::Thick)); }, tr("Thick bottom border"));
    make("calcBorderTopBottomAction", tr("Top and Botto&m Border"), [this, plan] { return plan(borderLine(), borderLine()); },
         tr("Top and bottom border"));
    make("calcBorderTopThickBottomAction", tr("Top and Thick Bottom Border"),
         [this, plan] { return plan(borderLine(), borderLine(BorderStyle::Thick)); }, tr("Top and thick bottom border"));
    make("calcBorderTopDoubleBottomAction", tr("Top and Double Bottom Border"),
         [this, plan] { return plan(borderLine(), borderLine(BorderStyle::Double)); }, tr("Top and double bottom border"));
    // Line Style: the line the commands above draw. A radio group, since one
    // is always in force.
    for (const StyleEntry &entry : kLineStyles) {
        ActionEntry *action = model->add(QString::fromLatin1(entry.id), tr(entry.label));
        action->setCheckable(true);
        action->setRadioGroup(QStringLiteral("calcBorderStyle"));
        connect(action, &ActionEntry::triggered, this, [this, style = entry.style] {
            m_borderStyle = style;
            syncLookFromCursor();
        });
    }
    for (const ColorEntry &entry : kLineColors) {
        ActionEntry *action = model->add(QString::fromLatin1(entry.id), tr(entry.label));
        action->setCheckable(true);
        action->setRadioGroup(QStringLiteral("calcBorderColor"));
        connect(action, &ActionEntry::triggered, this, [this, entry] {
            m_borderColor = entry.automatic ? std::nullopt : std::optional<StyleColor>(rgbOf(entry.rgb));
            syncLookFromCursor();
        });
    }
    connect(model->add(QStringLiteral("calcBorderColorMoreAction"), tr("&More Colors…")), &ActionEntry::triggered, this,
            [this] { emit borderColorDialogRequested(); });
}

void CalcHost::applyBorderColor(const QColor &color)
{
    if (color.isValid()) {
        m_borderColor = StyleColor(Rgb{quint8(color.red()), quint8(color.green()), quint8(color.blue())});
        syncLookFromCursor();
    }
}

QList<MenuNode> CalcHost::bordersMenuNodes() const
{
    const auto a = [](const char *id) { return MenuNode::action(QString::fromLatin1(id)); };
    QList<MenuNode> styles;
    for (const StyleEntry &entry : kLineStyles) {
        styles.append(a(entry.id));
    }
    QList<MenuNode> colors;
    for (const ColorEntry &entry : kLineColors) {
        colors.append(a(entry.id));
    }
    colors.append(MenuNode::separator());
    colors.append(a("calcBorderColorMoreAction"));
    return {a("calcBorderBottomAction"), a("calcBorderTopAction"), a("calcBorderLeftAction"), a("calcBorderRightAction"),
            MenuNode::separator(), a(ActionId::kCalcBordersNone), a(ActionId::kCalcBordersAll), a(ActionId::kCalcBordersOutline),
            a("calcBorderThickOutsideAction"), MenuNode::separator(), a("calcBorderBottomDoubleAction"),
            a("calcBorderBottomThickAction"), a("calcBorderTopBottomAction"), a("calcBorderTopThickBottomAction"),
            a("calcBorderTopDoubleBottomAction"), MenuNode::separator(),
            MenuNode::submenu(QStringLiteral("calcBorderColorMenu"), tr("Line &Color"), colors),
            MenuNode::submenu(QStringLiteral("calcBorderStyleMenu"), tr("Line St&yle"), styles)};
}

void CalcHost::syncBordersFromState()
{
    Quick::ActionModel *model = actions();
    for (const StyleEntry &entry : kLineStyles) {
        model->setChecked(QString::fromLatin1(entry.id), entry.style == m_borderStyle);
    }
    for (const ColorEntry &entry : kLineColors) {
        const bool same = entry.automatic ? !m_borderColor.has_value()
                                          : m_borderColor.has_value() && *m_borderColor == rgbOf(entry.rgb);
        model->setChecked(QString::fromLatin1(entry.id), same);
    }
}

} // namespace QindaOffice::Apps::QindaCalc
