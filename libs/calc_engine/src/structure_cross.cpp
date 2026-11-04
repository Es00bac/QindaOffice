// SPDX-License-Identifier: GPL-3.0-or-later
#include "structure_cross_internal.h"
#include "structure_cells_internal.h"
#include "range_math.h"
#include "workbook.h"
#include <algorithm>
namespace QindaOffice::Calc::CrossMove {
namespace {
CellRange destination(const CellMove &m) { return translatedRange(m.from,m.to.row-m.from.topLeft.row,m.to.col-m.from.topLeft.col); }
CellAddr address(quint64 key) { return {qint32(key & 0xffffffffu),qint32(key >> 32)}; }
void shiftFilter(AutoFilter &filter,const CellMove &m)
{
    const qint32 dr=m.to.row-m.from.topLeft.row, dc=m.to.col-m.from.topLeft.col;
    if(filter.range.isValid()) filter.range=translatedRange(filter.range,dr,dc);
    QHash<qint32,QStringList> allowed;
    for(auto it=filter.allowed.cbegin();it!=filter.allowed.cend();++it) allowed.insert(it.key()+dc,it.value());
    filter.allowed=allowed;
    if(filter.sortState) {
        filter.sortState->ref=translatedRange(filter.sortState->ref,dr,dc);
        for(auto &condition:filter.sortState->conditions) condition.ref=translatedRange(condition.ref,dr,dc);
    }
}

QString movedThreads(const Sheet &source,const Sheet &target,const CellMove &m,CommentThreads *left,CommentThreads *right)
{
    *left=source.threadedComments(); *right=target.threadedComments();
    const auto dest=destination(m);
    QList<ThreadedComment> moved;
    for(auto comment:left->comments) if(m.from.contains(comment.cell)) {
        comment.cell={comment.cell.row+m.to.row-m.from.topLeft.row,comment.cell.col+m.to.col-m.from.topLeft.col};
        moved.append(comment);
    }
    const bool removes=std::any_of(right->comments.cbegin(),right->comments.cend(),[&](const auto &c) { return dest.contains(c.cell); });
    if(moved.isEmpty() && !removes) return {};
    for(const auto *state:{left,right}) {
        if(!state->managed && !state->sourcePart.isEmpty()) return QStringLiteral("This worksheet's comment metadata is read-only.");
        if(const auto why=validateCommentThreads(*state); !why.isEmpty()) return why;
    }
    mapCommentThreads(left,[&](CellAddr at)->std::optional<CellAddr>{ return m.from.contains(at) ? std::nullopt : std::optional<CellAddr>(at); });
    mapCommentThreads(right,[&](CellAddr at)->std::optional<CellAddr>{ return dest.contains(at) ? std::nullopt : std::optional<CellAddr>(at); });
    QSet<QString> people;
    for(const auto &comment:moved) people.insert(comment.personId.toUpper());
    for(const auto &person:source.threadedComments().people) if(people.contains(person.id.toUpper())) {
        const auto found=std::find_if(right->people.cbegin(),right->people.cend(),[&](const auto &p) { return p.id.compare(person.id,Qt::CaseInsensitive)==0; });
        if(found==right->people.cend()) right->people.append(person);
        else if(found->displayName!=person.displayName || found->userId!=person.userId || found->providerId!=person.providerId)
            return QStringLiteral("The moved comments have conflicting author identities.");
    }
    right->comments+=moved; left->managed=true; right->managed=true;
    return validateCommentThreads(*right);
}
}
QString refusal(const Workbook &book,const CellMove &move)
{
    if(move.sheet<0 || move.sheet>=book.sheetCount() || move.targetSheet<0 || move.targetSheet>=book.sheetCount()
       || !move.from.isValid() || !move.to.isValid()) return QStringLiteral("There is nothing to move.");
    const auto dest=destination(move);
    if(move.from.bottomRight.row>=Sheet::kMaxRows || move.from.bottomRight.col>=Sheet::kMaxCols
       || dest.bottomRight.row>=Sheet::kMaxRows || dest.bottomRight.col>=Sheet::kMaxCols)
        return QStringLiteral("The cells would run past the end of the worksheet.");
    if(move.from.cellCount()>4'000'000) return QStringLiteral("This cell move is too large.");
    auto sourceMap=CellRemap::moveMap(move); sourceMap.zone={move.from}; sourceMap.gone.clear();
    if(const auto why=CellRemap::refuseMap(book,sourceMap,false); !why.isEmpty()) return why;
    auto targetMap=CellRemap::moveMap({move.targetSheet,dest,move.to});
    targetMap.zone={dest}; targetMap.moved.clear(); targetMap.gone={dest};
    if(const auto why=CellRemap::refuseMap(book,targetMap,false); !why.isEmpty()) return why;
    const auto &source=book.sheetAt(move.sheet), &target=book.sheetAt(move.targetSheet);
    if(!source.protectedRangesInitialized() || !target.protectedRangesInitialized())
        return QStringLiteral("Recover the worksheet's editable-range definitions before moving cells.");
    for(const auto *sheet:{&source,&target}) {
        if(!sheet->threadedComments().managed && !sheet->threadedComments().sourcePart.isEmpty())
            return QStringLiteral("This worksheet's comment metadata is read-only.");
    }
    for(const auto *sheet:{&source,&target}) for(const auto &r:sheet->protectedRanges())
        if(!r.referencesKnown) return QStringLiteral("An editable range has an unsupported reference.");
    for(const auto &r:source.protectedRanges()) {
        bool touches=false;
        for(const auto &area:r.areas) touches=touches || rangesOverlap(move.from,area);
        if(!touches) continue;
        if(!r.referencesKnown) return QStringLiteral("An editable range has an unsupported reference.");
        for(const auto &other:target.protectedRanges()) if(r.name.compare(other.name,Qt::CaseInsensitive)==0)
            return QStringLiteral("An editable range with this name already exists on the destination worksheet.");
    }
    for(const auto &[sheet,area]:QList<std::pair<qint32,CellRange>>{{move.sheet,move.from},{move.targetSheet,dest}}) {
        for(const auto &scenario:book.sheetAt(sheet).scenarios().scenarios)
            for(const auto &at:scenario.cells) if(area.contains(at))
                return QStringLiteral("QindaCalc cannot yet move scenario changing cells between worksheets.");
    }
    if(rangeContains(move.from,source.autoFilter().range) && target.autoFilter().range.isValid())
        return QStringLiteral("The destination worksheet already has an AutoFilter range.");
    CommentThreads left,right;
    return movedThreads(source,target,move,&left,&right);
}
void apply(Workbook &book,const CellMove &move)
{
    const auto dest=destination(move);
    auto &source=book.sheetAt(move.sheet), &target=book.sheetAt(move.targetSheet);
    CommentThreads left,right;
    if(!movedThreads(source,target,move,&left,&right).isEmpty()) return; // caller preflight; defensive no mutation
    book.beginBulkLoad();
    rewriteWorkbook(book,move); // all references still have their pre-move owner
    moveRules(book,move);
    auto sourceCells=source.cells(), targetCells=target.cells();
    for(auto it=targetCells.begin();it!=targetCells.end();) {
        if(dest.contains(address(it.key()))) it=targetCells.erase(it); else ++it;
    }
    for(auto it=sourceCells.begin();it!=sourceCells.end();) {
        const auto at=address(it.key());
        if(!move.from.contains(at)) { ++it; continue; }
        auto cell=it.value();
        if(!cell.isSpilled()) {
            if(cell.arrayRange.isValid()) cell.arrayRange=translatedRange(cell.arrayRange,move.to.row-move.from.topLeft.row,move.to.col-move.from.topLeft.col);
            targetCells.insert(CellAddr{at.row+move.to.row-move.from.topLeft.row,at.col+move.to.col-move.from.topLeft.col}.key(),cell);
        }
        it=sourceCells.erase(it);
    }
    auto sourceStyles=source.styleIds(), targetStyles=target.styleIds();
    for(qint32 r=move.from.topLeft.row;r<=move.from.bottomRight.row;++r) for(qint32 c=move.from.topLeft.col;c<=move.from.bottomRight.col;++c) {
        const CellAddr from{r,c}, to{r+move.to.row-move.from.topLeft.row,c+move.to.col-move.from.topLeft.col};
        const auto style=source.styleIdAt(from);
        if(style!=0 || target.rowStyleId(to.row)>0 || target.columnStyleId(to.col)>0) targetStyles.insert(to.key(),style);
        else targetStyles.remove(to.key());
        if(source.rowStyleId(r)>0 || source.columnStyleId(c)>0) sourceStyles.insert(from.key(),0);
        else sourceStyles.remove(from.key());
    }
    auto sourceNotes=source.comments(), targetNotes=target.comments();
    for(auto it=targetNotes.begin();it!=targetNotes.end();) {
        if(dest.contains(address(it.key()))) it=targetNotes.erase(it); else ++it;
    }
    for(auto it=sourceNotes.begin();it!=sourceNotes.end();) {
        const auto at=address(it.key());
        if(!move.from.contains(at)) { ++it; continue; }
        targetNotes.insert(CellAddr{at.row+move.to.row-move.from.topLeft.row,at.col+move.to.col-move.from.topLeft.col}.key(),it.value());
        it=sourceNotes.erase(it);
    }
    auto sourceMerges=source.merges(), targetMerges=target.merges();
    targetMerges.removeIf([&](const auto &r) { return rangeContains(dest,r); });
    sourceMerges.removeIf([&](const auto &r) {
        if(!rangeContains(move.from,r)) return false;
        targetMerges.append(translatedRange(r,move.to.row-move.from.topLeft.row,move.to.col-move.from.topLeft.col)); return true;
    });
    source.replaceContents(std::move(sourceCells),std::move(sourceStyles),source.columnWidths(),source.rowHeights(),sourceMerges);
    target.replaceContents(std::move(targetCells),std::move(targetStyles),target.columnWidths(),target.rowHeights(),targetMerges);
    source.setComments(sourceNotes); target.setComments(targetNotes);
    source.setThreadedComments(left); target.setThreadedComments(right);
    auto sourceTables=source.tables(), targetTables=target.tables();
    sourceTables.removeIf([&](TableSpec table) {
        if(!rangeContains(move.from,table.range)) return false;
        for(auto &text:table.calculatedColumns) text=formulaText(book,move,text,move.sheet,move.targetSheet);
        table.range=translatedRange(table.range,move.to.row-move.from.topLeft.row,move.to.col-move.from.topLeft.col);
        shiftFilter(table.filter,move);
        targetTables.append(table); return true;
    });
    source.setTables(sourceTables); target.setTables(targetTables);
    auto filter=source.autoFilter();
    if(filter.range.isValid() && rangeContains(move.from,filter.range)) {
        shiftFilter(filter,move);
        target.setAutoFilter(filter); source.setAutoFilter({});
    }
    book.recordRangeEdit(move);
    book.endBulkLoad();
}
} // namespace QindaOffice::Calc::CrossMove
