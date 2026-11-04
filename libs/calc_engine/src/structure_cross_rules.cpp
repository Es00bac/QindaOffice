// SPDX-License-Identifier: GPL-3.0-or-later
#include "structure_cross_internal.h"
#include "range_math.h"
#include "workbook.h"
namespace QindaOffice::Calc::CrossMove {
namespace {
struct Piece { qint32 sheet; CellRange oldRange, range; };
QList<Piece> pieces(qint32 sheet,const CellRange &range,const CellMove &move)
{
    const auto dest=translatedRange(move.from,move.to.row-move.from.topLeft.row,move.to.col-move.from.topLeft.col);
    QList<Piece> out;
    if(sheet!=move.sheet && sheet!=move.targetSheet) return {{sheet,range,range}};
    for(const auto &part:subtractRange(range,sheet==move.sheet ? move.from : dest)) out.append({sheet,part,part});
    if(sheet==move.sheet) if(const auto hit=intersectRanges(range,move.from))
        out.append({move.targetSheet,*hit,translatedRange(*hit,move.to.row-move.from.topLeft.row,move.to.col-move.from.topLeft.col)});
    return out;
}
}
void moveRules(Workbook &book,const CellMove &move)
{
    QList<QList<CondFormatRule>> formats(book.sheetCount());
    QList<QList<ValidationRule>> validations(book.sheetCount());
    QList<QList<Hyperlink>> links(book.sheetCount());
    QList<QList<ProtectedRange>> protectedRanges(book.sheetCount());
    QList<QList<IgnoredError>> ignored(book.sheetCount());
    QList<QList<CellAddr>> watches(book.sheetCount());
    for(qint32 s=0;s<book.sheetCount();++s) {
        const auto &sheet=book.sheetAt(s);
        for(const auto &rule:sheet.condFormats()) for(const auto &range:QList<CellRange>{rule.range}+rule.moreRanges)
            for(const auto &piece:pieces(s,range,move)) {
                auto part=rule; part.range=piece.range; part.moreRanges.clear();
                part.formula=formulaText(book,move,rule.formula,s,piece.sheet,rule.range.topLeft,piece.oldRange.topLeft);
                part.formula2=formulaText(book,move,rule.formula2,s,piece.sheet,rule.range.topLeft,piece.oldRange.topLeft);
                for(auto &threshold:part.thresholds) if(threshold.type==CfThreshold::Type::Formula)
                    threshold.value=formulaText(book,move,threshold.value,s,piece.sheet);
                static_cast<void>(prepareCondRule(part)); formats[piece.sheet].append(part);
            }
        for(const auto &rule:sheet.validations()) for(const auto &range:QList<CellRange>{rule.range}+rule.moreRanges)
            for(const auto &piece:pieces(s,range,move)) {
                auto part=rule; part.range=piece.range; part.moreRanges.clear();
                part.formula1=formulaText(book,move,rule.formula1,s,piece.sheet,rule.range.topLeft,piece.oldRange.topLeft);
                part.formula2=formulaText(book,move,rule.formula2,s,piece.sheet,rule.range.topLeft,piece.oldRange.topLeft);
                part.listSource=formulaText(book,move,rule.listSource,s,piece.sheet);
                static_cast<void>(prepareValidationRule(part)); validations[piece.sheet].append(part);
            }
        for(const auto &link:sheet.hyperlinks()) for(const auto &piece:pieces(s,link.range,move)) {
            auto part=link; part.range=piece.range;
            if(part.isInternal()) part.location=formulaText(book,move,part.location,s,piece.sheet);
            links[piece.sheet].append(part);
        }
        for(const auto &entry:sheet.protectedRanges()) {
            QMap<qint32,QList<CellRange>> perSheet;
            for(const auto &range:entry.areas) for(const auto &piece:pieces(s,range,move)) perSheet[piece.sheet].append(piece.range);
            if(!entry.referencesKnown) { protectedRanges[s].append(entry); continue; }
            for(auto it=perSheet.cbegin();it!=perSheet.cend();++it) {
                auto part=entry; part.areas=it.value();
                if(perSheet.size()>1 && it.key()!=s) part.identity=QUuid::createUuid();
                protectedRanges[it.key()].append(part);
            }
        }
        for(const auto &entry:sheet.ignoredErrors()) {
            QMap<qint32,QList<CellRange>> perSheet;
            for(const auto &range:entry.ranges) for(const auto &piece:pieces(s,range,move)) perSheet[piece.sheet].append(piece.range);
            for(auto it=perSheet.cbegin();it!=perSheet.cend();++it) ignored[it.key()].append({it.value(),entry.rules});
        }
        for(const auto &at:sheet.watches()) for(const auto &piece:pieces(s,{at,at},move)) watches[piece.sheet].append(piece.range.topLeft);
    }
    for(qint32 s=0;s<book.sheetCount();++s) {
        auto &sheet=book.sheetAt(s);
        sheet.setCondFormats(formats[s]); sheet.setValidations(validations[s]); sheet.setHyperlinks(links[s]);
        const bool initialized=sheet.protectedRangesInitialized();
        sheet.setProtectedRanges(protectedRanges[s]); sheet.setProtectedRangesInitialized(initialized);
        sheet.setIgnoredErrors(ignored[s]); sheet.setWatches(watches[s]);
    }
}
} // namespace QindaOffice::Calc::CrossMove
