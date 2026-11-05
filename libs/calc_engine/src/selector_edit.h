// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "selector.h"
#include "pivot_edit.h"
#include <QHash>

namespace QindaOffice::Calc {
// All operations are synchronous. Workbook owns model values; returned pointers
// remain valid only until its selector/report collections change. Callers own
// sheet/object protection, Undo and notifications. A failed edit changes nothing.
[[nodiscard]] const SelectorCache *selectorCacheOf(const Workbook &book, const QUuid &id);
[[nodiscard]] const SelectorView *selectorViewOf(const Workbook &book, const QUuid &id);
[[nodiscard]] PivotRef pivotById(const Workbook &book, const QUuid &id);

[[nodiscard]] PivotSourceFilter selectorReportFilter(const SelectorCache &cache, const PivotCache &source);

struct SelectorChange {
    SelectorCache cache;
    QList<SelectorView> newViews;
    std::optional<PivotCache> timelineCache;
    bool preserveTableFilter = false; // inserting/styling a view retains a native custom/table filter
};
// Shared transaction used by multi-field insertion, connections and filtering.
// Prepare every affected report and all future extents before installing any
// cache, view, table filter or report output. New cache names must be unique.
bool applySelectorChanges(Workbook &book, const QList<SelectorChange> &changes, QString *error = nullptr,
                          const QHash<QUuid, PivotTable> &reportEdits = {});
bool setSelectorSelection(Workbook &book, const QUuid &cache, const QList<Value> &selected, bool all,
                           QString *error = nullptr);
bool setTimelineSelection(Workbook &book, const QUuid &cache, const std::optional<TimelineRange> &range,
                           QString *error = nullptr);
bool connectSelectorReports(Workbook &book, const QUuid &cache, const QList<QUuid> &reports,
                             QString *error = nullptr);
// Removing a view leaves its shared cache/filter intact, including other views.
bool removeSelectorView(Workbook &book, const QUuid &view);
} // namespace QindaOffice::Calc
