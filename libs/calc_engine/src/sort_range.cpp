// SPDX-License-Identifier: GPL-3.0-or-later
// Data ▸ Sort (sort_range.h, M108, D-125): reading the keys, comparing them
// as Excel's Sort does, working out the permutation and recording the sort
// state. The move itself is sort_move.cpp's.

#include "sort_range.h"

#include "cell_colors.h"
#include "data_tools.h"
#include "filter_apply.h"
#include "filter_dates.h"
#include "sort_internal.h"
#include "workbook.h"

#include <algorithm>

namespace QindaOffice::Calc {

namespace {

// Excel's order of kinds in an ascending sort; blanks come last in both
// directions.
constexpr int kBlankRank = 9;

struct Key {
    Value value;
    int rank = kBlankRank;
    int listPos = -1;   // position in the level's custom list, -1: not in it
    bool match = false; // colour / icon levels: the record shows the chosen one
};

int rankOf(const Value &v)
{
    if (isBlank(v)) return kBlankRank;
    if (isNumber(v)) return 0;
    if (isText(v)) return 1;
    if (isBool(v)) return 2;
    return 3; // errors: all equal
}

int compareText(const QString &a, const QString &b, bool caseSensitive)
{
    const int folded = QString::compare(a, b, Qt::CaseInsensitive);
    if (folded != 0 || !caseSensitive) {
        return folded;
    }
    // Case sensitive: a lower-case letter sorts before its capital ("a" < "A" < "b").
    return -QString::compare(a, b, Qt::CaseSensitive);
}

int naturalOrder(const Key &a, const Key &b, bool caseSensitive)
{
    if (a.rank != b.rank) {
        return a.rank < b.rank ? -1 : 1;
    }
    switch (a.rank) {
    case 0: {
        const double x = std::get<double>(a.value);
        const double y = std::get<double>(b.value);
        return x < y ? -1 : (x > y ? 1 : 0);
    }
    case 1:
        return compareText(std::get<QString>(a.value), std::get<QString>(b.value), caseSensitive);
    case 2:
        return std::get<bool>(a.value) == std::get<bool>(b.value) ? 0 : (std::get<bool>(a.value) ? 1 : -1);
    default:
        return 0;
    }
}

// One level's comparison of two records, direction included.
int compareLevel(const Key &a, const Key &b, const SortLevel &level, bool caseSensitive)
{
    if (level.by != SortCondition::By::Value) {
        const int c = (a.match ? 0 : 1) - (b.match ? 0 : 1);
        return level.descending ? -c : c;
    }
    if (a.rank == kBlankRank || b.rank == kBlankRank) {
        return a.rank == b.rank ? 0 : (a.rank == kBlankRank ? 1 : -1); // blanks last, whatever the direction
    }
    int c = 0;
    if (!level.customList.isEmpty() && (a.listPos >= 0 || b.listPos >= 0)) {
        c = a.listPos >= 0 && b.listPos >= 0 ? a.listPos - b.listPos : (a.listPos >= 0 ? -1 : 1);
    } else {
        c = naturalOrder(a, b, caseSensitive);
    }
    return level.descending ? -c : c;
}

struct Axis {
    bool rows = true;
    qint32 firstRecord = 0; // the first record (the row or column after the header)
    qint32 lastRecord = 0;
    qint32 lo = 0;          // the cross axis: the columns of a row's cells (rows), the rows (columns)
    qint32 hi = 0;
    qint32 keyLo = 0;       // where the keys may sit: the same span
};

CellAddr cellOf(const Axis &axis, qint32 record, qint32 cross)
{
    return axis.rows ? CellAddr{record, cross} : CellAddr{cross, record};
}

QString validate(const Workbook &book, qint32 sheet, const SortRequest &request, const Axis &axis)
{
    if (request.levels.isEmpty()) {
        return QStringLiteral("Add at least one sort level.");
    }
    if (request.levels.size() > kMaxSortLevels) {
        return QStringLiteral("Excel sorts by at most 64 levels.");
    }
    for (const SortLevel &level : request.levels) {
        if (level.key < axis.lo || level.key > axis.hi) {
            return QStringLiteral("A sort level names a column (row) outside the range.");
        }
    }
    const Sheet &target = book.sheetAt(sheet);
    // Merged cells: only one-record merges inside the range can move.
    const CellRange data{cellOf(axis, axis.firstRecord, axis.lo), cellOf(axis, axis.lastRecord, axis.hi)};
    for (const CellRange &merge : target.merges()) {
        const bool touches = merge.topLeft.row <= data.bottomRight.row && merge.bottomRight.row >= data.topLeft.row
            && merge.topLeft.col <= data.bottomRight.col && merge.bottomRight.col >= data.topLeft.col;
        if (!touches) {
            continue;
        }
        const bool oneRecord = axis.rows ? merge.topLeft.row == merge.bottomRight.row
                                         : merge.topLeft.col == merge.bottomRight.col;
        const bool inside = merge.topLeft.row >= data.topLeft.row && merge.bottomRight.row <= data.bottomRight.row
            && merge.topLeft.col >= data.topLeft.col && merge.bottomRight.col <= data.bottomRight.col;
        if (!oneRecord || !inside) {
            return QStringLiteral("To do this, all the merged cells need to be the same size.");
        }
    }
    for (qint32 r = data.topLeft.row; r <= data.bottomRight.row; ++r) {
        for (qint32 c = data.topLeft.col; c <= data.bottomRight.col; ++c) {
            const Cell *cell = target.cellAt({r, c});
            if (cell != nullptr && (cell->arrayRange.isValid() || cell->spillAnchor.isValid())) {
                return QStringLiteral("You can't change part of an array.");
            }
            if (cell != nullptr && cell->dynamicArray && book.spillAt(sheet, {r, c}).has_value()) {
                return QStringLiteral("You can't change part of an array.");
            }
        }
    }
    return {};
}

Key keyOf(const Workbook &book, qint32 sheet, const SortLevel &level, const CellAddr &at)
{
    Key key;
    const Cell *cell = book.sheetAt(sheet).cellAt(at);
    switch (level.by) {
    case SortCondition::By::Value: {
        key.value = cell != nullptr ? cell->value : Value();
        key.rank = rankOf(key.value);
        if (!level.customList.isEmpty() && key.rank != kBlankRank) {
            const QString text = toText(key.value).trimmed();
            for (qsizetype i = 0; i < level.customList.size(); ++i) {
                if (level.customList.at(i).trimmed().compare(text, Qt::CaseInsensitive) == 0) {
                    key.listPos = int(i);
                    break;
                }
            }
        }
        break;
    }
    case SortCondition::By::CellColor:
        key.match = cellFillColor(book, sheet, at) == level.color;
        break;
    case SortCondition::By::FontColor:
        key.match = cellFontColor(book, sheet, at) == level.color;
        break;
    case SortCondition::By::Icon: {
        const std::optional<IconPaint> icon = cellIcon(book, sheet, at);
        const bool none = level.iconSet.isEmpty() || level.iconId >= iconSetSize(level.iconSet);
        key.match = none ? !icon.has_value() : (icon.has_value() && icon->set == level.iconSet && icon->index == level.iconId);
        break;
    }
    }
    return key;
}

} // namespace

SortKeyInfo sortKeyInfo(const Workbook &book, qint32 sheet, const SortRequest &request, qint32 key)
{
    SortKeyInfo info;
    if (sheet < 0 || sheet >= book.sheetCount() || !request.range.isValid()) {
        return info;
    }
    const bool rows = !request.leftToRight;
    const qint32 first = (rows ? request.range.topLeft.row : request.range.topLeft.col) + (request.hasHeader ? 1 : 0);
    const qint32 last = rows ? request.range.bottomRight.row : request.range.bottomRight.col;
    const Sheet &target = book.sheetAt(sheet);
    for (qint32 record = first; record <= last; ++record) {
        const CellAddr at = rows ? CellAddr{record, key} : CellAddr{key, record};
        const Cell *cell = target.cellAt(at);
        if (cell != nullptr && !isBlank(cell->value)) {
            if (isNumber(cell->value)) {
                const CellStyle *style = book.style(target.styleIdAt(at));
                (style != nullptr && isDateFormatCode(style->numberFormat) ? info.dates : info.numbers) = true;
            } else {
                info.text = true;
            }
        }
        if (const std::optional<Rgb> fill = cellFillColor(book, sheet, at)) {
            if (!info.fillColors.contains(*fill)) {
                info.fillColors.append(*fill);
            }
        } else {
            info.noFill = true;
        }
        if (const std::optional<Rgb> ink = cellFontColor(book, sheet, at)) {
            if (!info.fontColors.contains(*ink)) {
                info.fontColors.append(*ink);
            }
        } else {
            info.noFontColor = true;
        }
        if (const std::optional<IconPaint> icon = cellIcon(book, sheet, at)) {
            if (!info.icons.contains(*icon)) {
                info.icons.append(*icon);
            }
        } else {
            info.noIcon = true;
        }
    }
    return info;
}

SortState sortStateOf(const SortRequest &request)
{
    SortState state;
    const bool rows = !request.leftToRight;
    const qint32 first = (rows ? request.range.topLeft.row : request.range.topLeft.col) + (request.hasHeader ? 1 : 0);
    state.ref = rows ? CellRange{{first, request.range.topLeft.col}, request.range.bottomRight}
                     : CellRange{{request.range.topLeft.row, first}, request.range.bottomRight};
    state.columnSort = request.leftToRight;
    state.caseSensitive = request.caseSensitive;
    for (const SortLevel &level : request.levels) {
        SortCondition condition;
        condition.ref = rows ? CellRange{{state.ref.topLeft.row, level.key}, {state.ref.bottomRight.row, level.key}}
                             : CellRange{{level.key, state.ref.topLeft.col}, {level.key, state.ref.bottomRight.col}};
        condition.descending = level.descending;
        condition.by = level.by;
        condition.customList = level.customList.join(QLatin1Char(','));
        condition.color = level.color;
        condition.iconSet = level.iconSet;
        condition.iconId = level.iconId;
        state.conditions.append(condition);
    }
    return state;
}

SortRequest sortRequestOf(const SortState &state)
{
    SortRequest request;
    request.range = state.ref;
    request.hasHeader = false;
    request.leftToRight = state.columnSort;
    request.caseSensitive = state.caseSensitive;
    for (const SortCondition &condition : state.conditions) {
        SortLevel level;
        level.key = state.columnSort ? condition.ref.topLeft.row : condition.ref.topLeft.col;
        level.by = condition.by;
        level.descending = condition.descending;
        if (!condition.customList.isEmpty()) {
            level.customList = condition.customList.split(QLatin1Char(','));
        }
        level.color = condition.color;
        level.iconSet = condition.iconSet;
        level.iconId = condition.iconId;
        request.levels.append(level);
    }
    return request;
}

CellRange sortRangeAround(const Workbook &book, qint32 sheet, const CellAddr &at)
{
    const Sheet &target = book.sheetAt(sheet);
    if (const std::optional<FilterView> view = filterViewContaining(target, at)) {
        return view->range; // a table's totals row is not part of it
    }
    return currentRegion(target, at);
}

SortResult sortWorkbookRange(Workbook &book, qint32 sheet, const SortRequest &request)
{
    SortResult result;
    if (sheet < 0 || sheet >= book.sheetCount() || !request.range.isValid()) {
        result.error = QStringLiteral("Select a range of cells to sort.");
        return result;
    }
    Axis axis;
    axis.rows = !request.leftToRight;
    axis.firstRecord = (axis.rows ? request.range.topLeft.row : request.range.topLeft.col) + (request.hasHeader ? 1 : 0);
    axis.lastRecord = axis.rows ? request.range.bottomRight.row : request.range.bottomRight.col;
    axis.lo = axis.rows ? request.range.topLeft.col : request.range.topLeft.row;
    axis.hi = axis.rows ? request.range.bottomRight.col : request.range.bottomRight.row;
    if (axis.firstRecord >= axis.lastRecord) {
        return result; // nothing to put in another order
    }
    result.error = validate(book, sheet, request, axis);
    if (!result.error.isEmpty()) {
        return result;
    }

    // The records that take part: all of them, less the rows a filter hid.
    const Sheet &target = book.sheetAt(sheet);
    QVector<qint32> places;
    for (qint32 record = axis.firstRecord; record <= axis.lastRecord; ++record) {
        const bool kept = axis.rows && target.outline().line(OutlineAxis::Rows, record).filtered
            && target.outline().line(OutlineAxis::Rows, record).hidden;
        if (!kept) {
            places.append(record);
        }
    }
    // Every record's key at every level, read once.
    QHash<qint32, QVector<Key>> keys;
    for (const qint32 record : std::as_const(places)) {
        QVector<Key> row;
        row.reserve(request.levels.size());
        for (const SortLevel &level : request.levels) {
            row.append(keyOf(book, sheet, level, cellOf(axis, record, level.key)));
        }
        keys.insert(record, row);
    }
    QVector<qint32> order = places;
    // std::stable_sort: equal keys keep their order, which is what makes a
    // second sort a tie-break and a level that ties fall to the next.
    std::stable_sort(order.begin(), order.end(), [&](qint32 a, qint32 b) {
        const QVector<Key> &ka = keys[a];
        const QVector<Key> &kb = keys[b];
        for (qsizetype i = 0; i < request.levels.size(); ++i) {
            const int c = compareLevel(ka.at(i), kb.at(i), request.levels.at(i), request.caseSensitive);
            if (c != 0) {
                return c < 0;
            }
        }
        return false;
    });
    result.moved = order != places;

    if (result.moved) {
        SortMove move;
        move.rows = axis.rows;
        move.block = axis.rows ? CellRange{{axis.firstRecord, axis.lo}, {axis.lastRecord, axis.hi}}
                               : CellRange{{axis.lo, axis.firstRecord}, {axis.hi, axis.lastRecord}};
        move.places = places;
        move.sources = order;
        applySortMove(book, sheet, move);
    }

    // The state the range's filter or table shows as its sort arrow.
    const SortState state = sortStateOf(request);
    Sheet &changed = book.sheetAt(sheet);
    for (const FilterView &view : filterViews(changed)) {
        const CellRange body{{view.firstBodyRow(), view.range.topLeft.col}, view.range.bottomRight};
        if (view.hasBody() && axis.rows && state.ref.topLeft.col >= body.topLeft.col && state.ref.bottomRight.col <= body.bottomRight.col
            && state.ref.topLeft.row >= body.topLeft.row && state.ref.bottomRight.row <= body.bottomRight.row) {
            AutoFilter filter = filterOf(changed, view);
            filter.sortState = state;
            setFilterOf(changed, view, filter);
        }
    }
    return result;
}

} // namespace QindaOffice::Calc
