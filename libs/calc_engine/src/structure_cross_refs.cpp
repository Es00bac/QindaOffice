// SPDX-License-Identifier: GPL-3.0-or-later
#include "drawing_objects.h"
#include "image_geometry.h"
#include "structure_cross_internal.h"
#include "formula_names.h"
#include "range_math.h"
#include "structure_internal.h"
#include "chart_data.h"
#include "workbook.h"
#include "drawing_objects.h"
#include "drawing_geometry.h"
namespace QindaOffice::Calc::CrossMove {
NodePtr formula(const Workbook &book, const CellMove &move, const NodePtr &node, qint32 owner, qint32 newOwner)
{
    // Qualify only names here. References must still be interpreted against
    // their old owner when deciding whether they belong to the moved block.
    const auto input=owner==newOwner ? node : qualifyFormulaContext(book,node,owner,false);
    const auto dest=translatedRange(move.from,move.to.row-move.from.topLeft.row,move.to.col-move.from.topLeft.col);
    return transformFormulaReferences(input,[&](RangeRef ref) {
        if(ref.isExternal() || ref.isSpan()) return Node::makeRef(ref);
        const qint32 sheet=ref.sheet.isEmpty() ? owner : book.sheetIndex(unquotedSheetName(ref.sheet));
        qint32 target=sheet;
        if(sheet==move.sheet && rangeContains(move.from,ref.range)) {
            ref.range=translatedRange(ref.range,move.to.row-move.from.topLeft.row,move.to.col-move.from.topLeft.col);
            target=move.targetSheet;
        } else if(sheet==move.targetSheet && rangeContains(dest,ref.range)) return Node::makeError(Err::Ref);
        if(target>=0 && (!ref.sheet.isEmpty() || target!=newOwner)) ref.sheet=quotedSheetName(book.sheetName(target));
        return Node::makeRef(ref);
    },[](const QString &name,bool) { return name; });
}
QString formulaText(const Workbook &book,const CellMove &move,const QString &text,qint32 owner,qint32 newOwner,
                    CellAddr oldAnchor,CellAddr pieceAnchor)
{
    if(text.isEmpty()) return text;
    const auto parsed=parseFormula(text);
    if(!parsed.root || !parsed.error.isEmpty()) return text;
    auto node=parsed.root;
    if(oldAnchor.isValid() && pieceAnchor.isValid() && oldAnchor!=pieceAnchor)
        node=shiftNode(node,pieceAnchor.row-oldAnchor.row,pieceAnchor.col-oldAnchor.col);
    return nodeText(formula(book,move,node,owner,newOwner));
}
void rewriteWorkbook(Workbook &book,const CellMove &move)
{
    for(qint32 s=0;s<book.sheetCount();++s) {
        auto &sheet=book.sheetAt(s);
        auto cells=sheet.cells();
        for(auto it=cells.begin();it!=cells.end();++it) {
            if(!it->ast) continue;
            const CellAddr at{qint32(it.key() & 0xffffffffu),qint32(it.key() >> 32)};
            const qint32 placed=s==move.sheet && move.from.contains(at) ? move.targetSheet : s;
            it->ast=formula(book,move,it->ast,s,placed);
            it->formula=nodeText(it->ast);
        }
        sheet.replaceContents(std::move(cells),sheet.styleIds(),sheet.columnWidths(),sheet.rowHeights(),sheet.merges());
    }
    const auto names=book.namedRanges();
    for(auto it=names.cbegin();it!=names.cend();++it) {
        const auto mapped=formula(book,move,Node::makeRef(it.value()),-1,-1);
        if(mapped->kind==Node::Kind::Ref) book.defineName(it.key(),mapped->ref);
        else { book.removeName(it.key()); auto defs=book.definedNames(); defs.append({it.key(),-1,QStringLiteral("#REF!"),mapped,false,{}}); book.setDefinedNames(defs); }
    }
    auto defs=book.definedNames();
    for(auto &entry:defs) {
        entry.ast=formula(book,move,entry.ast,entry.sheet,entry.sheet);
        if(entry.ast) entry.formula=nameBodyText(entry.ast);
    }
    book.setDefinedNames(defs);
    for (auto &cache : book.pivotCaches) {
        if (cache.source.sheet.isEmpty() || !cache.source.range.isValid()) continue;
        RangeRef ref; ref.sheet=quotedSheetName(cache.source.sheet); ref.range=cache.source.range;
        const auto mapped=formula(book,move,Node::makeRef(ref),-1,-1);
        if(mapped->kind==Node::Kind::Ref) { cache.source.sheet=unquotedSheetName(mapped->ref.sheet); cache.source.range=mapped->ref.range; }
        else cache.source.range={};
    }
    for(qint32 s=0;s<book.sheetCount();++s) {
        auto groups=book.sheetAt(s).sparklineGroups();
        for(auto &group:groups) {
            group.dateRange=formulaText(book,move,group.dateRange,s,s);
            for(auto &line:group.sparklines) line.data=formulaText(book,move,line.data,s,s);
        }
        book.sheetAt(s).setSparklineGroups(groups);
        auto kept=book.sheetAt(s).keptRules();
        for(auto &rule:kept) rule.xml=StructureMath::mapKeptFormulaText(rule.xml,[&](const QString &text) {
            const auto parsed=parseFormula(text);
            if(!parsed.root || !parsed.error.isEmpty()) {
                rule.staleFormulas=rule.staleFormulas || s==move.sheet || s==move.targetSheet
                    || text.contains(book.sheetName(move.sheet),Qt::CaseInsensitive)
                    || text.contains(book.sheetName(move.targetSheet),Qt::CaseInsensitive);
                return text;
            }
            auto result=formulaText(book,move,text,s,s);
            for(const auto *prefix:{"_xlfn.","_xlws.","_xlpm."}) result.replace(QString::fromLatin1(prefix).toUpper(),QString::fromLatin1(prefix));
            return result;
        });
        book.sheetAt(s).setKeptRules(kept);
    }
    for(auto &chart:book.charts) {
        const qint32 old=chart.sheet;
        DrawingAnchor normalized = chart;
        if (normalized.placement == DrawingAnchor::Placement::Free)
            setDrawingFrame(normalized, book.sheetAt(old), drawingFrame(normalized, book.sheetAt(old)));
        const CellAddr at{normalized.anchorRow,normalized.anchorCol};
        const qint32 placed=old==move.sheet && move.from.contains(at) ? move.targetSheet : old;
        for(auto &series:chart.series) for(auto *text:{&series.catRange,&series.valRange,&series.name}) {
            const auto parsed=parseFormula(*text);
            if(parsed.root && parsed.root->kind==Node::Kind::Ref) *text=formulaText(book,move,*text,old,placed);
        }
        if(chart.part) { chart.part=mappedPart(*chart.part,[&](const QString &text) { return formulaText(book,move,text,old,placed); }); syncChartFields(chart); }
        if(const auto range=parseChartRange(chart.rangeText); range.isValid()) {
            RangeRef ref; ref.range=range;
            const auto mapped=formula(book,move,Node::makeRef(ref),old,placed);
            if(mapped->kind==Node::Kind::Ref && (mapped->ref.sheet.isEmpty() || book.sheetIndex(unquotedSheetName(mapped->ref.sheet))==placed))
                chart.rangeText=addrText(mapped->ref.range.topLeft)+QLatin1Char(':')+addrText(mapped->ref.range.bottomRight);
            else chart.rangeText.clear();
        }
    }
    for (DrawingAnchor &image : drawingAnchors(book)) {
        if (image.sheet != move.sheet) continue;
        DrawingAnchor placed = image;
        if (placed.placement == DrawingAnchor::Placement::Free)
            setDrawingFrame(placed, book.sheetAt(move.sheet), drawingFrame(placed, book.sheetAt(move.sheet)), {}, true);
        if (!move.from.contains({placed.anchorRow, placed.anchorCol})) continue;
        image = placed;
        const int dr = move.to.row - move.from.topLeft.row, dc = move.to.col - move.from.topLeft.col;
        image.sheet=move.targetSheet; image.anchorRow+=dr; image.anchorCol+=dc;
        if (image.endRow >= 0) image.endRow += dr;
        if (image.endCol >= 0) image.endCol += dc;
        if (image.placement == DrawingAnchor::Placement::Free) {
            const auto &target = book.sheetAt(move.targetSheet);
            image.absoluteX = imageAxisPosition(target, image.anchorCol, false) + image.offsetX;
            image.absoluteY = imageAxisPosition(target, image.anchorRow, true) + image.offsetY;
        }
    }
}
} // namespace QindaOffice::Calc::CrossMove
