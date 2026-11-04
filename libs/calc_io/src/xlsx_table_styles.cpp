// SPDX-License-Identifier: GPL-3.0-or-later
// Table styles in xl/styles.xml (xlsx_table_styles.h, M107, D-124).

#include "xlsx_table_styles.h"

#include "xlsx_rules.h"
#include "xlsx_styles_elements.h"
#include "xlsx_xml.h"

#include <QXmlStreamReader>

namespace QindaOffice::Calc::IO {

namespace {

bool truth(const QXmlStreamAttributes &a, QLatin1StringView name, bool fallback)
{
    if (!a.hasAttribute(name)) {
        return fallback;
    }
    const QStringView value = a.value(name);
    return value == QLatin1String("1") || value.compare(QLatin1String("true"), Qt::CaseInsensitive) == 0;
}

// One border side of a dxf: <left style="thin"><color theme="0"/></left>.
std::optional<BorderEdge> readSide(QXmlStreamReader &reader, const ColorContext &colors)
{
    BorderEdge edge;
    if (const auto style = borderStyleFromName(reader.attributes().value(QLatin1String("style")))) {
        edge.style = *style;
    }
    while (!reader.atEnd()) {
        const auto token = reader.readNext();
        if (token == QXmlStreamReader::EndElement) {
            break;
        }
        if (token == QXmlStreamReader::StartElement) {
            if (reader.name() == QLatin1String("color")) {
                edge.color = readColor(reader.attributes(), colors);
            }
            reader.skipCurrentElement();
        }
    }
    if (edge.color && (edge.color->kind == StyleColor::Kind::Auto || (edge.color->kind == StyleColor::Kind::Indexed && edge.color->index == 64))) {
        edge.color.reset();
    }
    if (!edge.visible()) {
        return std::nullopt;
    }
    return edge;
}

QString attributesOf(const QXmlStreamAttributes &attributes)
{
    QString out;
    for (const QXmlStreamAttribute &a : attributes) {
        out += QLatin1Char(' ') + a.name().toString() + QStringLiteral("=\"") + QString::fromUtf8(xmlAttribute(a.value().toString())) + QLatin1Char('"');
    }
    return out;
}

QByteArray sideXml(const char *element, const std::optional<BorderEdge> &edge)
{
    if (!edge.has_value() || !edge->visible()) {
        return {};
    }
    const QLatin1StringView style = borderStyleName(edge->style);
    return QByteArrayLiteral("<") + element + QByteArrayLiteral(" style=\"") + QByteArray(style.data(), qsizetype(style.size()))
        + QByteArrayLiteral("\">") + (edge->color.has_value() ? colorXml("color", *edge->color) : QByteArrayLiteral("<color auto=\"1\"/>"))
        + QByteArrayLiteral("</") + element + '>';
}

// One of the self-closed pieces of ElementFormat::extra (<numFmt …/>, <alignment …/>, <protection …/>).
QByteArray extraPiece(const QString &extra, const char *element)
{
    const qsizetype start = extra.indexOf(QLatin1Char('<') + QLatin1String(element));
    if (start < 0) {
        return {};
    }
    const qsizetype end = extra.indexOf(QLatin1String("/>"), start);
    return end < 0 ? QByteArray() : extra.mid(start, end + 2 - start).toUtf8();
}

} // namespace

ElementFormat decodeElementFormat(const QString &dxfXml, const ColorContext &colors)
{
    ElementFormat f;
    QXmlStreamReader reader(dxfXml);
    bool inFont = false;
    bool inFill = false;
    bool patterned = true;
    std::optional<StyleColor> foreground;
    std::optional<StyleColor> background;
    while (!reader.atEnd()) {
        const auto token = reader.readNext();
        if (token == QXmlStreamReader::EndElement) {
            if (reader.name() == QLatin1String("font")) {
                inFont = false;
            } else if (reader.name() == QLatin1String("fill")) {
                inFill = false;
            }
            continue;
        }
        if (token != QXmlStreamReader::StartElement) {
            continue;
        }
        const QStringView name = reader.name();
        const QXmlStreamAttributes a = reader.attributes();
        if (name == QLatin1String("font")) {
            inFont = true;
        } else if (name == QLatin1String("fill")) {
            inFill = true;
        } else if (inFont && name == QLatin1String("b")) {
            f.bold = truth(a, QLatin1StringView("val"), true);
        } else if (inFont && name == QLatin1String("i")) {
            f.italic = truth(a, QLatin1StringView("val"), true);
        } else if (inFont && name == QLatin1String("strike")) {
            f.strikeout = truth(a, QLatin1StringView("val"), true);
        } else if (inFont && name == QLatin1String("u")) {
            f.underline = underlineFromName(a.hasAttribute(QLatin1String("val")) ? a.value(QLatin1String("val")) : QStringView(u"single"))
                              .value_or(Underline(Underline::Single));
        } else if (inFont && name == QLatin1String("color")) {
            f.fontColor = readColor(a, colors);
        } else if (inFill && name == QLatin1String("patternFill")) {
            patterned = a.value(QLatin1String("patternType")) != QLatin1String("none");
        } else if (inFill && name == QLatin1String("bgColor")) {
            background = readColor(a, colors);
        } else if (inFill && name == QLatin1String("fgColor")) {
            foreground = readColor(a, colors);
        } else if (name == QLatin1String("left") || name == QLatin1String("start")) {
            f.left = readSide(reader, colors);
        } else if (name == QLatin1String("right") || name == QLatin1String("end")) {
            f.right = readSide(reader, colors);
        } else if (name == QLatin1String("top")) {
            f.top = readSide(reader, colors);
        } else if (name == QLatin1String("bottom")) {
            f.bottom = readSide(reader, colors);
        } else if (name == QLatin1String("vertical")) {
            f.vertical = readSide(reader, colors);
        } else if (name == QLatin1String("horizontal")) {
            f.horizontal = readSide(reader, colors);
        } else if (name == QLatin1String("numFmt") || name == QLatin1String("alignment") || name == QLatin1String("protection")) {
            f.extra += QLatin1Char('<') + name.toString() + attributesOf(a) + QStringLiteral("/>");
            reader.skipCurrentElement();
        }
    }
    // A dxf's visible fill is the bgColor (the reverse of a cell fill), fgColor as the fallback.
    if (patterned) {
        f.fill = background.has_value() ? background : foreground;
    }
    return f;
}

QByteArray encodeElementFormat(const ElementFormat &f)
{
    QByteArray font;
    const auto toggle = [&font](const char *element, const std::optional<bool> &on) {
        if (on.has_value()) {
            font += QByteArrayLiteral("<") + element + (*on ? QByteArray() : QByteArrayLiteral(" val=\"0\"")) + QByteArrayLiteral("/>");
        }
    };
    toggle("b", f.bold);
    toggle("i", f.italic);
    toggle("strike", f.strikeout);
    if (f.underline.has_value()) {
        font += f.underline->kind() == Underline::Single
            ? QByteArrayLiteral("<u/>")
            : QByteArrayLiteral("<u val=\"") + QByteArray(underlineName(*f.underline).data(), qsizetype(underlineName(*f.underline).size()))
                + QByteArrayLiteral("\"/>");
    }
    if (f.fontColor.has_value()) {
        font += colorXml("color", *f.fontColor);
    }
    QByteArray out = QByteArrayLiteral("<dxf>");
    if (!font.isEmpty()) {
        out += QByteArrayLiteral("<font>") + font + QByteArrayLiteral("</font>");
    }
    out += extraPiece(f.extra, "numFmt");
    if (f.fill.has_value()) {
        out += QByteArrayLiteral("<fill><patternFill>") + colorXml("bgColor", *f.fill) + QByteArrayLiteral("</patternFill></fill>");
    }
    out += extraPiece(f.extra, "alignment");
    const QByteArray border = sideXml("left", f.left) + sideXml("right", f.right) + sideXml("top", f.top) + sideXml("bottom", f.bottom)
        + sideXml("vertical", f.vertical) + sideXml("horizontal", f.horizontal);
    if (!border.isEmpty()) {
        out += QByteArrayLiteral("<border>") + border + QByteArrayLiteral("</border>");
    }
    out += extraPiece(f.extra, "protection");
    return out + QByteArrayLiteral("</dxf>");
}

TableStyleBook readTableStyles(const QString &tableStylesXml, const QStringList &dxfs, const ColorContext &colors)
{
    TableStyleBook book;
    if (tableStylesXml.isEmpty()) {
        return book;
    }
    QXmlStreamReader reader(tableStylesXml);
    TableStyleDef *current = nullptr;
    while (!reader.atEnd()) {
        const auto token = reader.readNext();
        if (token == QXmlStreamReader::EndElement && reader.name() == QLatin1String("tableStyle")) {
            current = nullptr;
            continue;
        }
        if (token != QXmlStreamReader::StartElement) {
            continue;
        }
        const QXmlStreamAttributes a = reader.attributes();
        if (reader.name() == QLatin1String("tableStyles")) {
            if (a.hasAttribute(QLatin1String("defaultTableStyle"))) {
                book.defaultTable = a.value(QLatin1String("defaultTableStyle")).toString();
            }
            if (a.hasAttribute(QLatin1String("defaultPivotStyle"))) {
                book.defaultPivot = a.value(QLatin1String("defaultPivotStyle")).toString();
            }
        } else if (reader.name() == QLatin1String("tableStyle")) {
            TableStyleDef style;
            style.name = a.value(QLatin1String("name")).toString();
            style.forTable = truth(a, QLatin1StringView("table"), true);
            style.forPivot = truth(a, QLatin1StringView("pivot"), true);
            book.custom.append(style);
            current = &book.custom.last();
        } else if (reader.name() == QLatin1String("tableStyleElement") && current != nullptr) {
            const auto type = tableElementFromName(a.value(QLatin1String("type")));
            if (!type) {
                continue;
            }
            ElementFormat format;
            const int id = a.hasAttribute(QLatin1String("dxfId")) ? a.value(QLatin1String("dxfId")).toInt() : -1;
            if (id >= 0 && id < dxfs.size()) {
                format = decodeElementFormat(dxfs.at(id), colors);
                format.dxfId = id;
            }
            format.stripeSize = qBound(1, a.hasAttribute(QLatin1String("size")) ? a.value(QLatin1String("size")).toInt() : 1, 9);
            // An element that names no dxf still holds its place (and stripe size).
            current->elements.append({*type, format});
        }
    }
    return book;
}

QByteArray tableStylesXml(const TableStyleBook &book, const QStringList &sourceDxfs, const ColorContext &colors, DxfTable *dxfs)
{
    QByteArray out = QByteArrayLiteral("<tableStyles count=\"") + QByteArray::number(book.custom.size()) + QByteArrayLiteral("\" defaultTableStyle=\"")
        + xmlAttribute(book.defaultTable) + QByteArrayLiteral("\" defaultPivotStyle=\"") + xmlAttribute(book.defaultPivot) + '"';
    if (book.custom.isEmpty()) {
        return out + QByteArrayLiteral("/>");
    }
    out += '>';
    for (const TableStyleDef &style : book.custom) {
        out += QByteArrayLiteral("<tableStyle name=\"") + xmlAttribute(style.name) + QByteArrayLiteral("\" pivot=\"") + (style.forPivot ? "1" : "0")
            + '"' + (style.forTable ? QByteArray() : QByteArrayLiteral(" table=\"0\"")) + QByteArrayLiteral(" count=\"")
            + QByteArray::number(style.elements.size()) + QByteArrayLiteral("\">");
        for (const auto &[element, format] : style.elements) {
            int id = -1;
            if (format.dxfId >= 0 && format.dxfId < sourceDxfs.size()) {
                ElementFormat read = decodeElementFormat(sourceDxfs.at(format.dxfId), colors);
                ElementFormat mine = format;
                read.stripeSize = mine.stripeSize;
                read.dxfId = mine.dxfId;
                if (read == mine) {
                    id = format.dxfId; // still the dxf it was read from
                }
            }
            if (id < 0 && !format.isEmpty()) {
                id = dxfs->idForRaw(encodeElementFormat(format));
            }
            const QLatin1StringView type = tableElementName(element);
            out += QByteArrayLiteral("<tableStyleElement type=\"") + QByteArray(type.data(), qsizetype(type.size())) + '"';
            if (id >= 0) {
                out += QByteArrayLiteral(" dxfId=\"") + QByteArray::number(id) + '"';
            }
            if (format.stripeSize != 1) {
                out += QByteArrayLiteral(" size=\"") + QByteArray::number(format.stripeSize) + '"';
            }
            out += QByteArrayLiteral("/>");
        }
        out += QByteArrayLiteral("</tableStyle>");
    }
    return out + QByteArrayLiteral("</tableStyles>");
}

} // namespace QindaOffice::Calc::IO
