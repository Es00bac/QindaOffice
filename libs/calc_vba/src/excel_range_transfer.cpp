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
            m_st->checkChange(sheetPtr(),m_range);
            refuseArrayPart();
            if (target == sheetPtr()) {
                const Calc::CellMove move{sheetIndex(),m_range,rect.topLeft};
                const auto destination = Calc::translatedRange(m_range,rect.topLeft.row-m_range.topLeft.row,rect.topLeft.col-m_range.topLeft.col);
                if (const auto why=Calc::cellMoveRefusal(*m_st->wb,move); !why.isEmpty()) raise(1004,why);
                m_st->checkChange(target,destination);
                if (const auto why=Calc::cellMoveRefusal(*m_st->wb,move); !why.isEmpty()) raise(1004,why);
                m_st->beginChange(); Calc::applyCellMove(*m_st->wb,move);
                m_st->afterAreaChange(sheetPtr(),unionAreas({move.from,destination}));
                return Value::boolean(true);
            }
            copyTo(target,rect.topLeft,CopyFormulas|CopyFormats|CopyAsCut);
            if (!(target == sheetPtr() && rect.topLeft == m_range.topLeft)) {
                const Calc::CellRange moved{rect.topLeft,{rect.topLeft.row+m_range.bottomRight.row-m_range.topLeft.row,rect.topLeft.col+m_range.bottomRight.col-m_range.topLeft.col}};
                for (qint32 r=m_range.topLeft.row;r<=m_range.bottomRight.row;++r) for(qint32 c=m_range.topLeft.col;c<=m_range.bottomRight.col;++c) {
                    if (target==sheetPtr() && moved.contains({r,c})) continue;
                    m_st->wb->setCellValue(sheetIndex(),{r,c},Calc::Value()); sheet().setStyleIdAt({r,c},0);
                }
            }
        } else m_st->clip = {sheet().identity(),m_range,true,{},sheet().rangeRevision()};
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
