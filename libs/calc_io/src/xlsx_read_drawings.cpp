// SPDX-License-Identifier: GPL-3.0-or-later
// Direct package reader for a sheet's drawing (xlsx_read_xml.h): one walk
// over the anchors yields both floating objects the engine models — charts
// (QXlsx's chart support is write-only, so chart XML is parsed here: plot
// type and grouping, title, per-series tx/cat/val references) and pictures
// (the blip's media bytes, kept in the format the file used). Producers may
// put either on any path (the sample uses xl/drawings/charts/), so parts are
// always resolved through the rels, never by convention.

#include "xlsx_read_xml.h"
#include "xlsx_selectors.h"

#include "xlsx_parts.h"
#include "xlsx_drawing_info.h"
#include "xlsx_picture.h"
#include "xlsx_shapes.h"
#include "xlsx_chart_anchor.h"
#include <algorithm>

#include "chart_data.h"
#include "chart_xml.h"
#include "chart_ex.h"
#include "workbook.h"

#include <QSharedPointer>
#include <QSize>
#include <QXmlStreamReader>

#include <xlsxzipreader_p.h>

namespace QindaOffice::Calc::IO {

namespace {

QString relsPathFor(const QString &part)
{
    const int slash = part.lastIndexOf(QLatin1Char('/'));
    return part.left(slash) + QStringLiteral("/_rels") + part.mid(slash)
        + QStringLiteral(".rels");
}

// The first text inside c:title (rich runs concatenated).
QString readChartTitle(QXmlStreamReader &reader)
{
    QString title;
    while (!reader.atEnd()) {
        const auto token = reader.readNext();
        if (token == QXmlStreamReader::StartElement && reader.name() == QLatin1String("t")) {
            title += reader.readElementText();
        } else if (token == QXmlStreamReader::EndElement && reader.name() == QLatin1String("title")) {
            break;
        }
    }
    return title;
}

// One <c:ser>: series name (c:tx plain or strRef), category and value refs
// (scatter spells them xVal/yVal).
ChartSeriesSpec readChartSeries(QXmlStreamReader &reader)
{
    ChartSeriesSpec series;
    QString nameRef;
    enum class Section { None, Tx, Cat, Val } section = Section::None;
    while (!reader.atEnd()) {
        const auto token = reader.readNext();
        if (token == QXmlStreamReader::StartElement) {
            const QStringView name = reader.name();
            if (name == QLatin1String("tx")) {
                section = Section::Tx;
            } else if (name == QLatin1String("cat") || name == QLatin1String("xVal")) {
                section = Section::Cat;
            } else if (name == QLatin1String("val") || name == QLatin1String("yVal")) {
                section = Section::Val;
            } else if (name == QLatin1String("v")) {
                if (section == Section::Tx && series.name.isEmpty()) {
                    series.name = reader.readElementText();
                } else {
                    reader.skipCurrentElement();
                }
            } else if (name == QLatin1String("f")) {
                const QString ref = reader.readElementText();
                if (section == Section::Tx) {
                    nameRef = ref;
                } else if (section == Section::Cat && series.catRange.isEmpty()) {
                    series.catRange = ref;
                } else if (section == Section::Val && series.valRange.isEmpty()) {
                    series.valRange = ref;
                }
            }
            continue;
        }
        if (token == QXmlStreamReader::EndElement) {
            if (reader.name() == QLatin1String("ser")) {
                break;
            }
            if (reader.name() == QLatin1String("tx") || reader.name() == QLatin1String("cat")
                || reader.name() == QLatin1String("val") || reader.name() == QLatin1String("xVal")
                || reader.name() == QLatin1String("yVal")) {
                section = Section::None;
            }
        }
    }
    if (series.name.isEmpty()) {
        series.name = nameRef;
    }
    return series;
}

// One chart part: kind (first plot type; mixed charts read as their first —
// documented), grouping, title, series.
void readChartPart(const QByteArray &xml, ChartSpec *spec)
{
    QXmlStreamReader reader(xml);
    bool inPlotArea = false;
    while (!reader.atEnd()) {
        const auto token = reader.readNext();
        if (token != QXmlStreamReader::StartElement) {
            if (token == QXmlStreamReader::EndElement && reader.name() == QLatin1String("plotArea")) {
                inPlotArea = false;
            }
            continue;
        }
        const QStringView name = reader.name();
        if (name == QLatin1String("pivotSource") && !inPlotArea) { // a PivotChart (M74)
            while (reader.readNextStartElement()) {
                if (reader.name() == QLatin1String("name")) {
                    spec->pivotSource = reader.readElementText();
                } else {
                    reader.skipCurrentElement();
                }
            }
            continue;
        }
        if (name == QLatin1String("title")) {
            spec->title = readChartTitle(reader);
            continue;
        }
        if (name == QLatin1String("plotArea")) {
            inPlotArea = true;
            continue;
        }
        if (!inPlotArea) {
            continue;
        }
        if (name == QLatin1String("barChart")) {
            spec->kind = ChartSpec::Kind::Bar; // grouping below may upgrade
        } else if (name == QLatin1String("lineChart")) {
            spec->kind = ChartSpec::Kind::Line;
        } else if (name == QLatin1String("areaChart")) {
            spec->kind = ChartSpec::Kind::Area;
        } else if (name == QLatin1String("pieChart")) {
            spec->kind = ChartSpec::Kind::Pie;
        } else if (name == QLatin1String("scatterChart")) {
            spec->kind = ChartSpec::Kind::Scatter;
        } else if (name == QLatin1String("grouping")
                   && reader.attributes().value(QLatin1String("val")) == QLatin1String("stacked")
                   && spec->kind == ChartSpec::Kind::Bar) {
            spec->kind = ChartSpec::Kind::StackedBar;
        } else if (name == QLatin1String("ser")) {
            spec->series.append(readChartSeries(reader));
        }
    }
}

} // namespace

void readSheetDrawings(const QString &packagePath, Workbook *wb, qint32 sheetIndex)
{
    QXlsx::ZipReader zip(packagePath);
    if (!zip.exists()) {
        return;
    }
    const QVector<QString> parts = sheetPartMap(zip);
    if (sheetIndex < 0 || sheetIndex >= parts.size() || parts.at(sheetIndex).isEmpty()) {
        return;
    }
    const QString sheetPart = parts.at(sheetIndex);
    const int slash = sheetPart.lastIndexOf(QLatin1Char('/'));
    const QString ownerDir = sheetPart.left(slash);
    const QHash<QString, QPair<QString, QString>> sheetRels = readRels(zip, relsPathFor(sheetPart));
    QString drawingPart;
    for (auto it = sheetRels.constBegin(); it != sheetRels.constEnd(); ++it) {
        if (it.value().first.endsWith(QLatin1String("/drawing"))) {
            drawingPart = resolveTarget(ownerDir, it.value().second);
            break;
        }
    }
    if (drawingPart.isEmpty()) {
        return;
    }
    const QByteArray drawingXml = zip.fileData(drawingPart);
    if (drawingXml.isEmpty()) {
        return;
    }
    const QString drawingDir = drawingPart.left(drawingPart.lastIndexOf(QLatin1Char('/')));
    const QHash<QString, QPair<QString, QString>> drawingRels =
        readRels(zip, relsPathFor(drawingPart));
    const Sheet &sheet = wb->sheetAt(sheetIndex);
    const auto drawingTree = Ooxml::parseXml(drawingXml);
    const auto drawingElements = drawingTree ? drawingTree->elements() : QList<const Ooxml::XmlElement *>{};

    // Each source root child remains one carry identity. ChartEx MC choices
    // are editable as one chart; group members and fallback pictures stay opaque.
    QList<qint32> modelled;
    std::shared_ptr<const Ooxml::Package> shapePackage;
    for (int i = 0; i < drawingElements.size(); ++i) {
        const auto &anchor = *drawingElements[i];
        const QString xdr = QStringLiteral("http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing");
        if (!anchor.child(xdr, u"sp") && !anchor.child(xdr, u"cxnSp")) continue;
        if (!shapePackage) shapePackage = Ooxml::Package::load(packagePath);
        ShapeSpec shape;
        if (!shapePackage || !readShapeAnchor(anchor, sheet, *shapePackage, drawingPart, &shape)) continue;
        shape.sheet = sheetIndex; shape.sourceSheet = sheetPart; shape.sourceObject = i;
        wb->shapes.append(shape); modelled.append(i);
    }
    for (int i = 0; i < drawingElements.size(); ++i) {
        if (findChartAnchor(*drawingElements.at(i)) || findSelectorAnchor(*drawingElements.at(i))) continue; // native ChartEx wins over its fallback picture
        ImageSpec image;
        const QString rid = readPictureAnchor(*drawingElements.at(i), sheet, &image);
        if (rid.isEmpty()) continue;
        const QString mediaPart = resolveTarget(drawingDir, drawingRels.value(rid).second);
        const QByteArray bytes = zip.fileData(mediaPart);
        if (bytes.isEmpty()) continue; // leave dangling/unsupported pictures in the carry path
        image.bytes = QSharedPointer<const QByteArray>::create(bytes);
        const int dot = mediaPart.lastIndexOf(QLatin1Char('.'));
        if (dot > 0) image.format = mediaPart.mid(dot + 1).toLower();
        image.sheet = sheetIndex;
        image.sourceSheet = sheetPart; image.sourceObject = i;
        wb->images.append(image); modelled.append(i);
    }
    for (int topIndex = 0; topIndex < drawingElements.size(); ++topIndex) {
        ChartSpec spec;
        const QString chartRid = readChartAnchor(*drawingElements.at(topIndex), sheet, &spec);
        if (chartRid.isEmpty()) continue;
        const auto relation = drawingRels.value(chartRid);
        if (!relation.first.endsWith(QLatin1String("/chart")) && !relation.first.endsWith(QLatin1String("/chartEx"))) continue;
        const QString chartPart = resolveTarget(drawingDir, relation.second);
        const QByteArray chartXml = zip.fileData(chartPart);
        if (chartXml.isEmpty()) continue;
        spec.sheet = sheetIndex;
        spec.sourceSheet = sheetPart;
        spec.sourceObject = topIndex;
        readChartPart(chartXml, &spec);
        // M105 (D-122): the chart as DrawingML. The tree is what is drawn and
        // edited; the part, its anchor and the parts it names are carried
        // from the source while the chart is not changed.
        if (const Ooxml::XmlElementPtr tree = Ooxml::parseXml(chartXml); tree && (Chart::Xml::plotAreaOf(*tree) != nullptr || Chart::Ex::isChart(*tree))) {
            ChartPart part;
            part.tree = tree;
            part.sourcePart = chartPart;
            part.sourceSheet = sheetPart;
            part.sourceObject = topIndex;
            const QString pivot = spec.pivotSource;
            spec.part = std::make_shared<const ChartPart>(part);
            syncChartFields(spec);
            spec.pivotSource = pivot;
        }
        if (!spec.series.isEmpty()) {
            wb->charts.append(spec);
            // M112: the editable chart tree retains c:pivotSource. Mark its
            // anchor modelled so deleting a PivotChart also removes it on save.
            modelled.append(topIndex);
        }
    }
    SheetSource source = sheet.source();
    std::sort(modelled.begin(), modelled.end());
    source.modelledObjects = modelled;
    wb->sheetAt(sheetIndex).setSource(source);
}

void readChartSheet(const QString &packagePath, Workbook *wb, qint32 sheetIndex, const QString &sheetPart)
{
    Sheet &sheet = wb->sheetAt(sheetIndex);
    sheet.setChartSheet(true);
    SheetSource source = sheet.source();
    source.part = sheetPart;
    sheet.setSource(source);
    QXlsx::ZipReader zip(packagePath);
    if (!zip.exists() || sheetPart.isEmpty()) {
        return;
    }
    const QString ownerDir = sheetPart.left(sheetPart.lastIndexOf(QLatin1Char('/')));
    QString drawingPart;
    for (const auto &[type, target] : readRels(zip, relsPathFor(sheetPart))) {
        if (type.endsWith(QLatin1String("/drawing"))) {
            drawingPart = resolveTarget(ownerDir, target);
            break;
        }
    }
    const QByteArray drawingXml = drawingPart.isEmpty() ? QByteArray() : zip.fileData(drawingPart);
    if (drawingXml.isEmpty()) {
        return;
    }
    ChartSpec spec;
    spec.sheet = sheetIndex;
    spec.sourceSheet = sheetPart;
    QString chartRid;
    if (const auto drawing = Ooxml::parseXml(drawingXml)) {
        const auto elements = drawing->elements();
        for (int i = 0; i < elements.size(); ++i) {
            chartRid = readChartAnchor(*elements.at(i), sheet, &spec);
            if (!chartRid.isEmpty()) { spec.sourceObject = i; break; }
        }
    }
    const QString drawingDir = drawingPart.left(drawingPart.lastIndexOf(QLatin1Char('/')));
    const QString chartPart = resolveTarget(drawingDir, readRels(zip, relsPathFor(drawingPart)).value(chartRid).second);
    const QByteArray chartXml = chartRid.isEmpty() ? QByteArray() : zip.fileData(chartPart);
    if (chartXml.isEmpty()) {
        return;
    }
    readChartPart(chartXml, &spec);
    if (const Ooxml::XmlElementPtr tree = Ooxml::parseXml(chartXml); tree && (Chart::Xml::plotAreaOf(*tree) != nullptr || Chart::Ex::isChart(*tree))) {
        ChartPart part;
        part.tree = tree;
        part.sourcePart = chartPart;
        part.sourceSheet = sheetPart;
        spec.part = std::make_shared<const ChartPart>(part);
        const QString pivot = spec.pivotSource;
        syncChartFields(spec);
        spec.pivotSource = pivot;
    }
    wb->charts.append(spec);
}

} // namespace QindaOffice::Calc::IO
