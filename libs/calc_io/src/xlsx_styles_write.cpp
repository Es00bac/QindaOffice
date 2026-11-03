// SPDX-License-Identifier: GPL-3.0-or-later
// xl/styles.xml written from the workbook's cell formats (xlsx_styles_write.h,
// M99, D-115).

#include "xlsx_styles_write.h"

#include "number_format.h"
#include "xlsx_styles_elements.h"
#include "xlsx_styles_read.h"
#include "xlsx_xml.h"

#include <QRegularExpression>

namespace QindaOffice::Calc::IO {

namespace {

const QByteArray kMainNs = QByteArrayLiteral("http://schemas.openxmlformats.org/spreadsheetml/2006/main");

// A one-part styles document around a source row, so the reader that knows
// how to read a font, fill or border reads it.
StyleSheet readRow(const QString &table, const QString &row, const QString &xf)
{
    const QByteArray xml = QByteArrayLiteral("<styleSheet xmlns=\"") + kMainNs + QByteArrayLiteral("\"><") + table.toUtf8() + '>'
        + row.toUtf8() + QByteArrayLiteral("</") + table.toUtf8() + QByteArrayLiteral("><cellXfs>") + xf.toUtf8()
        + QByteArrayLiteral("</cellXfs></styleSheet>");
    return readStyleSheet(xml, ColorContext());
}

const char *kDefaultFont = "<font><sz val=\"11\"/><color theme=\"1\"/><name val=\"Calibri\"/><family val=\"2\"/>"
                           "<scheme val=\"minor\"/></font>";

int countOf(const QString &element)
{
    static const QRegularExpression count(QStringLiteral("^<[\\w:]+[^>]*?\\scount=\"(\\d+)\""));
    const QRegularExpressionMatch match = count.match(element);
    return match.hasMatch() ? match.captured(1).toInt() : 1;
}

} // namespace

StylesWriter::StylesWriter(const StylesKept &kept)
    : m_kept(kept)
{
    m_fonts = kept.fonts;
    m_fills = kept.fills;
    m_borders = kept.borders;
    if (m_fonts.isEmpty()) {
        m_fonts.append(QString::fromLatin1(kDefaultFont));
    }
    // The reserved fills: none, then gray125 (Excel's placeholder).
    static const QStringList reserved{QStringLiteral("<fill><patternFill patternType=\"none\"/></fill>"),
                                      QStringLiteral("<fill><patternFill patternType=\"gray125\"/></fill>")};
    while (m_fills.size() < 2) {
        m_fills.append(reserved.at(m_fills.size()));
    }
    if (m_borders.isEmpty()) {
        m_borders.append(QStringLiteral("<border><left/><right/><top/><bottom/><diagonal/></border>"));
    }
    // What each source row says, so a format needing it finds it again.
    for (int i = 0; i < m_fonts.size(); ++i) {
        const StyleSheet row = readRow(QStringLiteral("fonts"), m_fonts.at(i), QStringLiteral("<xf fontId=\"0\"/>"));
        if (!row.fonts.isEmpty()) {
            m_fontIndex.insert(fontChildrenXml(row.fonts.first(), false), i);
            if (i == 0) {
                m_normal = row.fonts.first();
            }
        }
    }
    for (int i = 0; i < m_fills.size(); ++i) {
        const StyleSheet row = readRow(QStringLiteral("fills"), m_fills.at(i), QStringLiteral("<xf fillId=\"0\"/>"));
        if (!row.xfs.isEmpty()) {
            m_fillIndex.insert(fillXml(row.xfs.first()), i);
        }
    }
    for (int i = 0; i < m_borders.size(); ++i) {
        const StyleSheet row = readRow(QStringLiteral("borders"), m_borders.at(i), QStringLiteral("<xf borderId=\"0\"/>"));
        if (!row.xfs.isEmpty()) {
            m_borderIndex.insert(borderXml(row.xfs.first().borders), i);
        }
    }
    m_numFmts = kept.numFmts;
    for (auto it = m_numFmts.constBegin(); it != m_numFmts.constEnd(); ++it) {
        m_numFmtByCode.insert(it.value(), it.key());
        m_nextNumFmt = qMax(m_nextNumFmt, it.key() + 1);
    }
    m_parentCount = kept.cellStyleXfs.isEmpty() ? 1 : countOf(kept.cellStyleXfs);
}

int StylesWriter::numFmtId(const QString &code)
{
    if (code.isEmpty() || code.compare(QLatin1String("General"), Qt::CaseInsensitive) == 0) {
        return 0;
    }
    static const QHash<QString, int> builtin = [] {
        QHash<QString, int> table;
        for (int id = 1; id <= 49; ++id) {
            const QString text = NumberFormat::builtinCode(id);
            if (text != QLatin1String("General") && !table.contains(text)) {
                table.insert(text, id);
            }
        }
        return table;
    }();
    if (const auto found = builtin.constFind(code); found != builtin.constEnd()) {
        return found.value();
    }
    if (const auto found = m_numFmtByCode.constFind(code); found != m_numFmtByCode.constEnd()) {
        return found.value();
    }
    const int id = m_nextNumFmt++;
    m_numFmts.insert(id, code);
    m_numFmtByCode.insert(code, id);
    return id;
}

int StylesWriter::intern(QStringList *table, QHash<QByteArray, int> *index, const QByteArray &element)
{
    if (const auto found = index->constFind(element); found != index->constEnd()) {
        return found.value();
    }
    table->append(QString::fromUtf8(element));
    index->insert(element, int(table->size()) - 1);
    return int(table->size()) - 1;
}

RunFont StylesWriter::completeFont(const CellStyle &style) const
{
    // A format that states no family, size or colour takes the Normal
    // font's, as Excel's own formats do; a font of its own (a family that is
    // not the Normal one) does not inherit the theme font scheme.
    RunFont font = fontOf(style);
    const bool sameFamily = !font.family.has_value() || font.family == m_normal.family;
    if (!font.family.has_value()) {
        font.family = m_normal.family;
    }
    if (!font.size.has_value()) {
        font.size = m_normal.size;
    }
    if (!font.color.has_value()) {
        font.color = m_normal.color;
    }
    if (font.traits == FontTraits() && sameFamily) {
        font.traits = m_normal.traits;
    }
    return font;
}

int StylesWriter::fontId(const RunFont &font)
{
    // The font exactly as stated: a phonetic guide's font is a row of its
    // own, often sparse, and reads back as the record it was.
    const QByteArray children = fontChildrenXml(font, false);
    if (const auto found = m_fontIndex.constFind(children); found != m_fontIndex.constEnd()) {
        return found.value();
    }
    m_fonts.append(QString::fromUtf8(QByteArrayLiteral("<font>") + children + QByteArrayLiteral("</font>")));
    m_fontIndex.insert(children, int(m_fonts.size()) - 1);
    return int(m_fonts.size()) - 1;
}

int StylesWriter::addXf(const CellStyle &style)
{
    // Font: the format's own record if the table has it, else the complete one.
    int font = -1;
    if (const auto found = m_fontIndex.constFind(fontChildrenXml(fontOf(style), false)); found != m_fontIndex.constEnd()) {
        font = found.value();
    } else {
        const QByteArray children = fontChildrenXml(completeFont(style), false);
        if (const auto complete = m_fontIndex.constFind(children); complete != m_fontIndex.constEnd()) {
            font = complete.value();
        } else {
            m_fonts.append(QString::fromUtf8(QByteArrayLiteral("<font>") + children + QByteArrayLiteral("</font>")));
            font = int(m_fonts.size()) - 1;
            m_fontIndex.insert(children, font);
        }
    }
    const QByteArray fill = fillXml(style);
    const QByteArray border = borderXml(style.borders);
    const int fillIndex = intern(&m_fills, &m_fillIndex, fill);
    const int borderIndex = intern(&m_borders, &m_borderIndex, border);
    const int numFmt = numFmtId(style.numberFormat);
    const QByteArray alignment = alignmentXml(style);
    const QByteArray protection = protectionXml(style);
    QByteArray xf = QByteArrayLiteral("<xf numFmtId=\"") + QByteArray::number(numFmt) + QByteArrayLiteral("\" fontId=\"")
        + QByteArray::number(font) + QByteArrayLiteral("\" fillId=\"") + QByteArray::number(fillIndex)
        + QByteArrayLiteral("\" borderId=\"") + QByteArray::number(borderIndex) + QByteArrayLiteral("\" xfId=\"")
        + QByteArray::number(qBound(0, style.parentStyle, m_parentCount - 1)) + '"';
    if (style.quotePrefix) {
        xf += QByteArrayLiteral(" quotePrefix=\"1\"");
    }
    if (numFmt != 0) {
        xf += QByteArrayLiteral(" applyNumberFormat=\"1\"");
    }
    if (font != 0) {
        xf += QByteArrayLiteral(" applyFont=\"1\"");
    }
    if (fillIndex != 0) {
        xf += QByteArrayLiteral(" applyFill=\"1\"");
    }
    if (borderIndex != 0) {
        xf += QByteArrayLiteral(" applyBorder=\"1\"");
    }
    if (!alignment.isEmpty()) {
        xf += QByteArrayLiteral(" applyAlignment=\"1\"");
    }
    if (!protection.isEmpty()) {
        xf += QByteArrayLiteral(" applyProtection=\"1\"");
    }
    xf += alignment.isEmpty() && protection.isEmpty()
        ? QByteArrayLiteral("/>")
        : '>' + alignment + protection + QByteArrayLiteral("</xf>");
    m_xfs.append(xf);
    return int(m_xfs.size()); // xf 0 is the Normal style's
}

QByteArray StylesWriter::xml(const QByteArray &dxfsXml) const
{
    QByteArray out = QByteArrayLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<styleSheet xmlns=\"")
        + kMainNs + QByteArrayLiteral("\">");
    if (!m_numFmts.isEmpty()) {
        out += QByteArrayLiteral("<numFmts count=\"") + QByteArray::number(m_numFmts.size()) + QByteArrayLiteral("\">");
        for (auto it = m_numFmts.constBegin(); it != m_numFmts.constEnd(); ++it) {
            out += QByteArrayLiteral("<numFmt numFmtId=\"") + QByteArray::number(it.key()) + QByteArrayLiteral("\" formatCode=\"")
                + xmlAttribute(it.value()) + QByteArrayLiteral("\"/>");
        }
        out += QByteArrayLiteral("</numFmts>");
    }
    const auto table = [&out](const char *name, const QStringList &rows) {
        out += QByteArrayLiteral("<") + name + QByteArrayLiteral(" count=\"") + QByteArray::number(rows.size()) + QByteArrayLiteral("\">");
        for (const QString &row : rows) {
            out += row.toUtf8();
        }
        out += QByteArrayLiteral("</") + name + '>';
    };
    table("fonts", m_fonts);
    table("fills", m_fills);
    table("borders", m_borders);
    out += m_kept.cellStyleXfs.isEmpty()
        ? QByteArrayLiteral("<cellStyleXfs count=\"1\"><xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\"/></cellStyleXfs>")
        : m_kept.cellStyleXfs.toUtf8();
    out += QByteArrayLiteral("<cellXfs count=\"") + QByteArray::number(m_xfs.size() + 1)
        + QByteArrayLiteral("\"><xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\" xfId=\"0\"/>");
    for (const QByteArray &xf : m_xfs) {
        out += xf;
    }
    out += QByteArrayLiteral("</cellXfs>");
    out += m_kept.cellStyles.isEmpty()
        ? QByteArrayLiteral("<cellStyles count=\"1\"><cellStyle name=\"Normal\" xfId=\"0\" builtinId=\"0\"/></cellStyles>")
        : m_kept.cellStyles.toUtf8();
    out += dxfsXml.isEmpty() ? QByteArrayLiteral("<dxfs count=\"0\"/>") : dxfsXml;
    out += m_kept.tableStyles.isEmpty()
        ? QByteArrayLiteral("<tableStyles count=\"0\" defaultTableStyle=\"TableStyleMedium2\" defaultPivotStyle=\"PivotStyleLight16\"/>")
        : m_kept.tableStyles.toUtf8();
    out += m_kept.colors.toUtf8();
    out += m_kept.extLst.toUtf8();
    return out + QByteArrayLiteral("</styleSheet>");
}

} // namespace QindaOffice::Calc::IO
