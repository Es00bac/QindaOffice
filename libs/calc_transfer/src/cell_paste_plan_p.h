// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Internal preparation/writer boundary; callers use opaque PreparedPaste.
#include "cell_paste.h"
#include <QSet>
namespace QindaOffice::CalcTransfer
{
struct PreparedPaste::Data {
    qint32 sheet = -1;
    QUuid identity;
    CalcEng::CellRange area;
    ClipBlock clip;
    PasteOptions options;
    bool threadsChanged = false;
    QSet<QString> removedThreads;
    QList<CalcEng::ThreadedComment> addedThreads;
    QList<CalcEng::CommentPerson> people;
};
[[nodiscard]] QString pasteGeometryRefusal(const CalcEng::Workbook &, qint32, const CalcEng::CellRange &,
                                           const ClipBlock &, const PasteOptions &, const QString &);
} // namespace QindaOffice::CalcTransfer
