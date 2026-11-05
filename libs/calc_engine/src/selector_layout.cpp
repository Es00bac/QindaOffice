// SPDX-License-Identifier: GPL-3.0-or-later
#include "selector_paint.h"
#include "selector_edit.h"
#include "drawing_geometry.h"
#include "workbook.h"
#include <QLocale>
#include <QObject>
#include <algorithm>
#include <cmath>
namespace QindaOffice::Calc {
QHash<QString, SelectorPaintStyle> selectorPaintStyles(const Workbook &, const SelectorView &, SelectorKind);
SelectorPresentation selectorPresentation(const Workbook &book, const SelectorView &view, const QSizeF &requested)
{
    SelectorPresentation out;
    const auto *cache = selectorCacheOf(book, view.cache);
    if (!cache || view.sheet < 0 || view.sheet >= book.sheetCount()) { out.problem = QObject::tr("The selector source is unavailable."); return out; }
    out.size = requested.isValid() ? requested : drawingFrame(view, book.sheetAt(view.sheet)).size();
    if (out.size.width() <= 0 || out.size.height() <= 0) return out;
    out.kind = cache->kind; out.caption = view.caption; out.filtered = !cache->all || cache->dateSelection || cache->timelineFilter;
    out.styles = selectorPaintStyles(book, view, cache->kind);
    const auto items = selectorItems(book, *cache, &out.problem);
    out.totalItems = qint32(items.size());
    constexpr qreal margin = 8, gap = 4, header = 30, action = 22;
    const qreal width = out.size.width(), height = out.size.height();
    const qreal top = view.showHeader ? header + margin : margin;
    const qreal contentWidth = qMax(0.0, width - 2 * margin);
    out.body = QRectF(margin, top, contentWidth, qMax(0.0, height - top - margin));
    if (view.showHeader) {
        const qreal buttons = cache->kind == SelectorKind::Slicer ? 2 : 1;
        out.captionRect = QRectF(margin, margin / 2, qMax(0.0, contentWidth - buttons * action - gap), header - margin / 2);
        out.hits.append({SelectorHitKind::Clear, QRectF(width - margin - action, margin / 2, action, action), QObject::tr("Clear filter")});
        if (cache->kind == SelectorKind::Slicer)
            out.hits.append({SelectorHitKind::MultiSelect, QRectF(width - margin - 2 * action, margin / 2, action, action), QObject::tr("Multi-select"), {}, {}, -1, view.multiSelect});
    }
    if (!out.problem.isEmpty()) return out;
    if (cache->kind == SelectorKind::Slicer) {
        const qint32 columns = qMax(1, qMin(view.columns, qMax(1, qint32(std::floor(contentWidth / 12)))));
        const qreal row = qMax(8.0, view.itemHeight);
        const qint32 rows = qMax(0, qint32(std::floor((out.body.height() + gap) / (row + gap))));
        out.pageItems = qint32(qMin<qint64>(items.size(), qint64(rows) * columns));
        const bool scrolling = items.size() > out.pageItems;
        const qreal bar = scrolling ? 18 : 0;
        const qreal itemWidth = qMax(0.0, (contentWidth - bar - gap * (columns - 1)) / columns);
        const qint32 first = qBound(0, view.startItem, qMax(0, qint32(items.size()) - out.pageItems));
        for (qint32 i = 0; i < out.pageItems && first + i < items.size(); ++i) {
            const auto &item = items.at(first + i);
            out.hits.append({SelectorHitKind::Item, QRectF(margin + (i % columns) * (itemWidth + gap), top + (i / columns) * (row + gap), itemWidth, row),
                item.caption, item.value, {}, first + i, item.selected, item.hasData});
        }
        if (scrolling) {
            out.hits.append({SelectorHitKind::Previous, QRectF(width - margin - bar, top, bar, 20), QObject::tr("Scroll up")});
            out.hits.append({SelectorHitKind::Next, QRectF(width - margin - bar, qMax(top + 20, height - margin - 20), bar, 20), QObject::tr("Scroll down")});
        }
    } else {
        qreal y = top;
        const auto locale = QLocale();
        if (cache->dateSelection) out.selectionLabel = QObject::tr("%1 – %2").arg(locale.toString(cache->dateSelection->first, QLocale::ShortFormat), locale.toString(cache->dateSelection->last, QLocale::ShortFormat));
        else if (cache->all && !cache->timelineFilter) out.selectionLabel = QObject::tr("All dates");
        else out.selectionLabel = QObject::tr("Multiple periods");
        if (view.showSelectionLabel || view.showTimeLevel) {
            const qreal levelWidth = view.showTimeLevel ? qMin(80.0, contentWidth / 2) : 0;
            if (view.showSelectionLabel) out.selectionRect = QRectF(margin, y, qMax(0.0, contentWidth - levelWidth - gap), 24);
            if (view.showTimeLevel) {
                const QStringList levels{QObject::tr("Years"), QObject::tr("Quarters"), QObject::tr("Months"), QObject::tr("Days")};
                out.hits.append({SelectorHitKind::Level, QRectF(width - margin - levelWidth, y, levelWidth, 24), levels.value(int(view.level))});
            }
            y += 26;
        }
        auto boundsCache = *cache; boundsCache.hideItemsWithNoData = false;
        const auto bounds = selectorDateBounds(book, boundsCache, &out.problem);
        if (!bounds) return out;
        const auto first = view.scrollPosition.isValid() ? view.scrollPosition : bounds->first;
        const qreal unit = view.level == TimelineLevel::Day ? 40 : view.level == TimelineLevel::Year ? 64 : 52;
        const qint32 count = qBound(1, qint32(std::floor(contentWidth / unit)), 4096);
        const qreal itemWidth = contentWidth / count;
        const qreal bottom = height - margin - (view.showScrollbar ? 20 : 0);
        const qreal itemHeight = qMax(8.0, bottom - y - 20);
        const auto buckets = timelineBuckets(items, view.level, first, count, cache->dateSelection);
        out.pageItems = count;
        QString previous;
        for (qsizetype i = 0; i < buckets.size(); ++i) {
            const auto &bucket = buckets.at(i);
            const QRectF rect(margin + i * itemWidth, y + 20, itemWidth, itemHeight);
            out.hits.append({SelectorHitKind::Item, rect, bucket.caption, {}, bucket.dates, qint32(i), bucket.selected, bucket.hasData});
            if (bucket.groupCaption != previous) {
                out.groupLabels.append({QRectF(rect.x(), y, contentWidth - i * itemWidth, 20), bucket.groupCaption});
                previous = bucket.groupCaption;
            }
        }
        if (view.showScrollbar) {
            out.hits.append({SelectorHitKind::Previous, QRectF(margin, height - margin - 18, 24, 18), QObject::tr("Previous period")});
            out.hits.append({SelectorHitKind::Next, QRectF(width - margin - 24, height - margin - 18, 24, 18), QObject::tr("Next period")});
        }
    }
    return out;
}
qint32 selectorHitAt(const SelectorPresentation &presentation, const QPointF &point)
{
    for (qsizetype i = presentation.hits.size(); i > 0; --i) if (presentation.hits.at(i - 1).rect.contains(point)) return qint32(i - 1);
    return -1;
}
}
