// SPDX-License-Identifier: GPL-3.0-or-later
// CalcHost's alignment commands (M99, D-115): Top, Middle and Bottom Align
// and Excel's other vertical placements, Justify, Distributed, Fill and
// Center Across Selection, Increase and Decrease Indent, the Orientation
// menu (angles, vertical text, rotate up and down), Shrink to Fit, Double
// Underline — and the tab colour of the sheet, which lives on the Sheet tab
// and the sheet-tab menu. One ActionEntry each, shared by every route.

#include "calc_host.h"

#include "standard_actions.h"

#include "sheet.h"

namespace QindaOffice::Apps::QindaCalc {

using namespace CalcEng;
using Quick::ActionEntry;
using Quick::MenuNode;
namespace ActionId = Quick::ActionId;

namespace {

struct Placement {
    const char *id;
    const char *label;
    int value;
    const char *icon;
};

// The horizontal placements that arrived with M99; Left, Center and Right
// are the older commands (formatAlign…Action).
const Placement kHorizontal[] = {
    {"calcAlignGeneralAction", QT_TR_NOOP("&General Alignment"), kAlignGeneral, nullptr},
    {"calcAlignFillAction", QT_TR_NOOP("&Fill"), kAlignFill, nullptr},
    {"calcAlignJustifyAction", QT_TR_NOOP("&Justify"), kAlignJustify, "align-justify"},
    {"calcAlignCenterAcrossAction", QT_TR_NOOP("Center &Across Selection"), kAlignCenterContinuous, "text-align-center"},
    {"calcAlignDistributedAction", QT_TR_NOOP("&Distributed (Indent)"), kAlignDistributed, "align-horizontal-distribute-center"},
};

const Placement kVertical[] = {
    {"calcAlignTopAction", QT_TR_NOOP("&Top Align"), kVAlignTop, "align-start-vertical"},
    {"calcAlignMiddleAction", QT_TR_NOOP("&Middle Align"), kVAlignCenter, "align-center-vertical"},
    {"calcAlignBottomAction", QT_TR_NOOP("&Bottom Align"), kVAlignBottom, "align-end-vertical"},
    {"calcAlignVJustifyAction", QT_TR_NOOP("Vertical &Justify"), kVAlignJustify, nullptr},
    {"calcAlignVDistributedAction", QT_TR_NOOP("Vertical D&istributed"), kVAlignDistributed, "align-vertical-space-between"},
};

// Excel's Orientation menu, as it encodes the angle.
const Placement kOrientation[] = {
    {"calcOrientCounterclockwiseAction", QT_TR_NOOP("Angle Counter&clockwise"), 45, "rotate-ccw"},
    {"calcOrientClockwiseAction", QT_TR_NOOP("Angle C&lockwise"), 135, "rotate-cw"},
    {"calcOrientVerticalAction", QT_TR_NOOP("&Vertical Text"), kRotationStacked, "type"},
    {"calcOrientUpAction", QT_TR_NOOP("Rotate Text &Up"), 90, "arrow-up"},
    {"calcOrientDownAction", QT_TR_NOOP("Rotate Text &Down"), 180, "arrow-down"},
};

struct TabColor {
    const char *id;
    const char *label;
    quint32 rgb;
};

// Excel's ten standard colours for a tab.
const TabColor kTabColors[] = {
    {"calcTabColor_darkRed", QT_TR_NOOP("Dark Red"), 0xC00000},     {"calcTabColor_red", QT_TR_NOOP("Red"), 0xFF0000},
    {"calcTabColor_orange", QT_TR_NOOP("Orange"), 0xFFC000},        {"calcTabColor_yellow", QT_TR_NOOP("Yellow"), 0xFFFF00},
    {"calcTabColor_lightGreen", QT_TR_NOOP("Light Green"), 0x92D050}, {"calcTabColor_green", QT_TR_NOOP("Green"), 0x00B050},
    {"calcTabColor_lightBlue", QT_TR_NOOP("Light Blue"), 0x00B0F0}, {"calcTabColor_blue", QT_TR_NOOP("Blue"), 0x0070C0},
    {"calcTabColor_darkBlue", QT_TR_NOOP("Dark Blue"), 0x002060},   {"calcTabColor_purple", QT_TR_NOOP("Purple"), 0x7030A0},
};

Rgb rgbOf(quint32 value)
{
    return Rgb{quint8((value >> 16) & 0xff), quint8((value >> 8) & 0xff), quint8(value & 0xff)};
}

} // namespace

void CalcHost::createAlignActions()
{
    Quick::ActionModel *model = actions();
    const auto icon = [](const char *name) { return name != nullptr ? QString::fromLatin1(name) : QString(); };
    for (const Placement &p : kHorizontal) {
        ActionEntry *entry = model->add(QString::fromLatin1(p.id), tr(p.label), {}, icon(p.icon));
        entry->setCheckable(true);
        entry->setRadioGroup(QStringLiteral("calcAlign"));
        connect(entry, &ActionEntry::triggered, this, [this, value = p.value] {
            if (!m_syncing) {
                StylePatch patch;
                patch.alignment = value;
                applyPatch(patch, tr("Alignment"));
            }
        });
    }
    for (const Placement &p : kVertical) {
        ActionEntry *entry = model->add(QString::fromLatin1(p.id), tr(p.label), {}, icon(p.icon));
        entry->setCheckable(true);
        entry->setRadioGroup(QStringLiteral("calcVAlign"));
        connect(entry, &ActionEntry::triggered, this, [this, value = p.value] {
            if (!m_syncing) {
                StylePatch patch;
                patch.vAlign = value;
                applyPatch(patch, tr("Vertical alignment"));
            }
        });
    }
    // An orientation toggles: choosing the one in force puts the text back.
    for (const Placement &p : kOrientation) {
        ActionEntry *entry = model->add(QString::fromLatin1(p.id), tr(p.label), {}, icon(p.icon));
        entry->setCheckable(true);
        connect(entry, &ActionEntry::toggled, this, [this, value = p.value](bool on) {
            if (!m_syncing) {
                StylePatch patch;
                patch.rotation = on ? value : 0;
                applyPatch(patch, tr("Orientation"));
            }
        });
    }
    connect(model->add(QStringLiteral("calcIndentIncreaseAction"), tr("&Increase Indent"), {}, QStringLiteral("indent-increase")),
            &ActionEntry::triggered, this, [this] {
                StylePatch patch;
                patch.indentStep = 1;
                applyPatch(patch, tr("Increase indent"));
            });
    connect(model->add(QStringLiteral("calcIndentDecreaseAction"), tr("D&ecrease Indent"), {}, QStringLiteral("indent-decrease")),
            &ActionEntry::triggered, this, [this] {
                StylePatch patch;
                patch.indentStep = -1;
                applyPatch(patch, tr("Decrease indent"));
            });
    ActionEntry *shrink = model->add(QStringLiteral("calcShrinkToFitAction"), tr("S&hrink to Fit"), {}, QStringLiteral("shrink"));
    shrink->setCheckable(true);
    connect(shrink, &ActionEntry::toggled, this, [this](bool on) {
        if (!m_syncing) {
            StylePatch patch;
            patch.shrinkToFit = on;
            applyPatch(patch, tr("Shrink to fit"));
        }
    });
    ActionEntry *doubleUnderline = model->add(QStringLiteral("calcUnderlineDoubleAction"), tr("Dou&ble Underline"));
    doubleUnderline->setCheckable(true);
    connect(doubleUnderline, &ActionEntry::toggled, this, [this](bool on) {
        if (!m_syncing) {
            StylePatch patch;
            patch.underline = on ? Underline(Underline::Double) : Underline();
            applyPatch(patch, tr("Double underline"));
        }
    });
    // The sheet's tab colour: the ten standard colours, No Color, and More
    // Colors… (the window's colour dialog answers through applyTabColor).
    for (const TabColor &color : kTabColors) {
        connect(model->add(QString::fromLatin1(color.id), tr(color.label)), &ActionEntry::triggered, this,
                [this, rgb = color.rgb] { m_document->setSheetTabColor(m_document->activeSheet(), StyleColor(rgbOf(rgb))); });
    }
    connect(model->add(QStringLiteral("calcTabColorNoneAction"), tr("No Color")), &ActionEntry::triggered, this,
            [this] { m_document->setSheetTabColor(m_document->activeSheet(), std::nullopt); });
    connect(model->add(QStringLiteral("calcTabColorMoreAction"), tr("More Colors…")), &ActionEntry::triggered, this,
            [this] { emit tabColorDialogRequested(); });
}

void CalcHost::applyTabColor(const QColor &color)
{
    if (color.isValid()) {
        m_document->setSheetTabColor(m_document->activeSheet(),
                                     StyleColor(Rgb{quint8(color.red()), quint8(color.green()), quint8(color.blue())}));
    }
}

QStringList CalcHost::sheetTabColors() const
{
    QStringList colors;
    const Workbook *book = m_document->workbook();
    const int tabs = int(sheetNames().size());
    for (int view = 0; view < tabs; ++view) {
        const qint32 engine = engineSheetIndex(view);
        const std::optional<StyleColor> color = engine >= 0 ? book->sheetAt(engine).tabColor() : std::nullopt;
        colors.append(color.has_value() ? QColor(color->r, color->g, color->b).name() : QString());
    }
    return colors;
}

void CalcHost::insertLookMenus()
{
    const auto a = [](const char *id) { return MenuNode::action(QString::fromLatin1(id)); };
    QList<MenuNode> alignment;
    for (const Placement &p : kHorizontal) {
        alignment.append(a(p.id));
    }
    alignment.append(MenuNode::separator());
    for (const Placement &p : kVertical) {
        alignment.append(a(p.id));
    }
    QList<MenuNode> orientation;
    for (const Placement &p : kOrientation) {
        orientation.append(a(p.id));
    }
    QList<MenuNode> tabColors;
    for (const TabColor &color : kTabColors) {
        tabColors.append(a(color.id));
    }
    tabColors.append(MenuNode::separator());
    tabColors.append(a("calcTabColorNoneAction"));
    tabColors.append(a("calcTabColorMoreAction"));
    const QString format = QStringLiteral("calcFormatMenu");
    menuTree()->insertInto(format, QString::fromLatin1(ActionId::kFormatStrikeOut), a("calcUnderlineDoubleAction"));
    const QString bordersAnchor = QStringLiteral("calcBordersMenu");
    menuTree()->insertInto(format, bordersAnchor, MenuNode::submenu(QStringLiteral("calcAlignMenu"), tr("A&lignment"), alignment));
    menuTree()->insertInto(format, bordersAnchor,
                           MenuNode::submenu(QStringLiteral("calcOrientMenu"), tr("Or&ientation"), orientation));
    menuTree()->insertInto(format, bordersAnchor, a("calcIndentDecreaseAction"));
    menuTree()->insertInto(format, bordersAnchor, a("calcIndentIncreaseAction"));
    menuTree()->insertInto(format, bordersAnchor, a("calcShrinkToFitAction"));
    menuTree()->insertInto(QStringLiteral("calcSheetMenu"), QString::fromLatin1(ActionId::kCalcSheetHide),
                           MenuNode::submenu(QStringLiteral("calcTabColorMenu"), tr("&Tab Color"), tabColors));
    menuTree()->insertInto(QStringLiteral("calcSheetMenu"), QString::fromLatin1(ActionId::kCalcSheetHide), MenuNode::separator());
}

void CalcHost::syncLookFromCursor()
{
    m_syncing = true;
    const CellStyle *style = m_document->workbook()->style(sheet().styleIdAt(cursor()));
    const CellStyle plain;
    if (style == nullptr) {
        style = &plain;
    }
    Quick::ActionModel *model = actions();
    for (const Placement &p : kHorizontal) {
        model->setChecked(QString::fromLatin1(p.id), style->alignment == p.value);
    }
    for (const Placement &p : kVertical) {
        model->setChecked(QString::fromLatin1(p.id), style->vAlign == p.value);
    }
    for (const Placement &p : kOrientation) {
        model->setChecked(QString::fromLatin1(p.id), style->rotation == p.value);
    }
    model->setChecked(QStringLiteral("calcShrinkToFitAction"), style->shrinkToFit);
    model->setChecked(QStringLiteral("calcUnderlineDoubleAction"), style->underline.kind() == Underline::Double);
    syncBordersFromState();
    m_syncing = false;
}

} // namespace QindaOffice::Apps::QindaCalc
