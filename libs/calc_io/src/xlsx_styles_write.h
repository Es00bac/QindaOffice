// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// xl/styles.xml written from the workbook's cell formats (M99, D-115). The
// post-pass replaces QXlsx's styles part with this one: QXlsx's Format cannot
// say a border's style per side, a gradient, a theme colour or a half-point
// size, so it only numbers the formats (xf indices) and this writes them.
//
// A save starts its tables from the source package's (StylesKept): the font,
// fill and border rows the named cell styles name keep their index, and a
// format that needs a font, fill or border the source already has uses that
// row (matched by what the record says, not by its text); only what edited
// formats add is appended. xf 0 is the Normal style's, as written.

#include "workbook.h"

#include <QByteArray>
#include <QHash>
#include <QVector>

namespace QindaOffice::Calc::IO {

class StylesWriter {
public:
    explicit StylesWriter(const StylesKept &kept);

    // Appends the xf of a cell format and answers its index (the order of
    // the calls is the xf order: the first call is xf 1; xf 0 is the Normal
    // style's and is written by xml()).
    int addXf(const CellStyle &style);
    // The font row for a rich text phonetic guide's font (<phoneticPr
    // fontId>): the Normal font with `font` laid over it.
    int fontId(const RunFont &font);
    // The finished part. `dxfsXml` is the <dxfs> element (DxfTable::xml()),
    // empty for none.
    [[nodiscard]] QByteArray xml(const QByteArray &dxfsXml) const;

private:
    int intern(QStringList *table, QHash<QByteArray, int> *index, const QByteArray &element);
    int numFmtId(const QString &code);
    [[nodiscard]] RunFont completeFont(const CellStyle &style) const;

    const StylesKept &m_kept;
    RunFont m_normal; // the Normal style's font, from the first <font>
    QStringList m_fonts;
    QStringList m_fills;
    QStringList m_borders;
    QHash<QByteArray, int> m_fontIndex;
    QHash<QByteArray, int> m_fillIndex;
    QHash<QByteArray, int> m_borderIndex;
    QMap<int, QString> m_numFmts;
    QHash<QString, int> m_numFmtByCode;
    int m_nextNumFmt = 164;
    int m_parentCount = 1; // rows in cellStyleXfs
    QList<QByteArray> m_xfs;
};

} // namespace QindaOffice::Calc::IO
