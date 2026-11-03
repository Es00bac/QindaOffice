// SPDX-License-Identifier: GPL-3.0-or-later
// Create from Selection and the name syntax it shares with the Name Manager
// (defined_names.h, defined_names_internal.h; M104, D-121).

#include "defined_names.h"
#include "defined_names_internal.h"

#include "eval.h"
#include "sheet.h"

#include <QRegularExpression>

#include <algorithm>

namespace QindaOffice::Calc {

namespace Names {

bool isCellReferenceName(const QString &name)
{
    // A1 style: up to three letters (a column up to XFD) and a row up to 1048576.
    static const QRegularExpression a1(QStringLiteral("^([A-Za-z]{1,3})(\\d+)$"));
    if (const QRegularExpressionMatch match = a1.match(name); match.hasMatch()) {
        const auto column = colFromName(match.captured(1).toUpper());
        const qint64 row = match.captured(2).toLongLong();
        if (column.has_value() && *column < Sheet::kMaxCols && row >= 1 && row <= Sheet::kMaxRows) {
            return true;
        }
    }
    // R1C1 style: R, C, RC, R5, C5, R5C5 …
    static const QRegularExpression r1c1(QStringLiteral("^([Rr]\\d*)?([Cc]\\d*)?$"));
    return r1c1.match(name).hasMatch() && !name.isEmpty();
}

bool sameName(const QString &a, const QString &b)
{
    return a.compare(b, Qt::CaseInsensitive) == 0;
}

} // namespace Names

using namespace Names;

QString nameFromLabel(const QString &label)
{
    QString out;
    for (const QChar c : label.trimmed()) {
        out += c.isLetterOrNumber() || c == QLatin1Char('_') || c == QLatin1Char('.') || c == QLatin1Char('\\') ? c : QLatin1Char('_');
    }
    while (out.startsWith(QLatin1Char('.'))) {
        out.remove(0, 1);
    }
    if (out.isEmpty() || std::all_of(out.cbegin(), out.cend(), [](QChar c) { return c == QLatin1Char('_'); })) {
        return {};
    }
    if (!(out.at(0).isLetter() || out.at(0) == QLatin1Char('_') || out.at(0) == QLatin1Char('\\'))
        || isCellReferenceName(out) || sameName(out, QStringLiteral("TRUE")) || sameName(out, QStringLiteral("FALSE"))) {
        out.prepend(QLatin1Char('_'));
    }
    return out.left(kMaxNameLength);
}

QList<NameEntry> namesFromSelection(const Workbook &book, qint32 sheet, const CellRange &selection, const CreateNamesSides &sides,
                                    QStringList *skipped)
{
    QList<NameEntry> out;
    if (!selection.isValid() || sheet < 0 || sheet >= book.sheetCount()) {
        return out;
    }
    const qint32 r0 = selection.topLeft.row;
    const qint32 r1 = selection.bottomRight.row;
    const qint32 c0 = selection.topLeft.col;
    const qint32 c1 = selection.bottomRight.col;
    const auto reference = [&](qint32 rowA, qint32 colA, qint32 rowB, qint32 colB) {
        RangeRef ref;
        ref.sheet = quotedSheetName(book.sheetName(sheet));
        ref.range = {{rowA, colA}, {rowB, colB}};
        ref.absRow0 = ref.absCol0 = ref.absRow1 = ref.absCol1 = true;
        return QLatin1Char('=') + rangeRefText(ref);
    };
    const auto add = [&](qint32 row, qint32 col, const QString &refersTo) {
        const Value label = book.cellValue(sheet, row, col);
        if (isBlank(label)) {
            return;
        }
        const QString name = nameFromLabel(toText(label));
        if (name.isEmpty()) {
            if (skipped != nullptr) {
                skipped->append(toText(label));
            }
            return;
        }
        NameEntry entry;
        entry.name = name;
        entry.scope = -1;
        entry.refersTo = refersTo;
        out.append(entry);
    };
    // The data rows and columns once the label edges are taken off.
    const qint32 dataTop = r0 + (sides.top ? 1 : 0);
    const qint32 dataBottom = r1 - (sides.bottom ? 1 : 0);
    const qint32 dataLeft = c0 + (sides.left ? 1 : 0);
    const qint32 dataRight = c1 - (sides.right ? 1 : 0);
    if (sides.top && dataTop <= dataBottom) {
        for (qint32 c = c0; c <= c1; ++c) {
            if (!((sides.left && c == c0) || (sides.right && c == c1))) {
                add(r0, c, reference(dataTop, c, dataBottom, c));
            }
        }
    }
    if (sides.left && dataLeft <= dataRight) {
        for (qint32 r = r0; r <= r1; ++r) {
            if (!((sides.top && r == r0) || (sides.bottom && r == r1))) {
                add(r, c0, reference(r, dataLeft, r, dataRight));
            }
        }
    }
    if (sides.bottom && dataTop <= dataBottom) {
        for (qint32 c = c0; c <= c1; ++c) {
            if (!((sides.left && c == c0) || (sides.right && c == c1))) {
                add(r1, c, reference(dataTop, c, dataBottom, c));
            }
        }
    }
    if (sides.right && dataLeft <= dataRight) {
        for (qint32 r = r0; r <= r1; ++r) {
            if (!((sides.top && r == r0) || (sides.bottom && r == r1))) {
                add(r, c1, reference(r, dataLeft, r, dataRight));
            }
        }
    }
    return out;
}

} // namespace QindaOffice::Calc
