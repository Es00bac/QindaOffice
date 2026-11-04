// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Helpers of the M105 (D-122) chart tests through calc_io: the charts of a
// saved worksheet in anchor order with what each names, a package's broken
// relationships, file bytes and a model rendered to an image.

#include "excel_package.h"

#include "chart_model.h"
#include "chart_paint.h"
#include "ooxml_package.h"

#include <QFile>
#include <QImage>
#include <QPainter>
#include <QRegularExpression>

namespace XlChartSupport {

namespace Ooxml = QindaOffice::Ooxml;
namespace Chart = QindaOffice::Chart;
using Ooxml::Package;
using namespace QindaOffice::Test;

inline const QString kChartType = QStringLiteral("application/vnd.openxmlformats-officedocument.drawingml.chart+xml");

struct Placed {
    QString part;
    QByteArray bytes;
    QString anchor;          // the anchor element, serialized
    QList<QPair<QString, QByteArray>> related; // relationship id and the bytes of what it leads to
};

// The charts of a worksheet part's drawing, in anchor order.
inline QList<Placed> chartsOn(const Package &package, const QString &sheetPart)
{
    QList<Placed> out;
    const auto drawing = package.firstOfType(sheetPart, officeRel("drawing"));
    if (!drawing) {
        return out;
    }
    const QString drawingPart = package.targetPart(sheetPart, *drawing);
    const auto root = package.xml(drawingPart);
    if (!root) {
        return out;
    }
    for (const auto &child : root->children) {
        if (!child.element) {
            continue;
        }
        const Ooxml::XmlElement *frame = child.element->descendant(QString::fromUtf16(Ooxml::Ns::C), u"chart");
        if (frame == nullptr) {
            continue;
        }
        const auto rel = package.relationship(drawingPart, frame->attribute(QString::fromUtf16(Ooxml::Ns::R), u"id"));
        if (!rel) {
            continue;
        }
        Placed placed;
        placed.part = package.targetPart(drawingPart, *rel);
        placed.bytes = package.data(placed.part);
        placed.anchor = Ooxml::serializeFragment(*child.element);
        for (const Ooxml::Relationship &r : package.relationships(placed.part)) {
            placed.related.append({r.id, r.external ? QByteArray() : package.data(package.targetPart(placed.part, r))});
        }
        out.append(placed);
    }
    return out;
}

inline QString firstSheetPart(const Package &package)
{
    const auto root = package.xml(QStringLiteral("xl/workbook.xml"));
    const auto *sheets = root ? root->child(QString::fromUtf16(Ooxml::Ns::S), u"sheets") : nullptr;
    if (sheets == nullptr) {
        return {};
    }
    const auto list = sheets->elements(QString::fromUtf16(Ooxml::Ns::S), u"sheet");
    const auto rel = package.relationship(QStringLiteral("xl/workbook.xml"), list.first()->attribute(QString::fromUtf16(Ooxml::Ns::R), u"id"));
    return rel ? package.targetPart(QStringLiteral("xl/workbook.xml"), *rel) : QString();
}

// Every internal relationship target exists, and every part has a content type.
inline QString brokenRelationships(const Package &package)
{
    QStringList sources{QString()};
    sources += package.partNames();
    for (const QString &source : std::as_const(sources)) {
        for (const Ooxml::Relationship &rel : package.relationships(source)) {
            if (!rel.external && !package.contains(package.targetPart(source, rel))) {
                return source + QStringLiteral(" → ") + rel.target;
            }
        }
    }
    for (const QString &name : package.partNames()) {
        if (!name.endsWith(QLatin1String(".rels")) && name != u"[Content_Types].xml" && package.contentType(name).isEmpty()) {
            return QStringLiteral("no content type: ") + name;
        }
    }
    return {};
}

inline QByteArray fileBytes(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

inline QImage render(const Chart::Model &model, QSize size = QSize(480, 288))
{
    QImage image(size, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::white);
    QPainter painter(&image);
    Chart::PaintOptions options;
    options.pointScale = 96.0 / 72.0;
    Chart::paint(&painter, QRectF(QPointF(0, 0), QSizeF(size)), model, options);
    return image;
}

} // namespace XlChartSupport
