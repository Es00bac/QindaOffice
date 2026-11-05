// SPDX-License-Identifier: GPL-3.0-or-later
#include "xlsx_write_charts.h"
#include "xlsx_drawing_anchor.h"
#include "ooxml_namespaces.h"
#include "chart_ex.h"
#include "xlsx_drawing_info.h"

#include <QXmlStreamWriter>

namespace QindaOffice::Calc::IO {

namespace {

// Axis ids are arbitrary integers shared between the plot-type element and
// its axes; two are enough for every kind here.
constexpr qint64 kCatAxId = 100000001;
constexpr qint64 kValAxId = 100000002;

void writeAxisIds(QXmlStreamWriter &writer)
{
    writer.writeEmptyElement(QStringLiteral("c:axId"));
    writer.writeAttribute(QStringLiteral("val"), QString::number(kCatAxId));
    writer.writeEmptyElement(QStringLiteral("c:axId"));
    writer.writeAttribute(QStringLiteral("val"), QString::number(kValAxId));
}

void writeAxes(QXmlStreamWriter &writer, bool scatter)
{
    // catAx for category kinds, a second valAx for scatter (both numeric).
    writer.writeStartElement(scatter ? QStringLiteral("c:valAx") : QStringLiteral("c:catAx"));
    writer.writeEmptyElement(QStringLiteral("c:axId"));
    writer.writeAttribute(QStringLiteral("val"), QString::number(kCatAxId));
    writer.writeStartElement(QStringLiteral("c:scaling"));
    writer.writeEmptyElement(QStringLiteral("c:orientation"));
    writer.writeAttribute(QStringLiteral("val"), QStringLiteral("minMax"));
    writer.writeEndElement(); // scaling
    writer.writeEmptyElement(QStringLiteral("c:delete"));
    writer.writeAttribute(QStringLiteral("val"), QStringLiteral("0"));
    writer.writeEmptyElement(QStringLiteral("c:axPos"));
    writer.writeAttribute(QStringLiteral("val"), QStringLiteral("b"));
    writer.writeEmptyElement(QStringLiteral("c:crossAx"));
    writer.writeAttribute(QStringLiteral("val"), QString::number(kValAxId));
    writer.writeEndElement(); // catAx/valAx

    writer.writeStartElement(QStringLiteral("c:valAx"));
    writer.writeEmptyElement(QStringLiteral("c:axId"));
    writer.writeAttribute(QStringLiteral("val"), QString::number(kValAxId));
    writer.writeStartElement(QStringLiteral("c:scaling"));
    writer.writeEmptyElement(QStringLiteral("c:orientation"));
    writer.writeAttribute(QStringLiteral("val"), QStringLiteral("minMax"));
    writer.writeEndElement(); // scaling
    writer.writeEmptyElement(QStringLiteral("c:delete"));
    writer.writeAttribute(QStringLiteral("val"), QStringLiteral("0"));
    writer.writeEmptyElement(QStringLiteral("c:axPos"));
    writer.writeAttribute(QStringLiteral("val"), QStringLiteral("l"));
    writer.writeEmptyElement(QStringLiteral("c:majorGridlines"));
    writer.writeEmptyElement(QStringLiteral("c:crossAx"));
    writer.writeAttribute(QStringLiteral("val"), QString::number(kCatAxId));
    writer.writeEndElement(); // valAx
}

void writeSeries(QXmlStreamWriter &writer, const ChartSpec &spec)
{
    const bool scatter = spec.kind == ChartSpec::Kind::Scatter;
    for (int i = 0; i < spec.series.size(); ++i) {
        const ChartSeriesSpec &ser = spec.series.at(i);
        writer.writeStartElement(QStringLiteral("c:ser"));
        writer.writeEmptyElement(QStringLiteral("c:idx"));
        writer.writeAttribute(QStringLiteral("val"), QString::number(i));
        writer.writeEmptyElement(QStringLiteral("c:order"));
        writer.writeAttribute(QStringLiteral("val"), QString::number(i));
        if (!ser.name.isEmpty()) {
            writer.writeStartElement(QStringLiteral("c:tx"));
            writer.writeTextElement(QStringLiteral("c:v"), ser.name);
            writer.writeEndElement(); // tx
        }
        if (!ser.catRange.isEmpty()) {
            writer.writeStartElement(scatter ? QStringLiteral("c:xVal") : QStringLiteral("c:cat"));
            writer.writeStartElement(QStringLiteral("c:strRef"));
            writer.writeTextElement(QStringLiteral("c:f"), ser.catRange);
            writer.writeEndElement(); // strRef
            writer.writeEndElement(); // cat/xVal
        }
        writer.writeStartElement(scatter ? QStringLiteral("c:yVal") : QStringLiteral("c:val"));
        writer.writeStartElement(QStringLiteral("c:numRef"));
        writer.writeTextElement(QStringLiteral("c:f"), ser.valRange);
        writer.writeEndElement(); // numRef
        writer.writeEndElement(); // val/yVal
        writer.writeEndElement(); // ser
    }
}

} // namespace

QByteArray chartPartXml(const ChartSpec &spec)
{
    QByteArray xml;
    QXmlStreamWriter writer(&xml);
    writer.writeStartDocument();
    writer.writeStartElement(QStringLiteral("c:chartSpace"));
    writer.writeNamespace(QStringLiteral("http://schemas.openxmlformats.org/drawingml/2006/chart"), QStringLiteral("c"));
    writer.writeNamespace(QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships"), QStringLiteral("r"));
    // AGENT-GUARD: the rich-text title uses a: elements — declare the
    // prefix or the part is namespace-invalid and every reader errors out
    // at the title (QXmlStreamReader stops with "prefix not declared").
    writer.writeNamespace(QStringLiteral("http://schemas.openxmlformats.org/drawingml/2006/main"), QStringLiteral("a"));
    writer.writeStartElement(QStringLiteral("c:chart"));
    if (!spec.title.isEmpty()) {
        writer.writeStartElement(QStringLiteral("c:title"));
        writer.writeStartElement(QStringLiteral("c:tx"));
        writer.writeStartElement(QStringLiteral("c:rich"));
        writer.writeEmptyElement(QStringLiteral("a:bodyPr"));
        writer.writeStartElement(QStringLiteral("a:p"));
        writer.writeStartElement(QStringLiteral("a:r"));
        writer.writeTextElement(QStringLiteral("a:t"), spec.title);
        writer.writeEndElement(); // a:r
        writer.writeEndElement(); // a:p
        writer.writeEndElement(); // c:rich
        writer.writeEndElement(); // c:tx
        writer.writeEndElement(); // c:title
    }
    writer.writeStartElement(QStringLiteral("c:plotArea"));
    switch (spec.kind) {
    case ChartSpec::Kind::Bar:
    case ChartSpec::Kind::StackedBar:
        writer.writeStartElement(QStringLiteral("c:barChart"));
        writer.writeEmptyElement(QStringLiteral("c:barDir"));
        writer.writeAttribute(QStringLiteral("val"), QStringLiteral("col"));
        writer.writeEmptyElement(QStringLiteral("c:grouping"));
        writer.writeAttribute(QStringLiteral("val"), spec.kind == ChartSpec::Kind::StackedBar
                                           ? QStringLiteral("stacked")
                                           : QStringLiteral("clustered"));
        writeSeries(writer, spec);
        writeAxisIds(writer);
        writer.writeEndElement(); // c:barChart
        break;
    case ChartSpec::Kind::Line:
        writer.writeStartElement(QStringLiteral("c:lineChart"));
        writer.writeEmptyElement(QStringLiteral("c:grouping"));
        writer.writeAttribute(QStringLiteral("val"), QStringLiteral("standard"));
        writeSeries(writer, spec);
        writeAxisIds(writer);
        writer.writeEndElement(); // c:lineChart
        break;
    case ChartSpec::Kind::Area:
        writer.writeStartElement(QStringLiteral("c:areaChart"));
        writer.writeEmptyElement(QStringLiteral("c:grouping"));
        writer.writeAttribute(QStringLiteral("val"), QStringLiteral("standard"));
        writeSeries(writer, spec);
        writeAxisIds(writer);
        writer.writeEndElement(); // c:areaChart
        break;
    case ChartSpec::Kind::Pie:
        writer.writeStartElement(QStringLiteral("c:pieChart"));
        writer.writeEmptyElement(QStringLiteral("c:varyColors"));
        writer.writeAttribute(QStringLiteral("val"), QStringLiteral("1"));
        writeSeries(writer, spec);
        writer.writeEmptyElement(QStringLiteral("c:firstSliceAng"));
        writer.writeAttribute(QStringLiteral("val"), QStringLiteral("0"));
        writer.writeEndElement(); // c:pieChart
        break;
    case ChartSpec::Kind::Scatter:
        writer.writeStartElement(QStringLiteral("c:scatterChart"));
        writer.writeEmptyElement(QStringLiteral("c:scatterStyle"));
        writer.writeAttribute(QStringLiteral("val"), QStringLiteral("marker"));
        writeSeries(writer, spec);
        writeAxisIds(writer);
        writer.writeEndElement(); // c:scatterChart
        break;
    }
    if (spec.kind != ChartSpec::Kind::Pie) {
        writeAxes(writer, spec.kind == ChartSpec::Kind::Scatter);
    }
    writer.writeEndElement(); // c:plotArea
    writer.writeEndElement(); // c:chart
    writer.writeEndElement(); // c:chartSpace
    writer.writeEndDocument();
    return xml;
}

QByteArray graphicFrameAnchorXml(const QString &rid, quint32 cNvPrId, const DrawingAnchor &anchor, const QRectF &frame, bool extended)
{
    const QString xdr = QStringLiteral("http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing");
    const QString a = QString::fromUtf16(Ooxml::Ns::A), r = QString::fromUtf16(Ooxml::Ns::R);
    auto xml = drawingAnchorShell(anchor, frame);
    if (extended) xml->setAttribute(QStringLiteral("http://schemas.openxmlformats.org/markup-compatibility/2006"),
                                   QStringLiteral("Ignorable"), u'{' + Chart::Ex::ns() + u'}');
    auto graphicFrame = std::make_shared<Ooxml::XmlElement>(xdr, QStringLiteral("graphicFrame"));
    graphicFrame->setAttribute({}, QStringLiteral("macro"), {});
    auto &nv = graphicFrame->appendElement(xdr, QStringLiteral("nvGraphicFramePr"));
    auto &props = nv.appendElement(xdr, QStringLiteral("cNvPr"));
    props.setAttribute({}, QStringLiteral("id"), QString::number(cNvPrId));
    props.setAttribute({}, QStringLiteral("name"), QStringLiteral("Chart %1").arg(cNvPrId));
    applyDrawingInfo(props, anchor.info);
    if (anchor.hidden) props.setAttribute({}, QStringLiteral("hidden"), QStringLiteral("1"));
    nv.appendElement(xdr, QStringLiteral("cNvGraphicFramePr")).appendElement(a, QStringLiteral("graphicFrameLocks"))
        .setAttribute({}, QStringLiteral("noChangeAspect"), anchor.lockAspect ? QStringLiteral("1") : QStringLiteral("0"));
    auto &transform = graphicFrame->appendElement(xdr, QStringLiteral("xfrm"));
    transform.appendElement(a, QStringLiteral("off")).setAttribute({}, QStringLiteral("x"), QStringLiteral("0")).setAttribute({}, QStringLiteral("y"), QStringLiteral("0"));
    transform.appendElement(a, QStringLiteral("ext")).setAttribute({}, QStringLiteral("cx"), QStringLiteral("0")).setAttribute({}, QStringLiteral("cy"), QStringLiteral("0"));
    const QString chartNs = extended ? Chart::Ex::ns() : QString::fromUtf16(Ooxml::Ns::C);
    auto &data = graphicFrame->appendElement(a, QStringLiteral("graphic")).appendElement(a, QStringLiteral("graphicData"));
    data.setAttribute({}, QStringLiteral("uri"), chartNs);
    data.appendElement(chartNs, QStringLiteral("chart")).setAttribute(r, QStringLiteral("id"), rid);
    xml->insertElementBefore(graphicFrame, {u"clientData"});
    return Ooxml::serializeFragment(*xml).toUtf8();
}

QByteArray graphicFrameAnchorXml(const QString &rid, quint32 cNvPrId,
                                 int fromCol, int fromRow, int toCol, int toRow,
                                 int fromColOff, int fromRowOff, int toColOff, int toRowOff, const DrawingInfo &info, bool extended)
{
    DrawingAnchor anchor;
    anchor.lockAspect = false;
    anchor.placement = DrawingAnchor::Placement::MoveAndSize;
    anchor.anchorCol = fromCol; anchor.anchorRow = fromRow;
    anchor.endCol = toCol; anchor.endRow = toRow;
    anchor.offsetX = fromColOff / 9525.0; anchor.offsetY = fromRowOff / 9525.0;
    anchor.endOffsetX = toColOff / 9525.0; anchor.endOffsetY = toRowOff / 9525.0;
    anchor.info = info;
    return graphicFrameAnchorXml(rid, cNvPrId, anchor, {}, extended);
}

} // namespace QindaOffice::Calc::IO
