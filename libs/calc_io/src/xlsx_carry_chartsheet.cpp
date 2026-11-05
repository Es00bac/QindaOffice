// SPDX-License-Identifier: GPL-3.0-or-later
// Carry phase 4 (xlsx_carry_phases.h, M69, D-078): chart sheets.
//
// AGENT-NOTE: QXlsx can only write worksheets, and the post-pass names
// every sheet part by its position (xl/worksheets/sheet<N>.xml), so a chart
// sheet is written as an empty worksheet in its place first. Here the
// source chartsheet part is copied in whole — with its drawing, its chart
// and the chart's style parts, every byte as Excel wrote it (D-068 rules 2
// and 3) — and once every part is flushed the workbook relationship that
// named the placeholder is re-pointed at it and the placeholder goes. The
// chart's data references (<c:f>) are the only text that changes: they
// follow renamed sheets and inserted or removed rows and columns through
// the data sheets' edit journals, as a pivot cache's source does.

#include "chart_ex.h"
#include "ooxml_namespaces.h"
#include "xlsx_carry_phases.h"
#include "xlsx_carry_chart_assets.h"

#include "xlsx_carry_types.h"
#include "xlsx_carry_xml.h"
#include "xlsx_xml.h"
#include "xlsx_drawing_info.h"

#include "lexer.h"
#include "parser.h"

#include <QObject>
#include <QRegularExpression>
#include <QSet>
#include <functional>

namespace QindaOffice::Calc::IO::Carry {

namespace {

QString decoded(QString text)
{
    return text.replace(QStringLiteral("&lt;"), QStringLiteral("<"))
        .replace(QStringLiteral("&gt;"), QStringLiteral(">"))
        .replace(QStringLiteral("&quot;"), QStringLiteral("\""))
        .replace(QStringLiteral("&apos;"), QStringLiteral("'"))
        .replace(QStringLiteral("&amp;"), QStringLiteral("&"));
}

QString encoded(QString text)
{
    return text.replace(QLatin1Char('&'), QStringLiteral("&amp;"))
        .replace(QLatin1Char('<'), QStringLiteral("&lt;"))
        .replace(QLatin1Char('>'), QStringLiteral("&gt;"));
}

// A chart formula's sheet references through the edits since the load:
// Sheet1!$B$2:$B$13 names the sheet as it is called now and the cells where
// they went; a removed sheet or range is #REF!. Anything else — a constant,
// an external workbook's [1]Sheet1!A1 — stays as written.
QString movedReference(const Context &ctx, const QString &formula)
{
    const QVector<Token> tokens = lexFormula(formula);
    QString out;
    qsizetype copied = 0;
    for (qsizetype i = 0; i + 1 < tokens.size(); ++i) {
        const Token &sheet = tokens.at(i);
        const Token &ref = tokens.at(i + 1);
        const bool qualified = sheet.type == Token::Type::SheetName || sheet.type == Token::Type::QuotedSheetName;
        const bool external = i > 0
            && (tokens.at(i - 1).type == Token::Type::StructRef
                || (tokens.at(i - 1).type == Token::Type::Op && tokens.at(i - 1).text == QLatin1String("]")));
        if (!qualified || ref.type != Token::Type::Ref || external) {
            continue;
        }
        const SourceSheet *source = nullptr;
        for (const SourceSheet &candidate : ctx.sourceSheets()) {
            if (candidate.name.compare(sheet.text, Qt::CaseInsensitive) == 0) {
                source = &candidate;
            }
        }
        if (source == nullptr) {
            continue;
        }
        const DestSheet *dest = ctx.destForSource(source->part);
        const ParseResult parsed = parseFormula(ref.text);
        QString moved = QStringLiteral("#REF!");
        if (dest != nullptr && dest->patch != nullptr && parsed.root && parsed.root->kind == Node::Kind::Ref) {
            RangeRef range = parsed.root->ref;
            if (const auto mapped = mapSourceRange(dest->patch->source.steps, range.range)) {
                if (*mapped == range.range && dest->name == sheet.text) {
                    ++i; // nothing moved: the author's spelling stays, byte for byte
                    continue;
                }
                range.range = *mapped;
                range.sheet = dest->name;
                moved = rangeRefText(range);
            }
        }
        const qsizetype end = ref.pos + ref.text.size();
        if (moved != formula.mid(sheet.pos, end - sheet.pos)) {
            out += QStringView(formula).mid(copied, sheet.pos - copied);
            out += moved;
            copied = end;
        }
        ++i;
    }
    out += QStringView(formula).mid(copied);
    return out;
}

// Every <c:f> (and c15:f) of a chart part through movedReference; the
// bytes are untouched when nothing moved.
QByteArray movedChartBytes(const Context &ctx, const QByteArray &xml)
{
    static const QRegularExpression kFormula(QStringLiteral("<((?:[\\w.-]+:)?f)>([^<]*)</\\1>"));
    const QString text = QString::fromUtf8(xml);
    QString out;
    qsizetype copied = 0;
    bool changed = false;
    auto it = kFormula.globalMatch(text);
    while (it.hasNext()) {
        const QRegularExpressionMatch match = it.next();
        const QString formula = decoded(match.captured(2));
        const QString moved = movedReference(ctx, formula);
        if (moved == formula) {
            continue;
        }
        out += QStringView(text).mid(copied, match.capturedStart(2) - copied);
        out += encoded(moved);
        copied = match.capturedEnd(2);
        changed = true;
    }
    if (!changed) {
        return xml;
    }
    out += QStringView(text).mid(copied);
    return out.toUtf8();
}

} // namespace

QByteArray movedChart(const Context &ctx, const QByteArray &xml)
{
    return movedChartBytes(ctx, xml);
}

namespace {

constexpr const char *kMainNs = "http://schemas.openxmlformats.org/spreadsheetml/2006/main";
constexpr const char *kRelNs = "http://schemas.openxmlformats.org/officeDocument/2006/relationships";
constexpr const char *kDrawingNs = "http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing";

QString preparedDrawing(const Context &ctx, const DestSheet &dest)
{
    const auto sheet = parse(ctx.part(dest.part));
    const auto *drawing = sheet ? sheet->child(QString::fromLatin1(kMainNs), u"drawing") : nullptr;
    if (!drawing) return {};
    const QString id = drawing->attribute(QString::fromLatin1(kRelNs), u"id");
    const auto relationships = parse(ctx.part(relsPathFor(dest.part)));
    if (!relationships) return {};
    for (const auto *rel : relationships->elements()) {
        if (rel->attr(u"Id") == id && rel->attr(u"Type").endsWith(QLatin1String("/drawing"))
            && rel->attr(u"TargetMode") != QLatin1String("External"))
            return Ooxml::Package::resolveTarget(dest.part, rel->attr(u"Target"));
    }
    return {};
}

struct ChartFrame {
    Ooxml::XmlElement *data = nullptr;
    Ooxml::XmlElement *reference = nullptr;
};

// AGENT-CONTRACT: readChartSheet and this writer both choose the first chart
// reference. Other objects (including secondary chart frames) stay intact.
ChartFrame primaryChartFrame(Ooxml::XmlElement &element)
{
    if (element.is(QString::fromUtf16(Ooxml::Ns::A), u"graphicData")) {
        for (auto &child : element.children) {
            if (!child.element || child.element->name != u"chart") continue;
            if (child.element->ns != QString::fromUtf16(Ooxml::Ns::C) && child.element->ns != Chart::Ex::ns()) continue;
            if (!child.element->attribute(QString::fromUtf16(Ooxml::Ns::R), u"id").isEmpty()) return {&element, child.element.get()};
        }
    }
    for (auto &child : element.children) {
        if (!child.element) continue;
        const auto found = primaryChartFrame(*child.element);
        if (found.reference) return found;
    }
    return {};
}

// A chart sheet made here (Move Chart ▸ New sheet): the chart part, a drawing
// with one absolute anchor holding it as Excel's chart sheets do, and the
// chartsheet part naming the drawing. Returns the chartsheet part, or empty.
QString makeChartSheet(Context &ctx, const DestSheet &dest, const QByteArray &chartXml, const DrawingInfo &info, QString *error)
{
    const auto tree = Ooxml::parseXml(chartXml);
    if (!tree) { if (error) *error = QObject::tr("The chart sheet's chart cannot be read."); return {}; }
    const bool extended = tree && Chart::Ex::isChart(*tree);
    QString drawing = preparedDrawing(ctx, dest);
    const bool reuse = !drawing.isEmpty();
    const auto existing = reuse ? parse(ctx.part(drawing)) : Ooxml::XmlElementPtr{};
    if (reuse && !existing) {
        if (error) *error = QObject::tr("The chart sheet's prepared drawing cannot be read.");
        return {};
    }
    QSet<int> usedIds;
    const auto collect = [&](auto &&self, const Ooxml::XmlElement &element) -> void {
        if (element.name == u"cNvPr") usedIds.insert(element.attr(u"id").toInt());
        for (const auto &child : element.children) if (child.element) self(self, *child.element);
    };
    if (existing) collect(collect, *existing);
    int objectId = 2;
    while (usedIds.contains(objectId)) ++objectId;
    const QString chart = ctx.addNewPart(QStringLiteral("xl/charts/chart"), QStringLiteral(".xml"), chartXml,
                                         extended ? QStringLiteral("application/vnd.ms-office.chartex+xml") : QStringLiteral("application/vnd.openxmlformats-officedocument.drawingml.chart+xml"));
    if (!reuse) drawing = ctx.addNewPart(QStringLiteral("xl/drawings/drawing"), QStringLiteral(".xml"), QByteArray(),
                                       QStringLiteral("application/vnd.openxmlformats-officedocument.drawing+xml"));
    if (!carryChartAssets(ctx, chart, dest.patch ? dest.patch->chartSheetSourcePart : QString(), true, error)) return {};
    const QString chartRid = ctx.addRelationship(drawing, extended ? QStringLiteral("http://schemas.microsoft.com/office/2014/relationships/chartEx") : QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/chart"), chart);
    // 9334500 × 6076950 EMU: the size Excel gives a chart sheet's frame.
    QByteArray drawingXml = QByteArrayLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
                                                    "<xdr:wsDr xmlns:xdr=\"http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing\""
                                                    " xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\">"
                                                    "<xdr:absoluteAnchor><xdr:pos x=\"0\" y=\"0\"/><xdr:ext cx=\"9334500\" cy=\"6076950\"/>"
                                                    "<xdr:graphicFrame macro=\"\"><xdr:nvGraphicFramePr>")
        + drawingInfoXml(objectId, QStringLiteral("Chart 1"), info)
        + QByteArrayLiteral("<xdr:cNvGraphicFramePr/></xdr:nvGraphicFramePr><xdr:xfrm><a:off x=\"0\" y=\"0\"/>"
                                                    "<a:ext cx=\"0\" cy=\"0\"/></xdr:xfrm><a:graphic>"
                                                    "<a:graphicData uri=\"http://schemas.openxmlformats.org/drawingml/2006/chart\">"
                                                    "<c:chart xmlns:c=\"http://schemas.openxmlformats.org/drawingml/2006/chart\""
                                                    " xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" r:id=\"")
        + chartRid.toUtf8()
        + QByteArrayLiteral("\"/></a:graphicData></a:graphic></xdr:graphicFrame><xdr:clientData/></xdr:absoluteAnchor></xdr:wsDr>");
    if (extended) {
        drawingXml.replace("http://schemas.openxmlformats.org/drawingml/2006/chart", Chart::Ex::ns().toUtf8());
        drawingXml.replace("c:chart", "cx:chart").replace("xmlns:c=", "xmlns:cx=");
        // The anchor may be transplanted into a prepared drawing. Put the
        // compatibility declaration on it so it travels with the native chart.
        drawingXml.replace("<xdr:absoluteAnchor>", QByteArray("<xdr:absoluteAnchor xmlns:mc=\"http://schemas.openxmlformats.org/markup-compatibility/2006\" xmlns:cx=\"")
            + Chart::Ex::ns().toUtf8() + QByteArray("\" mc:Ignorable=\"cx\">"));
    }
    if (existing) {
        const auto generated = parse(drawingXml);
        const auto *anchor = generated ? generated->child(QString::fromLatin1(kDrawingNs), u"absoluteAnchor") : nullptr;
        if (!anchor) {
            if (error) *error = QObject::tr("The chart sheet's chart frame cannot be written.");
            return {};
        }
        // Retain every authored picture/shape and its relationship IDs.
        // The chart is the background; existing objects keep their z-order.
        existing->children.prepend({anchor->clone(), {}});
        ctx.setPart(drawing, Ooxml::serializeDocument(*existing));
    } else ctx.replaceCopied(drawing, drawingXml);
    const QString sheet = ctx.addNewPart(QStringLiteral("xl/chartsheets/sheet"), QStringLiteral(".xml"), QByteArray(),
                                         QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.chartsheet+xml"));
    const QString drawingRid = ctx.addRelationship(sheet, QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/drawing"), drawing);
    ctx.replaceCopied(sheet, QByteArrayLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<chartsheet xmlns=\"")
                                 + kMainNs + QByteArrayLiteral("\" xmlns:r=\"") + kRelNs
                                 + QByteArrayLiteral("\"><sheetViews><sheetView workbookViewId=\"0\" zoomToFit=\"1\"/></sheetViews>"
                                                     "<pageMargins left=\"0.7\" right=\"0.7\" top=\"0.75\" bottom=\"0.75\" header=\"0.3\" footer=\"0.3\"/>"
                                                     "<drawing r:id=\"")
                                 + drawingRid.toUtf8() + QByteArrayLiteral("\"/></chartsheet>"));
    return sheet;
}

} // namespace

bool carryChartSheets(Context &ctx, QList<ChartSheetSwap> *swaps, QString *error)
{
    for (const DestSheet &dest : ctx.destSheets()) {
        if (dest.patch == nullptr || !dest.patch->chartSheet) {
            continue;
        }
        const QString source = dest.patch->source.part;
        if (source.isEmpty() || !ctx.source().contains(source)) {
            // M105 (D-122): a chart sheet made here has its chart's bytes.
            if (dest.patch->chartSheetNew && !dest.patch->chartSheetPartXml.isEmpty()) {
                QString failure;
                const QString made = makeChartSheet(ctx, dest, dest.patch->chartSheetPartXml, dest.patch->chartSheetInfo, &failure);
                if (!made.isEmpty()) {
                    swaps->append({dest.part, made, dest.relId});
                    continue;
                }
                if (error) *error = failure.isEmpty() ? QObject::tr("The new chart sheet could not be written.") : failure;
                return false;
            }
            ctx.warn(QObject::tr("The chart sheet “%1” could not be kept: it was saved as an empty sheet.")
                         .arg(dest.name));
            continue;
        }
        const QString copied = ctx.copyPart(source);
        for (const QString &drawing : sourceTargets(ctx.source(), source, QStringLiteral("drawing"))) {
            const QString destDrawing = ctx.copyPart(drawing);
            const auto drawingTree = Ooxml::parseXml(ctx.copiedData(destDrawing));
            const auto frame = drawingTree ? primaryChartFrame(*drawingTree) : ChartFrame{};
            const QString primary = frame.reference ? ctx.relatedPart(destDrawing, frame.reference->attribute(QString::fromUtf16(Ooxml::Ns::R), u"id")) : QString();
            bool drawingChanged = false;
            if (drawingTree && dest.patch->chartSheetInfo.edited) {
                applyObjectDrawingInfo(*drawingTree, dest.patch->chartSheetInfo);
                drawingChanged = true;
            }
            for (const QString &chart : sourceTargets(ctx.source(), drawing, QStringLiteral("chart")) + sourceTargets(ctx.source(), drawing, QStringLiteral("chartEx"))) {
                const QString destChart = ctx.copyPart(chart);
                const QByteArray data = ctx.copiedData(destChart);
                const QByteArray moved = destChart == primary && !dest.patch->chartSheetPartXml.isEmpty()
                    ? dest.patch->chartSheetPartXml : movedChart(ctx, data);
                if (moved == data) continue;
                const auto before = Ooxml::parseXml(data), after = Ooxml::parseXml(moved);
                if (before && after && before->ns != after->ns && destChart == primary && frame.reference) {
                    // Change Chart Type across vocabularies keeps the original
                    // frame, geometry and every other drawing object. The old
                    // part/relationship remains valid but is no longer displayed.
                    const bool extended = Chart::Ex::isChart(*after);
                    const QString replacement = ctx.addNewPart(QStringLiteral("xl/charts/chart"), QStringLiteral(".xml"), moved,
                        extended ? QStringLiteral("application/vnd.ms-office.chartex+xml") : QStringLiteral("application/vnd.openxmlformats-officedocument.drawingml.chart+xml"));
                    if (!carryChartAssets(ctx, replacement, chart, true, error)) return false;
                    const QString id = ctx.addRelationship(destDrawing,
                        extended ? QStringLiteral("http://schemas.microsoft.com/office/2014/relationships/chartEx") : QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/chart"), replacement);
                    frame.reference->ns = after->ns;
                    frame.reference->setAttribute(QString::fromUtf16(Ooxml::Ns::R), QStringLiteral("id"), id);
                    frame.data->setAttribute({}, QStringLiteral("uri"), after->ns);
                    if (extended) frame.data->setAttribute(QString::fromUtf16(Ooxml::Ns::MC), QStringLiteral("Ignorable"), QStringLiteral("{%1}").arg(Chart::Ex::ns()));
                    drawingChanged = true;
                } else {
                    ctx.replaceCopied(destChart, moved);
                }
            }
            if (drawingChanged) ctx.replaceCopied(destDrawing, Ooxml::serializeDocument(*drawingTree));
        }
        swaps->append({dest.part, copied, dest.relId});
    }
    return true;
}

bool finishChartSheets(QHash<QString, QByteArray> *parts, const QList<ChartSheetSwap> &swaps, QString *error)
{
    if (swaps.isEmpty()) {
        return true;
    }
    const QString workbook = QStringLiteral("xl/workbook.xml");
    const QString relsPath = relsPathFor(workbook);
    QByteArray rels = parts->value(relsPath);
    QByteArray types = parts->value(QStringLiteral("[Content_Types].xml"));
    for (const ChartSheetSwap &swap : swaps) {
        bool found = false;
        rels = editStartTags(rels, QStringLiteral("Relationship"), [&swap, &found, &workbook](const QString &tag) {
            if (tagAttribute(tag, QStringLiteral("Id")) != swap.relId) {
                return tag;
            }
            found = true;
            const QString typed = withTagAttribute(
                tag, QStringLiteral("Type"),
                QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/chartsheet"));
            return withTagAttribute(typed, QStringLiteral("Target"), Ooxml::relativeTargetFor(workbook, swap.chartSheet));
        });
        if (!found) {
            if (error != nullptr) {
                *error = QStringLiteral("carry: no workbook relationship %1 for a chart sheet").arg(swap.relId);
            }
            return false;
        }
        parts->remove(swap.placeholder);
        parts->remove(relsPathFor(swap.placeholder));
        const QRegularExpression override(QStringLiteral("<Override\\b[^>]*PartName=\"/%1\"[^>]*/>")
                                              .arg(QRegularExpression::escape(swap.placeholder)));
        types = QString::fromUtf8(types).remove(override).toUtf8();
    }
    parts->insert(relsPath, rels);
    parts->insert(QStringLiteral("[Content_Types].xml"), types);
    return true;
}

} // namespace QindaOffice::Calc::IO::Carry
