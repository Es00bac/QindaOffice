// SPDX-License-Identifier: GPL-3.0-or-later
// Excel's nonadjacent Copy collapses unused rows and columns into a rectangle.
#include "cell_clip.h"
#include "range_math.h"
#include <algorithm>
namespace QindaOffice::CalcTransfer {
using namespace CalcEng;
namespace {
using Band = QPair<qint32,qint32>;
QList<Band> bands(const QList<CellRange> &areas, bool rows)
{
    QList<Band> list, out;
    for (const auto &a : areas) list.append(rows ? Band{a.topLeft.row,a.bottomRight.row} : Band{a.topLeft.col,a.bottomRight.col});
    std::sort(list.begin(), list.end());
    for (const auto &b : list) {
        if (!out.isEmpty() && b.first <= out.last().second + 1) out.last().second = qMax(out.last().second,b.second);
        else out.append(b);
    }
    return out;
}
}
ClipBlock captureAreas(const Workbook &book, qint32 sheet, const QList<CellRange> &areas,
                       ClipShape shape, const QString &documentId, QString *error)
{
    const auto fail = [&](const QString &why) { if (error) *error = why; return ClipBlock{}; };
    if (error) error->clear();
    if (areas.isEmpty() || sheet < 0 || sheet >= book.sheetCount()) return fail(QStringLiteral("There are no cells to copy."));
    for (const auto &a : areas) if (!a.isValid() || a.bottomRight.row >= Sheet::kMaxRows || a.bottomRight.col >= Sheet::kMaxCols)
        return fail(QStringLiteral("The copied reference is outside the worksheet."));
    if (book.sheetAt(sheet).isChartSheet()) return fail(QStringLiteral("A chart sheet has no cells to copy."));
    const auto rows = bands(areas, true), cols = bands(areas, false);
    qint64 nr = 0, nc = 0;
    for (const auto &b : rows) nr += b.second - b.first + 1;
    for (const auto &b : cols) nc += b.second - b.first + 1;
    if (nr * nc > 4'000'000) return fail(QStringLiteral("The copied cells exceed the clipboard's four-million-cell limit."));
    for (const auto &r : rows) for (const auto &c : cols)
        if (!coveredBy({{r.first,c.first},{r.second,c.second}}, areas))
            return fail(QStringLiteral("This action won't work on multiple selections."));
    if (rows.size() == 1 && cols.size() == 1)
        return captureClip(book, sheet, {{rows.first().first,cols.first().first},{rows.last().second,cols.last().second}}, shape, documentId);
    ClipBlock out; out.documentId = documentId; out.sheetName = book.sheetAt(sheet).name(); out.shape = shape;
    out.source = {{rows.first().first,cols.first().first},{rows.last().second,cols.last().second}};
    out.rows = qint32(nr); out.cols = qint32(nc); out.cells.resize(nr * nc); out.threads.managed = true;
    for (const auto &b : rows) for (qint32 r = b.first; r <= b.second; ++r) {
        out.sourceRows.append(r); out.rowHeights.append(book.sheetAt(sheet).rowHeights().value(r,0));
    }
    for (const auto &b : cols) for (qint32 c = b.first; c <= b.second; ++c) {
        out.sourceCols.append(c); out.colWidths.append(book.sheetAt(sheet).columnWidths().value(c,0));
    }
    qint32 row = 0;
    for (const auto &r : rows) {
        qint32 col = 0;
        for (const auto &c : cols) {
            auto piece = captureClip(book, sheet, {{r.first,c.first},{r.second,c.second}}, shape, documentId);
            for (qint32 y = 0; y < piece.rows; ++y) for (qint32 x = 0; x < piece.cols; ++x) out.at(row+y,col+x) = piece.at(y,x);
            for (const auto &m : piece.merges) out.merges.append(translatedRange(m,row,col));
            for (auto rule : piece.validations) { rule.range = translatedRange(rule.range,row,col); out.validations.append(rule); }
            for (auto rule : piece.condFormats) { rule.range = translatedRange(rule.range,row,col); out.condFormats.append(rule); }
            for (auto array : piece.arrays) { array.block = translatedRange(array.block,row,col); out.arrays.append(array); }
            for (auto message : piece.threads.comments) { message.cell.row += row; message.cell.col += col; out.threads.comments.append(message); }
            for (const auto &person : piece.threads.people) {
                const auto found = std::find_if(out.threads.people.cbegin(),out.threads.people.cend(),[&](const auto &p) { return p.id.compare(person.id,Qt::CaseInsensitive)==0; });
                if (found == out.threads.people.cend()) out.threads.people.append(person);
            }
            col += piece.cols;
        }
        row += r.second-r.first+1;
    }
    return out;
}
} // namespace QindaOffice::CalcTransfer
