// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "drawing_anchor.h"
#include "pivot.h"
#include <QDate>
#include <QList>
#include <QStringList>
#include <optional>

namespace QindaOffice::Calc {
// A cache owns filtering; any number of floating views can display it. Item
// identity uses typed values, never the position in a refreshable PivotCache.
// Workbook owns both collections; document commands own protection and Undo.
enum class SelectorKind : quint8 { Slicer, Timeline };
enum class SelectorCrossFilter : quint8 { None, ShowDataFirst, ShowDataInOrder };
enum class TimelineLevel : quint8 { Year, Quarter, Month, Day };
struct TimelineRange {
    QDate first;
    QDate last; // inclusive calendar day
    bool operator==(const TimelineRange &) const = default;
};
struct SelectorCache {
    QUuid id = QUuid::createUuid();
    QString name; // unique among workbook defined names
    bool nativeIdentity = false; // source xr10:uid; new members follow the workbook's UID convention
    SelectorKind kind = SelectorKind::Slicer;
    // Pivot selectors use cacheId; table slicers use tableName. The source
    // field name survives column moves, and source edits remap it explicitly.
    qint32 cacheId = -1;
    QString tableName;
    QString fieldName;
    QList<QUuid> pivotIds; // stable report identities, independent of captions/sheet moves
    QStringList sourcePivotParts; // native import association before the reports are read
    bool all = true;
    QList<Value> selected;
    bool includeNewItems = true;
    bool descending = false;
    bool customListSort = true;
    SelectorCrossFilter crossFilter = SelectorCrossFilter::ShowDataFirst;
    bool hideItemsWithNoData = false;
    bool showMissing = true;
    std::optional<TimelineRange> dateSelection;
    std::optional<PivotFilter> timelineFilter; // native/custom date filters beyond a selected range
    quint32 minimalRefreshVersion = 0;
    quint32 lastRefreshVersion = 0;
    // MS-XLSX 2.3.5.1.2: native timelines require a distinct dedicated cache,
    // based on the same source as the connected report caches.
    qint32 timelineCacheId = -1;
    QByteArray extensions;
    QString sourcePart;
    QByteArray sourceFingerprint;
    bool modelled = true;
    QString unsupportedReason;
    bool operator==(const SelectorCache &) const = default;
};
struct SelectorView : DrawingAnchor {
    QUuid cache;
    QString name; // native view identity, workbook-unique
    bool nativeIdentity = false;
    bool lockedPosition = false; // independent of worksheet protection's DrawingAnchor::locked
    QString caption;
    QString style;
    bool showHeader = true;
    qint32 columns = 1;
    qreal itemHeight = 24; // document geometry, worksheet pixels at 96 dpi
    qint32 startItem = 0;
    bool multiSelect = false;
    TimelineLevel level = TimelineLevel::Month;
    TimelineLevel selectionLevel = TimelineLevel::Month;
    bool showSelectionLabel = true;
    bool showTimeLevel = true;
    bool showScrollbar = true;
    QDate scrollPosition;
    QByteArray extensions;
    QString sourcePart;
    QString sourceName; // original native view name, for borrowed definition edits/deletion
    QByteArray sourceFingerprint;
    bool operator==(const SelectorView &) const = default;
};
struct SelectorItem {
    Value value;
    QString caption;
    bool selected = true;
    bool hasData = true;
};
struct TimelineBucket {
    TimelineRange dates;
    QString caption;
    QString groupCaption;
    bool selected = false;
    bool hasData = false;
};
// Public queries are synchronous and return detached values. Invalid or
// unsupported sources return an empty result and a reason, never mutate.
class Workbook;
[[nodiscard]] QList<SelectorItem> selectorItems(const Workbook &book, const SelectorCache &cache,
                                                QString *error = nullptr);
[[nodiscard]] std::optional<TimelineRange> selectorDateBounds(const Workbook &book, const SelectorCache &cache,
                                                              QString *error = nullptr);
[[nodiscard]] TimelineRange timelineBucketRange(const QDate &date, TimelineLevel level);
[[nodiscard]] QList<TimelineBucket> timelineBuckets(const QList<SelectorItem> &items, TimelineLevel level,
                                                    const QDate &first, qsizetype count,
                                                    const std::optional<TimelineRange> &selection);
} // namespace QindaOffice::Calc
