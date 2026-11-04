// SPDX-License-Identifier: GPL-3.0-or-later
// Typed literal cells straight from the worksheet XML (xlsx_read_cells.h).
// Element names are compared as local names: producers may prefix them
// (the Open XML SDK writes <x:c>).

#include "xlsx_read_cells.h"

#include "xlsx_parts.h"
#include "xlsx_text.h"

#include "functions/functions.h"

#include <QDateTime>
#include <QXmlStreamReader>

namespace QindaOffice::Calc::IO {

namespace {

// A rich string element (<si>, <is>) read to its end tag: the text — every
// <t> directly in it or in one of its <r> runs, _xHHHH_ escapes decoded —
// and, when there are runs with fonts or phonetic guides, those (M99,
// D-115). `element` must be a literal.
SharedString richString(QXmlStreamReader &reader, QLatin1StringView element, const ColorContext &colors,
                        const QVector<RunFont> &fonts)
{
    RichText rich;
    QString plain;
    bool hasRuns = false;
    while (!reader.atEnd()) {
        const auto token = reader.readNext();
        if (token == QXmlStreamReader::EndElement && reader.name() == element) {
            break;
        }
        if (token != QXmlStreamReader::StartElement) {
            continue;
        }
        if (reader.name() == QLatin1String("t")) {
            plain += decodeXString(reader.readElementText());
        } else if (reader.name() == QLatin1String("r")) {
            hasRuns = true;
            TextRun run;
            while (!reader.atEnd()) {
                const auto inner = reader.readNext();
                if (inner == QXmlStreamReader::EndElement && reader.name() == QLatin1String("r")) {
                    break;
                }
                if (inner != QXmlStreamReader::StartElement) {
                    continue;
                }
                if (reader.name() == QLatin1String("rPr")) {
                    run.font = readRunFont(reader, colors);
                } else if (reader.name() == QLatin1String("t")) {
                    run.text += decodeXString(reader.readElementText());
                } else {
                    reader.skipCurrentElement();
                }
            }
            plain += run.text;
            rich.runs.append(run);
        } else if (reader.name() == QLatin1String("rPh")) {
            PhoneticRun guide;
            guide.start = reader.attributes().value(QLatin1String("sb")).toInt();
            guide.end = reader.attributes().value(QLatin1String("eb")).toInt();
            while (!reader.atEnd()) {
                const auto inner = reader.readNext();
                if (inner == QXmlStreamReader::EndElement && reader.name() == QLatin1String("rPh")) {
                    break;
                }
                if (inner == QXmlStreamReader::StartElement) {
                    if (reader.name() == QLatin1String("t")) {
                        guide.text += decodeXString(reader.readElementText());
                    } else {
                        reader.skipCurrentElement();
                    }
                }
            }
            rich.phonetic.append(guide);
        } else if (reader.name() == QLatin1String("phoneticPr")) {
            const auto a = reader.attributes();
            rich.phoneticSettings.present = true;
            rich.phoneticSettings.type = a.value(QLatin1String("type")).toString();
            rich.phoneticSettings.alignment = a.value(QLatin1String("alignment")).toString();
            const int fontId = a.value(QLatin1String("fontId")).toInt();
            if (fontId >= 0 && fontId < fonts.size()) {
                rich.phoneticSettings.font = fonts.at(fontId);
            }
            reader.skipCurrentElement();
        } else {
            reader.skipCurrentElement(); // rPr outside a run, extLst
        }
    }
    SharedString out;
    out.text = plain;
    if (!hasRuns) {
        rich.runs.clear();
    }
    if (!rich.isTrivial()) {
        out.rich = std::make_shared<const RichText>(std::move(rich));
    }
    return out;
}

std::optional<Value> isoDate(const QString &text)
{
    QDateTime when = QDateTime::fromString(text, Qt::ISODateWithMs);
    if (!when.isValid()) {
        const QDate date = QDate::fromString(text, Qt::ISODate);
        if (!date.isValid()) {
            return std::nullopt;
        }
        when = QDateTime(date, QTime(0, 0));
    }
    return serialFromDate(when.date()) + when.time().msecsSinceStartOfDay() / 86400000.0;
}

TypedCell typedValue(const QString &type, const QString &v, const SharedString &inlineString,
                     const QList<SharedString> &sharedStrings)
{
    if (type == QLatin1String("s")) {
        bool ok = false;
        const int index = v.trimmed().toInt(&ok);
        if (!ok || index < 0 || index >= sharedStrings.size()) {
            return {};
        }
        TypedCell cell;
        cell.value = sharedStrings.at(index).text;
        cell.rich = sharedStrings.at(index).rich;
        return cell;
    }
    if (type == QLatin1String("inlineStr")) {
        TypedCell cell;
        cell.value = inlineString.text;
        cell.rich = inlineString.rich;
        return cell;
    }
    if (type == QLatin1String("str")) {
        return {decodeXString(v)};
    }
    if (type == QLatin1String("b")) {
        const QString flag = v.trimmed();
        return {flag == QLatin1String("1") || flag.compare(QLatin1String("true"), Qt::CaseInsensitive) == 0};
    }
    if (type == QLatin1String("e")) {
        return {errorFromFile(v)};
    }
    if (type == QLatin1String("d")) {
        if (const std::optional<Value> serial = isoDate(v.trimmed())) {
            return {*serial, true};
        }
        return {decodeXString(v)};
    }
    // t="n" or no t at all: Excel's number. An empty <v/> is a blank cell;
    // anything that does not read as a number is kept as the text it is
    // rather than lost.
    const QString number = v.trimmed();
    if (number.isEmpty()) {
        return {};
    }
    bool ok = false;
    const double d = number.toDouble(&ok); // QString::toDouble is C-locale
    return {ok ? Value(d) : Value(v)};
}

} // namespace

QList<SharedString> readSharedStrings(const QByteArray &sstXml, const ColorContext &colors,
                                      const QVector<RunFont> &fonts)
{
    QList<SharedString> out;
    QXmlStreamReader reader(sstXml);
    while (!reader.atEnd()) {
        if (reader.readNext() == QXmlStreamReader::StartElement && reader.name() == QLatin1String("si")) {
            out.append(richString(reader, QLatin1StringView("si"), colors, fonts));
        }
    }
    return out;
}

QHash<quint64, TypedCell> readTypedCells(const QByteArray &sheetXml, const QList<SharedString> &sharedStrings,
                                         const ColorContext &colors, const QVector<RunFont> &fonts)
{
    return scanSheetCells(sheetXml, sharedStrings, colors, fonts).literals;
}

CellScan scanSheetCells(const QByteArray &sheetXml, const QList<SharedString> &sharedStrings,
                        const ColorContext &colors, const QVector<RunFont> &fonts)
{
    CellScan out;
    QXmlStreamReader reader(sheetXml);
    qint32 row = 0; // 1-based; tracked for producers that omit r
    qint32 col = 0;
    while (!reader.atEnd()) {
        if (reader.readNext() != QXmlStreamReader::StartElement) {
            continue;
        }
        if (reader.name() == QLatin1String("row")) {
            const auto rowAttributes = reader.attributes();
            const QString r = rowAttributes.value(QLatin1String("r")).toString();
            row = r.isEmpty() ? row + 1 : r.toInt();
            col = 0;
            bool sized = false;
            const double height = rowAttributes.value(QLatin1String("ht")).toDouble(&sized);
            if (sized && height > 0 && row >= 1) {
                out.rowHeights.insert(row - 1, height);
            }
            // <row s="3" customFormat="1">: the format of the row's other cells.
            const QStringView custom = rowAttributes.value(QLatin1String("customFormat"));
            bool styleGiven = false;
            const int xf = rowAttributes.value(QLatin1String("s")).toInt(&styleGiven);
            if (styleGiven && xf >= 0 && row >= 1 && (custom == QLatin1String("1") || custom.compare(QLatin1String("true"), Qt::CaseInsensitive) == 0)) {
                out.rowStyles.insert(row - 1, xf);
            }
            continue;
        }
        if (reader.name() == QLatin1String("sheetFormatPr")) {
            const auto format = reader.attributes();
            bool given = false;
            const double width = format.value(QLatin1String("defaultColWidth")).toDouble(&given);
            const int base = format.value(QLatin1String("baseColWidth")).toInt();
            out.defaultColumnWidth = given ? width : (base > 0 ? base : 8);
            out.defaultColumnWidthGiven = given;
            continue;
        }
        if (reader.name() == QLatin1String("col")) {
            const auto span = reader.attributes();
            bool styleGiven = false;
            const int xf = span.value(QLatin1String("style")).toInt(&styleGiven);
            if (styleGiven && xf >= 0) {
                out.columnStyles.append({span.value(QLatin1String("min")).toInt(), span.value(QLatin1String("max")).toInt(), xf});
            }
            bool given = false;
            const double width = span.value(QLatin1String("width")).toDouble(&given);
            if (given) {
                out.columnWidths.append({span.value(QLatin1String("min")).toInt(),
                                         span.value(QLatin1String("max")).toInt(), width});
            }
            continue;
        }
        if (reader.name() != QLatin1String("c")) {
            continue;
        }
        const auto attributes = reader.attributes();
        const QString type = attributes.value(QLatin1String("t")).toString();
        CellAddr addr{row - 1, col};
        if (const std::optional<CellAddr> parsed = addrFromText(attributes.value(QLatin1String("r")).toString())) {
            addr = *parsed;
        }
        col = addr.col + 1;
        if (attributes.hasAttribute(QLatin1String("s")) && addr.isValid()) {
            const int xf = attributes.value(QLatin1String("s")).toInt();
            if (xf > 0) {
                out.cellXfs.insert(addr.key(), xf);
            }
        }
        const int cm = attributes.value(QLatin1String("cm")).toInt();
        QString v;
        SharedString inlineString;
        bool formula = false;
        bool valued = false;
        while (!reader.atEnd()) {
            const auto token = reader.readNext();
            if (token == QXmlStreamReader::EndElement && reader.name() == QLatin1String("c")) {
                break;
            }
            if (token != QXmlStreamReader::StartElement) {
                continue;
            }
            if (reader.name() == QLatin1String("v")) {
                v = reader.readElementText();
                valued = true;
            } else if (reader.name() == QLatin1String("is")) {
                inlineString = richString(reader, QLatin1StringView("is"), colors, fonts);
                valued = true;
            } else {
                if (reader.name() == QLatin1String("f")) {
                    formula = true;
                    const auto f = reader.attributes();
                    if (f.value(QLatin1String("t")) == QLatin1String("array") && addr.isValid()) {
                        const auto ref = rangeFromText(f.value(QLatin1String("ref")).toString());
                        out.arrays.append({addr, ref.value_or(CellRange{addr, addr}), cm});
                    }
                }
                reader.skipCurrentElement();
            }
        }
        if (!formula && valued && addr.isValid()) {
            out.literals.insert(addr.key(), typedValue(type, v, inlineString, sharedStrings));
        }
    }
    return out;
}

double scannedColumnWidth(const CellScan &scan, int column)
{
    // A later span wins, as in QXlsx (valid files never overlap them).
    for (auto it = scan.columnWidths.crbegin(); it != scan.columnWidths.crend(); ++it) {
        if (column >= it->first && column <= it->last) {
            return it->width;
        }
    }
    return scan.defaultColumnWidth;
}

} // namespace QindaOffice::Calc::IO
