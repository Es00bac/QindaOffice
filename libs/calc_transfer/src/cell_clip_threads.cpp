// SPDX-License-Identifier: GPL-3.0-or-later
// Conversations are part of the rich clipboard, independent of cell values.
// Preflight their replacement and author identities before any cell changes.
#include "cell_paste.h"
#include <QCoreApplication>
#include <QSet>
#include <algorithm>

namespace QindaOffice::CalcTransfer {
using namespace CalcEng;
CommentThreads clipThreads(const CommentThreads &state, const CellRange &range)
{
    CommentThreads out = state;
    mapCommentThreads(&out, [&](CellAddr at) -> std::optional<CellAddr> {
        if (!range.contains(at)) return std::nullopt;
        return CellAddr{at.row - range.topLeft.row, at.col - range.topLeft.col};
    });
    QSet<QString> used;
    for (const auto &comment : out.comments) used.insert(comment.personId.toUpper());
    out.people.removeIf([&](const CommentPerson &person) { return !used.contains(person.id.toUpper()); });
    out.sourceXml.clear();
    out.peopleXml.clear();
    out.sourcePart.clear();
    out.originalComments.clear();
    out.managed = true;
    return out;
}
QString preparePasteThreads(const Sheet &sheet, const ClipBlock &clip, const CellRange &area,
                             const PasteOptions &options, CommentThreads *result, bool interfaceOnly)
{
    *result = sheet.threadedComments();
    const auto parts = partsOf(options);
    if (!parts.comments) return {};
    const auto tr = [](const char *text) { return QCoreApplication::translate("CalcPaste", text); };
    if (const auto why = validateCommentThreads(clip.threads); !why.isEmpty()) return why;
    const CellRange whole{{0, 0}, {clip.rows - 1, clip.cols - 1}};
    QSet<quint64> sourceRoots;
    for (const auto &message : clip.threads.comments) {
        if (!whole.contains(message.cell)) return tr("A copied comment is outside the copied cells.");
        if (message.parentId.isEmpty()) sourceRoots.insert(message.cell.key());
    }
    CommentThreads next = *result;
    const qint32 rows = options.transpose ? clip.cols : clip.rows;
    const qint32 cols = options.transpose ? clip.rows : clip.cols;
    bool writesNotes = false;
    for (qint32 row = area.topLeft.row; row <= area.bottomRight.row; row += rows) {
        for (qint32 col = area.topLeft.col; col <= area.bottomRight.col; col += cols) {
            QSet<quint64> replaced;
            for (qint32 r = 0; r < clip.rows; ++r) {
                for (qint32 c = 0; c < clip.cols; ++c) {
                    const auto &cell = clip.at(r, c);
                    const bool thread = sourceRoots.contains(CellAddr{r, c}.key());
                    if (options.skipBlanks && !cell.present && !cell.comment && !cell.link && !thread) continue;
                    if (cell.comment || thread || parts.replaceComments) {
                        const CellAddr at{row + (options.transpose ? c : r), col + (options.transpose ? r : c)};
                        replaced.insert(at.key());
                        writesNotes = writesNotes || cell.comment.has_value() || sheet.commentAt(at) != nullptr;
                    }
                }
            }
            mapCommentThreads(&next, [&](CellAddr at) -> std::optional<CellAddr> {
                return replaced.contains(at.key()) ? std::nullopt : std::optional<CellAddr>(at);
            });
            auto copy = duplicateCommentThreads(clip.threads);
            mapCommentThreads(&copy, [&](CellAddr at) -> std::optional<CellAddr> {
                return CellAddr{row + (options.transpose ? at.col : at.row), col + (options.transpose ? at.row : at.col)};
            });
            for (const auto &person : copy.people) {
                const auto known = std::find_if(next.people.cbegin(), next.people.cend(), [&](const auto &p) {
                    return p.id.compare(person.id, Qt::CaseInsensitive) == 0;
                });
                if (known == next.people.cend()) next.people.append(person);
                else if (known->displayName != person.displayName || known->userId != person.userId || known->providerId != person.providerId)
                    return tr("Copied comment authors conflict with this workbook's author identities.");
            }
            next.comments.append(copy.comments);
        }
    }
    if (next == *result && !writesNotes) return {};
    if (!interfaceOnly && sheet.protection().isProtected() && sheet.protection().objects) return tr("Unprotect the sheet before pasting comments or notes.");
    if (!next.managed && !next.sourcePart.isEmpty()) return tr("This worksheet's comment metadata is read-only.");
    if (const auto why = validateCommentThreads(next); !why.isEmpty()) return why;
    next.managed = true;
    *result = std::move(next);
    return {};
}
} // namespace QindaOffice::CalcTransfer
