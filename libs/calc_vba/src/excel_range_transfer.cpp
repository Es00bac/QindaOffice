// SPDX-License-Identifier: GPL-3.0-or-later
// VBA copy and Paste Special use the same detached transfer as the desktop.
#include "excel_objects.h"
#include "structure_cells.h"
#include "range_math.h"
namespace QindaOffice::CalcVba {
namespace T = CalcTransfer;
void RangeObject::pasteBlock(const T::ClipBlock &clip, const T::PasteOptions &options)
{
    refresh();
    (void)range();
    if (clip.cut) raise(1004,QStringLiteral("Use the worksheet's Paste command to complete this pending cut"));
    const auto area = T::pasteArea(clip,m_range,options);
    const auto parts = T::partsOf(options);
    const auto &p = sheet().protection();
    if (m_st->macroProtected(sheetPtr())) {
        if ((options.what == T::PasteWhat::Formats && p.formatCells)
            || (options.what == T::PasteWhat::ColumnWidths && p.formatColumns)
            || options.what == T::PasteWhat::Validation)
            raise(1004,QStringLiteral("Worksheet protection does not allow this paste operation"));
    }
    const auto why = T::pasteClipRefusal(*m_st->wb,sheetIndex(),m_range,clip,options,m_st->clipboardDocumentId(),m_st->userInterfaceOnly(sheetPtr()));
    if (!why.isEmpty()) raise(1004,why);
    m_st->checkChange(sheetPtr(),area,parts.contents);
    m_st->beginChange();
    const auto result = T::pasteClipInto(*m_st->wb,sheetIndex(),m_range,clip,options,m_st->clipboardDocumentId(),m_st->userInterfaceOnly(sheetPtr()));
    if (!result.ok) raise(1004,result.refusal);
    if (parts.contents) m_st->afterChange(sheetPtr(),result.area);
}

Value RangeObject::transfer(Vba::Interpreter &vm, const QString &name, const Args &args)
{
    refresh();
    if (m_st->readOnly) raise(1004,QStringLiteral("A worksheet function cannot change the clipboard or paste cells"));
    if (name == QLatin1String("COPY")) {
        const ArgList a(args,{QStringLiteral("DESTINATION")}); QString error;
        const auto shape = m_view == View::Rows ? T::ClipShape::Rows : m_view == View::Columns ? T::ClipShape::Columns : T::ClipShape::Cells;
        auto copied = T::captureAreas(*m_st->wb,sheetIndex(),m_areas,shape,m_st->clipboardDocumentId(),&error);
        if (copied.isEmpty()) raise(1004,error.isEmpty() ? QStringLiteral("There are no cells to copy") : error);
        if (a.has(0)) {
            const auto [target,rect] = m_st->rangeArg(a.at(0),sheetPtr());
            RangeObject destination(m_st,target,rect); destination.pasteBlock(copied,{});
        } else {
            m_st->clip = {}; m_st->clip.copy = std::make_shared<const T::ClipBlock>(copied);
            if (m_st->ui.clipboardWrite) m_st->ui.clipboardWrite(copied);
        }
        return Value::boolean(true);
    }
    if (name == QLatin1String("CUT")) {
        (void)range(); // Excel Cut requires adjacent cells.
        const ArgList a(args,{QStringLiteral("DESTINATION")});
        if (a.has(0)) {
            const auto [target,rect] = m_st->rangeArg(a.at(0),sheetPtr());
            const auto *source=sheetPtr();
            const auto targetId=target->identity(), sourceId=source->identity();
            const auto revision=m_st->wb->rangeRevision();
            const Calc::CellMove move{sheetIndex(),m_range,rect.topLeft,m_st->indexOf(target)};
            const auto destination=Calc::translatedRange(move.from,rect.topLeft.row-move.from.topLeft.row,rect.topLeft.col-move.from.topLeft.col);
            const auto refusal=Calc::cellMoveRefusal(*m_st->wb,move,m_st->userInterfaceOnly(source),m_st->userInterfaceOnly(target));
            if(!refusal.isEmpty()) raise(1004,refusal);
            m_st->checkChange(source,move.from); m_st->checkChange(target,destination);
            refuseArrayPart();
            if(revision!=m_st->wb->rangeRevision() || move.sheet>=m_st->wb->sheetCount() || move.targetSheet>=m_st->wb->sheetCount()
               || m_st->wb->sheetAt(move.sheet).identity()!=sourceId || m_st->wb->sheetAt(move.targetSheet).identity()!=targetId)
                raise(1004,QStringLiteral("The worksheet changed while the move was being authorized"));
            if(!m_st->clipboardMoveToken.isEmpty()) {
                const auto live=m_st->ui.clipboardCutSource ? m_st->ui.clipboardCutSource() : std::optional<SessionCut>{};
                if(!live || live->token!=m_st->clipboardMoveToken) raise(1004,QStringLiteral("The cut source changed before the move could complete"));
            }
            m_st->beginChange(); Calc::applyCellMove(*m_st->wb,move);
            if(source==target) m_st->afterAreaChange(source,unionAreas({move.from,destination}));
            else {
                m_st->afterChange(source,move.from);
                // The source handler may legitimately delete the destination sheet.
                for(qint32 s=0;s<m_st->wb->sheetCount();++s) if(m_st->wb->sheetAt(s).identity()==targetId) {
                    m_st->afterChange(&m_st->wb->sheetAt(s),destination); break;
                }
            }
        } else {
            if(m_range.cellCount()>4'000'000) raise(7,QStringLiteral("The cut selection is too large"));
            if(m_st->ui.clipboardCutCancelled) m_st->ui.clipboardCutCancelled();
            m_st->clip = {sheet().identity(),m_range,true,{},m_st->wb->rangeRevision()};
        }
        return Value::boolean(true);
    }
    const ArgList a(args,{QStringLiteral("PASTE"),QStringLiteral("OPERATION"),QStringLiteral("SKIPBLANKS"),QStringLiteral("TRANSPOSE")});
    if (m_st->clip.cut) raise(1004,QStringLiteral("Use Paste to move cut cells"));
    T::PasteOptions options;
    const qint64 paste = a.has(0) ? vm.scalar(a.at(0)).toLong() : -4104;
    switch(paste) {
    case -4104: options.what=T::PasteWhat::All; break;
    case -4123: options.what=T::PasteWhat::Formulas; break;
    case -4163: options.what=T::PasteWhat::Values; break;
    case -4122: options.what=T::PasteWhat::Formats; break;
    case -4144: options.what=T::PasteWhat::CommentsAndNotes; break;
    case 6: options.what=T::PasteWhat::Validation; break;
    case 7: options.what=T::PasteWhat::AllExceptBorders; break;
    case 8: options.what=T::PasteWhat::ColumnWidths; break;
    case 11: options.what=T::PasteWhat::FormulasAndNumberFormats; break;
    case 12: options.what=T::PasteWhat::ValuesAndNumberFormats; break;
    case 13: options.what=T::PasteWhat::AllSourceTheme; break;
    case 14: options.what=T::PasteWhat::AllMergingConditionalFormats; break;
    default: raise(1004,QStringLiteral("Invalid Paste Special mode"));
    }
    const auto operation = a.has(1) ? vm.scalar(a.at(1)).toLong() : -4142;
    if(operation!=-4142 && (operation<2 || operation>5)) raise(1004,QStringLiteral("Invalid Paste Special operation"));
    options.operation = operation==-4142 ? T::PasteOperation::None : T::PasteOperation(operation-1);
    options.skipBlanks = a.has(2) && vm.scalar(a.at(2)).toBool();
    options.transpose = a.has(3) && vm.scalar(a.at(3)).toBool();
    const auto copied = m_st->ui.clipboardRead ? m_st->ui.clipboardRead() : m_st->clip.copy ? *m_st->clip.copy : T::ClipBlock{};
    if (copied.isEmpty()) raise(1004,QStringLiteral("PasteSpecial method of Range class failed: nothing was copied"));
    pasteBlock(copied,options);
    return {};
}
} // namespace QindaOffice::CalcVba
