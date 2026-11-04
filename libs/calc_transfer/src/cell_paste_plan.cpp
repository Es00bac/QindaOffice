// SPDX-License-Identifier: GPL-3.0-or-later
#include "cell_paste_plan_p.h"
namespace QindaOffice::CalcTransfer
{
using namespace CalcEng;
PreparedPaste::PreparedPaste(std::shared_ptr<const Data> data) : m_data(std::move(data)) {}
CellRange PreparedPaste::area() const { return m_data->area; }
std::optional<PreparedPaste> preparePaste(const Workbook &book, qint32 sheet, const CellRange &target,
                                          const ClipBlock &clip, const PasteOptions &options, const QString &documentId,
                                          bool interfaceOnly, QString *error)
{
    const auto fail = [error](const QString &why) -> std::optional<PreparedPaste> {
        if (error)
            *error = why;
        return std::nullopt;
    };
    const auto why = pasteGeometryRefusal(book, sheet, target, clip, options, documentId);
    if (!why.isEmpty())
        return fail(why);
    auto data = std::make_shared<PreparedPaste::Data>();
    data->sheet = sheet;
    data->identity = book.sheetAt(sheet).identity();
    data->area = pasteArea(clip, target, options);
    data->clip = clip;
    data->options = options;
    const auto &before = book.sheetAt(sheet).threadedComments();
    CommentThreads after;
    const auto commentError =
        preparePasteThreads(book.sheetAt(sheet), clip, data->area, options, &after, interfaceOnly);
    if (!commentError.isEmpty())
        return fail(commentError);
    data->threadsChanged = before != after;
    if (data->threadsChanged) {
        QSet<QString> original, kept;
        for (const auto &comment : before.comments)
            original.insert(comment.id.toUpper());
        for (const auto &comment : after.comments) {
            kept.insert(comment.id.toUpper());
            if (!original.contains(comment.id.toUpper()))
                data->addedThreads.append(comment);
        }
        data->removedThreads = original - kept;
        data->people = after.people;
    }
    return PreparedPaste(std::move(data));
}
QString pasteClipRefusal(const Workbook &book, qint32 sheet, const CellRange &target, const ClipBlock &clip,
                         const PasteOptions &options, const QString &documentId, bool interfaceOnly)
{
    QString why;
    (void)preparePaste(book, sheet, target, clip, options, documentId, interfaceOnly, &why);
    return why;
}
} // namespace QindaOffice::CalcTransfer
