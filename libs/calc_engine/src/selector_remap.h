// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "selector.h"
namespace QindaOffice::Calc {
// Prepared alongside a shared PivotCache mutation. No workbook mutation until
// every report using the new cache has passed layout/collision validation.
struct SelectorRemap {
    QList<SelectorCache> caches;
    QList<PivotCache> timelines;
};
void retainSelectorItems(const Workbook &, const PivotCache &old, PivotCache &fresh);
bool prepareSelectorRemap(const Workbook &, const PivotCache &old, const PivotCache &mappingBase,
                          const PivotCache &fresh, bool includeNew, SelectorRemap *, QString *error);
void remapSelectorFilters(PivotTable &, const PivotCache &, const SelectorRemap &);
void commitSelectorRemap(Workbook &, const SelectorRemap &);
void pruneSelectorConnections(Workbook &);
}
