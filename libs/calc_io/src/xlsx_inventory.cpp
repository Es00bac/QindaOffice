// SPDX-License-Identifier: GPL-3.0-or-later
#include "xlsx_inventory_internal.h"
#include "ooxml_namespaces.h"
#include <QCoreApplication>
#include <QSet>

namespace QindaOffice::Calc::IO {
namespace {
QString tr(const char *text) { return QCoreApplication::translate("CalcInventory", text); }
CellAddr address(quint64 key) { return {qint32(key & 0xffffffffu), qint32(key >> 32)}; }
void take(CellAddr *last, CellAddr at)
{
    if (!at.isValid() || at.row >= Sheet::kMaxRows || at.col >= Sheet::kMaxCols) return;
    last->row = qMax(last->row, at.row);
    last->col = qMax(last->col, at.col);
}
void connections(const Workbook &book, const Ooxml::Package *package, WorkbookInventory *out)
{
    QSet<QString> ids;
    QSet<int> seen;
    if (package) {
        for (const auto &rel : package->relationships(package->mainPart())) {
            if (!rel.type.endsWith(QLatin1String("/connections"))) continue;
            const auto root = rel.external ? nullptr : package->xml(package->targetPart(package->mainPart(), rel));
            if (!root || !root->is(Ooxml::Ns::S, u"connections")) {
                out->connections.complete = false;
                out->warnings.append(tr("A retained data-connection part could not be inspected."));
                continue;
            }
            for (const auto *entry : root->elements(Ooxml::Ns::S, u"connection")) {
                const auto id = entry->attr(u"id");
                bool valid = false;
                const auto number = id.toInt(&valid);
                if (!valid || number <= 0 || seen.contains(number)) {
                    out->connections.complete = false;
                    continue;
                }
                seen.insert(number);
                // AGENT-CONTRACT: xlsx_write_queries owns/removes exactly
                // WorkbookSource::textConnections, then writes textQueries.
                // Deleted model connections must not reappear from the source.
                if (!book.source.textConnections.contains(number)) ids.insert(QString::number(number));
            }
        }
    } else if (!book.source.carried.isEmpty()) out->connections.complete = false;
    for (const auto &query : book.textQueries) {
        if (query.id <= 0) { out->connections.complete = false; continue; }
        ids.insert(QString::number(query.id));
    }
    out->connections.value = ids.size();
}
}
WorkbookInventory workbookInventory(const Workbook &book)
{
    WorkbookInventory out;
    const auto package = book.source.carried.isEmpty() ? nullptr : Ooxml::Package::fromData(book.source.carried);
    if (!book.source.carried.isEmpty() && !package) out.warnings.append(tr("Retained workbook metadata could not be inspected. Some counts are unknown."));
    connections(book, package.get(), &out);
    for (qint32 s = 0; s < book.sheetCount(); ++s) {
        const auto &sheet = book.sheetAt(s);
        SheetInventory item;
        item.chartSheet = sheet.isChartSheet();
        if (!item.chartSheet) {
            for (auto it = sheet.cells().cbegin(); it != sheet.cells().cend(); ++it) {
                const auto &cell = it.value();
                const bool formula = cell.hasFormula() || !cell.formula.isEmpty();
                if (formula) ++item.formulas.value;
                if (formula || !isBlank(cell.value)) { ++item.cells.value; take(&item.lastCell, address(it.key())); }
            }
            for (auto it = sheet.styleIds().cbegin(); it != sheet.styleIds().cend(); ++it)
                if (it.value() != 0) take(&item.lastCell, address(it.key()));
            for (auto it = sheet.rowStyleIds().cbegin(); it != sheet.rowStyleIds().cend(); ++it)
                if (it.value() > 0) take(&item.lastCell, {it.key(), Sheet::kMaxCols - 1});
            for (auto it = sheet.columnStyleIds().cbegin(); it != sheet.columnStyleIds().cend(); ++it)
                if (it.value() > 0) take(&item.lastCell, {Sheet::kMaxRows - 1, it.key()});
            for (const auto &merge : sheet.merges()) take(&item.lastCell, merge.bottomRight);
            item.tables.value = sheet.tables().size();
            for (const auto &table : sheet.tables()) take(&item.lastCell, table.range.bottomRight);
            item.pivots.value = sheet.pivots().size();
            for (const auto &pivot : sheet.pivots()) take(&item.lastCell, pivot.extent.bottomRight);
            QSet<quint64> threads;
            for (const auto &message : sheet.threadedComments().comments) if (message.parentId.isEmpty()) threads.insert(message.cell.key());
            item.comments.value = threads.size(); // conversations, not replies
            for (auto it = sheet.comments().cbegin(); it != sheet.comments().cend(); ++it)
                if (!threads.contains(it.key())) ++item.notes.value;
            if (!sheet.threadedComments().managed && !sheet.threadedComments().sourcePart.isEmpty()) {
                item.comments.complete = item.notes.complete = false;
                item.notes.value = 0; // unreadable roots may own legacy compatibility notes
                item.warnings.append(tr("Read-only comment metadata prevents exact comment and note counts."));
            }
        }
        inventoryDrawings(book, s, package.get(), &item);
        out.sheets.append(std::move(item));
    }
    return out;
}
void hydrateDrawingInfo(Workbook *book, QStringList *warnings)
{
    if (!book) return;
    const auto inventory = workbookInventory(*book);
    for (int s = 0; s < inventory.sheets.size(); ++s) {
        for (const auto &item : inventory.sheets.at(s).drawingObjects) {
            if (item.modelIndex < 0) continue;
            DrawingInfo *info = item.kind == InventoryObject::Kind::Chart ? &book->charts[item.modelIndex].info
                : item.kind == InventoryObject::Kind::Image ? &book->images[item.modelIndex].info
                : item.kind == InventoryObject::Kind::Shape ? &book->shapes[item.modelIndex].info
                : item.kind == InventoryObject::Kind::Selector ? &book->selectorViews[item.modelIndex].info : nullptr;
            if (!info || info->initialized) continue;
            if (!item.metadataKnown) {
                if (warnings) warnings->append(tr("Some recovered object accessibility metadata could not be matched to its retained source. Review its alt text."));
                continue;
            }
            *info = {item.name, item.title, item.description, item.decorative, true, false};
            if (item.kind == InventoryObject::Kind::Image && item.sourceObject >= 0) {
                auto &image = book->images[item.modelIndex];
                image.sourceSheet = book->sheetAt(s).source().part;
                image.sourceObject = item.sourceObject;
            }
        }
    }
    if (warnings) warnings->removeDuplicates();
}
} // namespace QindaOffice::Calc::IO
