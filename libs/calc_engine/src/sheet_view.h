// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QString>
#include <QStringView>
namespace QindaOffice::Calc {
enum class SheetViewMode : quint8 { Normal, PageBreakPreview, PageLayout };
inline QString sheetViewModeName(SheetViewMode mode)
{
    if (mode == SheetViewMode::PageLayout) return QStringLiteral("pageLayout");
    if (mode == SheetViewMode::PageBreakPreview) return QStringLiteral("pageBreakPreview");
    return QStringLiteral("normal");
}
inline SheetViewMode sheetViewModeFromName(QStringView name)
{
    if (name == u"pageLayout") return SheetViewMode::PageLayout;
    if (name == u"pageBreakPreview") return SheetViewMode::PageBreakPreview;
    return SheetViewMode::Normal;
}
inline int sheetViewZoom(int value, int fallback = 100)
{
    return value > 0 ? qBound(10, value, 400) : qBound(10, fallback, 400);
}
}
